/**
 * @file mg2p_cli.c
 * @brief Native C99 CLI & Scientific Evaluation Harness Binary for Multilingual G2P
 *
 * Subcommands:
 *   --locales
 *   --inspect --lang <bcp47> --text "<utf8>" [--rules-only]
 *   --batch --lang <bcp47> [--rules-only]
 *   --audit-dict --lang <bcp47> [--limit N]
 */

#include "mg2p.h"
#include "mg2p_internal.h"
#include "mg2p_locale.h"
#include "mg2p_normalize.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

static void print_json_str(const char* s) {
    putchar('"');
    if (s) {
        for (const unsigned char* p = (const unsigned char*)s; *p; p++) {
            unsigned char c = *p;
            if (c == '"') {
                fputs("\\\"", stdout);
            } else if (c == '\\') {
                fputs("\\\\", stdout);
            } else if (c == '\b') {
                fputs("\\b", stdout);
            } else if (c == '\f') {
                fputs("\\f", stdout);
            } else if (c == '\n') {
                fputs("\\n", stdout);
            } else if (c == '\r') {
                fputs("\\r", stdout);
            } else if (c == '\t') {
                fputs("\\t", stdout);
            } else if (c < 0x20) {
                printf("\\u%04x", (unsigned int)c);
            } else {
                putchar((int)c);
            }
        }
    }
    putchar('"');
}

static const char* boundary_name(uint8_t b) {
    switch (b) {
        case MG2P_BOUNDARY_SYLLABLE: return "syllable";
        case MG2P_BOUNDARY_MORPHEME: return "morpheme";
        case MG2P_BOUNDARY_WORD:     return "word";
        case MG2P_BOUNDARY_PAUSE:    return "pause";
        default:                       return "none";
    }
}

static const char* stress_name(uint8_t s) {
    switch (s) {
        case MG2P_STRESS_PRIMARY:   return "primary";
        case MG2P_STRESS_SECONDARY: return "secondary";
        default:                      return "none";
    }
}

static const char* phoneme_mnemonic_by_code(const mg2p_locale_desc_t* desc, uint8_t code) {
    if (!desc || !desc->phonemes) return "?";
    for (size_t i = 0; i < desc->num_phonemes; i++) {
        if (desc->phonemes[i].code == code) {
            return desc->phonemes[i].mnemonic;
        }
    }
    return "?";
}

static int cmd_locales(void) {
    size_t count = 0;
    const char** locales = mg2p_get_locales(&count);
    mg2p_config_t cfg = MG2P_CONFIG_DEFAULT();
    cfg.max_word_length = 2048;

    fputs("{\"version\":", stdout);
    print_json_str(mg2p_version());
    fputs(",\"locales\":[", stdout);

    for (size_t i = 0; i < count; i++) {
        const mg2p_locale_desc_t* desc = mg2p_locale_find(locales[i]);
        mg2p_handle_t h = NULL;
        size_t dict_count = 0;
        size_t heap_bytes = 0;
        if (mg2p_init(locales[i], &cfg, &h) == MG2P_OK) {
            const mg2p_dict_entry_t* entries = NULL;
            if (mg2p_get_dictionary(h, &entries, &dict_count) != MG2P_OK) {
                dict_count = desc ? desc->dict_count : 0;
            }
            heap_bytes = mg2p_get_heap_usage(h);
            mg2p_deinit(h);
        } else if (desc) {
            dict_count = desc->dict_count;
        }

        if (i > 0) putchar(',');
        fputs("{\"locale\":", stdout);
        print_json_str(locales[i]);
        fputs(",\"name\":", stdout);
        print_json_str(desc ? desc->name : locales[i]);
        printf(",\"phonemes\":%zu,\"dict_entries\":%zu,\"heap_bytes\":%zu,\"custom_stress\":%s,\"preserve_diacritics\":%s}",
               desc ? desc->num_phonemes : 0,
               dict_count,
               heap_bytes,
               (desc && desc->custom_stress_engine) ? "true" : "false",
               (desc && desc->preserve_diacritics) ? "true" : "false");
    }

    fputs("]}\n", stdout);
    return 0;
}

