import { useState } from 'react';
import { ArrowUpDown, RefreshCw } from 'lucide-react';
import type { BenchmarkReport, BenchmarkTier } from '../types';
import {
  formatBytes,
  formatCi95,
  formatCompactCount,
  formatWordsPerSec,
  sortBenchmarks,
  type LocaleBenchmark,
  type SortField,
} from '../lib/metrics';

interface BenchmarksViewProps {
  report: BenchmarkReport | null;
  tier: BenchmarkTier;
  onTierChange: (tier: BenchmarkTier) => void;
  loading: boolean;
  running: boolean;
  error: string | null;
  onRunBenchmark: () => void;
}

export function BenchmarksView({
  report,
  tier,
  onTierChange,
  loading,
  running,
  error,
  onRunBenchmark,
}: BenchmarksViewProps) {
  const [sortField, setSortField] = useState<SortField>('allophone_per_pct');
  const [sortDir, setSortDir] = useState<'asc' | 'desc'>('asc');
  const [selectedLocale, setSelectedLocale] = useState<string>('de-DE');

  const toggleSort = (field: SortField) => {
    if (sortField === field) {
      setSortDir((prev) => (prev === 'asc' ? 'desc' : 'asc'));
    } else {
      setSortField(field);
      setSortDir(
        field === 'throughput_wps' || field === 'stress_acc_pct' || field === 'rules_coverage_pct'
          ? 'desc'
          : 'asc'
      );
    }
  };

  if (loading && !report) {
    return (
      <div className="rounded-xl border border-[#E2E8F0] bg-white p-8 text-center text-sm text-[#64748B]">
        Running native C99 scientific benchmark suite across all 7 languages...
      </div>
    );
  }

  if (error && !report) {
    return (
      <div className="rounded-xl border border-[#E2E8F0] bg-white p-6 text-sm text-[#BE123C]">
        {error}
      </div>
    );
  }

  if (!report) return null;

  const sortedRows = sortBenchmarks(report.locales, sortField, sortDir);
  const activeDetail: LocaleBenchmark | undefined =
    report.locales.find((l) => l.locale === selectedLocale) ?? sortedRows[0];
  const isOpenTier = tier === 'open';
  const poolWords = report.open_corpus_pool_words;

  const renderSortHeader = (label: string, field: SortField, alignRight = true) => (
    <th className={`px-4 py-3 ${alignRight ? 'text-right' : 'text-left'}`}>
      <button
        type="button"
        onClick={() => toggleSort(field)}
        className={`inline-flex items-center gap-1 whitespace-nowrap text-[11px] font-semibold uppercase tracking-wider transition-colors ${
          sortField === field ? 'text-[#1D4ED8]' : 'text-[#64748B] hover:text-[#0F172A]'
        }`}
      >
        {label}
        <ArrowUpDown className="h-3 w-3" />
      </button>
    </th>
  );

  return (
    <div className="space-y-6">
      {/* KPI Summary Strip */}
      <section className="grid grid-cols-2 gap-4 lg:grid-cols-4">
        <div className="rounded-xl border border-[#E2E8F0] bg-white p-4">
          <p className="text-[11px] font-semibold uppercase tracking-wider text-[#64748B]">
            7-Lang Mean Allo PER
          </p>
          <p className="mt-1.5 font-mono text-2xl font-bold tabular-nums text-[#059669]">
            {report.summary.avg_allophone_per_pct.toFixed(2)}%
          </p>
          <p className="mt-1 text-xs text-[#64748B]">
            Strict IPA PER:{' '}
            <span className="font-mono font-medium text-[#0F172A]">
              {report.summary.avg_strict_per_pct.toFixed(2)}%
            </span>
          </p>
        </div>

        <div className="rounded-xl border border-[#E2E8F0] bg-white p-4">
          <p className="text-[11px] font-semibold uppercase tracking-wider text-[#64748B]">
            Mean Stress Accuracy
          </p>
          <p className="mt-1.5 font-mono text-2xl font-bold tabular-nums text-[#0F172A]">
            {report.summary.avg_stress_acc_pct.toFixed(2)}%
          </p>
          <p className="mt-1 text-xs text-[#64748B]">
            Primary lexical stress placement
          </p>
        </div>

        <div className="rounded-xl border border-[#E2E8F0] bg-white p-4">
          <p className="text-[11px] font-semibold uppercase tracking-wider text-[#64748B]">
            Pure Rules Coverage
          </p>
          <p className="mt-1.5 font-mono text-2xl font-bold tabular-nums text-[#1D4ED8]">
            {report.summary.avg_rules_coverage_pct.toFixed(1)}%
          </p>
          <p className="mt-1 text-xs text-[#64748B]">
            {report.summary.total_dict_entries.toLocaleString()} total dict exceptions
          </p>
        </div>

        <div className="rounded-xl border border-[#E2E8F0] bg-white p-4">
          <p className="text-[11px] font-semibold uppercase tracking-wider text-[#64748B]">
            {isOpenTier
              ? poolWords && report.summary.total_words >= poolWords
                ? 'Full Open Lexicon'
                : 'Open Lexicon Sample'
              : 'Curated Gold Corpus'}
          </p>
          <p className="mt-1.5 font-mono text-2xl font-bold tabular-nums text-[#0F172A]">
            {report.summary.total_words.toLocaleString()}
          </p>
          <p className="mt-1 text-xs text-[#64748B]">
            {isOpenTier && poolWords
              ? report.summary.total_words >= poolWords
                ? '100% full corpus · 0% sampled · WikiPron/ipa-dict'
                : `Sample of ${formatCompactCount(poolWords)} WikiPron/ipa-dict`
              : `SHA-256 deduplicated · ${report.summary.locales_evaluated} locales`}
          </p>
        </div>
      </section>

      {/* Main Sortable Benchmark Matrix */}
      <section className="overflow-hidden rounded-xl border border-[#E2E8F0] bg-white">
        <div className="flex flex-wrap items-center justify-between gap-3 border-b border-[#E2E8F0] px-5 py-4">
          <div>
            <h2 className="text-sm font-semibold text-[#0F172A]">
              Multi-Language Scientific Benchmark Matrix
            </h2>
            <p className="text-xs text-[#64748B]">
              {isOpenTier
                ? `Unseen open-vocabulary test (${report.summary.total_words.toLocaleString()} SHA-256 deduplicated words from WikiPron + ipa-dict)`
                : 'Curated phenomenon stress test across orthography, morphology, and irregulars'}
            </p>
          </div>

          <div className="flex flex-wrap items-center gap-2">
            <div
              className="inline-flex rounded-lg border border-[#E2E8F0] bg-[#F8FAFC] p-0.5 text-xs"
              role="group"
              aria-label="Benchmark corpus tier"
            >
              <button
                type="button"
                onClick={() => onTierChange('open')}
                disabled={loading || running}
                className={`whitespace-nowrap rounded-md px-2.5 py-1 font-medium transition-colors ${
                  isOpenTier
                    ? 'bg-white text-[#1D4ED8] shadow-xs'
                    : 'text-[#64748B] hover:text-[#0F172A]'
                }`}
              >
                Open Lexicon ({formatCompactCount(isOpenTier ? report.summary.total_words : (poolWords ?? 2016550))})
              </button>
              <button
                type="button"
                onClick={() => onTierChange('curated')}
                disabled={loading || running}
                className={`whitespace-nowrap rounded-md px-2.5 py-1 font-medium transition-colors ${
                  !isOpenTier
                    ? 'bg-white text-[#1D4ED8] shadow-xs'
                    : 'text-[#64748B] hover:text-[#0F172A]'
                }`}
              >
                Curated Gold ({!isOpenTier ? report.summary.total_words : 385})
              </button>
            </div>

            <button
              type="button"
              onClick={onRunBenchmark}
              disabled={running}
              className="inline-flex shrink-0 items-center gap-1.5 whitespace-nowrap rounded-lg bg-[#1D4ED8] px-3.5 py-1.5 text-xs font-semibold text-white transition-colors hover:bg-[#1E40AF] disabled:opacity-50 sm:hidden"
            >
              <RefreshCw className={`h-3.5 w-3.5 ${running ? 'animate-spin' : ''}`} />
              {running ? 'Evaluating...' : 'Run Suite'}
            </button>
          </div>
        </div>

        <div className="overflow-x-auto">
          <table className="w-full border-collapse text-xs">
            <thead>
              <tr className="border-b border-[#E2E8F0] bg-[#F8FAFC]">
                {renderSortHeader('Locale', 'locale', false)}
                {renderSortHeader('Allo PER', 'allophone_per_pct')}
                {renderSortHeader('Strict PER', 'strict_per_pct')}
                {renderSortHeader('Rules PER', 'rules_only_per_pct')}
                {renderSortHeader('Stress Acc', 'stress_acc_pct')}
                {renderSortHeader('Rules Cov', 'rules_coverage_pct')}
                {renderSortHeader('Dict Entries', 'dict_entries')}
                {renderSortHeader('Throughput', 'throughput_wps')}
              </tr>
            </thead>
            <tbody className="divide-y divide-[#F1F5F9]">
              {sortedRows.map((row) => {
                const isSelected = activeDetail?.locale === row.locale;
                return (
                  <tr
                    key={row.locale}
                    onClick={() => setSelectedLocale(row.locale)}
                    className={`cursor-pointer transition-colors ${
                      isSelected ? 'bg-[#EFF6FF]/70' : 'hover:bg-[#F8FAFC]'
                    }`}
                  >
                    <td className="px-4 py-3">
                      <div className="font-mono font-semibold text-[#0F172A]">{row.locale}</div>
                      <div className="text-[11px] text-[#64748B]">
                        {row.language_name} · {formatBytes(row.heap_bytes)} RAM
                      </div>
                    </td>
                    <td className="px-4 py-3 text-right font-mono font-semibold tabular-nums">
                      <span
                        className={
                          row.allophone_per_pct <= 2.0
                            ? 'text-[#059669]'
                            : row.allophone_per_pct <= 8.0
                              ? 'text-[#0F172A]'
                              : 'text-[#B45309]'
                        }
                      >
                        {row.allophone_per_pct.toFixed(2)}%
                      </span>
                      {typeof row.allophone_per_ci95_pct === 'number' && row.allophone_per_ci95_pct > 0 && (
                        <div className="text-[10px] font-normal text-[#94A3B8]">
                          {formatCi95(row.allophone_per_ci95_pct)}
                        </div>
                      )}
                    </td>
                    <td className="px-4 py-3 text-right font-mono tabular-nums text-[#334155]">
                      {row.strict_per_pct.toFixed(2)}%
                    </td>
                    <td className="px-4 py-3 text-right font-mono tabular-nums text-[#475569]">
                      {row.rules_only_per_pct.toFixed(2)}%
                    </td>
                    <td className="px-4 py-3 text-right font-mono tabular-nums text-[#0F172A]">
                      {row.stress_acc_pct.toFixed(2)}%
                    </td>
                    <td className="px-4 py-3 text-right font-mono tabular-nums text-[#1D4ED8]">
                      {row.rules_coverage_pct.toFixed(1)}%
                    </td>
                    <td className="px-4 py-3 text-right font-mono tabular-nums text-[#334155]">
                      {row.dict_entries.toLocaleString()}
                    </td>
                    <td className="px-4 py-3 text-right font-mono tabular-nums text-[#334155]">
                      {formatWordsPerSec(row.throughput_wps)}
                    </td>
                  </tr>
                );
              })}
            </tbody>
          </table>
        </div>
      </section>

      {/* Per-Locale Error Analysis, Confusions & Rule-Mining Suffixes */}
      {activeDetail && (
        <section className="overflow-hidden rounded-xl border border-[#E2E8F0] bg-white">
          <div className="flex flex-wrap items-center justify-between gap-2 border-b border-[#E2E8F0] px-5 py-3.5">
            <div>
              <h3 className="text-sm font-semibold text-[#0F172A]">
                Error Analysis &amp; Rule Mining: {activeDetail.locale} ({activeDetail.language_name})
              </h3>
              <p className="text-xs text-[#64748B]">
                {activeDetail.mismatches.length === 0
                  ? 'Zero strict word errors on this evaluation corpus.'
                  : `Showing top ${activeDetail.mismatches.length} mismatches from ${activeDetail.corpus_size.toLocaleString()} evaluated words (${activeDetail.engine_errors ?? 0} bounded ${(activeDetail.engine_errors ?? 0) === 1 ? 'error' : 'errors'}, 0 crashes).`}
              </p>
            </div>
            <div className="flex flex-wrap items-center gap-4 font-mono text-xs tabular-nums text-[#475569]">
              {typeof activeDetail.allophone_word_acc_pct === 'number' && (
                <span>
                  Allo Word Acc:{' '}
                  <strong className="text-[#059669]">
                    {activeDetail.allophone_word_acc_pct.toFixed(1)}%
                  </strong>
                </span>
              )}
              <span>
                Strict Word Acc:{' '}
                <strong className="text-[#0F172A]">{activeDetail.word_acc_pct.toFixed(1)}%</strong>
              </span>
            </div>
          </div>

          {(activeDetail.top_confusions.length > 0 ||
            (activeDetail.top_error_suffixes && activeDetail.top_error_suffixes.length > 0)) && (
            <div className="grid grid-cols-1 divide-y divide-[#E2E8F0] border-b border-[#E2E8F0] bg-[#F8FAFC]/60 md:grid-cols-2 md:divide-x md:divide-y-0">
              <div className="px-5 py-3.5">
                <p className="text-[11px] font-semibold uppercase tracking-wider text-[#64748B]">
                  Top Phoneme Confusions (Gold → Predicted)
                </p>
                <div className="mt-2 grid grid-cols-2 gap-x-4 gap-y-1 font-mono text-xs">
                  {activeDetail.top_confusions.slice(0, 6).map((c) => (
                    <div key={c.pair} className="flex items-center justify-between">
                      <span className="text-[#0F172A]">{c.pair.replace('->', ' → ')}</span>
                      <span className="tabular-nums text-[#64748B]">{c.count.toLocaleString()}</span>
                    </div>
                  ))}
                </div>
              </div>

              <div className="px-5 py-3.5">
                <p className="text-[11px] font-semibold uppercase tracking-wider text-[#64748B]">
                  Top Error Suffixes (Rule-Mining Candidates)
                </p>
                <div className="mt-2 grid grid-cols-2 gap-x-4 gap-y-1 font-mono text-xs">
                  {(activeDetail.top_error_suffixes ?? []).slice(0, 6).map((s) => (
                    <div key={s.suffix} className="flex items-center justify-between">
                      <span className="text-[#1D4ED8]">-{s.suffix}</span>
                      <span className="tabular-nums text-[#64748B]">{s.count.toLocaleString()}</span>
                    </div>
                  ))}
                  {(!activeDetail.top_error_suffixes || activeDetail.top_error_suffixes.length === 0) && (
                    <span className="text-[#64748B]">No recurring suffix clusters</span>
                  )}
                </div>
              </div>
            </div>
          )}

          {activeDetail.mismatches.length > 0 ? (
            <div className="overflow-x-auto">
              <table className="w-full border-collapse text-left text-xs">
                <thead>
                  <tr className="border-b border-[#E2E8F0] bg-[#F8FAFC] text-[11px] font-semibold uppercase tracking-wider text-[#64748B]">
                    <th className="px-5 py-2.5">Word</th>
                    <th className="px-4 py-2.5">Source / Tag</th>
                    <th className="px-4 py-2.5">Reference IPA</th>
                    <th className="px-4 py-2.5">Multilingual G2P Output</th>
                    <th className="px-4 py-2.5 text-right">Allo / Strict</th>
                    <th className="px-5 py-2.5 text-right">Stress</th>
                  </tr>
                </thead>
                <tbody className="divide-y divide-[#F1F5F9]">
                  {activeDetail.mismatches.slice(0, 20).map((m) => (
                    <tr key={m.word} className="hover:bg-[#F8FAFC]/80">
                      <td className="px-5 py-2.5 font-medium text-[#0F172A]">{m.word}</td>
                      <td className="px-4 py-2.5 font-mono text-[11px] text-[#64748B]">{m.category}</td>
                      <td className="px-4 py-2.5 font-mono text-sm text-[#059669]">{m.gold}</td>
                      <td className="px-4 py-2.5 font-mono text-sm text-[#BE123C]">{m.predicted}</td>
                      <td className="px-4 py-2.5 text-right font-mono tabular-nums text-[#334155]">
                        {m.allophone_edits} / {m.strict_edits}
                      </td>
                      <td className="px-5 py-2.5 text-right font-mono text-[11px]">
                        <span className={m.stress_match ? 'text-[#059669]' : 'text-[#B45309]'}>
                          {m.stress_match ? 'Match' : 'Shift'}
                        </span>
                      </td>
                    </tr>
                  ))}
                </tbody>
              </table>
            </div>
          ) : (
            <div className="px-5 py-6 text-xs text-[#059669]">
              100% exact segmental and prosodic match across all {activeDetail.corpus_size} deduplicated gold test words.
            </div>
          )}
        </section>
      )}
    </div>
  );
}
