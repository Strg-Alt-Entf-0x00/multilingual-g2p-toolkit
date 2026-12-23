import express from 'express';
import { execFile } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { promisify } from 'node:util';

const execFileAsync = promisify(execFile);
const ROOT = process.cwd();
const CLI_PATH_CANDIDATES = [
  path.join(ROOT, 'build', 'mg2p_cli'),
  path.join(ROOT, 'build', 'mg2p_cli.exe'),
  path.join(ROOT, 'build', 'Release', 'mg2p_cli.exe'),
];
const EVAL_BIN_PATH_CANDIDATES = [
  path.join(ROOT, 'build', 'mg2p_eval'),
  path.join(ROOT, 'build', 'mg2p_eval.exe'),
  path.join(ROOT, 'build', 'Release', 'mg2p_eval.exe'),
];
const REPORT_CACHE_PATH = path.join(ROOT, 'benchmarks', 'latest_report.json');
const MASS_REPORT_CACHE_PATH = path.join(ROOT, 'benchmarks', 'mass_report.json');
const OPEN_MANIFEST_PATH = path.join(ROOT, 'benchmarks', 'open_corpora', 'manifest.json');

const ALLOWED_LOCALES = new Set([
  'de-DE',
  'en-US',
  'es-ES',
  'fr-FR',
  'it-IT',
  'pt-BR',
  'tr-TR',
]);

async function ensureNativeCli(): Promise<void> {
  if (CLI_PATH_CANDIDATES.some((candidate) => fs.existsSync(candidate)) &&
      EVAL_BIN_PATH_CANDIDATES.some((candidate) => fs.existsSync(candidate))) return;
  if (process.platform === 'win32') {
    await execFileAsync('cmake', ['-S', '.', '-B', 'build', '-DMG2P_BUILD_CLI=ON', '-DMG2P_BUILD_EVAL=ON'], { cwd: ROOT, timeout: 60000 });
    await execFileAsync('cmake', ['--build', 'build', '--config', 'Release', '-j4'], { cwd: ROOT, timeout: 120000 });
    return;
  }
  await execFileAsync('make', ['-j4', 'cli', 'eval'], { cwd: ROOT, timeout: 60000 });
}

async function runCliJson(args: string[]): Promise<unknown> {
  await ensureNativeCli();
  const cliPath = CLI_PATH_CANDIDATES.find((candidate) => fs.existsSync(candidate));
  if (!cliPath) throw new Error('Native MG2P CLI binary was not found');
  const { stdout } = await execFileAsync(cliPath, args, {
    cwd: ROOT,
    timeout: 15000,
    maxBuffer: 8 * 1024 * 1024,
  });
  return JSON.parse(stdout);
}

function attachOpenManifest(report: Record<string, unknown>): Record<string, unknown> {
  if (!fs.existsSync(OPEN_MANIFEST_PATH)) return report;
  try {
    const manifest = JSON.parse(fs.readFileSync(OPEN_MANIFEST_PATH, 'utf-8'));
    return {
      ...report,
      open_corpus_pool_words: typeof manifest.total_unique_words === 'number' ? manifest.total_unique_words : undefined,
    };
  } catch {
    return report;
  }
}

