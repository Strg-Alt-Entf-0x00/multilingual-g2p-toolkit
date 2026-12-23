import { useState } from 'react';
import { Check, Copy, Play } from 'lucide-react';
import type { InspectResponse, LocaleInfo } from '../types';
import { LOCALE_PRESETS } from '../lib/presets';
import { formatBytes } from '../lib/metrics';

interface InspectorViewProps {
  locale: string;
  localeInfo?: LocaleInfo;
  text: string;
  onTextChange: (value: string) => void;
  rulesOnly: boolean;
  onRulesOnlyChange: (value: boolean) => void;
  result: InspectResponse | null;
  loading: boolean;
  error: string | null;
  onRun: () => void;
}

export function InspectorView({
  locale,
  localeInfo,
  text,
  onTextChange,
  rulesOnly,
  onRulesOnlyChange,
  result,
  loading,
  error,
  onRun,
}: InspectorViewProps) {
  const [copiedKey, setCopiedKey] = useState<'ipa' | 'kirsh' | null>(null);
  const presets = LOCALE_PRESETS[locale] ?? [];

  const copyText = (key: 'ipa' | 'kirsh', value: string) => {
    if (!value) return;
    navigator.clipboard?.writeText(value).catch(() => {});
    setCopiedKey(key);
    window.setTimeout(() => setCopiedKey(null), 1500);
  };

  const rulesWordCount = result ? result.words.filter((w) => w.source === 'rules').length : 0;
  const totalWordCount = result ? result.words.length : 0;
  const rulesShare = totalWordCount > 0 ? Math.round((100 * rulesWordCount) / totalWordCount) : 0;

  return (
    <div className="space-y-6">
      {/* Input & Controls Panel */}
      <section className="rounded-xl border border-[#E2E8F0] bg-white p-5">
        <div className="flex flex-wrap items-center justify-between gap-3 pb-3">
          <div>
            <h2 className="text-sm font-semibold text-[#0F172A]">Input Utterance</h2>
            <p className="text-xs text-[#64748B]">
              Executed directly against the compiled C99 <span className="font-mono">mg2p_cli</span> binary
            </p>
          </div>

          <div className="inline-flex rounded-lg border border-[#E2E8F0] bg-[#F8FAFC] p-0.5">
            <button
              type="button"
              onClick={() => onRulesOnlyChange(false)}
              className={`whitespace-nowrap rounded-md px-3 py-1.5 text-xs font-medium transition-colors ${
                !rulesOnly
                  ? 'bg-white text-[#0F172A] shadow-xs'
                  : 'text-[#64748B] hover:text-[#0F172A]'
              }`}
            >
              Rules + Exceptions
            </button>
            <button
              type="button"
              onClick={() => onRulesOnlyChange(true)}
              className={`whitespace-nowrap rounded-md px-3 py-1.5 text-xs font-medium transition-colors ${
                rulesOnly
                  ? 'bg-[#1D4ED8] text-white shadow-xs'
                  : 'text-[#64748B] hover:text-[#0F172A]'
              }`}
            >
              Pure Rules Only
            </button>
          </div>
        </div>

        <textarea
          value={text}
          onChange={(e) => onTextChange(e.target.value)}
          onKeyDown={(e) => {
            if ((e.metaKey || e.ctrlKey) && e.key === 'Enter') {
              e.preventDefault();
              onRun();
            }
          }}
          rows={3}
          aria-label="Input text for phonemization"
          placeholder="Enter a word or sentence in the selected language..."
          className="w-full resize-none rounded-lg border border-[#CBD5E1] bg-[#F8FAFC] px-3.5 py-2.5 text-sm text-[#0F172A] placeholder:text-[#94A3B8] focus:border-[#1D4ED8] focus:bg-white focus:outline-none"
        />

        <div className="mt-3 flex flex-wrap items-center justify-between gap-3">
          <div className="flex flex-wrap items-center gap-2">
            <span className="text-xs font-medium text-[#64748B]">Examples:</span>
            {presets.map((preset) => (
              <button
                key={preset.label}
                type="button"
                onClick={() => onTextChange(preset.text)}
                title={preset.note}
                className="whitespace-nowrap rounded-md border border-[#E2E8F0] bg-[#F8FAFC] px-2.5 py-1 text-xs font-medium text-[#334155] transition-colors hover:border-[#CBD5E1] hover:bg-[#F1F5F9]"
              >
                {preset.label}
              </button>
            ))}
          </div>

          <button
            type="button"
            onClick={onRun}
            disabled={loading || !text.trim()}
            className="inline-flex shrink-0 items-center gap-1.5 whitespace-nowrap rounded-lg bg-[#1D4ED8] px-4 py-2 text-xs font-semibold text-white transition-colors hover:bg-[#1E40AF] disabled:opacity-50"
          >
            <Play className="h-3.5 w-3.5" />
            {loading ? 'Phonemizing...' : 'Run C99 Pipeline'}
          </button>
        </div>

        {error && (
          <p className="mt-3 text-xs font-medium text-[#BE123C]" role="alert">
            {error}
          </p>
        )}
      </section>

      {/* Primary Phonemization Output & Telemetry */}
      {result && (
        <>
          <section className="grid grid-cols-1 gap-4 lg:grid-cols-3">
            <div className="rounded-xl border border-[#E2E8F0] bg-white p-5 lg:col-span-2">
              <div className="flex items-center justify-between gap-3">
                <span className="text-xs font-semibold uppercase tracking-wider text-[#64748B]">
                  Unicode IPA Output {result.rules_only ? '(Rules Only)' : '(Full Pipeline)'}
                </span>
                <button
                  type="button"
                  onClick={() => copyText('ipa', result.ipa)}
                  className="inline-flex items-center gap-1 whitespace-nowrap text-xs font-medium text-[#475569] hover:text-[#1D4ED8]"
                >
                  {copiedKey === 'ipa' ? <Check className="h-3.5 w-3.5 text-[#059669]" /> : <Copy className="h-3.5 w-3.5" />}
                  {copiedKey === 'ipa' ? 'Copied' : 'Copy IPA'}
                </button>
              </div>
              <p
                data-testid="ipa-output"
                className="mt-2.5 break-words font-mono text-xl font-medium leading-relaxed text-[#0F172A]"
              >
                /{result.ipa}/
              </p>

              <div className="mt-4 grid grid-cols-1 gap-3 border-t border-[#E2E8F0] pt-4 sm:grid-cols-2">
                <div>
                  <div className="flex items-center justify-between">
                    <span className="text-[11px] font-semibold uppercase tracking-wider text-[#64748B]">
                      ASCII Kirshenbaum
                    </span>
                    <button
                      type="button"
                      onClick={() => copyText('kirsh', result.kirshenbaum)}
                      className="text-[11px] font-medium text-[#475569] hover:text-[#1D4ED8]"
                    >
                      {copiedKey === 'kirsh' ? 'Copied' : 'Copy'}
                    </button>
                  </div>
                  <p className="mt-1 break-all font-mono text-xs text-[#334155]">{result.kirshenbaum}</p>
                </div>
                <div>
                  <span className="text-[11px] font-semibold uppercase tracking-wider text-[#64748B]">
                    Stage 1 Normalized Text
                  </span>
                  <p className="mt-1 break-words text-xs text-[#334155]">{result.normalized}</p>
                </div>
              </div>
            </div>

            <div className="rounded-xl border border-[#E2E8F0] bg-white p-5">
              <span className="text-xs font-semibold uppercase tracking-wider text-[#64748B]">
                Execution Profile
              </span>
              <dl className="mt-3 divide-y divide-[#F1F5F9] text-xs">
                <div className="flex items-center justify-between py-2">
                  <dt className="text-[#64748B]">C99 Latency</dt>
                  <dd className="font-mono font-semibold tabular-nums text-[#0F172A]">
                    {result.latency_us} µs
                  </dd>
                </div>
                <div className="flex items-center justify-between py-2">
                  <dt className="text-[#64748B]">Handle Heap</dt>
                  <dd className="font-mono font-semibold tabular-nums text-[#0F172A]">
                    {formatBytes(result.heap_bytes)}
                  </dd>
                </div>
                <div className="flex items-center justify-between py-2">
                  <dt className="text-[#64748B]">Rules-Only Share</dt>
                  <dd className="font-mono font-semibold tabular-nums text-[#059669]">
                    {rulesWordCount}/{totalWordCount} ({rulesShare}%)
                  </dd>
                </div>
                <div className="flex items-center justify-between py-2">
                  <dt className="text-[#64748B]">Locale Dictionary</dt>
                  <dd className="font-mono font-semibold tabular-nums text-[#0F172A]">
                    {localeInfo ? `${localeInfo.dict_entries} entries` : '—'}
                  </dd>
                </div>
                <div className="flex items-center justify-between py-2">
                  <dt className="text-[#64748B]">Stream Segments</dt>
                  <dd className="font-mono font-semibold tabular-nums text-[#0F172A]">
                    {result.segments.length}
                  </dd>
                </div>
              </dl>
            </div>
          </section>

          {/* Word-by-Word Pipeline Attribution */}
          <section className="overflow-hidden rounded-xl border border-[#E2E8F0] bg-white">
            <div className="flex flex-wrap items-center justify-between gap-2 border-b border-[#E2E8F0] px-5 py-3.5">
              <div>
                <h3 className="text-sm font-semibold text-[#0F172A]">Per-Token Pipeline Trace</h3>
                <p className="text-xs text-[#64748B]">
                  Compares active output against pure rules-only phonemization for each normalized token
                </p>
              </div>
              <span className="font-mono text-xs tabular-nums text-[#64748B]">
                {result.words.length} tokens
              </span>
            </div>

            <div className="overflow-x-auto">
              <table className="w-full border-collapse text-left text-xs">
                <thead>
                  <tr className="border-b border-[#E2E8F0] bg-[#F8FAFC] text-[11px] font-semibold uppercase tracking-wider text-[#64748B]">
                    <th className="px-5 py-2.5">Token</th>
                    <th className="px-4 py-2.5">Resolution Path</th>
                    <th className="px-4 py-2.5">Morphology</th>
                    <th className="px-4 py-2.5">Active IPA</th>
                    <th className="px-5 py-2.5">Pure Rules IPA</th>
                  </tr>
                </thead>
                <tbody className="divide-y divide-[#F1F5F9]">
                  {result.words.map((w, idx) => {
                    const diffFromRules = w.ipa !== w.rules_only_ipa;
                    return (
                      <tr key={`${w.token}-${idx}`} className="hover:bg-[#F8FAFC]/80">
                        <td className="px-5 py-2.5 font-medium text-[#0F172A]">{w.token}</td>
                        <td className="px-4 py-2.5">
                          <span
                            className={`font-mono text-[11px] font-semibold uppercase ${
                              w.source === 'rules' ? 'text-[#059669]' : 'text-[#1D4ED8]'
                            }`}
                          >
                            {w.source === 'rules' ? 'Rules Engine' : 'Exception Dict'}
                          </span>
                        </td>
                        <td className="px-4 py-2.5 font-mono text-[#475569]">
                          {w.morph_split || '—'}
                        </td>
                        <td className="px-4 py-2.5 font-mono text-sm text-[#0F172A]">{w.ipa}</td>
                        <td
                          className={`px-5 py-2.5 font-mono text-sm ${
                            diffFromRules ? 'text-[#B45309]' : 'text-[#475569]'
                          }`}
                        >
                          {w.rules_only_ipa}
                        </td>
                      </tr>
                    );
                  })}
                </tbody>
              </table>
            </div>
          </section>

          {/* Stage 6 Structured TTS Stream */}
          <section className="overflow-hidden rounded-xl border border-[#E2E8F0] bg-white">
            <div className="flex flex-wrap items-center justify-between gap-2 border-b border-[#E2E8F0] px-5 py-3.5">
              <div>
                <h3 className="text-sm font-semibold text-[#0F172A]">Stage 6 Structured Phoneme Stream</h3>
                <p className="text-xs text-[#64748B]">
                  Zero-allocation numeric <span className="font-mono">mg2p_segment_t</span> output for embedded acoustic TTS frontends
                </p>
              </div>
              <span className="font-mono text-xs tabular-nums text-[#64748B]">
                {result.segments.length} segments · {result.segments.length * 2} bytes
              </span>
            </div>

            <div className="flex flex-wrap gap-1.5 p-5">
              {result.segments.map((seg, i) => (
                <div
                  key={`${seg.id}-${i}`}
                  className={`flex flex-col items-center rounded-md border px-2 py-1.5 font-mono ${
                    seg.stress === 'primary'
                      ? 'border-[#1D4ED8]/40 bg-[#EFF6FF] text-[#1D4ED8]'
                      : seg.stress === 'secondary'
                        ? 'border-[#CBD5E1] bg-[#F8FAFC] text-[#334155]'
                        : 'border-[#E2E8F0] bg-white text-[#0F172A]'
                  }`}
                >
                  <span className="text-sm font-semibold leading-none">
                    {seg.stress === 'primary' ? 'ˈ' : seg.stress === 'secondary' ? 'ˌ' : ''}
                    {seg.ipa}
                  </span>
                  <span className="mt-1 text-[10px] tabular-nums text-[#64748B]">
                    #{seg.id}
                    {seg.boundary === 'word' ? ' ␣' : seg.boundary === 'pause' ? ' ‖' : ''}
                  </span>
                </div>
              ))}
            </div>
          </section>
        </>
      )}
    </div>
  );
}
