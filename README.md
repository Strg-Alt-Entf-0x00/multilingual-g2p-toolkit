# Multilingual G2P

[![License](https://img.shields.io/badge/License-PolyForm_Noncommercial_1.0.0-blue.svg)](LICENSE)
[![Standard](https://img.shields.io/badge/core-ISO%20C99%20%2B%20C%2B%2B17%2F20%20%2B%20Python-blue.svg)]()
[![Platform](https://img.shields.io/badge/platform-ESP32%20%7C%20Linux%20%7C%20macOS%20%7C%20Windows-red.svg)](https://www.espressif.com/)
[![Locales](https://img.shields.io/badge/locales-7%20rule--first%20languages-brightgreen.svg)]()
[![Sanitizers](https://img.shields.io/badge/ASan%20%2B%20UBSan%20%2B%20LSan-100%25%20clean-brightgreen.svg)]()

**Multilingual G2P** (`v2.1.0`) is a portable, deterministic, rule-first Grapheme-to-Phoneme (G2P) engine written in strict **ISO C99** with a thin **ESP-IDF** platform shim, a zero-overhead **C++17/20 RAII header** (`include/mg2p.hpp`), and native **Python `ctypes` bindings**. It converts UTF-8 text into Unicode IPA, ASCII Kirshenbaum, or zero-allocation structured phonetic streams (`mg2p_segment_t`) for edge TTS, formant synthesizers, and neural acoustic vocoders.

The engine ships **7 rule-first locales** (`de-DE`, `en-US`, `es-ES`, `fr-FR`, `it-IT`, `pt-BR`, `tr-TR`), minimizing exception dictionaries so that **99.92%** of unseen words across **2,016,550 deduplicated open-corpus entries** are handled purely by compiled letter-to-sound, morphological, stress, and phonological rules.

---

## Architecture Overview

```mermaid
flowchart TD
    A["Raw UTF-8 Input Text"] --> B["Text Normalization\n(Numbers, Currency, Abbreviations, Diacritics)"]
    B --> C{"Exception Dictionary\nLookup? (3,461 total across 7 locales)"}
    C -- "Hit (Irregular / Homograph)" --> D["Phoneme Sequence"]
    C -- "Miss (99.9% Open Vocabulary)" --> E["Morphological Compound Splitter\n(Forward-DP Prefix / Root / Suffix)"]
    E --> F["Locale Rule Engine\n(Context-Sensitive L2P + Native Stress)"]
    F --> D
    D --> G["Post-Lexical Phonology\n(Devoicing, Coda-r, Palatalization, Assimilation)"]
    G --> H["Unicode IPA / ASCII Kirshenbaum"]
    G --> I["Stage 6 Structured Stream\n(Zero-Heap mg2p_segment_t[])"]
```

### Core Design Properties
- **Single Portable Codebase (ESP-IDF + Desktop/Server/Mobile):** `include/mg2p_platform.h` abstracts ESP-IDF logging, timing, and PSRAM/heap macros. ESP32/ESP32-S3/ESP32-P4 builds stay 100% Flash/RAM-deterministic while Linux, macOS, Windows, and ARM compile natively with standard C99/C++17 compilers.
- **Static Flash ROM Tables:** All phoneme inventories, rules, and dictionaries live in `const` `.rodata`. Per-locale handle RAM ranges from **744 bytes (`it-IT`)** to **74.8 KB (`de-DE` plain)** — or **<1 KB DRAM + 48.6 KB Flash ROM** in Huffman-compressed mode (`CONFIG_MG2P_DICT_HUFFMAN_TRIE=1`).
- **Verified Memory & Thread Safety:** Zero warnings under `-Wall -Wextra -Werror`, 100% clean under **AddressSanitizer + UndefinedBehaviorSanitizer + LeakSanitizer** (`make sanitize`), **70,000-iteration mutation fuzzing** across all 7 locales, **zero-heap hot-path verification**, and **7-thread concurrent determinism** (using per-thread handles).

---

## Scientific Validation (2,016,550 Unique Unseen Words — 0% Sampling)

Every unique word in our SHA-256 deduplicated open-source [WikiPron](https://github.com/CUNY-CL/wikipron) + [open-dict-data/ipa-dict](https://github.com/open-dict-data/ipa-dict) evaluation pool (**2,016,550 words across 7 locales**) was evaluated natively through the compiled C99 evaluator. Full methodology, error taxonomy, and confusion matrices are published in [`benchmarks/SCIENTIFIC_VALIDATION_REPORT.md`](benchmarks/SCIENTIFIC_VALIDATION_REPORT.md).

| Locale | Language | Evaluated Words | Strict PER | Allo PER (±95% CI) | Stress Acc | Rules Cov | Dict Entries | Dict Purity | Heap RAM | Throughput |
| :--- | :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `it-IT` | Italian (Standard) | 81,311 *(100%)* | 13.09% | **1.20%** (±0.030) | **100.00%** | 100.0% | 7 | **100.0%** | 744 B | 118,862 w/s |
| `tr-TR` | Turkish (Standard) | 13,016 *(100%)* | 12.06% | **1.47%** (±0.080) | **100.00%** | 100.0% | 8 | **100.0%** | 768 B | 122,306 w/s |
| `es-ES` | Spanish (Castilian) | 653,503 *(100%)* | **2.18%** | **1.49%** (±0.010) | **97.80%** | 100.0% | 11 | **100.0%** | 840 B | 91,396 w/s |
| `pt-BR` | Portuguese (Brazilian) | 126,593 *(100%)* | **5.99%** | **1.94%** (±0.030) | **99.05%** | 100.0% | 8 | **100.0%** | 768 B | 74,299 w/s |
| `fr-FR` | French (Metropolitan) | 271,059 *(100%)* | **3.11%** | **2.25%** (±0.020) | **100.00%** | 100.0% | 24 | **100.0%** | 1,152 B | 135,594 w/s |
| `de-DE` | German (Standard) | 709,586 *(100%)* | 18.76% | **7.02%** (±0.020) | **82.25%** | 99.7% | 3,166 | **99.91%*** | 74.8 KB | 28,690 w/s |
| `en-US` | English (Gen. American) | 161,482 *(100%)* | 26.36% | **17.30%** (±0.070) | **76.13%** | 99.8% | 237 | **100.0%** | 6.1 KB | 112,108 w/s |
| **MEAN / TOTAL** | **7 Locales** | **2,016,550 (100%)** | **11.65%** | **4.67%** | **93.60%** | **99.92%** | **3,461** | **99.91%+** | — | **97,608 w/s** |

*\*The 3 entries flagged in `de-DE` (`Handeln`, `Unterdrücken`, `Weg`) are mandatory uppercase homograph shields preventing fallback to lowercase overrides (`handeln`, `unterdrücken`, `weg`).*

### Curated Linguistic Gold Suite (385 Words)
Across the 385-word curated gold test set (`benchmarks/gold_corpora/*.tsv`), Multilingual G2P achieves **1.83% Strict PER**, **0.58% Allo PER**, **98.49% Stress Accuracy**, and **0 errors** (`es-ES` and `fr-FR` at **0.00% PER**).

### Honest Scientific Positioning
Multilingual G2P is designed for **deterministic, ultra-low-footprint, zero-hallucination rule-first G2P** on microcontrollers and edge/server systems:
- On **transparent & semi-transparent orthographies** (`it-IT`, `tr-TR`, `es-ES`, `pt-BR`, `fr-FR`; 1,145,482 unseen words), pure C99 rules with only 7–24 exceptions achieve **1.20%–2.25% Allo PER** and **97.8%–100.0% stress accuracy** in **<1.2 KB RAM**.
- On **deep/irregular orthographies** (`en-US`, 17.30% Allo PER with 237 exceptions; `de-DE`, 7.02% Allo PER with 3,166 exceptions), Multilingual G2P intentionally prioritizes tiny deterministic ROM/RAM budgets over 130,000-entry dictionaries or 50+ MB neural transformers, which remain more accurate on arbitrary opaque proper nouns and foreign loanwords when megabytes of RAM are available.

---

## Quick Start

### 1. Standalone C99 / C++17 / Python Build & Full Release Gate (`Make`)

```bash
# Build static library, shared library (libmg2p.so), CLI, evaluator, and dict compiler
make -j4 all

# Run the complete release verification gate:
#   - 9 C99 host suites + C++17 RAII wrapper suite
#   - AddressSanitizer + UndefinedBehaviorSanitizer + LeakSanitizer (-Werror)
#   - 70,000-iteration adversarial fuzzer + zero-heap + 7-thread concurrency stress
#   - Huffman compressed ROM parity suite (CONFIG_MG2P_DICT_HUFFMAN_TRIE=1)
#   - Native Python ctypes binding test suite
make -j4 check
```

### 2. CMake Build (Linux, macOS, Windows)

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j

# Host CTest suite (all 10 tests)
cmake -S tests/host -B tests/host/build -DCMAKE_BUILD_TYPE=Release
cmake --build tests/host/build -j
ctest --test-dir tests/host/build --output-on-failure
```

### 3. ESP-IDF Component Integration (ESP32 / ESP32-S3 / ESP32-P4)

Add Multilingual G2P via `EXTRA_COMPONENT_DIRS` or `main/idf_component.yml`, then enable desired locales and optional Huffman compression (`CONFIG_MG2P_DICT_HUFFMAN_TRIE=y`, 48.6 KB Flash ROM / 0 KB DRAM for German) via `idf.py menuconfig`. See [`examples/console-mg2p-dev/`](examples/console-mg2p-dev/) for a complete ESP-IDF reference application.

---

## API Examples

### C99 API (`include/mg2p.h`)

```c
#include "mg2p.h"
#include <stdio.h>

int main(void) {
    mg2p_handle_t g2p = NULL;
    mg2p_config_t config = MG2P_CONFIG_DEFAULT();

    if (mg2p_init("de-DE", &config, &g2p) != MG2P_OK) {
        return 1;
    }

    char ipa[256];
    if (mg2p_phonemize(g2p, "Guten Tag! Schifffahrt.", ipa, sizeof(ipa), true) == MG2P_OK) {
        printf("IPA: %s\n", ipa);
    }

    // Zero-heap Stage 6 structured phoneme stream
    mg2p_segment_t segments[128];
    mg2p_stream_t stream = {0};
    if (mg2p_phonemize_stream(g2p, "Tag", segments, 128, &stream) == MG2P_OK) {
        for (uint16_t i = 0; i < stream.segment_count; i++) {
            printf("seg[%u]: id=%u stress=%u boundary=%u\n",
                   i, stream.segments[i].segment_id,
                   stream.segments[i].stress, stream.segments[i].boundary);
        }
    }

    mg2p_deinit(g2p);
    return 0;
}
```

### C++17 / C++20 RAII Wrapper (`include/mg2p.hpp`)

```cpp
#include "mg2p.hpp"
#include <iostream>

int main() {
    mg2p::Engine g2p("es-ES");
    std::cout << g2p.phonemize("corazón español") << "\n";
    return 0;
}
```

### Python Native Bindings (`bindings/python/`)

```python
from bindings.python import G2P

with G2P(locale="fr-FR", strict=True) as g2p:
    print(g2p.phonemize("château français"))
    print(g2p.phonemize_stream("bonjour"))
```

---

## Repository Structure

```text
├── CMakeLists.txt                  # Dual-mode ESP-IDF & portable CMake build
├── Makefile                        # Standalone C99/C++17 build, ASan/UBSan, Huffman & Python gates
├── Kconfig                         # ESP-IDF menuconfig locale & compression flags
├── include/
│   ├── mg2p.h                    # Public ISO C99 API (v2.1.0)
│   ├── mg2p.hpp                  # Header-only C++17/20 RAII wrapper
│   └── mg2p_platform.h           # Thin ESP-IDF / POSIX / Win32 abstraction
├── src/                            # Portable ISO C99 G2P core (13 modules)
├── lang/                           # 7 compiled rule-first locale packs
│   ├── de_DE/                      # German (rules, morph trie, 3,166-entry plain & 48.6 KB Huffman dict)
│   ├── en_US/                      # General American English (rules + 237 exceptions)
│   ├── es_ES/                      # Castilian Spanish (rules + 11 exceptions)
│   ├── fr_FR/                      # Metropolitan French (rules + 24 exceptions)
│   ├── it_IT/                      # Standard Italian (rules + 7 exceptions)
│   ├── pt_BR/                      # Brazilian Portuguese (rules + 8 exceptions)
│   └── tr_TR/                      # Standard Turkish (rules + 8 exceptions)
├── bindings/python/                # Native ctypes bindings (libmg2p.so / dll / dylib)
├── tools/
│   ├── mg2p_cli.c                # Interactive/JSON CLI & dictionary purity auditor
│   ├── mg2p_eval.c               # Multithreaded C99 scientific evaluator (2.02M words in ~40s)
│   ├── build_dict.c                # Zero-dependency C99 plain & Huffman dictionary compiler
│   └── scientific_suite/           # Open-corpus fetcher & deduplication scripts
├── tests/
│   ├── host/                       # 10 C99 + C++17 + 70k-iteration fuzz & concurrency tests
│   └── test_python_bindings.py     # Native Python ctypes test suite
├── benchmarks/                     # Curated gold TSVs, 2.02M-word reports & scientific analysis
└── examples/console-mg2p-dev/    # ESP32-P4 / ESP-IDF reference application
```

---

## License

This project is licensed under the [PolyForm Noncommercial License 1.0.0](LICENSE).
- **Free for noncommercial use:** Personal, educational, research, and hobbyist projects are free.
- **Commercial use:** Requires prior written authorization from the author.

### Third-Party Lexical Data
Lexical rule data and phonetic mappings derived from eSpeak-NG sources are licensed under **GPL-3.0-or-later**. Open evaluation lexicons are downloaded into the benchmark corpus cache and originate from WikiPron / Wiktionary (CC BY-SA 3.0/4.0) and `open-dict-data/ipa-dict` (MIT / CC BY-SA).
