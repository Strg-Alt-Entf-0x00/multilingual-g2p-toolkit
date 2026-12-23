/**
 * @file test_fuzz_and_safety.c
 * @brief Adversarial fuzzing, UTF-8 hardening, buffer-canary, zero-heap,
 *        and multi-threaded concurrency verification across all 7 locales.
 */

#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mg2p.h"
#include "mg2p_morph.h"
#include "mg2p_normalize.h"

static const char* const ALL_LOCALES[] = {
    "de-DE", "en-US", "es-ES", "fr-FR", "it-IT", "pt-BR", "tr-TR"
};
static const size_t NUM_LOCALES = sizeof(ALL_LOCALES) / sizeof(ALL_LOCALES[0]);

/* Deterministic xorshift64* PRNG for reproducible fuzzing */
static uint64_t rng_next(uint64_t* state) {
    uint64_t x = *state;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    *state = x;
    return x * 2685821657736338717ULL;
}

static bool check_canary(const unsigned char* raw, size_t cap) {
    for (size_t i = 0; i < 16; i++) {
        if (raw[i] != 0xA5 || raw[16 + cap + i] != 0x5A) {
            return false;
        }
    }
    if (cap > 0) {
        /* Output must be NUL-terminated within [0, cap-1] whenever err == OK or buffer touched */
        bool has_nul = false;
        for (size_t i = 0; i < cap; i++) {
            if (raw[16 + i] == 0) {
                has_nul = true;
                break;
            }
        }
        return has_nul;
    }
    return true;
}

static int test_api_contracts_and_canaries(void) {
    mg2p_handle_t h = NULL;
    mg2p_config_t cfg = MG2P_CONFIG_DEFAULT();

    if (mg2p_init(NULL, &cfg, &h) == MG2P_OK) {
        fprintf(stderr, "FAIL: mg2p_init accepted NULL locale\n");
        return 1;
    }
    if (mg2p_init("de-DE", &cfg, NULL) == MG2P_OK) {
        fprintf(stderr, "FAIL: mg2p_init accepted NULL out_handle\n");
        return 1;
    }
    if (mg2p_init("xx-YY", &cfg, &h) == MG2P_OK) {
        fprintf(stderr, "FAIL: mg2p_init accepted unknown locale\n");
        return 1;
    }
    /* Deinit NULL must be a safe no-op */
    mg2p_deinit(NULL);

    static const size_t CAPACITIES[] = {1, 2, 3, 4, 5, 7, 8, 15, 16, 31, 63, 64, 128};
    static const char* const PROBES[] = {
        "",
        " ",
        "a",
        "Straßenbahn-Führerschein",
        "abolitionist 123.45 €",
        "¡Hola corazón! 2026",
        "aujourd'hui tranquille",
        "biologia dell'università",
        "caminho coração 100%",
        "değerli güneş ışığı"
    };

    for (size_t l = 0; l < NUM_LOCALES; l++) {
        if (mg2p_init(ALL_LOCALES[l], &cfg, &h) != MG2P_OK || !h) {
            fprintf(stderr, "FAIL: init failed for %s\n", ALL_LOCALES[l]);
            return 1;
        }

        char small[32];
        if (mg2p_phonemize(NULL, "test", small, sizeof(small), true) == MG2P_OK ||
            mg2p_phonemize(h, NULL, small, sizeof(small), true) == MG2P_OK ||
            mg2p_phonemize(h, "test", NULL, sizeof(small), true) == MG2P_OK ||
            mg2p_phonemize(h, "test", small, 0, true) == MG2P_OK) {
            fprintf(stderr, "FAIL: mg2p_phonemize accepted invalid args for %s\n", ALL_LOCALES[l]);
            mg2p_deinit(h);
            return 1;
        }

        for (size_t p = 0; p < sizeof(PROBES) / sizeof(PROBES[0]); p++) {
            for (size_t c = 0; c < sizeof(CAPACITIES) / sizeof(CAPACITIES[0]); c++) {
                size_t cap = CAPACITIES[c];
                unsigned char raw[16 + 256 + 16];
                memset(raw, 0xA5, 16);
                memset(raw + 16, 0x00, cap);
                memset(raw + 16 + cap, 0x5A, 16);

                (void)mg2p_phonemize(h, PROBES[p], (char*)(raw + 16), cap, true);
                if (!check_canary(raw, cap)) {
                    fprintf(stderr, "FAIL: buffer canary corrupted (%s, cap=%zu, probe=%zu)\n",
                            ALL_LOCALES[l], cap, p);
                    mg2p_deinit(h);
                    return 1;
                }

                memset(raw, 0xA5, 16);
                memset(raw + 16, 0x00, cap);
                memset(raw + 16 + cap, 0x5A, 16);

                mg2p_options_t opts = MG2P_OPTIONS_DEFAULT();
                opts.rules_only = true;
                (void)mg2p_phonemize_ex(h, PROBES[p], (char*)(raw + 16), cap, &opts);
                if (!check_canary(raw, cap)) {
                    fprintf(stderr, "FAIL: rules_only buffer canary corrupted (%s, cap=%zu)\n",
                            ALL_LOCALES[l], cap);
                    mg2p_deinit(h);
                    return 1;
                }
            }

            /* Stream tiny buffer capacities */
            for (size_t scap = 0; scap <= 4; scap++) {
                mg2p_segment_t segs[8];
                mg2p_stream_t stream;
                memset(&stream, 0, sizeof(stream));
                mg2p_err_t serr = mg2p_phonemize_stream(
                    h, PROBES[p], scap ? segs : NULL, scap, &stream);
                if (serr == MG2P_OK && stream.segment_count > scap) {
                    fprintf(stderr, "FAIL: stream overflowed segment_count (%u > %zu)\n",
                            stream.segment_count, scap);
                    mg2p_deinit(h);
                    return 1;
                }
            }
        }

        mg2p_deinit(h);
    }
    return 0;
}