static bool word_in_dictionary(const mg2p_locale_desc_t* desc, mg2p_handle_t handle, const char* word) {
    if (!desc || !word || !*word) return false;
    const mg2p_dict_entry_t* entries = NULL;
    size_t count = 0;
    if (mg2p_get_dictionary(handle, &entries, &count) != MG2P_OK || !entries || count == 0) {
        return false;
    }

    /* Check via temporary mg2p_dictionary_t lookup semantics using exact binary search via mg2p_dictionary_init?
       Simpler: compare rules_only vs default or do lowercase compare via mg2p_dictionary_t!
       Actually let's initialize a lightweight dictionary lookup directly for exact source attribution. */
    mg2p_config_t cfg = MG2P_CONFIG_DEFAULT();
    mg2p_dictionary_t* dict = NULL;
    if (mg2p_dictionary_init(desc->locale, &cfg, &dict) != MG2P_OK) {
        return false;
    }
    char ph[128];
    uint32_t flags = 0;
    bool hit = (mg2p_dictionary_lookup(dict, word, ph, sizeof(ph), &flags) == MG2P_OK);
    mg2p_dictionary_deinit(dict);
    return hit;
}

static int cmd_inspect(const char* lang, const char* text, bool rules_only) {
    const mg2p_locale_desc_t* desc = mg2p_locale_find(lang);
    if (!desc) {
        fprintf(stderr, "Unknown locale: %s\n", lang);
        return 2;
    }

    mg2p_config_t cfg = MG2P_CONFIG_DEFAULT();
    cfg.max_word_length = 2048;
    mg2p_handle_t handle = NULL;
    mg2p_err_t err = mg2p_init(lang, &cfg, &handle);
    if (err != MG2P_OK) {
        fprintf(stderr, "Init failed (%d): %s\n", err, mg2p_err_str(err));
        return 3;
    }

    char normalized[2048] = {0};
    if (mg2p_normalize_text(lang, text, normalized, sizeof(normalized)) != MG2P_OK) {
        mg2p_strlcpy(normalized, text, sizeof(normalized));
    }

    char ipa_out[4096] = {0};
    char kirsh_out[4096] = {0};
    char rules_ipa[4096] = {0};

    mg2p_options_t opts = MG2P_OPTIONS_DEFAULT();
    opts.format = MG2P_FORMAT_IPA;
    opts.rules_only = rules_only;

    int64_t t0 = esp_timer_get_time();
    err = mg2p_phonemize_ex(handle, text, ipa_out, sizeof(ipa_out), &opts);
    int64_t t1 = esp_timer_get_time();
    int64_t latency_us = t1 - t0;

    if (err != MG2P_OK) {
        fprintf(stderr, "Phonemize failed (%d): %s\n", err, mg2p_err_str(err));
        mg2p_deinit(handle);
        return 4;
    }

    opts.format = MG2P_FORMAT_KIRSHENBAUM;
    opts.rules_only = rules_only;
    mg2p_phonemize_ex(handle, text, kirsh_out, sizeof(kirsh_out), &opts);

    opts.format = MG2P_FORMAT_IPA;
    opts.rules_only = true;
    mg2p_phonemize_ex(handle, text, rules_ipa, sizeof(rules_ipa), &opts);

    mg2p_segment_t seg_buf[512];
    mg2p_stream_t stream = {0};
    mg2p_err_t stream_err = mg2p_phonemize_stream(handle, text, seg_buf, 512, &stream);

    /* Open dictionary once for per-word source trace */
    mg2p_dictionary_t* dict = NULL;
    if (mg2p_dictionary_init(lang, &cfg, &dict) == MG2P_OK) {
        mg2p_dictionary_load_embedded(dict, lang);
    }

    fputs("{\"locale\":", stdout);
    print_json_str(lang);
    fputs(",\"language_name\":", stdout);
    print_json_str(desc->name);
    fputs(",\"input\":", stdout);
    print_json_str(text);
    fputs(",\"normalized\":", stdout);
    print_json_str(normalized);
    fputs(",\"rules_only\":", stdout);
    fputs(rules_only ? "true" : "false", stdout);
    fputs(",\"ipa\":", stdout);
    print_json_str(ipa_out);
    fputs(",\"kirshenbaum\":", stdout);
    print_json_str(kirsh_out);
    fputs(",\"rules_only_ipa\":", stdout);
    print_json_str(rules_ipa);
    printf(",\"latency_us\":%lld,\"heap_bytes\":%zu", (long long)latency_us, mg2p_get_heap_usage(handle));

    /* Per-word breakdown on normalized tokens */
    fputs(",\"words\":[", stdout);
    char norm_copy[2048];
    mg2p_strlcpy(norm_copy, normalized, sizeof(norm_copy));
    char* p = norm_copy;
    int word_idx = 0;
    while (*p) {
        while (*p && isspace((unsigned char)*p)) p++;
        if (!*p) break;
        char* start = p;
        while (*p && !isspace((unsigned char)*p)) p++;
        char saved = *p;
        *p = '\0';

        char w_ipa[512] = {0};
        char w_rules[512] = {0};
        char w_morph[256] = {0};
        char w_dict_ph[256] = {0};
        uint32_t w_flags = 0;

        bool dict_hit = (!rules_only && dict &&
                         mg2p_dictionary_lookup(dict, start, w_dict_ph, sizeof(w_dict_ph), &w_flags) == MG2P_OK);
        bool morph_split = mg2p_morph_split(lang, start, w_morph, sizeof(w_morph));

        mg2p_options_t wo = MG2P_OPTIONS_DEFAULT();
        wo.rules_only = rules_only;
        mg2p_phonemize_ex(handle, start, w_ipa, sizeof(w_ipa), &wo);
        wo.rules_only = true;
        mg2p_phonemize_ex(handle, start, w_rules, sizeof(w_rules), &wo);

        if (word_idx > 0) putchar(',');
        fputs("{\"token\":", stdout);
        print_json_str(start);
        fputs(",\"source\":", stdout);
        print_json_str(dict_hit ? "dictionary" : "rules");
        fputs(",\"morph_split\":", stdout);
        print_json_str(morph_split ? w_morph : "");
        fputs(",\"ipa\":", stdout);
        print_json_str(w_ipa);
        fputs(",\"rules_only_ipa\":", stdout);
        print_json_str(w_rules);
        putchar('}');
        word_idx++;

        *p = saved;
    }
    fputs("]", stdout);

    /* Structured Stage 6 segments */
    fputs(",\"segments\":[", stdout);
    if (stream_err == MG2P_OK && stream.segments) {
        for (uint16_t i = 0; i < stream.segment_count; i++) {
            const mg2p_segment_t* s = &stream.segments[i];
            const char* mnem = phoneme_mnemonic_by_code(desc, s->segment_id);
            const char* ipa_sym = (desc->ipa_lookup && strcmp(mnem, "?") != 0) ? desc->ipa_lookup(mnem) : NULL;
            if (i > 0) putchar(',');
            printf("{\"id\":%u,\"mnemonic\":", (unsigned int)s->segment_id);
            print_json_str(mnem);
            fputs(",\"ipa\":", stdout);
            print_json_str(ipa_sym ? ipa_sym : mnem);
            fputs(",\"stress\":", stdout);
            print_json_str(stress_name(s->stress));
            fputs(",\"boundary\":", stdout);
            print_json_str(boundary_name(s->boundary));
            printf(",\"length\":%u}", (unsigned int)s->length_modifier);
        }
    }
    fputs("]}\n", stdout);

    if (dict) mg2p_dictionary_deinit(dict);
    mg2p_deinit(handle);
    (void)word_in_dictionary;
    return 0;
}

