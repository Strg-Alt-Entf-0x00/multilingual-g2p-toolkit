#!/usr/bin/env python3
"""
Multilingual G2P Scientific Multi-Metric Evaluation Suite
===================================================
Evaluates the native compiled C99 `mg2p_cli` binary across:
  - Curated phenomenon gold corpora (`benchmarks/gold_corpora/*.tsv`)
  - Massive SHA-256 deduplicated open lexicons (`benchmarks/open_corpora/*.tsv`, >1M words!)

Supports multi-variant gold pronunciations (`ipa1|ipa2|...`), selecting the
closest accepted pronunciation variant per word (standard linguistic protocol).

Metrics computed per locale:
  - strict_per_pct      : Phoneme Error Rate (%) on full IPA phoneme tokens
  - allophone_per_pct   : PER (%) after standard allophonic equivalence folding
  - wer_pct             : Word Error Rate (%)
  - word_acc_pct        : Exact Word Accuracy (%)
  - stress_acc_pct      : Primary stress placement accuracy (%)
  - rules_only_per_pct  : Strict PER (%) when bypassing the dictionary completely
  - rules_coverage_pct  : % of corpus handled without dictionary lookup
  - dict_entries        : Total embedded dictionary entries in the binary
  - throughput_wps      : Sustained words/sec in native C99 batch mode
  - top_confusions      : Most frequent phoneme substitution pairs
  - top_error_suffixes  : Most frequent word endings among errors (for rule mining)
"""

import argparse
import concurrent.futures
import hashlib
import json
import os
import re
import subprocess
import sys
import time
from collections import Counter
from pathlib import Path
from typing import Dict, List, Tuple

ROOT = Path(__file__).resolve().parents[2]
CLI_BIN = ROOT / "build" / "mg2p_cli"
GOLD_DIR = ROOT / "benchmarks" / "gold_corpora"
OPEN_DIR = ROOT / "benchmarks" / "open_corpora"

MULTI_CHAR_IPA = sorted([
    "tʃ", "dʒ", "ts", "dz", "pf", "tːs", "kː", "tː", "pː", "bː", "dː", "ɡː",
    "fː", "sː", "vː", "lː", "mː", "nː", "rː", "ɲː", "ʎː", "ʃː", "cː",
    "aɪ", "aʊ", "ɔʏ", "ɔɪ", "eɪ", "oʊ", "əʊ", "ɪə", "ɛə", "ʊə",
    "ɐ̃w̃", "õj̃", "ẽj̃", "ũj̃", "ɐ̃", "ɑ̃", "ɛ̃", "ɔ̃", "œ̃", "ẽ", "ĩ", "õ", "ũ", "j̃", "w̃",
    "aː", "eː", "iː", "oː", "uː", "yː", "øː", "ɛː", "ɔː", "ɜː", "ɑː", "əː",
    "lʲ", "dʑ", "tɕ",
], key=len, reverse=True)

COMBINING_MARKS = {"\u0303", "\u032f", "\u0329", "\u0361", "\u035c", "\u032a", "\u031e", "\u031d", "ː", "ʲ", "ʰ"}


def tokenize_ipa(ipa: str, strip_stress: bool = False) -> List[str]:
    """Tokenize a Unicode IPA string into phonemic units."""
    s = ipa.strip().replace(" ", "").replace("g", "ɡ").replace(".", "")
    if strip_stress:
        s = s.replace("ˈ", "").replace("ˌ", "")
    tokens: List[str] = []
    i = 0
    n = len(s)
    while i < n:
        ch = s[i]
        if ch in ("ˈ", "ˌ"):
            tokens.append(ch)
            i += 1
            continue
        matched = None
        for m in MULTI_CHAR_IPA:
            if s.startswith(m, i):
                matched = m
                break
        if matched:
            tokens.append(matched)
            i += len(matched)
        else:
            tok = ch
            i += 1
            while i < n and s[i] in COMBINING_MARKS:
                tok += s[i]
                i += 1
            tokens.append(tok)
    return tokens


