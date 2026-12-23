export interface LocaleBenchmark {
  locale: string;
  language_name: string;
  corpus_size: number;
  duplicates_removed: number;
  engine_errors?: number;
  strict_per_pct: number;
  allophone_per_pct: number;
  allophone_per_ci95_pct?: number;
  rules_only_per_pct: number;
  wer_pct: number;
  word_acc_pct: number;
  allophone_word_acc_pct?: number;
  stress_acc_pct: number;
  rules_coverage_pct: number;
  dict_entries: number;
  phoneme_count: number;
  heap_bytes: number;
  throughput_wps: number;
  top_confusions: Array<{ pair: string; count: number }>;
  top_error_suffixes?: Array<{ suffix: string; count: number }>;
  mismatches: Array<{
    word: string;
    category: string;
    gold: string;
    predicted: string;
    rules_only: string;
    source: 'dictionary' | 'rules';
    strict_edits: number;
    allophone_edits: number;
    stress_match: boolean;
  }>;
}

export type SortField =
  | 'locale'
  | 'strict_per_pct'
  | 'allophone_per_pct'
  | 'rules_only_per_pct'
  | 'stress_acc_pct'
  | 'rules_coverage_pct'
  | 'dict_entries'
  | 'throughput_wps';

export function sortBenchmarks(
  rows: LocaleBenchmark[],
  field: SortField,
  direction: 'asc' | 'desc'
): LocaleBenchmark[] {
  const mult = direction === 'asc' ? 1 : -1;
  return [...rows].sort((a, b) => {
    if (field === 'locale') {
      return a.locale.localeCompare(b.locale) * mult;
    }
    return (a[field] - b[field]) * mult;
  });
}

export function formatBytes(bytes: number): string {
  if (!Number.isFinite(bytes) || bytes < 0) return '0 B';
  if (bytes < 1024) return `${Math.round(bytes)} B`;
  const kb = bytes / 1024;
  if (kb < 1024) return `${kb.toFixed(1)} KB`;
  return `${(kb / 1024).toFixed(2)} MB`;
}

export function formatWordsPerSec(wps: number): string {
  if (!Number.isFinite(wps) || wps <= 0) return '0 w/s';
  if (wps >= 1000) return `${(wps / 1000).toFixed(1)}k w/s`;
  return `${Math.round(wps)} w/s`;
}

export function formatCompactCount(count: number): string {
  if (!Number.isFinite(count) || count < 0) return '0';
  if (count >= 1_000_000) return `${(count / 1_000_000).toFixed(2)}M`;
  if (count >= 1_000) return `${Math.round(count / 1_000)}k`;
  return String(Math.round(count));
}

export function formatCi95(ci?: number): string {
  if (typeof ci !== 'number' || !Number.isFinite(ci) || ci < 0) return '';
  return `±${ci.toFixed(2)}%`;
}

export function computeWeightedStrictPer(rows: LocaleBenchmark[]): number {
  if (rows.length === 0) return 0;
  let totalWeight = 0;
  let weightedSum = 0;
  for (const r of rows) {
    const w = Math.max(r.corpus_size, 0);
    totalWeight += w;
    weightedSum += r.strict_per_pct * w;
  }
  if (totalWeight === 0) return 0;
  return Number((weightedSum / totalWeight).toFixed(2));
}

export function filterAuditEntries<T extends { word: string; dict_ipa: string; rules_ipa: string; redundant: boolean }>(
  entries: T[],
  query: string,
  filterMode: 'all' | 'redundant' | 'necessary'
): T[] {
  const q = query.trim().toLowerCase();
  return entries.filter((e) => {
    if (filterMode === 'redundant' && !e.redundant) return false;
    if (filterMode === 'necessary' && e.redundant) return false;
    if (!q) return true;
    return (
      e.word.toLowerCase().includes(q) ||
      e.dict_ipa.toLowerCase().includes(q) ||
      e.rules_ipa.toLowerCase().includes(q)
    );
  });
}
