import { useCallback, useEffect, useState } from 'react';
import {
  Activity,
  BarChart3,
  BookCheck,
  Cpu,
  Menu,
  RefreshCw,
  X,
} from 'lucide-react';
import type {
  AuditReport,
  BenchmarkReport,
  BenchmarkTier,
  InspectResponse,
  LocaleInfo,
  LocalesResponse,
  NavSection,
} from './types';
import { LOCALE_PRESETS } from './lib/presets';
import { InspectorView } from './components/InspectorView';
import { BenchmarksView } from './components/BenchmarksView';
import { AuditorView } from './components/AuditorView';
import { ArchitectureView } from './components/ArchitectureView';

const NAV_ITEMS: Array<{ id: NavSection; label: string; icon: typeof Activity }> = [
  { id: 'inspector', label: 'Live G2P Inspector', icon: Activity },
  { id: 'benchmarks', label: 'Scientific Benchmarks', icon: BarChart3 },
  { id: 'auditor', label: 'Dictionary Purity', icon: BookCheck },
  { id: 'architecture', label: 'C99 / ESP-IDF Core', icon: Cpu },
];

const VIEW_TITLES: Record<NavSection, string> = {
  inspector: 'Live G2P Pipeline Inspector',
  benchmarks: 'Scientific Benchmark Suite',
  auditor: 'Dictionary Purity Auditor',
  architecture: 'Portable C99 / ESP-IDF Architecture',
};

