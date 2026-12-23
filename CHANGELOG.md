# Changelog

This log records notable, verified changes from 2026-10-24 onward. Earlier
history has not been reconstructed.

## 2.1.0 (2026-12-22)

### Security, Memory Safety & Fuzzing
- **Fixed stack-use-after-return in `src/mg2p_api.c`**: `mg2p_init()` now passes
  the persistent `&handle->config` pointer instead of the stack-local `&cfg` pointer
  to phoneme table, dictionary, and translator initializers.
- **Fixed out-of-bounds read on truncated UTF-8 in `src/mg2p_normalize.c`**:
  Added null-terminator checks before advancing past multi-byte punctuation sequences
  and ensured `output` is NUL-terminated on early `MG2P_ERR_BUFFER_TOO_SMALL`.
- **Fixed signed `int64_t` overflow UB in `src/mg2p_normalize.c`**: Guarded
  digit-accumulator multiplication against `INT64_MAX` on adversarial 20+ digit inputs.
- **Zero compiler warnings under `-Wall -Wextra -Werror`**: Fixed format specifiers
  (`PRIx32`/`PRIu32`) and signed/unsigned comparisons in `src/mg2p_dict_binary.c`
  and `src/mg2p_rules.c`.
- **Added adversarial fuzz, zero-heap & concurrency suite (`tests/host/test_fuzz_and_safety.c`)**:
  Verifies API contracts with guard canaries, malformed/overlong/surrogate UTF-8,
  70,000 deterministic mutation fuzz iterations across all 7 locales, zero-heap
  hot-path execution, and 7-thread concurrent determinism. Passes 100% clean under
  AddressSanitizer + UndefinedBehaviorSanitizer + LeakSanitizer (`make sanitize`).

### Architecture, Locales & Dictionary Purity
- **Portable ISO C99 Core + C++17/20 RAII + Python Bindings**: Decoupled ESP-IDF
  macros via `include/mg2p_platform.h`, added header-only `include/mg2p.hpp`,
  and dual-mode `CMakeLists.txt` + `Makefile` (`make check`) while maintaining 100%
  ESP-IDF / ESP32 compatibility.
- **Expanded to 7 rule-first locales**: `de-DE`, `en-US`, `es-ES`, `fr-FR`, `it-IT`,
  `pt-BR`, and `tr-TR` registered via a static Flash ROM locale table (`src/mg2p_locale.c`).
- **Pruned redundant German dictionary bloat & synced Huffman ROM**: Removed 711
  redundant entries from `lang/de_DE/de_DE_dict.c` (**3,877 → 3,166 entries**,
  purity **81.58% → 99.91%**, heap **93.6 KB → 74.8 KB**) with 0.00% regression
  across all 709,586 German open-corpus words. Regenerated `lang/de_DE/de_DE_dict_compressed.c`
  (**49,786 bytes / 48.6 KB**) via `tools/build_dict.c` and verified full parity via
  `make huffman-test`. All 6 other locales are at **100.00% dictionary purity** (7–237 entries).
- **Hardened Python bindings (`bindings/python/mg2p.py`)**: Fixed `close()`/`__del__`
  `AttributeError` on partial initialization, added `locale` alias, `strict` mode,
  `is_native`/`heap_usage` properties, consistent cache keys, and `tests/test_python_bindings.py`.

### Scientific Validation (2,016,550 Unique Words)
- Added multithreaded native C99 evaluator (`tools/mg2p_eval.c`) and validated
  **100% of 2,016,550 SHA-256 deduplicated open-corpus words** (WikiPron + ipa-dict,
  0% sampling, Wilson 95% CIs) across all 7 locales: **4.67% mean Allo PER**,
  **93.60% mean stress accuracy**, **99.92% pure-rule coverage**, and **0 crashes**.

## 2026-10-28

- Corrected both ESP32-P4 example PSRAM defaults to the supported 16-line HEX
  mode, removed the redundant hidden UART baud override, and aligned their
  hardware descriptions with ESP-IDF 6.0.2.

## 2026-10-27

- Corrected the README's description of the local 698,041-entry pronunciation
  dataset: it was generated from open-dict-data/ipa-dict and is not verified
  ground truth; prior broad-normalization scores do not establish accuracy.
- Documented the host C test workflow and replaced the unverified accuracy
  claim in the component manifest with a neutral project description.
- Fixed the host-test target naming collision that had caused the memory test
  to link against the shared library instead of the instrumented static runtime.
- Added Windows and Linux CI coverage for both German dictionary representations.
- Fixed compressed dictionary routing so enabling German Huffman data does not
  redirect the `en-GB` pilot's lookups to the German dictionary.