async function startServer() {
  await ensureNativeCli();

  const app = express();
  app.use(express.json({ limit: '64kb' }));

  app.get('/api/locales', async (_req, res) => {
    try {
      const data = await runCliJson(['--locales']);
      res.json(data);
    } catch (err) {
      res.status(500).json({ error: 'Failed to query compiled C99 locales', detail: String(err) });
    }
  });

  app.post('/api/phonemize', async (req, res) => {
    try {
      const locale = typeof req.body?.locale === 'string' ? req.body.locale.trim() : 'de-DE';
      const text = typeof req.body?.text === 'string' ? req.body.text.slice(0, 1024) : '';
      const rulesOnly = Boolean(req.body?.rulesOnly);

      if (!ALLOWED_LOCALES.has(locale)) {
        res.status(400).json({ error: `Unsupported BCP 47 locale: ${locale}` });
        return;
      }
      if (!text.trim()) {
        res.status(400).json({ error: 'Input text must not be empty' });
        return;
      }

      const args = ['--inspect', '--lang', locale, '--text', text];
      if (rulesOnly) args.push('--rules-only');
      const data = await runCliJson(args);
      res.json(data);
    } catch (err) {
      res.status(500).json({ error: 'Native C99 phonemization failed', detail: String(err) });
    }
  });

  async function runAndCacheBenchmark(tier: 'curated' | 'open', forceRun: boolean): Promise<Record<string, unknown>> {
    const cachePath = tier === 'open' ? MASS_REPORT_CACHE_PATH : REPORT_CACHE_PATH;
    if (!forceRun && fs.existsSync(cachePath)) {
      const raw = fs.readFileSync(cachePath, 'utf-8');
      return attachOpenManifest(JSON.parse(raw) as Record<string, unknown>);
    }
    await ensureNativeCli();
    const args =
      tier === 'open'
        ? ['--open', '--all', '--max-words', '5000', '--threads', '4', '--json', '-']
        : ['--all', '--threads', '4', '--json', '-'];
    const evalPath = EVAL_BIN_PATH_CANDIDATES.find((candidate) => fs.existsSync(candidate));
    if (!evalPath) throw new Error('Native MG2P evaluator binary was not found');
    const { stdout } = await execFileAsync(evalPath, args, {
      cwd: ROOT,
      timeout: tier === 'open' ? 60000 : 15000,
      maxBuffer: 16 * 1024 * 1024,
    });
    const parsed = JSON.parse(stdout) as Record<string, unknown>;
    let shouldWriteCache = true;
    if (tier === 'open' && fs.existsSync(cachePath)) {
      try {
        const existing = JSON.parse(fs.readFileSync(cachePath, 'utf-8')) as {
          summary?: { total_words?: number };
        };
        const nextWords = (parsed.summary as { total_words?: number } | undefined)?.total_words ?? 0;
        if ((existing.summary?.total_words ?? 0) > nextWords) {
          shouldWriteCache = false;
        }
      } catch {
        shouldWriteCache = true;
      }
    }
    if (shouldWriteCache) {
      fs.mkdirSync(path.dirname(cachePath), { recursive: true });
      fs.writeFileSync(cachePath, stdout, 'utf-8');
    }
    return attachOpenManifest(parsed);
  }

  app.get('/api/benchmark', async (req, res) => {
    try {
      const tier = req.query.tier === 'open' ? 'open' : 'curated';
      const data = await runAndCacheBenchmark(tier, false);
      res.json(data);
    } catch (err) {
      res.status(500).json({ error: 'Failed to load benchmark report', detail: String(err) });
    }
  });

  app.post('/api/benchmark', async (req, res) => {
    try {
      const tier = req.query.tier === 'open' || req.body?.tier === 'open' ? 'open' : 'curated';
      const data = await runAndCacheBenchmark(tier, true);
      res.json(data);
    } catch (err) {
      res.status(500).json({ error: 'Benchmark run failed', detail: String(err) });
    }
  });

  app.get('/api/audit/:locale', async (req, res) => {
    try {
      const locale = req.params.locale;
      if (!ALLOWED_LOCALES.has(locale)) {
        res.status(400).json({ error: `Unsupported BCP 47 locale: ${locale}` });
        return;
      }
      const limitRaw = Number(req.query.limit ?? 300);
      const limit = Number.isFinite(limitRaw) ? Math.min(Math.max(Math.round(limitRaw), 10), 1000) : 300;
      const data = await runCliJson(['--audit-dict', '--lang', locale, '--limit', String(limit)]);
      res.json(data);
    } catch (err) {
      res.status(500).json({ error: 'Dictionary purity audit failed', detail: String(err) });
    }
  });

  const isProd = process.env.NODE_ENV === 'production' && fs.existsSync(path.join(ROOT, '.dist', 'index.html'));

  if (!isProd) {
    const { createServer: createViteServer } = await import('vite');
    const vite = await createViteServer({
      server: { middlewareMode: true },
      appType: 'spa',
    });
    app.use(vite.middlewares);
  } else {
    const distDir = path.join(ROOT, '.dist');
    app.use(express.static(distDir));
    app.get('*', (_req, res) => {
      res.sendFile(path.join(distDir, 'index.html'));
    });
  }

  const port = Number(process.env.PORT ?? 3000);
  app.listen(port, '0.0.0.0', () => {
    console.log(`Multilingual G2P Workbench running at http://localhost:${port}`);
  });
}

startServer().catch((err) => {
  console.error('Fatal startup error:', err);
  process.exit(1);
});
