#!/usr/bin/env python3
"""
Multilingual G2P Open Scientific Lexicon Fetcher & SHA-256 Deduplicator
=================================================================
Downloads open-license, peer-reviewed IPA pronunciation lexicons:
  - CUNY-CL/wikipron (CC BY-SA 3.0 / Wiktionary)
  - open-dict-data/ipa-dict (MIT / Wiktionary / CMUdict)

Cleans, normalizes (Unicode NFC), filters to single alphabetic words, merges
multiple valid pronunciation variants (`ipa1|ipa2`), and deduplicates strictly
via SHA-256 into `benchmarks/open_corpora/<locale>.tsv`.
"""

import argparse
import hashlib
import json
import re
import sys
import time
import unicodedata
import urllib.request
from pathlib import Path
from typing import Dict, List, Set, Tuple

ROOT = Path(__file__).resolve().parents[2]
OUT_DIR = ROOT / "benchmarks" / "open_corpora"

SOURCES: Dict[str, List[Tuple[str, str, str]]] = {
    "de-DE": [
        ("ipa-dict", "ipadict", "https://raw.githubusercontent.com/open-dict-data/ipa-dict/master/data/de.txt"),
        ("wikipron-broad", "wikipron", "https://raw.githubusercontent.com/CUNY-CL/wikipron/master/data/scrape/tsv/deu_latn_broad.tsv"),
        ("wikipron-narrow", "wikipron", "https://raw.githubusercontent.com/CUNY-CL/wikipron/master/data/scrape/tsv/deu_latn_narrow.tsv"),
    ],
    "en-US": [
        ("ipa-dict", "ipadict", "https://raw.githubusercontent.com/open-dict-data/ipa-dict/master/data/en_US.txt"),
        ("wikipron-broad", "wikipron", "https://raw.githubusercontent.com/CUNY-CL/wikipron/master/data/scrape/tsv/eng_latn_us_broad.tsv"),
        ("wikipron-narrow", "wikipron", "https://raw.githubusercontent.com/CUNY-CL/wikipron/master/data/scrape/tsv/eng_latn_us_narrow.tsv"),
    ],
    "es-ES": [
        ("ipa-dict", "ipadict", "https://raw.githubusercontent.com/open-dict-data/ipa-dict/master/data/es_ES.txt"),
        ("wikipron-broad", "wikipron", "https://raw.githubusercontent.com/CUNY-CL/wikipron/master/data/scrape/tsv/spa_latn_ca_broad.tsv"),
        ("wikipron-narrow", "wikipron", "https://raw.githubusercontent.com/CUNY-CL/wikipron/master/data/scrape/tsv/spa_latn_ca_narrow.tsv"),
    ],
    "fr-FR": [
        ("ipa-dict", "ipadict", "https://raw.githubusercontent.com/open-dict-data/ipa-dict/master/data/fr_FR.txt"),
        ("wikipron-broad", "wikipron", "https://raw.githubusercontent.com/CUNY-CL/wikipron/master/data/scrape/tsv/fra_latn_broad.tsv"),
        ("wikipron-narrow", "wikipron", "https://raw.githubusercontent.com/CUNY-CL/wikipron/master/data/scrape/tsv/fra_latn_narrow.tsv"),
    ],
    "it-IT": [
        ("wikipron-broad", "wikipron", "https://raw.githubusercontent.com/CUNY-CL/wikipron/master/data/scrape/tsv/ita_latn_broad.tsv"),
    ],
    "pt-BR": [
        ("ipa-dict", "ipadict", "https://raw.githubusercontent.com/open-dict-data/ipa-dict/master/data/pt_BR.txt"),
        ("wikipron-broad", "wikipron", "https://raw.githubusercontent.com/CUNY-CL/wikipron/master/data/scrape/tsv/por_latn_bz_broad.tsv"),
        ("wikipron-narrow", "wikipron", "https://raw.githubusercontent.com/CUNY-CL/wikipron/master/data/scrape/tsv/por_latn_bz_narrow.tsv"),
    ],
    "tr-TR": [
        ("wikipron-broad", "wikipron", "https://raw.githubusercontent.com/CUNY-CL/wikipron/master/data/scrape/tsv/tur_latn_broad.tsv"),
        ("wikipron-narrow", "wikipron", "https://raw.githubusercontent.com/CUNY-CL/wikipron/master/data/scrape/tsv/tur_latn_narrow.tsv"),
    ],
}

# Strictly single alphabetic Latin words (2..32 chars, no digits/spaces/punctuation)
VALID_WORD_RE = re.compile(r"^[A-Za-zÀ-ÖØ-öø-ÿĀ-žẞß]{2,32}$")


