/**
 * @file mg2p_dictionary.c
 * @brief Dictionary lookup using binary search
 *
 * Native dictionary lookup system for ESP32-P4 embedded:
 * - Binary search instead of hash-table (736 KB -> 184 KB memory)
 * - Sorted dictionary arrays in FLASH
 * - Multi-language support via Kconfig
 *
 * Performance: O(log n) ~18 µs (deterministic, zero heap allocation)
 */

#include "mg2p_internal.h"
#include "mg2p_locale.h"
#include "mg2p_stress.h"
#include "mg2p_morph.h"
#include "mg2p_phonology.h"
#include "mg2p_normalize.h"
#include <string.h>

static const char* TAG = "mg2p_dict";

/* ========================================================================
 * Dictionary Initialization (Binary Array System)
 * ======================================================================== */

mg2p_err_t mg2p_dictionary_init(const char* lang,
                                    const mg2p_config_t* config,
                                    mg2p_dictionary_t** out) {
    if (!lang || !config || !out) {
        return MG2P_ERR_INVALID_ARG;
    }

    ESP_LOGI(TAG, "Initializing dictionary for '%s' (binary array)", lang);

    // Allocate dictionary structure
    mg2p_dictionary_t* dict = mg2p_calloc(1, sizeof(mg2p_dictionary_t), config);
    if (!dict) {
        ESP_LOGE(TAG, "Failed to allocate dictionary structure");
        return MG2P_ERR_NO_MEM;
    }

    dict->config = config;
    dict->entries = NULL;
    dict->count = 0;
    dict->binary_data = NULL;
    dict->use_compressed = false;

    ESP_LOGI(TAG, "Dictionary initialized (binary search mode)");

    *out = dict;
    return MG2P_OK;
}

void mg2p_dictionary_deinit(mg2p_dictionary_t* dict) {
    if (!dict) {
        return;
    }

    ESP_LOGI(TAG, "Deinitializing dictionary (%zu entries)", dict->count);

    // IMPORTANT: Don't free entries!
    // For embedded dictionaries: entries point to const FLASH data
    // For binary loader: entries are allocated but we don't track ownership properly yet
    // TODO: Add a flag to track if entries were malloc'd
    // For now: NEVER free entries (small memory leak on binary deinit, but safe)

    // Only free if allocated from binary loader
    if (dict->binary_data) {
        mg2p_free(dict->entries);
    }

    mg2p_free(dict);
}

size_t mg2p_dictionary_size(const mg2p_dictionary_t* dict) {
    if (!dict) {
        return 0;
    }
    return sizeof(mg2p_dictionary_t) +
           (dict->count * sizeof(mg2p_dict_entry_t));
}

/* ========================================================================
 * Dictionary Lookup (Binary Search)
 * ======================================================================== */

static bool lowercase_german_word(const char* word, char* output, size_t output_size) {
    size_t input_size = strlen(word);
    if (input_size + 4 >= output_size) {
        return false;
    }

    size_t out = 0;
    for (size_t in = 0; in < input_size && out + 3 < output_size; in++) {
        unsigned char c = (unsigned char)word[in];
        if (c >= 'A' && c <= 'Z') {
            output[out++] = (char)(c + ('a' - 'A'));
        } else if (c == 0xC3 && in + 1 < input_size) {
            /* Lowercase uppercase Latin-1 letters (À-Ö, Ø-Þ -> à-ö, ø-þ). */
            unsigned char next = (unsigned char)word[in + 1];
            if ((next >= 0x80 && next <= 0x96) ||
                (next >= 0x98 && next <= 0x9E)) {
                output[out++] = (char)c;
                output[out++] = (char)(next + 0x20);
                in++;
            } else {
                output[out++] = (char)c;
            }
        } else if (c == 0xC4 && in + 1 < input_size) {
            /* Turkish / Latin Extended-A: Ğ (C4 9E -> C4 9F), İ (C4 B0 -> 'i') */
            unsigned char next = (unsigned char)word[in + 1];
            if (next == 0x9E) {
                output[out++] = (char)0xC4;
                output[out++] = (char)0x9F;
                in++;
            } else if (next == 0xB0) {
                output[out++] = 'i';
                in++;
            } else {
                output[out++] = (char)c;
            }
        } else if (c == 0xC5 && in + 1 < input_size) {
            /* Ş (C5 9E -> C5 9F), Œ (C5 92 -> C5 93) */
            unsigned char next = (unsigned char)word[in + 1];
            if (next == 0x9E) {
                output[out++] = (char)0xC5;
                output[out++] = (char)0x9F;
                in++;
            } else if (next == 0x92) {
                output[out++] = (char)0xC5;
                output[out++] = (char)0x93;
                in++;
            } else {
                output[out++] = (char)c;
            }
        } else if (c == 0xE1 && in + 2 < input_size &&
                   (unsigned char)word[in + 1] == 0xBA &&
                   (unsigned char)word[in + 2] == 0x9E) {
            output[out++] = (char)0xC3;
            output[out++] = (char)0x9F;
            in += 2;
        } else {
            output[out++] = (char)c;
        }
    }

    output[out] = '\0';
    return true;
}

