import type { LocaleBenchmark } from './lib/metrics';

export type NavSection = 'inspector' | 'benchmarks' | 'auditor' | 'architecture';

export interface LocaleInfo {
  locale: string;
  name: string;
  phonemes: number;
  dict_entries: number;
  heap_bytes: number;
  custom_stress: boolean;
  preserve_diacritics: boolean;
}

export interface LocalesResponse {
  version: string;
  locales: LocaleInfo[];
}

export interface WordTrace {
  token: string;
  source: 'dictionary' | 'rules';
  morph_split: string;
  ipa: string;
  rules_only_ipa: string;
}

export interface StreamSegment {
  id: number;
  mnemonic: string;
  ipa: string;
  stress: 'none' | 'primary' | 'secondary';
  boundary: 'none' | 'syllable' | 'morpheme' | 'word' | 'pause';
  length: number;
}

export interface InspectResponse {
  locale: string;
  language_name: string;
  input: string;
  normalized: string;
  rules_only: boolean;
  ipa: string;
  kirshenbaum: string;
  rules_only_ipa: string;
  latency_us: number;
  heap_bytes: number;
  words: WordTrace[];
  segments: StreamSegment[];
}

export type BenchmarkTier = 'curated' | 'open';

export interface BenchmarkReport {
  generated_at: string;
  corpus_tier?: 'curated_gold' | 'open_lexicon';
  open_corpus_pool_words?: number;
  engine_version: string;
  summary: {
    locales_evaluated: number;
    total_words: number;
    avg_strict_per_pct: number;
    avg_allophone_per_pct: number;
    avg_stress_acc_pct: number;
    avg_rules_coverage_pct: number;
    total_dict_entries: number;
  };
  locales: LocaleBenchmark[];
}

export interface AuditEntry {
  word: string;
  dict_ipa: string;
  rules_ipa: string;
  redundant: boolean;
}

export interface AuditReport {
  locale: string;
  language_name: string;
  total_entries: number;
  redundant_entries: number;
  necessary_entries: number;
  purity_pct: number;
  entries: AuditEntry[];
}