def clean_ipa_variant(raw: str, fmt: str, locale: str = "") -> str:
    s = unicodedata.normalize("NFC", raw.strip())
    s = s.strip("/[]() ")
    s = s.replace(" ", "")
    # Remove syllable dots & tie bars for consistent segmental alignment
    s = s.replace(".", "").replace("\u0361", "").replace("\u035c", "")
    # Normalize ASCII g -> IPA ɡ
    s = s.replace("g", "ɡ")
    if locale == "pt-BR" and fmt == "ipadict":
        # ipa-dict pt_BR uses non-standard ASCII-like symbols: y=/j/, ỹ=/j̃/, x=/ʁ/, ãʊ̃=/ɐ̃w̃/, ə=/ɐ/
        s = s.replace("ãʊ̃", "ɐ̃w̃").replace("ã", "ɐ̃").replace("ỹ", "j̃").replace("y", "j").replace("x", "ʁ").replace("ə", "ɐ")
    return s


def download_text(url: str) -> str:
    req = urllib.request.Request(url, headers={"User-Agent": "multilingual-g2p-scientific-suite/2.0"})
    with urllib.request.urlopen(req, timeout=30) as resp:
        return resp.read().decode("utf-8", errors="replace")


def fetch_locale(locale: str) -> dict:
    if locale not in SOURCES:
        raise ValueError(f"Unknown locale: {locale}")

    t0 = time.perf_counter()
    merged: Dict[bytes, Tuple[str, List[str], Set[str]]] = {}
    raw_lines_total = 0
    duplicates_merged = 0
    filtered_out = 0
    source_names: List[str] = []

    for src_name, fmt, url in SOURCES[locale]:
        print(f"  [{locale}] Downloading {src_name}...", file=sys.stderr, flush=True)
        text = download_text(url)
        source_names.append(src_name)
        for line in text.splitlines():
            line = line.strip()
            if not line or line.startswith("#") or "\t" not in line:
                continue
            raw_lines_total += 1
            word_raw, ipa_raw = line.split("\t", 1)
            word = unicodedata.normalize("NFC", word_raw.strip())
            if not VALID_WORD_RE.match(word):
                filtered_out += 1
                continue

            if fmt == "ipadict":
                variants_raw = ipa_raw.split(",")
            else:
                variants_raw = [ipa_raw]

            cleaned_variants = []
            for v in variants_raw:
                cv = clean_ipa_variant(v, fmt, locale)
                if cv:
                    cleaned_variants.append(cv)
            if not cleaned_variants:
                filtered_out += 1
                continue

            key = hashlib.sha256(word.lower().encode("utf-8")).digest()
            if key in merged:
                duplicates_merged += 1
                _, vlist, vset = merged[key]
                for cv in cleaned_variants:
                    if cv not in vset:
                        vset.add(cv)
                        vlist.append(cv)
            else:
                vset = set(cleaned_variants)
                merged[key] = (word.lower(), list(dict.fromkeys(cleaned_variants)), vset)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    out_path = OUT_DIR / f"{locale}.tsv"
    sorted_items = sorted(merged.values(), key=lambda x: x[0])
    with out_path.open("w", encoding="utf-8") as f:
        f.write(f"# {locale} SHA-256 Deduplicated Open Lexicon ({', '.join(source_names)})\n")
        for word, vlist, _ in sorted_items:
            f.write(f"{word}\t{'|'.join(vlist)}\topen_lexicon\n")

    elapsed = round(time.perf_counter() - t0, 2)
    stats = {
        "locale": locale,
        "sources": source_names,
        "raw_entries": raw_lines_total,
        "unique_words": len(sorted_items),
        "duplicates_merged": duplicates_merged,
        "filtered_non_alpha": filtered_out,
        "elapsed_sec": elapsed,
        "output_path": str(out_path.relative_to(ROOT)),
    }
    print(
        f"  [{locale}] Saved {len(sorted_items):,} unique words "
        f"(merged {duplicates_merged:,} duplicates, {elapsed:.1f}s)",
        file=sys.stderr,
    )
    return stats


def main() -> int:
    parser = argparse.ArgumentParser(description="Fetch & SHA-256 deduplicate open IPA lexicons")
    parser.add_argument("--all", action="store_true", help="Fetch all 7 locales")
    parser.add_argument("--lang", type=str, help="Fetch a single BCP 47 locale")
    args = parser.parse_args()

    targets = list(SOURCES.keys()) if (args.all or not args.lang) else [args.lang]
    manifest = {
        "fetched_at": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "locales": [],
        "total_unique_words": 0,
    }
    for loc in targets:
        st = fetch_locale(loc)
        manifest["locales"].append(st)
        manifest["total_unique_words"] += st["unique_words"]

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    (OUT_DIR / "manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    print(json.dumps(manifest, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