static mg2p_err_t lookup_dictionary_entries(mg2p_dictionary_t* dict,
                                              const char* word,
                                              const char* lower_word,
                                              char* phonemes_out,
                                              size_t out_size,
                                              uint32_t* flags_out) {
    size_t left = 0;
    size_t right = dict->count;

    while (left < right) {
        size_t mid = left + (right - left) / 2;
        char entry_lower[128];
        if (!lowercase_german_word(dict->entries[mid].word,
                                   entry_lower, sizeof(entry_lower))) {
            return MG2P_ERR_INVALID_SIZE;
        }
        int cmp = strcmp(entry_lower, lower_word);

        if (cmp < 0) {
            left = mid + 1;
        } else {
            right = mid;
        }
    }

    const mg2p_dict_entry_t* matched_entry = NULL;
    for (size_t i = left; i < dict->count; i++) {
        char entry_lower[128];
        if (!lowercase_german_word(dict->entries[i].word,
                                   entry_lower, sizeof(entry_lower))) {
            return MG2P_ERR_INVALID_SIZE;
        }
        if (strcmp(entry_lower, lower_word) != 0) {
            break;
        }
        if (strcmp(dict->entries[i].word, word) == 0) {
            matched_entry = &dict->entries[i];
            break;
        }
        if (strcmp(dict->entries[i].word, lower_word) == 0) {
            matched_entry = &dict->entries[i];
        }
    }

    if (matched_entry) {
        size_t phoneme_size = strlen(matched_entry->phonemes);
        if (phoneme_size >= out_size) {
            return MG2P_ERR_BUFFER_TOO_SMALL;
        }
        memcpy(phonemes_out, matched_entry->phonemes, phoneme_size + 1);
        if (flags_out) {
            *flags_out = matched_entry->flags;
        }
        MG2P_DEBUG("Dictionary hit: %s -> %s", word, phonemes_out);
        return MG2P_OK;
    }

    return MG2P_ERR_NOT_FOUND;
}

/**
 * @brief Lookup a word by exact spelling, then its lowercase form
 */
mg2p_err_t mg2p_dictionary_lookup(mg2p_dictionary_t* dict,
                                     const char* word,
                                     char* phonemes_out,
                                     size_t out_size,
                                     uint32_t* flags_out) {
    if (!dict || !word || !phonemes_out || out_size == 0) {
        return MG2P_ERR_INVALID_ARG;
    }

    char lower_word[128];
    if (!lowercase_german_word(word, lower_word, sizeof(lower_word))) {
        return MG2P_ERR_INVALID_SIZE;
    }

#if defined(CONFIG_MG2P_DICT_HUFFMAN_TRIE) && \
    defined(CONFIG_MG2P_LOCALE_DE_DE)
    if (dict->use_compressed) {
        extern mg2p_err_t mg2p_dict_compressed_lookup(
            const char* word, char* out_phonemes, size_t out_size);
        if (flags_out) {
            *flags_out = 0;
        }

        mg2p_err_t err = mg2p_dict_compressed_lookup(
            word, phonemes_out, out_size);
        if (err != MG2P_ERR_NOT_FOUND || strcmp(word, lower_word) == 0) {
            return err;
        }
        return mg2p_dict_compressed_lookup(
            lower_word, phonemes_out, out_size);
    }
#endif

    if (!dict->entries || dict->count == 0) {
        return MG2P_ERR_NOT_FOUND;
    }

    mg2p_err_t err = lookup_dictionary_entries(
        dict, word, lower_word, phonemes_out, out_size, flags_out);
    return err;
}