export function App() {
  const [section, setSection] = useState<NavSection>('inspector');
  const [mobileNavOpen, setMobileNavOpen] = useState(false);

  const [locales, setLocales] = useState<LocaleInfo[]>([]);
  const [selectedLocale, setSelectedLocale] = useState<string>('es-ES');

  const [inputText, setInputText] = useState<string>(LOCALE_PRESETS['es-ES'][0].text);
  const [rulesOnly, setRulesOnly] = useState<boolean>(false);
  const [inspectResult, setInspectResult] = useState<InspectResponse | null>(null);
  const [inspectLoading, setInspectLoading] = useState<boolean>(false);
  const [inspectError, setInspectError] = useState<string | null>(null);

  const [benchmarkTier, setBenchmarkTier] = useState<BenchmarkTier>('open');
  const [benchmarkReport, setBenchmarkReport] = useState<BenchmarkReport | null>(null);
  const [benchmarkLoading, setBenchmarkLoading] = useState<boolean>(false);
  const [benchmarkRunning, setBenchmarkRunning] = useState<boolean>(false);
  const [benchmarkError, setBenchmarkError] = useState<string | null>(null);

  const [auditReport, setAuditReport] = useState<AuditReport | null>(null);
  const [auditLoading, setAuditLoading] = useState<boolean>(false);
  const [auditError, setAuditError] = useState<string | null>(null);

  useEffect(() => {
    let active = true;
    fetch('/api/locales')
      .then((res) => {
        if (!res.ok) throw new Error(`HTTP ${res.status}`);
        return res.json() as Promise<LocalesResponse>;
      })
      .then((data) => {
        if (active && Array.isArray(data.locales)) {
          setLocales(data.locales);
        }
      })
      .catch(() => {});
    return () => {
      active = false;
    };
  }, []);

  const runInspect = useCallback(
    async (loc: string, txt: string, pureRules: boolean) => {
      if (!txt.trim()) return;
      setInspectLoading(true);
      setInspectError(null);
      try {
        const res = await fetch('/api/phonemize', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ locale: loc, text: txt, rulesOnly: pureRules }),
        });
        const data = await res.json();
        if (!res.ok) {
          throw new Error(data.error || `HTTP ${res.status}`);
        }
        setInspectResult(data as InspectResponse);
      } catch (err) {
        setInspectError(err instanceof Error ? err.message : 'Phonemization failed');
      } finally {
        setInspectLoading(false);
      }
    },
    []
  );

  // Initial inspection on mount and when rulesOnly or locale changes
  useEffect(() => {
    runInspect(selectedLocale, inputText, rulesOnly);
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [selectedLocale, rulesOnly]);

  const loadBenchmark = useCallback(async (tier: BenchmarkTier, forceRun: boolean) => {
    if (forceRun) setBenchmarkRunning(true);
    else setBenchmarkLoading(true);
    setBenchmarkError(null);
    try {
      const res = await fetch(`/api/benchmark?tier=${encodeURIComponent(tier)}`, {
        method: forceRun ? 'POST' : 'GET',
      });
      const data = await res.json();
      if (!res.ok) throw new Error(data.error || `HTTP ${res.status}`);
      setBenchmarkReport(data as BenchmarkReport);
    } catch (err) {
      setBenchmarkError(err instanceof Error ? err.message : 'Benchmark failed');
    } finally {
      setBenchmarkLoading(false);
      setBenchmarkRunning(false);
    }
  }, []);

  const loadAudit = useCallback(async (loc: string) => {
    setAuditLoading(true);
    setAuditError(null);
    try {
      const res = await fetch(`/api/audit/${encodeURIComponent(loc)}?limit=300`);
      const data = await res.json();
      if (!res.ok) throw new Error(data.error || `HTTP ${res.status}`);
      setAuditReport(data as AuditReport);
    } catch (err) {
      setAuditError(err instanceof Error ? err.message : 'Audit failed');
    } finally {
      setAuditLoading(false);
    }
  }, []);

  useEffect(() => {
    if (section === 'benchmarks') {
      loadBenchmark(benchmarkTier, false);
    }
  }, [section, benchmarkTier, loadBenchmark]);

  useEffect(() => {
    if (section === 'auditor') {
      loadAudit(selectedLocale);
    }
  }, [section, selectedLocale, loadAudit]);

  const handleLocaleChange = (nextLocale: string) => {
    setSelectedLocale(nextLocale);
    const defaultPreset = LOCALE_PRESETS[nextLocale]?.[0]?.text;
    if (defaultPreset) {
      setInputText(defaultPreset);
      runInspect(nextLocale, defaultPreset, rulesOnly);
    }
  };

  const currentLocaleInfo = locales.find((l) => l.locale === selectedLocale);

  return (
    <div className="flex min-h-screen bg-[#F8FAFC] text-[#0F172A]">
      {/* Desktop Sidebar */}
      <aside className="hidden w-60 shrink-0 flex-col border-r border-[#E2E8F0] bg-white lg:flex">
        <div className="flex h-16 items-center border-b border-[#E2E8F0] px-5">
          <div>
            <div className="text-sm font-bold tracking-tight text-[#0F172A]">Multilingual G2P</div>
            <div className="font-mono text-[11px] text-[#64748B]">C99 Core · 7 Locales</div>
          </div>
        </div>

        <nav className="flex-1 space-y-1 p-3" aria-label="Primary navigation">
          {NAV_ITEMS.map((item) => {
            const Icon = item.icon;
            const active = section === item.id;
            return (
              <button
                key={item.id}
                type="button"
                onClick={() => setSection(item.id)}
                className={`flex w-full items-center gap-2.5 rounded-lg px-3 py-2 text-left text-xs font-medium transition-colors ${
                  active
                    ? 'bg-[#EFF6FF] font-semibold text-[#1D4ED8]'
                    : 'text-[#475569] hover:bg-[#F8FAFC] hover:text-[#0F172A]'
                }`}
              >
                <Icon className="h-4 w-4 shrink-0" />
                <span className="truncate">{item.label}</span>
              </button>
            );
          })}
        </nav>

        <div className="border-t border-[#E2E8F0] p-4 text-[11px] text-[#64748B]">
          <div className="font-semibold text-[#334155]">Rule-First Architecture</div>
          <p className="mt-1 leading-relaxed">
            Portable ISO C99 + C++17 wrapper + ESP-IDF component. All results execute natively.
          </p>
        </div>
      </aside>

      {/* Mobile Sidebar Drawer */}
      {mobileNavOpen && (
        <div className="fixed inset-0 z-40 flex lg:hidden">
          <div
            className="fixed inset-0 bg-[#0F172A]/40"
            onClick={() => setMobileNavOpen(false)}
          />
          <aside className="relative z-50 flex w-64 flex-col bg-white shadow-xl">
            <div className="flex h-16 items-center justify-between border-b border-[#E2E8F0] px-4">
              <div className="text-sm font-bold text-[#0F172A]">Multilingual G2P</div>
              <button
                type="button"
                onClick={() => setMobileNavOpen(false)}
                aria-label="Close navigation"
                className="rounded-md p-1.5 text-[#475569] hover:bg-[#F1F5F9]"
              >
                <X className="h-4 w-4" />
              </button>
            </div>
            <nav className="space-y-1 p-3">
              {NAV_ITEMS.map((item) => {
                const Icon = item.icon;
                const active = section === item.id;
                return (
                  <button
                    key={item.id}
                    type="button"
                    onClick={() => {
                      setSection(item.id);
                      setMobileNavOpen(false);
                    }}
                    className={`flex w-full items-center gap-2.5 rounded-lg px-3 py-2 text-left text-xs font-medium ${
                      active
                        ? 'bg-[#EFF6FF] font-semibold text-[#1D4ED8]'
                        : 'text-[#475569] hover:bg-[#F8FAFC]'
                    }`}
                  >
                    <Icon className="h-4 w-4 shrink-0" />
                    <span>{item.label}</span>
                  </button>
                );
              })}
            </nav>
          </aside>
        </div>
      )}

      {/* Main Column */}
      <div className="flex min-w-0 flex-1 flex-col">
        {/* Strict 3-Zone Top Header */}
        <header className="sticky top-0 z-30 flex h-16 items-center justify-between gap-3 border-b border-[#E2E8F0] bg-white px-4 lg:px-8">
          <div className="flex min-w-0 items-center gap-2.5">
            <button
              type="button"
              onClick={() => setMobileNavOpen(true)}
              aria-label="Open navigation"
              className="shrink-0 rounded-lg p-1.5 text-[#475569] hover:bg-[#F1F5F9] lg:hidden"
            >
              <Menu className="h-5 w-5" />
            </button>
            <h1 className="truncate text-sm font-bold tracking-tight text-[#0F172A] sm:text-base">
              {VIEW_TITLES[section]}
            </h1>
          </div>

          <div className="flex shrink-0 items-center gap-2.5">
            <label htmlFor="locale-select" className="sr-only">
              Select BCP 47 Locale
            </label>
            <select
              id="locale-select"
              value={selectedLocale}
              onChange={(e) => handleLocaleChange(e.target.value)}
              className="max-w-[138px] truncate rounded-lg border border-[#CBD5E1] bg-[#F8FAFC] px-2.5 py-1.5 font-mono text-xs font-medium text-[#0F172A] focus:border-[#1D4ED8] focus:bg-white focus:outline-none sm:max-w-none"
            >
              {(locales.length > 0
                ? locales
                : [
                    { locale: 'de-DE', name: 'German (Standard)' },
                    { locale: 'en-US', name: 'English (General American)' },
                    { locale: 'es-ES', name: 'Spanish (Castilian)' },
                    { locale: 'fr-FR', name: 'French (Metropolitan)' },
                    { locale: 'it-IT', name: 'Italian (Standard)' },
                    { locale: 'pt-BR', name: 'Portuguese (Brazilian)' },
                    { locale: 'tr-TR', name: 'Turkish (Standard)' },
                  ]
              ).map((loc) => (
                <option key={loc.locale} value={loc.locale}>
                  {loc.locale} · {loc.name}
                </option>
              ))}
            </select>

            {section === 'benchmarks' && (
              <button
                type="button"
                onClick={() => loadBenchmark(benchmarkTier, true)}
                disabled={benchmarkRunning}
                className="hidden shrink-0 items-center gap-1.5 whitespace-nowrap rounded-lg bg-[#1D4ED8] px-3 py-1.5 text-xs font-semibold text-white transition-colors hover:bg-[#1E40AF] disabled:opacity-50 sm:inline-flex"
              >
                <RefreshCw className={`h-3.5 w-3.5 ${benchmarkRunning ? 'animate-spin' : ''}`} />
                {benchmarkRunning ? 'Evaluating...' : 'Run Live Suite'}
              </button>
            )}
          </div>
        </header>

        {/* Scrollable Content Workspace */}
        <main className="mx-auto w-full max-w-6xl flex-1 px-4 py-6 lg:px-8">
          {section === 'inspector' && (
            <InspectorView
              locale={selectedLocale}
              localeInfo={currentLocaleInfo}
              text={inputText}
              onTextChange={setInputText}
              rulesOnly={rulesOnly}
              onRulesOnlyChange={setRulesOnly}
              result={inspectResult}
              loading={inspectLoading}
              error={inspectError}
              onRun={() => runInspect(selectedLocale, inputText, rulesOnly)}
            />
          )}

          {section === 'benchmarks' && (
            <BenchmarksView
              report={benchmarkReport}
              tier={benchmarkTier}
              onTierChange={setBenchmarkTier}
              loading={benchmarkLoading}
              running={benchmarkRunning}
              error={benchmarkError}
              onRunBenchmark={() => loadBenchmark(benchmarkTier, true)}
            />
          )}

          {section === 'auditor' && (
            <AuditorView
              audit={auditReport}
              loading={auditLoading}
              error={auditError}
            />
          )}

          {section === 'architecture' && <ArchitectureView locales={locales} />}
        </main>
      </div>
    </div>
  );
}

export default App;