static int cmd_batch(const char* lang, bool rules_only) {
    mg2p_config_t cfg = MG2P_CONFIG_DEFAULT();
    cfg.max_word_length = 2048;
    mg2p_handle_t handle = NULL;
    mg2p_err_t err = mg2p_init(lang, &cfg, &handle);
    if (err != MG2P_OK) {
        fprintf(stderr, "Init failed for %s (%d): %s\n", lang, err, mg2p_err_str(err));
        return 3;
    }

    mg2p_dictionary_t* dict = NULL;
    if (mg2p_dictionary_init(lang, &cfg, &dict) == MG2P_OK) {
        mg2p_dictionary_load_embedded(dict, lang);
    }

    mg2p_options_t opts = MG2P_OPTIONS_DEFAULT();
    opts.format = MG2P_FORMAT_IPA;
    opts.rules_only = rules_only;

    char line[1024];
    char out[2048];
    char dict_ph[256];
    uint32_t flags = 0;
    size_t total = 0;
    size_t dict_hits = 0;

    int64_t t0 = esp_timer_get_time();
    while (fgets(line, sizeof(line), stdin)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[--len] = '\0';
        }
        if (len == 0) {
            puts("\tR");
            continue;
        }
        /* Accept either bare word or first column of TSV */
        char* tab = strchr(line, '\t');
        if (tab) *tab = '\0';

        bool hit = (!rules_only && dict &&
                    mg2p_dictionary_lookup(dict, line, dict_ph, sizeof(dict_ph), &flags) == MG2P_OK);
        if (hit) dict_hits++;

        out[0] = '\0';
        err = mg2p_phonemize_ex(handle, line, out, sizeof(out), &opts);
        if (err != MG2P_OK) {
            fputs("ERR\tE\n", stdout);
        } else {
            fputs(out, stdout);
            putchar('\t');
            putchar(hit ? 'D' : 'R');
            putchar('\n');
        }
        total++;
    }
    int64_t t1 = esp_timer_get_time();
    double elapsed_s = (double)(t1 - t0) / 1000000.0;
    if (elapsed_s < 1e-6) elapsed_s = 1e-6;
    fprintf(stderr, "BATCH_STATS\tlocale=%s\twords=%zu\tdict_hits=%zu\telapsed_us=%lld\twps=%.1f\n",
            lang, total, dict_hits, (long long)(t1 - t0), (double)total / elapsed_s);

    if (dict) mg2p_dictionary_deinit(dict);
    mg2p_deinit(handle);
    return 0;
}

