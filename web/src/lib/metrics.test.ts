import test from 'node:test';
import assert from 'node:assert/strict';
import {
  computeWeightedStrictPer,
  filterAuditEntries,
  formatBytes,
  formatCi95,
  formatCompactCount,
  formatWordsPerSec,
  sortBenchmarks,
  type LocaleBenchmark,
} from './metrics.ts';

const SAMPLE_ROWS: LocaleBenchmark[] = [
  {
    locale: 'es-ES',
    language_name: 'Spanish (Castilian)',
    corpus_size: 60,
    duplicates_removed: 0,
    strict_per_pct: 0.0,
    allophone_per_pct: 0.0,
    rules_only_per_pct: 0.6,
    wer_pct: 1.67,
    word_acc_pct: 98.33,
    stress_acc_pct: 98.33,
    rules_coverage_pct: 98.3,
    dict_entries: 14,
    phoneme_count: 44,
    heap_bytes: 912,
    throughput_wps: 102215,
    top_confusions: [],
    mismatches: [],
  },
  {
    locale: 'en-US',
    language_name: 'English (General American)',
    corpus_size: 65,
    duplicates_removed: 0,
    strict_per_pct: 2.82,
    allophone_per_pct: 2.56,
    rules_only_per_pct: 12.5,
    wer_pct: 10.77,
    word_acc_pct: 89.23,
    stress_acc_pct: 95.31,
    rules_coverage_pct: 75.4,
    dict_entries: 300,
    phoneme_count: 59,
    heap_bytes: 7776,
    throughput_wps: 90656,
    top_confusions: [],
    mismatches: [],
  },
];

test('sortBenchmarks sorts numerically and lexicographically', () => {
  const byPerAsc = sortBenchmarks(SAMPLE_ROWS, 'strict_per_pct', 'asc');
  assert.equal(byPerAsc[0].locale, 'es-ES');
  const byPerDesc = sortBenchmarks(SAMPLE_ROWS, 'strict_per_pct', 'desc');
  assert.equal(byPerDesc[0].locale, 'en-US');
  const byLocale = sortBenchmarks(SAMPLE_ROWS, 'locale', 'asc');
  assert.equal(byLocale[0].locale, 'en-US');
});

test('formatBytes, formatWordsPerSec, formatCompactCount, and formatCi95 format telemetry clearly', () => {
  assert.equal(formatBytes(912), '912 B');
  assert.equal(formatBytes(93624), '91.4 KB');
  assert.equal(formatWordsPerSec(146199), '146.2k w/s');
  assert.equal(formatWordsPerSec(420), '420 w/s');
  assert.equal(formatCompactCount(385), '385');
  assert.equal(formatCompactCount(35000), '35k');
  assert.equal(formatCompactCount(611227), '611k');
  assert.equal(formatCompactCount(2016550), '2.02M');
  assert.equal(formatCi95(0.02), '±0.02%');
  assert.equal(formatCi95(undefined), '');
});

test('computeWeightedStrictPer weights by corpus size', () => {
  const weighted = computeWeightedStrictPer(SAMPLE_ROWS);
  assert.equal(weighted, 1.47);
});

test('filterAuditEntries filters by redundancy and query substring', () => {
  const entries = [
    { word: 'all', dict_ipa: 'ˈɔːl', rules_ipa: 'ˈɔːl', redundant: true },
    { word: 'through', dict_ipa: 'θɹˈuː', rules_ipa: 'θɹˈaʊ', redundant: false },
  ];
  assert.equal(filterAuditEntries(entries, '', 'redundant').length, 1);
  assert.equal(filterAuditEntries(entries, '', 'necessary')[0].word, 'through');
  assert.equal(filterAuditEntries(entries, 'θɹ', 'all').length, 1);
});