static int test_adversarial_utf8_and_extremes(void) {
    static const char* const ADVERSARIAL[] = {
        "\xC0\xAF",                                     /* Overlong '/' */
        "\xE0\x80\xAF",                                 /* 3-byte overlong */
        "\xF0\x80\x80\xAF",                             /* 4-byte overlong */
        "\xC3",                                         /* Truncated 2-byte UTF-8 */
        "\xE2\x80",                                     /* Truncated 3-byte UTF-8 */
        "\xF0\x9F\x98",                                 /* Truncated 4-byte UTF-8 */
        "\x80\x81\xBF\xFE\xFF",                         /* Lone continuations + invalid bytes */
        "\xED\xA0\x80\xED\xBF\xBF",                     /* UTF-16 surrogates in UTF-8 */
        "\xEF\xBB\xBFHallo\xE2\x80\x8Bwelt",            /* BOM + zero-width space */
        "a\x01\x02\x07\x0B\x1F" "b",                    /* Embedded ASCII control chars */
        "😀🔥🚀日本語Кириллицаالعربية",                /* Non-Latin & emoji scripts */
        "----------------------------------------",     /* Repeated hyphens */
        "''''''''''''''''''''''''''''''''''''''''",     /* Repeated apostrophes */
        "999999999999999999999999999999999999999",      /* Huge integer */
        "0,00000000000001 € -1234567890.987654%",       /* Extreme numbers/currency */
        "Dr. Prof. z. B. usw. etc. M. Mme Sr. Sra.",    /* Abbreviation storm */
        "ßßßßßßßßßßßßßßßßßßßßßßßßßßßßßßßß",            /* Repeated sharp-s */
        "ÄÖÜäöüẞçñğşşıİâêîôûàèìòùáéíóúãõœæøł",          /* Mixed pan-European diacritics */
        "Donaudampfschifffahrtselektrizitätenhauptbetriebswerkbauunterbeamtengesellschaft",
        "supercalifragilisticexpialidociousness",
        "anticonstitutionnellement-intergouvernementalisation",
        "precipitevolissimevolmente-elettroencefalograficamente"
    };

    /* Dynamically construct 2048-byte single token and 2048-byte sentence */
    char huge_token[2049];
    memset(huge_token, 'a', 2048);
    huge_token[2048] = '\0';

    char huge_sentence[2049];
    size_t pos = 0;
    while (pos + 8 < sizeof(huge_sentence)) {
        memcpy(huge_sentence + pos, "palabra ", 8);
        pos += 8;
    }
    huge_sentence[pos] = '\0';

    mg2p_config_t cfg = MG2P_CONFIG_DEFAULT();
    char out[2048];
    mg2p_segment_t segs[256];
    mg2p_stream_t stream;

    for (size_t l = 0; l < NUM_LOCALES; l++) {
        mg2p_handle_t h = NULL;
        if (mg2p_init(ALL_LOCALES[l], &cfg, &h) != MG2P_OK || !h) {
            fprintf(stderr, "FAIL: init failed for %s\n", ALL_LOCALES[l]);
            return 1;
        }

        for (size_t a = 0; a < sizeof(ADVERSARIAL) / sizeof(ADVERSARIAL[0]); a++) {
            (void)mg2p_phonemize(h, ADVERSARIAL[a], out, sizeof(out), true);
            (void)mg2p_phonemize(h, ADVERSARIAL[a], out, sizeof(out), false);
            (void)mg2p_phonemize_stream(h, ADVERSARIAL[a], segs, 256, &stream);
            char msplit[256];
            (void)mg2p_morph_split(ALL_LOCALES[l], ADVERSARIAL[a], msplit, sizeof(msplit));
            char norm[512];
            (void)mg2p_normalize_text(ALL_LOCALES[l], ADVERSARIAL[a], norm, sizeof(norm));
        }

        (void)mg2p_phonemize(h, huge_token, out, sizeof(out), true);
        (void)mg2p_phonemize(h, huge_sentence, out, sizeof(out), true);
        (void)mg2p_phonemize_stream(h, huge_sentence, segs, 256, &stream);

        mg2p_deinit(h);
    }
    return 0;
}