static int cmd_audit_dict(const char* lang, size_t limit) {
    const mg2p_locale_desc_t* desc = mg2p_locale_find(lang);
    if (!desc) {
        fprintf(stderr, "Unknown locale: %s\n", lang);
        return 2;
    }

    mg2p_config_t cfg = MG2P_CONFIG_DEFAULT();
    cfg.max_word_length = 2048;
    mg2p_handle_t handle = NULL;
    if (mg2p_init(lang, &cfg, &handle) != MG2P_OK) {
        fprintf(stderr, "Init failed for %s\n", lang);
        return 3;
    }

    const mg2p_dict_entry_t* entries = NULL;
    size_t count = 0;
    if (mg2p_get_dictionary(handle, &entries, &count) != MG2P_OK) {
        fprintf(stderr, "Failed to read dictionary for %s\n", lang);
        mg2p_deinit(handle);
        return 4;
    }

    size_t redundant = 0;
    size_t sampled = (limit > 0 && limit < count) ? limit : count;

    /* First pass: compute exact full redundancy count across entire dictionary */
    char dict_ipa[512];
    char rules_ipa[512];
    mg2p_options_t opt_dict = MG2P_OPTIONS_DEFAULT();
    opt_dict.rules_only = false;
    mg2p_options_t opt_rules = MG2P_OPTIONS_DEFAULT();
    opt_rules.rules_only = true;

    for (size_t i = 0; i < count; i++) {
        dict_ipa[0] = '\0';
        rules_ipa[0] = '\0';
        mg2p_phonemize_ex(handle, entries[i].word, dict_ipa, sizeof(dict_ipa), &opt_dict);
        mg2p_phonemize_ex(handle, entries[i].word, rules_ipa, sizeof(rules_ipa), &opt_rules);
        if (dict_ipa[0] && strcmp(dict_ipa, rules_ipa) == 0) {
            redundant++;
        }
    }

    fputs("{\"locale\":", stdout);
    print_json_str(lang);
    fputs(",\"language_name\":", stdout);
    print_json_str(desc->name);
    printf(",\"total_entries\":%zu,\"redundant_entries\":%zu,\"necessary_entries\":%zu,\"purity_pct\":%.2f,\"entries\":[",
           count,
           redundant,
           count - redundant,
           count > 0 ? (100.0 * (double)(count - redundant) / (double)count) : 100.0);

    size_t emitted = 0;
    /* Emit redundant entries first (up to half of sampled), then necessary entries */
    for (size_t i = 0; i < count && emitted < sampled; i++) {
        dict_ipa[0] = '\0';
        rules_ipa[0] = '\0';
        mg2p_phonemize_ex(handle, entries[i].word, dict_ipa, sizeof(dict_ipa), &opt_dict);
        mg2p_phonemize_ex(handle, entries[i].word, rules_ipa, sizeof(rules_ipa), &opt_rules);
        bool is_red = (dict_ipa[0] && strcmp(dict_ipa, rules_ipa) == 0);
        if (count > sampled && !is_red && emitted >= sampled / 2 && (sampled - emitted) < (redundant > 0 ? 1 : 0)) {
            continue;
        }
        if (emitted > 0) putchar(',');
        fputs("{\"word\":", stdout);
        print_json_str(entries[i].word);
        fputs(",\"dict_ipa\":", stdout);
        print_json_str(dict_ipa);
        fputs(",\"rules_ipa\":", stdout);
        print_json_str(rules_ipa);
        printf(",\"redundant\":%s}", is_red ? "true" : "false");
        emitted++;
    }

    fputs("]}\n", stdout);
    mg2p_deinit(handle);
    return 0;
}