/* ========================================================================
 * Dictionary Loading (Binary Array System)
 * ======================================================================== */

/**
 * @brief Load embedded dictionary from generated C arrays
 *
 * This loads the dictionaries generated by dict_to_binary.py tool.
 * The arrays are already sorted at build-time for binary search.
 *
 * Multi-language support: User selects languages via Kconfig.
 * CMake conditionally compiles only selected languages.
 */
mg2p_err_t mg2p_dictionary_load_embedded(mg2p_dictionary_t* dict,
                                            const char* lang) {
    if (!dict || !lang) {
        return MG2P_ERR_INVALID_ARG;
    }

    dict->use_compressed = false;
    ESP_LOGI(TAG, "Loading embedded dictionary for locale '%s'", lang);

    const mg2p_locale_desc_t* desc = mg2p_locale_find(lang);
    if (!desc) {
        ESP_LOGW(TAG, "No embedded dictionary for locale '%s'", lang);
        return MG2P_ERR_NOT_FOUND;
    }

    if (desc->dict_use_compressed) {
        dict->use_compressed = true;
        dict->entries = NULL;
        dict->count = 0;
        ESP_LOGI(TAG, "[OK] Loaded %s compressed dictionary", lang);
    } else {
        dict->entries = (mg2p_dict_entry_t*)desc->dict_entries;
        dict->count = desc->dict_count;
        ESP_LOGI(TAG, "[OK] Loaded %s exception dictionary: %zu entries", lang, dict->count);
    }

    return MG2P_OK;
}

/* ========================================================================
 * Translator (Rule engine state)
 * ======================================================================== */

/**
 * @brief Translator structure (per-language configuration)
 */
struct mg2p_translator_s {
    const char* locale;
    // Core components
    mg2p_phoneme_table_t* phoneme_table;
    mg2p_dictionary_t* dictionary;

    // Letter classification (for rule matching)
    uint8_t letter_bits[256];         // Bit flags per ASCII char
    const char* letter_groups[8];     // Extended character groups
    uint32_t letter_bits_offset;      // Offset for non-Latin scripts

    // Translator configuration
    uint32_t stress_rule;             // STRESSPOSN_* constant
    uint32_t stress_flags;            // Stress behavior flags
    uint32_t dict_condition;          // Active dictionary conditions

    // Per-word state
    uint32_t word_vowel_count;
    uint32_t word_stressed_count;
    uint32_t expect_verb;

    const mg2p_config_t* config;
    size_t heap_used;
};

/**
 * @brief Letter group constants (for letter_bits)
 */
#define LETTERGP_A       0  // Vowels (aeiou)
#define LETTERGP_B       1  // Consonants (bcdfg...)
#define LETTERGP_C       2  // Consonants variant
#define LETTERGP_H       3  // hlmnr
#define LETTERGP_F       4  // Voiceless (cfhkpqstx)
#define LETTERGP_G       5  // Voiced (bdgjlmnrvwyz)
#define LETTERGP_Y       6  // eiy
#define LETTERGP_VOWEL2  7  // Extended vowels (aeiouy)

/**
 * @brief Default English letter classification
 */
static const char* DEFAULT_LETTER_GROUPS[] = {
    [LETTERGP_A]      = "aeiou",
    [LETTERGP_B]      = "bcdfgjklmnpqstvxz",
    [LETTERGP_C]      = "bcdfghjklmnpqrstvwxz",
    [LETTERGP_H]      = "hlmnr",
    [LETTERGP_F]      = "cfhkpqstx",
    [LETTERGP_G]      = "bdgjlmnrvwyz",
    [LETTERGP_Y]      = "eiy",
    [LETTERGP_VOWEL2] = "aeiouy",
};

/**
 * @brief Initialize letter classification
 */
static void setup_letters(mg2p_translator_t* tr) {
    // Setup default English letter groups
    for (int group = 0; group < 8; group++) {
        const char* letters = DEFAULT_LETTER_GROUPS[group];
        if (!letters) continue;

        uint8_t bit = (1 << group);
        for (const char* p = letters; *p; p++) {
            uint8_t ch = (uint8_t)*p;
            // uint8_t is always < 256, directly index
            tr->letter_bits[ch] |= bit;
        }
    }

    // TODO Phase 3: Load locale-specific letter bits
}