static int test_mutation_fuzzer_100k(void) {
    static const char* const DIACRITICS[] = {
        "ä", "ö", "ü", "ß", "é", "è", "ê", "à", "ç", "ñ", "á", "í", "ó", "ú",
        "ã", "õ", "â", "ô", "ğ", "ş", "ı", "İ", "œ", "æ", "ø", "ł", "ā", "ē",
        "sch", "ch", "tion", "ing", "ment", "nh", "lh", "qu", "gu", "ll", "rr",
        "-", "'", " ", "12", "3,5", "€", ".", "!", "?"
    };
    const size_t n_dia = sizeof(DIACRITICS) / sizeof(DIACRITICS[0]);

    mg2p_config_t cfg = MG2P_CONFIG_DEFAULT();
    mg2p_handle_t handles[7] = {0};
    for (size_t l = 0; l < NUM_LOCALES; l++) {
        if (mg2p_init(ALL_LOCALES[l], &cfg, &handles[l]) != MG2P_OK) {
            fprintf(stderr, "FAIL: fuzzer init failed for %s\n", ALL_LOCALES[l]);
            return 1;
        }
    }

    uint64_t rng = 0xE5904E629C992026ULL;
    const size_t TOTAL_ITERS = 70000; /* 10,000 per locale = 70,000 fuzz executions */

    for (size_t iter = 0; iter < TOTAL_ITERS; iter++) {
        size_t loc_idx = iter % NUM_LOCALES;
        mg2p_handle_t h = handles[loc_idx];
        uint64_t mode = rng_next(&rng) % 4;
        char input[160];
        size_t pos = 0;

        if (mode == 0) {
            /* Structured linguistic-like random token with diacritics & digraphs */
            size_t parts = 1 + (size_t)(rng_next(&rng) % 14);
            for (size_t k = 0; k < parts && pos + 8 < sizeof(input); k++) {
                if ((rng_next(&rng) & 3) == 0) {
                    const char* d = DIACRITICS[rng_next(&rng) % n_dia];
                    size_t dl = strlen(d);
                    if (pos + dl + 1 < sizeof(input)) {
                        memcpy(input + pos, d, dl);
                        pos += dl;
                    }
                } else {
                    char ch = (char)('a' + (rng_next(&rng) % 26));
                    if ((rng_next(&rng) & 7) == 0) ch = (char)(ch - 32);
                    input[pos++] = ch;
                }
            }
        } else if (mode == 1) {
            /* Raw arbitrary non-NUL bytes (invalid UTF-8 torture) */
            size_t len = 1 + (size_t)(rng_next(&rng) % 64);
            for (size_t k = 0; k < len; k++) {
                unsigned char b = (unsigned char)(1 + (rng_next(&rng) % 255));
                input[pos++] = (char)b;
            }
        } else if (mode == 2) {
            /* Multi-word random ASCII + digits + punctuation */
            size_t len = 1 + (size_t)(rng_next(&rng) % 96);
            for (size_t k = 0; k < len; k++) {
                input[pos++] = (char)(32 + (rng_next(&rng) % 95));
            }
        } else {
            /* Repeated-character / worst-case backtracking probe */
            const char* unit = DIACRITICS[rng_next(&rng) % n_dia];
            size_t ul = strlen(unit);
            size_t reps = 1 + (size_t)(rng_next(&rng) % 32);
            for (size_t k = 0; k < reps && pos + ul + 1 < sizeof(input); k++) {
                memcpy(input + pos, unit, ul);
                pos += ul;
            }
        }
        input[pos] = '\0';

        /* Random tight buffer with guard canaries */
        size_t cap = 1 + (size_t)(rng_next(&rng) % 256);
        unsigned char raw[16 + 256 + 16];
        memset(raw, 0xA5, 16);
        memset(raw + 16, 0x00, cap);
        memset(raw + 16 + cap, 0x5A, 16);

        bool ipa = (rng_next(&rng) & 1) != 0;
        if ((rng_next(&rng) & 3) == 0) {
            mg2p_options_t opts = MG2P_OPTIONS_DEFAULT();
            opts.format = ipa ? MG2P_FORMAT_IPA : MG2P_FORMAT_KIRSHENBAUM;
            opts.rules_only = true;
            (void)mg2p_phonemize_ex(h, input, (char*)(raw + 16), cap, &opts);
        } else {
            (void)mg2p_phonemize(h, input, (char*)(raw + 16), cap, ipa);
        }

        if (!check_canary(raw, cap)) {
            fprintf(stderr, "FAIL: fuzzer canary corrupted at iter %zu (%s, cap=%zu)\n",
                    iter, ALL_LOCALES[loc_idx], cap);
            for (size_t j = 0; j < NUM_LOCALES; j++) mg2p_deinit(handles[j]);
            return 1;
        }

        if ((iter & 15) == 0) {
            mg2p_segment_t segs[64];
            mg2p_stream_t stream;
            memset(&stream, 0, sizeof(stream));
            mg2p_err_t serr = mg2p_phonemize_stream(h, input, segs, 64, &stream);
            if (serr == MG2P_OK && stream.segment_count > 64) {
                fprintf(stderr, "FAIL: fuzzer stream overflow at iter %zu\n", iter);
                for (size_t j = 0; j < NUM_LOCALES; j++) mg2p_deinit(handles[j]);
                return 1;
            }
        }
    }

    for (size_t l = 0; l < NUM_LOCALES; l++) {
        mg2p_deinit(handles[l]);
    }
    return 0;
}