int main(int argc, char** argv) {
    const char* mode = NULL;
    const char* lang = "de-DE";
    const char* text = "";
    bool rules_only = false;
    size_t limit = 150;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--locales") == 0) {
            mode = "locales";
        } else if (strcmp(argv[i], "--inspect") == 0) {
            mode = "inspect";
        } else if (strcmp(argv[i], "--batch") == 0) {
            mode = "batch";
        } else if (strcmp(argv[i], "--audit-dict") == 0) {
            mode = "audit";
        } else if (strcmp(argv[i], "--rules-only") == 0) {
            rules_only = true;
        } else if (strcmp(argv[i], "--lang") == 0 && i + 1 < argc) {
            lang = argv[++i];
        } else if (strcmp(argv[i], "--text") == 0 && i + 1 < argc) {
            text = argv[++i];
        } else if (strcmp(argv[i], "--limit") == 0 && i + 1 < argc) {
            limit = (size_t)strtoul(argv[++i], NULL, 10);
        }
    }

    if (!mode) {
        fprintf(stderr, "Usage: mg2p_cli [--locales | --inspect --lang <loc> --text <txt> [--rules-only] | --batch --lang <loc> [--rules-only] | --audit-dict --lang <loc> [--limit N]]\n");
        return 1;
    }

    if (strcmp(mode, "locales") == 0) return cmd_locales();
    if (strcmp(mode, "inspect") == 0) return cmd_inspect(lang, text, rules_only);
    if (strcmp(mode, "batch") == 0) return cmd_batch(lang, rules_only);
    if (strcmp(mode, "audit") == 0) return cmd_audit_dict(lang, limit);
    return 1;
}