def normalize_allophones(ipa: str) -> str:
    """Fold predictable narrow allophonic / transcriptional variants across dictionaries."""
    s = ipa.strip().replace(" ", "").replace(".", "")
    s = s.replace("g", "ɡ").replace("ˌ", "").replace("ˈ", "")
    s = s.replace("ː", "").replace("ʲ", "").replace("ʰ", "")
    s = s.replace("\u032f", "").replace("\u0329", "").replace("\u032a", "").replace("\u0361", "").replace("\u035c", "")
    # Rhotics, dark-L & vocalic r equivalence
    s = s.replace("ɹ", "r").replace("ɾ", "r").replace("ʁ", "r").replace("ʀ", "r").replace("ɚ", "ə").replace("ɝ", "ɜ").replace("ɐ", "a").replace("ɫ", "l")
    # Spanish/Portuguese/Romance allophones & seseo/yeísmo broad variants
    s = s.replace("β", "b").replace("ð", "d").replace("ɣ", "ɡ").replace("ɱ", "m").replace("ŋ", "n")
    s = s.replace("ʎ", "j").replace("ʝ", "j").replace("χ", "x")
    # Broad vowel quality folding (open/close mid vowels, rhotic/lax variants)
    s = s.replace("ɛ", "e").replace("ɔ", "o").replace("ɪ", "i").replace("ʊ", "u").replace("ɑ", "a").replace("ʌ", "ə").replace("ɜ", "ə").replace("œ", "ø").replace("ʏ", "y")
    # Affricate folding
    s = s.replace("tʃ", "C").replace("dʒ", "J")
    # Turkish palatalized stops broad equivalence
    s = s.replace("c", "k").replace("ɟ", "ɡ")
    # Collapse doubled identical consonants (WikiPron bb/kk/ss vs IPA bː/kː/sː already stripped above)
    s = re.sub(r"([pbtdkɡfvszʃʒmnɲlrjwCJ])\1+", r"\1", s)
    return s


def levenshtein(a: List[str], b: List[str]) -> int:
    if a == b:
        return 0
    la, lb = len(a), len(b)
    if la == 0:
        return lb
    if lb == 0:
        return la
    if abs(la - lb) > 12:
        # Fast fallback still exact for typical words
        pass
    prev = list(range(lb + 1))
    for i in range(1, la + 1):
        curr = [i] + [0] * lb
        ai = a[i - 1]
        for j in range(1, lb + 1):
            cost = 0 if ai == b[j - 1] else 1
            curr[j] = min(prev[j] + 1, curr[j - 1] + 1, prev[j - 1] + cost)
        prev = curr
    return prev[lb]


def primary_stress_index(ipa: str) -> int:
    """Return index of stressed vowel (0-based among vowels), or -1 if unmarked."""
    s = ipa.replace(" ", "")
    vowels = set("aeiouyæøœɑɔɛɪʊəɐɜɯ")
    v_idx = 0
    i = 0
    stressed = -1
    pending = False
    while i < len(s):
        if s[i] == "ˈ":
            pending = True
            i += 1
            continue
        if s[i] in vowels:
            if pending:
                stressed = v_idx
                pending = False
            v_idx += 1
        i += 1
    return stressed