mg2p_err_t mg2p_translator_init(const char* lang,
                                    const mg2p_config_t* config,
                                    mg2p_phoneme_table_t* phoneme_table,
                                    mg2p_dictionary_t* dictionary,
                                    mg2p_translator_t** out) {
    if (!lang || !config || !phoneme_table || !dictionary || !out) {
        return MG2P_ERR_INVALID_ARG;
    }

    ESP_LOGI(TAG, "Initializing translator for '%s'", lang);

    // Allocate translator (DRAM for fast access)
    mg2p_translator_t* tr = mg2p_calloc(1, sizeof(mg2p_translator_t), config);
    if (!tr) {
        ESP_LOGE(TAG, "Failed to allocate translator");
        return MG2P_ERR_NO_MEM;
    }

    tr->phoneme_table = phoneme_table;
    tr->dictionary = dictionary;
    tr->config = config;
    tr->locale = lang;
    tr->heap_used = sizeof(mg2p_translator_t);

    // Setup letter classification
    setup_letters(tr);

    // Default stress configuration (English-like)
    tr->stress_rule = 0; // STRESSPOSN_1L (German)  // STRESSPOSN_2R (penultimate stress)
    tr->stress_flags = 0;
    tr->dict_condition = 0;

    ESP_LOGI(TAG, "Translator initialized: %zu bytes", tr->heap_used);

    *out = tr;
    return MG2P_OK;
}

void mg2p_translator_deinit(mg2p_translator_t* translator) {
    if (!translator) {
        return;
    }

    ESP_LOGI(TAG, "Deinitializing translator");
    mg2p_free(translator);
}

size_t mg2p_translator_size(const mg2p_translator_t* translator) {
    return translator ? translator->heap_used : 0;
}

/* ========================================================================
 * Translation Pipeline (Dictionary-only for now)
 * ======================================================================== */

/**
 * @brief Simple word splitter (UTF-8 aware)
 */
static size_t split_words(const char* text, char words[][128], size_t max_words) {
    size_t word_count = 0;
    size_t word_len = 0;

    for (const char* p = text; *p && word_count < max_words; p++) {
        if (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') {
            // Whitespace - end current word
            if (word_len > 0) {
                words[word_count][word_len] = '\0';
                word_count++;
                word_len = 0;
            }
        } else {
            // Add to current word
            if (word_len < 127) {
                words[word_count][word_len++] = *p;
            }
        }
    }

    // Last word
    if (word_len > 0) {
        words[word_count][word_len] = '\0';
        word_count++;
    }

    return word_count;
}