static int test_zero_heap_hot_path(void) {
    static const char* const SAMPLE_BY_LOCALE[7] = {
        "Forschungsabteilung",
        "abolitionist",
        "corazón",
        "tranquille",
        "biologia",
        "caminho",
        "değerli"
    };

    mg2p_config_t cfg = MG2P_CONFIG_DEFAULT();
    char out[256];
    mg2p_segment_t segs[128];
    mg2p_stream_t stream;

    for (size_t l = 0; l < NUM_LOCALES; l++) {
        mg2p_handle_t h = NULL;
        if (mg2p_init(ALL_LOCALES[l], &cfg, &h) != MG2P_OK || !h) {
            fprintf(stderr, "FAIL: zero-heap init failed for %s\n", ALL_LOCALES[l]);
            return 1;
        }
        size_t before = mg2p_get_heap_usage(h);
        for (int i = 0; i < 1000; i++) {
            if (mg2p_phonemize(h, SAMPLE_BY_LOCALE[l], out, sizeof(out), true) != MG2P_OK) {
                fprintf(stderr, "FAIL: zero-heap phonemize failed for %s\n", ALL_LOCALES[l]);
                mg2p_deinit(h);
                return 1;
            }
            if (mg2p_phonemize_stream(h, SAMPLE_BY_LOCALE[l], segs, 128, &stream) != MG2P_OK) {
                fprintf(stderr, "FAIL: zero-heap stream failed for %s\n", ALL_LOCALES[l]);
                mg2p_deinit(h);
                return 1;
            }
        }
        size_t after = mg2p_get_heap_usage(h);
        mg2p_deinit(h);

        if (after != before) {
            fprintf(stderr, "FAIL: heap grew on hot path for %s (%zu -> %zu)\n",
                    ALL_LOCALES[l], before, after);
            return 1;
        }
    }
    return 0;
}