def load_deduplicated_corpus(path: Path, max_words: int = 0) -> Tuple[List[Tuple[str, List[str], str]], int]:
    """Load TSV corpus with exact SHA-256 deduplication and multi-variant support."""
    seen = set()
    rows: List[Tuple[str, List[str], str]] = []
    dups = 0
    with path.open("r", encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            parts = line.split("\t")
            if len(parts) < 2:
                continue
            word = parts[0].strip()
            variants = [v.strip() for v in parts[1].split("|") if v.strip()]
            if not word or not variants:
                continue
            cat = parts[2].strip() if len(parts) > 2 else "general"
            digest = hashlib.sha256(word.lower().encode("utf-8")).digest()
            if digest in seen:
                dups += 1
                continue
            seen.add(digest)
            rows.append((word, variants, cat))
    if max_words > 0 and len(rows) > max_words:
        # Deterministic stratified sampling across the full sorted A-Z lexicon
        step = len(rows) / float(max_words)
        rows = [rows[int(i * step)] for i in range(max_words)]
    return rows, dups


def run_batch(locale: str, words: List[str], rules_only: bool = False) -> Tuple[List[Tuple[str, str]], float]:
    """Run native compiled mg2p_cli --batch on arbitrarily large word lists."""
    cmd = [str(CLI_BIN), "--batch", "--lang", locale]
    if rules_only:
        cmd.append("--rules-only")
    payload = ("\n".join(words) + "\n").encode("utf-8")
    t0 = time.perf_counter()
    proc = subprocess.run(cmd, input=payload, stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=True)
    dt = max(time.perf_counter() - t0, 1e-6)

    out_lines = proc.stdout.decode("utf-8").splitlines()
    results: List[Tuple[str, str]] = []
    for line in out_lines:
        if "\t" in line:
            ipa, src = line.rsplit("\t", 1)
        else:
            ipa, src = line, "R"
        results.append((ipa.strip(), src.strip()))

    wps = len(words) / dt
    stderr_txt = proc.stderr.decode("utf-8", errors="replace")
    m = re.search(r"wps=([0-9.]+)", stderr_txt)
    if m:
        wps = float(m.group(1))
    return results, wps


def get_locale_meta() -> Dict[str, dict]:
    proc = subprocess.run([str(CLI_BIN), "--locales"], stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=True)
    data = json.loads(proc.stdout.decode("utf-8"))
    return {item["locale"]: item for item in data.get("locales", [])}


def evaluate_locale(
    locale: str,
    corpus_path: Path,
    meta: Dict[str, dict],
    max_words: int = 0,
    max_mismatches: int = 50,
    skip_rules_only_pass: bool = False,
) -> dict:
    rows, duplicates_removed = load_deduplicated_corpus(corpus_path, max_words=max_words)
    words = [r[0] for r in rows]

    preds_full, wps_full = run_batch(locale, words, rules_only=False)
    preds_rules = preds_full if skip_rules_only_pass else run_batch(locale, words, rules_only=True)[0]

    strict_edits = 0
    strict_ref_len = 0
    allo_edits = 0
    allo_ref_len = 0
    rules_edits = 0
    rules_ref_len = 0
    word_exact = 0
    allo_word_exact = 0
    stress_checked = 0
    stress_correct = 0
    dict_hits = 0
    engine_errors = 0

    mismatches = []
    confusions = Counter()
    suffix_errors = Counter()

    for idx, (word, variants, cat) in enumerate(rows):
        pred, src = preds_full[idx] if idx < len(preds_full) else ("ERR", "E")
        pred_r, _ = preds_rules[idx] if idx < len(preds_rules) else ("ERR", "E")
        if src == "D":
            dict_hits += 1
        if src == "E" or pred == "ERR":
            engine_errors += 1

        p_tok = tokenize_ipa(pred, strip_stress=True)
        pa_tok = tokenize_ipa(normalize_allophones(pred), strip_stress=True)
        same_rules = (pred_r == pred)
        r_tok = p_tok if same_rules else tokenize_ipa(pred_r, strip_stress=True)

        # Pick closest accepted variant for strict PER and allophone PER
        best_strict = 999999
        best_gold = variants[0]
        best_g_tok: List[str] = []
        best_allo = 999999
        best_allo_len = 1
        best_rules = 999999

        for v in variants:
            gt = tokenize_ipa(v, strip_stress=True)
            ds = levenshtein(gt, p_tok)
            if ds < best_strict:
                best_strict = ds
                best_gold = v
                best_g_tok = gt
            if not same_rules:
                dr = levenshtein(gt, r_tok)
                if dr < best_rules:
                    best_rules = dr
            ga = tokenize_ipa(normalize_allophones(v), strip_stress=True)
            da = levenshtein(ga, pa_tok)
            if da < best_allo:
                best_allo = da
                best_allo_len = max(len(ga), 1)

        if same_rules:
            best_rules = best_strict

        strict_edits += best_strict
        strict_ref_len += max(len(best_g_tok), 1)
        rules_edits += best_rules
        rules_ref_len += max(len(best_g_tok), 1)
        allo_edits += best_allo
        allo_ref_len += best_allo_len

        if best_allo == 0:
            allo_word_exact += 1

        # Stress match if ANY variant with explicit stress matches predicted stress
        variant_stresses = [primary_stress_index(v) for v in variants]
        valid_stresses = [s for s in variant_stresses if s >= 0]
        ps = primary_stress_index(pred)
        stress_ok = True
        if valid_stresses:
            stress_checked += 1
            if ps in valid_stresses:
                stress_correct += 1
            else:
                stress_ok = False

        exact = (best_strict == 0 and stress_ok)
        if exact:
            word_exact += 1
        else:
            if len(mismatches) < max_mismatches:
                mismatches.append({
                    "word": word,
                    "category": cat,
                    "gold": best_gold,
                    "predicted": pred,
                    "rules_only": pred_r,
                    "source": "dictionary" if src == "D" else "rules",
                    "strict_edits": best_strict,
                    "allophone_edits": best_allo,
                    "stress_match": stress_ok,
                })
            if best_allo > 0 and len(word) >= 4:
                suffix_errors[word.lower()[-4:]] += 1
            if len(best_g_tok) == len(p_tok):
                for a, b in zip(best_g_tok, p_tok):
                    if a != b:
                        confusions[f"{a}->{b}"] += 1

    total = max(len(rows), 1)
    lmeta = meta.get(locale, {})
    strict_per = round(100.0 * strict_edits / max(strict_ref_len, 1), 2)
    allo_per = round(100.0 * allo_edits / max(allo_ref_len, 1), 2)
    rules_per = round(100.0 * rules_edits / max(rules_ref_len, 1), 2)
    word_acc = round(100.0 * word_exact / total, 2)
    allo_word_acc = round(100.0 * allo_word_exact / total, 2)
    wer = round(100.0 - word_acc, 2)
    stress_acc = round(100.0 * stress_correct / max(stress_checked, 1), 2) if stress_checked > 0 else 100.0
    rules_cov = round(100.0 * (total - dict_hits) / total, 2)

    return {
        "locale": locale,
        "language_name": lmeta.get("name", locale),
        "corpus_size": len(rows),
        "duplicates_removed": duplicates_removed,
        "engine_errors": engine_errors,
        "strict_per_pct": strict_per,
        "allophone_per_pct": allo_per,
        "rules_only_per_pct": rules_per,
        "wer_pct": wer,
        "word_acc_pct": word_acc,
        "allophone_word_acc_pct": allo_word_acc,
        "stress_acc_pct": stress_acc,
        "rules_coverage_pct": rules_cov,
        "dict_entries": lmeta.get("dict_entries", 0),
        "phoneme_count": lmeta.get("phonemes", 0),
        "heap_bytes": lmeta.get("heap_bytes", 0),
        "throughput_wps": round(wps_full, 1),
        "top_confusions": [{"pair": k, "count": v} for k, v in confusions.most_common(10)],
        "top_error_suffixes": [{"suffix": k, "count": v} for k, v in suffix_errors.most_common(10)],
        "mismatches": mismatches,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description="Multilingual G2P Scientific Multi-Metric Evaluator")
    parser.add_argument("--all", action="store_true", help="Evaluate all locales")
    parser.add_argument("--open", action="store_true", help="Use downloaded open lexicons (WikiPron + ipa-dict) instead of small gold set")
    parser.add_argument("--lang", type=str, help="Evaluate a single BCP 47 locale (e.g. es-ES)")
    parser.add_argument("--corpus", type=str, help="Optional custom TSV corpus path (word\\tipa)")
    parser.add_argument("--max-words", type=int, default=0, help="Cap words per locale (0 = full corpus)")
    parser.add_argument(
        "--locale-caps",
        type=str,
        default="",
        help="Optional per-locale word caps, e.g. de-DE=100000,es-ES=100000,fr-FR=100000",
    )
    parser.add_argument(
        "--workers",
        type=int,
        default=1,
        help="Parallel worker processes across locales (default 1)",
    )
    parser.add_argument("--json", type=str, help="Write JSON report to file (use '-' for stdout)")
    args = parser.parse_args()

    locale_caps: Dict[str, int] = {}
    if args.locale_caps:
        for item in args.locale_caps.split(","):
            item = item.strip()
            if "=" in item:
                k, v = item.split("=", 1)
                locale_caps[k.strip()] = int(v.strip())

    if not CLI_BIN.exists():
        print(f"ERROR: Native binary not found at {CLI_BIN}. Run `make cli` first.", file=sys.stderr)
        return 2

    base_dir = OPEN_DIR if args.open else GOLD_DIR
    meta = get_locale_meta()
    targets: List[Tuple[str, Path]] = []

    if args.all or not args.lang:
        for loc in ["de-DE", "en-US", "es-ES", "fr-FR", "it-IT", "pt-BR", "tr-TR"]:
            p = base_dir / f"{loc}.tsv"
            if p.exists():
                targets.append((loc, p))
    else:
        p = Path(args.corpus) if args.corpus else (base_dir / f"{args.lang}.tsv")
        if not p.exists():
            print(f"ERROR: Corpus file not found: {p}", file=sys.stderr)
            return 2
        targets.append((args.lang, p))

    if not targets:
        print(f"ERROR: No corpora found in {base_dir}. Run fetch_corpora.py --all first.", file=sys.stderr)
        return 2

    workers = max(1, min(args.workers, len(targets), os.cpu_count() or 1))
    if workers > 1:
        with concurrent.futures.ProcessPoolExecutor(max_workers=workers) as ex:
            futs = [
                ex.submit(
                    evaluate_locale,
                    loc,
                    path,
                    meta,
                    locale_caps.get(loc, args.max_words),
                    40,
                )
                for loc, path in targets
            ]
            results = [f.result() for f in futs]
    else:
        results = [
            evaluate_locale(
                loc,
                path,
                meta,
                max_words=locale_caps.get(loc, args.max_words),
                max_mismatches=40,
            )
            for loc, path in targets
        ]
    avg_strict_per = round(sum(r["strict_per_pct"] for r in results) / max(len(results), 1), 2)
    avg_allo_per = round(sum(r["allophone_per_pct"] for r in results) / max(len(results), 1), 2)
    avg_stress = round(sum(r["stress_acc_pct"] for r in results) / max(len(results), 1), 2)
    avg_rules_cov = round(sum(r["rules_coverage_pct"] for r in results) / max(len(results), 1), 2)

    report = {
        "generated_at": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "corpus_tier": "open_lexicon" if args.open else "curated_gold",
        "engine_version": "2.0.0-c99",
        "summary": {
            "locales_evaluated": len(results),
            "total_words": sum(r["corpus_size"] for r in results),
            "avg_strict_per_pct": avg_strict_per,
            "avg_allophone_per_pct": avg_allo_per,
            "avg_stress_acc_pct": avg_stress,
            "avg_rules_coverage_pct": avg_rules_cov,
            "total_dict_entries": sum(r["dict_entries"] for r in results),
        },
        "locales": results,
    }

    if args.json == "-":
        print(json.dumps(report, ensure_ascii=False, indent=2))
    else:
        if args.json:
            out_path = Path(args.json)
            out_path.parent.mkdir(parents=True, exist_ok=True)
            out_path.write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding="utf-8")
        print(f"{'Locale':<8} {'Words':>8} {'Strict PER':>10} {'Allo PER':>9} {'Rules PER':>10} {'Stress':>8} {'Rules Cov':>10} {'Dict':>6} {'Words/s':>10}")
        print("-" * 89)
        for r in results:
            print(
                f"{r['locale']:<8} {r['corpus_size']:>8,} "
                f"{r['strict_per_pct']:>9.2f}% {r['allophone_per_pct']:>8.2f}% "
                f"{r['rules_only_per_pct']:>9.2f}% {r['stress_acc_pct']:>7.2f}% "
                f"{r['rules_coverage_pct']:>9.1f}% {r['dict_entries']:>6} {r['throughput_wps']:>10,.0f}"
            )
        print("-" * 89)
        print(
            f"{'MEAN':<8} {report['summary']['total_words']:>8,} "
            f"{avg_strict_per:>9.2f}% {avg_allo_per:>8.2f}% "
            f"{'':>10} {avg_stress:>7.2f}% {avg_rules_cov:>9.1f}% "
            f"{report['summary']['total_dict_entries']:>6}"
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