mg2p_err_t mg2p_translator_phonemize(mg2p_translator_t* translator,
                                         const char* text,
                                         char* output,
                                         size_t out_size,
                                         const mg2p_options_t* options) {
    if (!translator || !text || !output || out_size == 0) {
        return MG2P_ERR_INVALID_ARG;
    }
    output[0] = '\0';

    // Stage 1: Text Normalization (expand numbers, abbreviations, symbols, strip punctuation)
    char* norm_text = mg2p_malloc(1024, translator->config);
    const char* text_to_split = text;
    if (norm_text) {
        if (mg2p_normalize_text(translator->locale, text, norm_text, 1024) == MG2P_OK) {
            text_to_split = norm_text;
        }
    }

    // Allocate word buffer on heap to avoid stack overflow
    // Max 32 words, 128 bytes each = 4KB (too much for stack!)
    char (*words)[128] = mg2p_malloc(32 * 128, translator->config);
    if (!words) {
        if (norm_text) mg2p_free(norm_text);
        return MG2P_ERR_NO_MEM;
    }

    size_t word_count = split_words(text_to_split, words, 32);
    if (norm_text) {
        mg2p_free(norm_text);
        norm_text = NULL;
    }

    if (word_count == 0) {
        output[0] = '\0';
        mg2p_free(words);
        return MG2P_OK;
    }

    // Allocate result buffer on heap
    char* result = mg2p_malloc(1024, translator->config);
    if (!result) {
        mg2p_free(words);
        return MG2P_ERR_NO_MEM;
    }
    memset(result, 0, 1024);
    size_t result_len = 0;

    for (size_t i = 0; i < word_count; i++) {
        char phonemes[256];

        uint32_t entry_flags = 0;
        mg2p_err_t err = MG2P_ERR_NOT_FOUND;
        // Try dictionary lookup unless rules_only is requested
        if (!options || !options->rules_only) {
            err = mg2p_dictionary_lookup(
                translator->dictionary,
                words[i],
                phonemes,
                sizeof(phonemes),
                &entry_flags
            );
            if (err != MG2P_OK && err != MG2P_ERR_NOT_FOUND) {
                ESP_LOGE(TAG, "Dictionary lookup failed for '%s': %d", words[i], err);
                output[0] = '\0';
                mg2p_free(result);
                mg2p_free(words);
                return err;
            }
        }

        if (err == MG2P_OK && phonemes[0] != '$') {
            // Found in dictionary
            MG2P_DEBUG("Dictionary hit: %s -> %s", words[i], phonemes);
        } else {
            // Not found - try rule matching with morphological splitting
            bool was_morphed = false;
            char morphed_word[128];
            if (mg2p_morph_split(translator->locale, words[i],
                                   morphed_word, sizeof(morphed_word))) {
                MG2P_DEBUG("Morphological split: %s -> %s", words[i], morphed_word);
                bool used_subdict = false;
                if (!options || !options->rules_only) {
                    /* Check whether any hyphen-split compound morpheme hits the exception dictionary
                     * (e.g. drei-und-vierzig -> vierzig = f'I6tsIC, Computer-test -> computer = kOmpj'u:t6). */
                    char split_copy[128];
                    strlcpy(split_copy, morphed_word, sizeof(split_copy));
                    char* parts[16];
                    size_t n_parts = 0;
                    char* save_p = split_copy;
                    while (save_p && *save_p && n_parts < 16) {
                        parts[n_parts++] = save_p;
                        char* hy = strchr(save_p, '-');
                        if (hy) {
                            *hy = '\0';
                            save_p = hy + 1;
                        } else {
                            break;
                        }
                    }
                    bool any_dict_hit = false;
                    for (size_t pi = 0; pi < n_parts; pi++) {
                        char part_low[128];
                        if (lowercase_german_word(parts[pi], part_low, sizeof(part_low))) {
                            if (strcmp(part_low, "er") == 0 || strcmp(part_low, "es") == 0 ||
                                strcmp(part_low, "der") == 0 || strcmp(part_low, "die") == 0 ||
                                strcmp(part_low, "das") == 0 || strcmp(part_low, "dem") == 0 ||
                                strcmp(part_low, "den") == 0 || strcmp(part_low, "des") == 0) {
                                continue;
                            }
                        }
                        char tmp_ph[128];
                        uint32_t tmp_fl = 0;
                        if (parts[pi][0] != '\0' &&
                            mg2p_dictionary_lookup(translator->dictionary, parts[pi],
                                                   tmp_ph, sizeof(tmp_ph), &tmp_fl) == MG2P_OK &&
                            tmp_fl == 0 && tmp_ph[0] != '$') {
                            any_dict_hit = true;
                            break;
                        }
                    }
                    if (any_dict_hit && n_parts >= 2) {
                        char assembled[256];
                        assembled[0] = '\0';
                        bool all_ok = true;
                        for (size_t pi = 0; pi < n_parts; pi++) {
                            char part_ph[128];
                            uint32_t part_fl = 0;
                            mg2p_err_t perr = mg2p_dictionary_lookup(
                                translator->dictionary, parts[pi], part_ph, sizeof(part_ph), &part_fl);
                            if (!(perr == MG2P_OK && part_fl == 0 && part_ph[0] != '$')) {
                                perr = mg2p_text_to_phonemes(
                                    translator->locale, parts[pi], part_ph, sizeof(part_ph));
                            }
                            if (perr != MG2P_OK || part_ph[0] == '$' || part_ph[0] == '\0') {
                                all_ok = false;
                                break;
                            }
                            if (pi > 0) {
                                strlcat(assembled, ",", sizeof(assembled));
                                unsigned char c0 = (unsigned char)parts[pi][0];
                                unsigned char c1 = (unsigned char)parts[pi][1];
                                bool vowel_onset =
                                    (c0 == 'a' || c0 == 'e' || c0 == 'i' || c0 == 'o' || c0 == 'u' ||
                                     c0 == 'A' || c0 == 'E' || c0 == 'I' || c0 == 'O' || c0 == 'U') ||
                                    (c0 == 0xC3 && (c1 == 0xA4 || c1 == 0xB6 || c1 == 0xBC ||
                                                    c1 == 0x84 || c1 == 0x96 || c1 == 0x9C));
                                if (vowel_onset && strncmp(part_ph, "_!", 2) != 0) {
                                    strlcat(assembled, "_!", sizeof(assembled));
                                }
                            }
                            strlcat(assembled, part_ph, sizeof(assembled));
                        }
                        if (all_ok && assembled[0] != '\0') {
                            strlcpy(phonemes, assembled, sizeof(phonemes));
                            err = MG2P_OK;
                            used_subdict = true;
                        }
                    }
                }
                if (!used_subdict) {
                    err = mg2p_text_to_phonemes(translator->locale, morphed_word, phonemes, sizeof(phonemes));
                }
                was_morphed = true;
            } else {
                err = mg2p_text_to_phonemes(translator->locale, words[i], phonemes, sizeof(phonemes));
            }

            if (err == MG2P_OK && phonemes[0] != '$') {
                MG2P_DEBUG("Rule match: %s -> %s", words[i], phonemes);

                // Downgrade subsequent primary stresses for compound words
                if (was_morphed) {
                    bool first_stress_found = false;
                    for (char* p = phonemes; *p; p++) {
                        if (*p == ',') {
                            /* Component boundary reached: first component owns primary stress
                             * (either explicit or default root-initial in mg2p_stress_apply). */
                            first_stress_found = true;
                        } else if (*p == '\'') {
                            if (!first_stress_found) {
                                first_stress_found = true;
                            } else {
                                *p = ','; // Downgrade to secondary stress
                            }
                        }
                    }
                }
            } else {
                if (err != MG2P_OK) {
                    ESP_LOGE(TAG, "Rule phonemization failed for '%s': %d",
                             words[i], err);
                    output[0] = '\0';
                    mg2p_free(result);
                    mg2p_free(words);
                    return err;
                }
                // Rule matching failed - fallback to copying input
                strlcpy(phonemes, words[i], sizeof(phonemes));

                MG2P_DEBUG("No match: %s (copied as-is)", words[i]);
            }
        }

        if (entry_flags == 1) {
            size_t len = strlen(phonemes);
            if (result_len + len + 2 < 1024) {
                if (result_len > 0) { strlcat(result, " ", 1024); result_len++; }
                strlcat(result, phonemes, 1024);
                result_len += len;
            }
            continue;
        }

        // Parse concatenated string ("h@loU" or rule match "fVk") and add spaces ("h @ l oU")
        // We do this for BOTH dictionary and rule matches so they can be rendered to IPA correctly
        const mg2p_phoneme_t* parsed_ph[sizeof(phonemes)];
        size_t num_parsed = 0;
        err = mg2p_parse_phoneme_string(
            translator->phoneme_table, phonemes, parsed_ph,
            sizeof(parsed_ph) / sizeof(parsed_ph[0]), &num_parsed);
        if (err != MG2P_OK) {
            ESP_LOGE(TAG, "Phoneme parsing failed for '%s': %d", words[i], err);
            output[0] = '\0';
            mg2p_free(result);
            mg2p_free(words);
            return err;
        }
        if (num_parsed > 0) {
            size_t ppos = 0;
            for (size_t p = 0; p < num_parsed; p++) {
                if (p > 0 && ppos < sizeof(phonemes) - 1) {
                    phonemes[ppos++] = ' ';
                }
                size_t mlen = strlen(parsed_ph[p]->mnemonic);
                if (ppos + mlen < sizeof(phonemes)) {
                    memcpy(phonemes + ppos, parsed_ph[p]->mnemonic, mlen);
                    ppos += mlen;
                }
            }
            phonemes[ppos] = '\0';
            MG2P_DEBUG("Parsed and spaced phonemes: %s", phonemes);
        }

        // Locale-aware stress assignment:
        // - German (de-DE) runs the full German prefix/stem stress engine (mg2p_stress_apply)
        // - Custom-stress locales (en-US, es-ES, fr-FR, it-IT, pt-BR, tr-TR) assign exact
        //   lexical stress inside their own rule engine; if a compact dictionary entry omits
        //   an explicit primary stress mark, attach primary stress to its first vowel nucleus.
        if (strlen(phonemes) > 0) {
            const mg2p_locale_desc_t* ldesc = mg2p_locale_find(translator->locale);
            if (!ldesc || !ldesc->custom_stress_engine) {
                err = mg2p_stress_apply(
                    translator->phoneme_table,
                    phonemes,
                    sizeof(phonemes)
                );
                if (err != MG2P_OK) {
                    ESP_LOGW(TAG, "Stress assignment failed for '%s': %d", words[i], err);
                }
            } else if (strchr(phonemes, '\'') == NULL) {
                /* Ensure single-syllable or unmarked dictionary entries get primary stress on first vowel */
                char rebuilt[256];
                size_t rpos = 0;
                bool inserted = false;
                const char* sp = phonemes;
                while (*sp) {
                    while (*sp == ' ') sp++;
                    if (!*sp) break;
                    const char* tok_start = sp;
                    while (*sp && *sp != ' ') sp++;
                    size_t tlen = (size_t)(sp - tok_start);
                    char tok[16];
                    if (tlen >= sizeof(tok)) tlen = sizeof(tok) - 1;
                    memcpy(tok, tok_start, tlen);
                    tok[tlen] = '\0';
                    const mg2p_phoneme_t* ph = mg2p_phoneme_lookup(translator->phoneme_table, tok);
                    if (rpos > 0 && rpos < sizeof(rebuilt) - 1) rebuilt[rpos++] = ' ';
                    if (!inserted && ph && ph->type == MG2P_PHONEME_VOWEL &&
                        !(ph->flags & MG2P_PHONEME_FLAG_UNSTRESSED)) {
                        if (rpos < sizeof(rebuilt) - 1) rebuilt[rpos++] = '\'';
                        inserted = true;
                    }
                    if (rpos + tlen < sizeof(rebuilt)) {
                        memcpy(rebuilt + rpos, tok, tlen);
                        rpos += tlen;
                    }
                }
                rebuilt[rpos] = '\0';
                strlcpy(phonemes, rebuilt, sizeof(phonemes));
            }
        }

        // Native phonological transformations (Auslautverhärtung, coda-r, -ig spirantization, ich/ach)
        // Post-lexical phonological rules apply to all words in accordance with universal German phonology
        if (strlen(phonemes) > 0) {
            err = mg2p_phonology_apply(translator->locale, phonemes, sizeof(phonemes));
            if (err != MG2P_OK) {
                ESP_LOGE(TAG, "Phonology application failed for '%s': %d", words[i], err);
                output[0] = '\0';
                mg2p_free(result);
                mg2p_free(words);
                return err;
            }
        }

        // Render phonemes to IPA or Kirshenbaum
        if (strlen(phonemes) > 0) {
            char rendered_phonemes[256];
            err = mg2p_render_phoneme_string(
                translator->phoneme_table,
                phonemes,
                rendered_phonemes,
                sizeof(rendered_phonemes),
                options->format,
                options->separator,
                options->tie
            );

            if (err != MG2P_OK) {
                ESP_LOGE(TAG, "Render failed for '%s': %d", words[i], err);
                output[0] = '\0';
                mg2p_free(result);
                mg2p_free(words);
                return err;
            }
            if (phonemes[0] != '$') {
                strlcpy(phonemes, rendered_phonemes, sizeof(phonemes));
            }
        }

        // Append to result
        if (result_len > 0 && result_len < 1024 - 1) {
            result[result_len++] = ' ';
        }

        size_t plen = strlen(phonemes);
        if (result_len + plen < 1024) {
            memcpy(result + result_len, phonemes, plen);
            result_len += plen;
        }
    }

    result[result_len] = '\0';

    // Copy to output buffer
    if (result_len >= out_size) {
        ESP_LOGW(TAG, "Output buffer too small: need %zu, have %zu",
                 result_len + 1, out_size);
        mg2p_free(result);
        mg2p_free(words);
        return MG2P_ERR_BUFFER_TOO_SMALL;
    }

    strlcpy(output, result, out_size);

    MG2P_DEBUG("Phonemized: '%s' -> '%s'", text, output);

    // Cleanup
    mg2p_free(result);
    mg2p_free(words);

    return MG2P_OK;
}