typedef struct {
    const char* locale;
    const char* word;
    char expected[256];
    int failed;
} thread_job_t;

static void* thread_worker(void* arg) {
    thread_job_t* job = (thread_job_t*)arg;
    mg2p_config_t cfg = MG2P_CONFIG_DEFAULT();
    mg2p_handle_t h = NULL;
    if (mg2p_init(job->locale, &cfg, &h) != MG2P_OK || !h) {
        job->failed = 1;
        return NULL;
    }
    char out[256];
    mg2p_segment_t segs[64];
    mg2p_stream_t stream;
    for (int i = 0; i < 2500; i++) {
        if (mg2p_phonemize(h, job->word, out, sizeof(out), true) != MG2P_OK ||
            strcmp(out, job->expected) != 0) {
            fprintf(stderr, "FAIL: thread-safety mismatch for %s (%s != %s)\n",
                    job->locale, out, job->expected);
            job->failed = 1;
            break;
        }
        if (mg2p_phonemize_stream(h, job->word, segs, 64, &stream) != MG2P_OK ||
            stream.segment_count == 0) {
            fprintf(stderr, "FAIL: thread-safety stream failure for %s\n", job->locale);
            job->failed = 1;
            break;
        }
    }
    mg2p_deinit(h);
    return NULL;
}

static int test_multithreaded_determinism(void) {
    static const char* const WORDS[7] = {
        "Bundesverfassungsgericht",
        "internationalization",
        "extraordinariamente",
        "aujourd'hui",
        "elettroencefalogramma",
        "constitucionalmente",
        "karşılaştırmalı"
    };

    thread_job_t jobs[7];
    pthread_t threads[7];
    mg2p_config_t cfg = MG2P_CONFIG_DEFAULT();

    /* Capture single-threaded golden references */
    for (size_t l = 0; l < NUM_LOCALES; l++) {
        mg2p_handle_t h = NULL;
        if (mg2p_init(ALL_LOCALES[l], &cfg, &h) != MG2P_OK || !h) return 1;
        jobs[l].locale = ALL_LOCALES[l];
        jobs[l].word = WORDS[l];
        jobs[l].failed = 0;
        if (mg2p_phonemize(h, WORDS[l], jobs[l].expected, sizeof(jobs[l].expected), true) != MG2P_OK) {
            mg2p_deinit(h);
            return 1;
        }
        mg2p_deinit(h);
    }

    for (size_t l = 0; l < NUM_LOCALES; l++) {
        if (pthread_create(&threads[l], NULL, thread_worker, &jobs[l]) != 0) {
            fprintf(stderr, "FAIL: pthread_create failed\n");
            return 1;
        }
    }
    int any_fail = 0;
    for (size_t l = 0; l < NUM_LOCALES; l++) {
        pthread_join(threads[l], NULL);
        if (jobs[l].failed) any_fail = 1;
    }
    return any_fail;
}

int main(void) {
    printf("[fuzz] 1/5 API contracts & buffer guard canaries...\n");
    if (test_api_contracts_and_canaries() != 0) return 1;

    printf("[fuzz] 2/5 Adversarial UTF-8, overlong, surrogates & extremes...\n");
    if (test_adversarial_utf8_and_extremes() != 0) return 1;

    printf("[fuzz] 3/5 70,000-iteration deterministic mutation fuzzer (all 7 locales)...\n");
    if (test_mutation_fuzzer_100k() != 0) return 1;

    printf("[fuzz] 4/5 Zero-heap hot-path verification (all 7 locales)...\n");
    if (test_zero_heap_hot_path() != 0) return 1;

    printf("[fuzz] 5/5 Multi-threaded concurrent determinism (7 threads x 2,500 calls)...\n");
    if (test_multithreaded_determinism() != 0) return 1;

    printf("[fuzz] ALL SAFETY, FUZZING, ZERO-HEAP & THREAD-SAFETY CHECKS PASSED!\n");
    return 0;
}
