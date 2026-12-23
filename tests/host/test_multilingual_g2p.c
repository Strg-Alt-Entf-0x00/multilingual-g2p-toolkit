#include "mg2p.h"
#include "mg2p_internal.h"
#include "mg2p_locale.h"
#include "mg2p_normalize.h"
#include <stdio.h>
#include <string.h>

static int check_dict_sorted(const char* locale) {
    mg2p_config_t cfg = MG2P_CONFIG_DEFAULT();
    mg2p_handle_t h = NULL;
    if (mg2p_init(locale, &cfg, &h) != MG2P_OK) {
        fprintf(stderr, "[%s] failed to init for dict sort check\n", locale);
        return 1;
    }
    const mg2p_dict_entry_t* entries = NULL;
    size_t count = 0;
    if (strcmp(locale, "de-DE") != 0 &&
        mg2p_get_dictionary(h, &entries, &count) == MG2P_OK && entries && count > 1) {
        for (size_t i = 1; i < count; i++) {
            if (strcmp(entries[i - 1].word, entries[i].word) >= 0) {
                fprintf(stderr, "[%s] DICTIONARY NOT SORTED at index %zu: '%s' >= '%s'\n",
                        locale, i, entries[i - 1].word, entries[i].word);
                mg2p_deinit(h);
                return 1;
            }
        }
    }
    mg2p_deinit(h);
    return 0;
}

static int check_phonemize_nonempty(const char* locale, const char* input, bool rules_only, const char* must_contain) {
    mg2p_config_t cfg = MG2P_CONFIG_DEFAULT();
    cfg.max_word_length = 512;
    mg2p_handle_t h = NULL;
    if (mg2p_init(locale, &cfg, &h) != MG2P_OK) {
        fprintf(stderr, "[%s] init failed\n", locale);
        return 1;
    }
    char out[512] = {0};
    mg2p_options_t opts = MG2P_OPTIONS_DEFAULT();
    opts.rules_only = rules_only;
    mg2p_err_t err = mg2p_phonemize_ex(h, input, out, sizeof(out), &opts);
    if (err != MG2P_OK || out[0] == '\0') {
        fprintf(stderr, "[%s] phonemize('%s', rules_only=%d) failed: err=%d out='%s'\n",
                locale, input, rules_only, err, out);
        mg2p_deinit(h);
        return 1;
    }
    if (must_contain && strstr(out, must_contain) == NULL) {
        fprintf(stderr, "[%s] phonemize('%s') expected substring '%s', got '%s'\n",
                locale, input, must_contain, out);
        mg2p_deinit(h);
        return 1;
    }

    /* Also verify Stage 6 structured phoneme stream produces >= 1 segment */
    mg2p_segment_t segs[128];
    mg2p_stream_t stream = {0};
    if (mg2p_phonemize_stream(h, input, segs, 128, &stream) != MG2P_OK || stream.segment_count == 0) {
        fprintf(stderr, "[%s] stream('%s') failed or returned 0 segments\n", locale, input);
        mg2p_deinit(h);
        return 1;
    }

    mg2p_deinit(h);
    return 0;
}

int main(void) {
    int failed = 0;

    size_t count = 0;
    const char** locales = mg2p_get_locales(&count);
    if (!locales || count != 7) {
        fprintf(stderr, "Expected 7 compiled locales, got %zu\n", count);
        return 1;
    }

    const char* expected_locales[7] = {
        "de-DE", "en-US", "es-ES", "fr-FR", "it-IT", "pt-BR", "tr-TR"
    };
    for (size_t i = 0; i < 7; i++) {
        if (!mg2p_locale_available(expected_locales[i])) {
            fprintf(stderr, "Missing expected locale: %s\n", expected_locales[i]);
            failed = 1;
        }
        failed |= check_dict_sorted(expected_locales[i]);
    }

    /* German (de-DE) */
    failed |= check_phonemize_nonempty("de-DE", "Guten Tag", false, "tˈaːk");
    failed |= check_phonemize_nonempty("de-DE", "Bahnhofstraße", true, "b");

    /* American English (en-US) - rule-first open vocabulary + sight words */
    failed |= check_phonemize_nonempty("en-US", "hello world", false, "həlˈoʊ");
    failed |= check_phonemize_nonempty("en-US", "information", true, "ʃ");
    failed |= check_phonemize_nonempty("en-US", "make", true, "eɪ");
    failed |= check_phonemize_nonempty("en-US", "knight", true, "aɪ");

    /* Castilian Spanish (es-ES) - RAE orthography + spirantization + stress */
    failed |= check_phonemize_nonempty("es-ES", "corazón", true, "θ");
    failed |= check_phonemize_nonempty("es-ES", "español", true, "ɲ");
    failed |= check_phonemize_nonempty("es-ES", "perro", true, "r");
    failed |= check_phonemize_nonempty("es-ES", "dedo", true, "ð");
    failed |= check_phonemize_nonempty("es-ES", "¡Hola mundo!", true, "ˈo");

    /* Metropolitan French (fr-FR) - nasalization + silent finals + ch/gn */
    failed |= check_phonemize_nonempty("fr-FR", "bonjour", true, "ʒ");
    failed |= check_phonemize_nonempty("fr-FR", "château", true, "ʃ");
    failed |= check_phonemize_nonempty("fr-FR", "montagne", true, "ɲ");

    /* Standard Italian (it-IT) - gemination + palatalization */
    failed |= check_phonemize_nonempty("it-IT", "cappuccino", true, "tʃ");
    failed |= check_phonemize_nonempty("it-IT", "famiglia", true, "ʎ");
    failed |= check_phonemize_nonempty("it-IT", "gnocchi", true, "ɲ");

    /* Brazilian Portuguese (pt-BR) - palatalization + nasal vowels + coda L */
    failed |= check_phonemize_nonempty("pt-BR", "coração", true, "s");
    failed |= check_phonemize_nonempty("pt-BR", "brasil", true, "w");
    failed |= check_phonemize_nonempty("pt-BR", "cidade", true, "dʒ");

    /* Standard Turkish (tr-TR) - dotted/dotless I + soft-g + sh/ch */
    failed |= check_phonemize_nonempty("tr-TR", "güneş", true, "ʃ");
    failed |= check_phonemize_nonempty("tr-TR", "çiçek", true, "tʃ");
    failed |= check_phonemize_nonempty("tr-TR", "dağ", true, "ː");

    /* Normalization checks across locales */
    char norm[256] = {0};
    if (mg2p_normalize_text("es-ES", "Sr. 25", norm, sizeof(norm)) != MG2P_OK ||
        strstr(norm, "señor") == NULL || strstr(norm, "veinticinco") == NULL) {
        fprintf(stderr, "[es-ES] normalization unexpected: '%s'\n", norm);
        failed = 1;
    }

    return failed;
}
