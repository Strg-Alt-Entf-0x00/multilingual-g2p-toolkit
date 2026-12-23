import { useMemo, useState } from 'react';
import { Search } from 'lucide-react';
import type { AuditReport } from '../types';
import { filterAuditEntries } from '../lib/metrics';

interface AuditorViewProps {
  audit: AuditReport | null;
  loading: boolean;
  error: string | null;
}

export function AuditorView({ audit, loading, error }: AuditorViewProps) {
  const [query, setQuery] = useState('');
  const [filterMode, setFilterMode] = useState<'all' | 'redundant' | 'necessary'>('all');

  const filtered = useMemo(() => {
    if (!audit) return [];
    return filterAuditEntries(audit.entries, query, filterMode);
  }, [audit, query, filterMode]);

  if (loading && !audit) {
    return (
      <div className="rounded-xl border border-[#E2E8F0] bg-white p-8 text-center text-sm text-[#64748B]">
        Auditing embedded dictionary against pure rules-only engine...
      </div>
    );
  }

  if (error) {
    return (
      <div className="rounded-xl border border-[#E2E8F0] bg-white p-6 text-sm text-[#BE123C]">
        {error}
      </div>
    );
  }

  if (!audit) return null;

  return (
    <div className="space-y-6">
      {/* Purity Metrics */}
      <section className="grid grid-cols-2 gap-4 lg:grid-cols-4">
        <div className="rounded-xl border border-[#E2E8F0] bg-white p-4">
          <p className="text-[11px] font-semibold uppercase tracking-wider text-[#64748B]">
            Dictionary Entries
          </p>
          <p className="mt-1.5 font-mono text-2xl font-bold tabular-nums text-[#0F172A]">
            {audit.total_entries.toLocaleString()}
          </p>
          <p className="mt-1 text-xs text-[#64748B]">{audit.locale} Flash table</p>
        </div>

        <div className="rounded-xl border border-[#E2E8F0] bg-white p-4">
          <p className="text-[11px] font-semibold uppercase tracking-wider text-[#64748B]">
            Irreducible Exceptions
          </p>
          <p className="mt-1.5 font-mono text-2xl font-bold tabular-nums text-[#059669]">
            {audit.necessary_entries.toLocaleString()}
          </p>
          <p className="mt-1 text-xs text-[#64748B]">Genuine non-rule pronunciations</p>
        </div>

        <div className="rounded-xl border border-[#E2E8F0] bg-white p-4">
          <p className="text-[11px] font-semibold uppercase tracking-wider text-[#64748B]">
            Prunable Redundancies
          </p>
          <p className="mt-1.5 font-mono text-2xl font-bold tabular-nums text-[#B45309]">
            {audit.redundant_entries.toLocaleString()}
          </p>
          <p className="mt-1 text-xs text-[#64748B]">Identical under pure rules</p>
        </div>

        <div className="rounded-xl border border-[#E2E8F0] bg-white p-4">
          <p className="text-[11px] font-semibold uppercase tracking-wider text-[#64748B]">
            Dictionary Purity
          </p>
          <p className="mt-1.5 font-mono text-2xl font-bold tabular-nums text-[#1D4ED8]">
            {audit.purity_pct.toFixed(1)}%
          </p>
          <p className="mt-1 text-xs text-[#64748B]">Rule-first minimalism index</p>
        </div>
      </section>

      {/* Filter & Entries Table */}
      <section className="overflow-hidden rounded-xl border border-[#E2E8F0] bg-white">
        <div className="flex flex-wrap items-center justify-between gap-3 border-b border-[#E2E8F0] px-5 py-3.5">
          <div className="relative min-w-[220px] flex-1 max-w-sm">
            <Search className="pointer-events-none absolute left-3 top-1/2 h-3.5 w-3.5 -translate-y-1/2 text-[#94A3B8]" />
            <input
              type="text"
              value={query}
              onChange={(e) => setQuery(e.target.value)}
              placeholder="Filter words or IPA..."
              className="w-full rounded-lg border border-[#CBD5E1] bg-[#F8FAFC] py-1.5 pl-8 pr-3 text-xs text-[#0F172A] placeholder:text-[#94A3B8] focus:border-[#1D4ED8] focus:bg-white focus:outline-none"
            />
          </div>

          <div className="inline-flex rounded-lg border border-[#E2E8F0] bg-[#F8FAFC] p-0.5">
            {(['all', 'necessary', 'redundant'] as const).map((mode) => (
              <button
                key={mode}
                type="button"
                onClick={() => setFilterMode(mode)}
                className={`whitespace-nowrap rounded-md px-3 py-1 text-xs font-medium capitalize transition-colors ${
                  filterMode === mode
                    ? 'bg-white text-[#0F172A] shadow-xs'
                    : 'text-[#64748B] hover:text-[#0F172A]'
                }`}
              >
                {mode}
              </button>
            ))}
          </div>
        </div>

        <div className="overflow-x-auto">
          <table className="w-full border-collapse text-left text-xs">
            <thead>
              <tr className="border-b border-[#E2E8F0] bg-[#F8FAFC] text-[11px] font-semibold uppercase tracking-wider text-[#64748B]">
                <th className="px-5 py-2.5">Word</th>
                <th className="px-4 py-2.5">Dictionary IPA</th>
                <th className="px-4 py-2.5">Pure Rules IPA</th>
                <th className="px-5 py-2.5 text-right">Audit Verdict</th>
              </tr>
            </thead>
            <tbody className="divide-y divide-[#F1F5F9]">
              {filtered.map((entry) => (
                <tr key={entry.word} className="hover:bg-[#F8FAFC]/80">
                  <td className="px-5 py-2.5 font-medium text-[#0F172A]">{entry.word}</td>
                  <td className="px-4 py-2.5 font-mono text-sm text-[#0F172A]">{entry.dict_ipa}</td>
                  <td className="px-4 py-2.5 font-mono text-sm text-[#475569]">{entry.rules_ipa}</td>
                  <td className="px-5 py-2.5 text-right font-mono text-[11px] font-semibold uppercase">
                    <span className={entry.redundant ? 'text-[#B45309]' : 'text-[#059669]'}>
                      {entry.redundant ? 'Prunable (Rule Covered)' : 'Necessary Exception'}
                    </span>
                  </td>
                </tr>
              ))}
              {filtered.length === 0 && (
                <tr>
                  <td colSpan={4} className="px-5 py-8 text-center text-xs text-[#64748B]">
                    No dictionary entries match the current filter.
                  </td>
                </tr>
              )}
            </tbody>
          </table>
        </div>
      </section>
    </div>
  );
}
