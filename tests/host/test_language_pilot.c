#include "mg2p.h"
#include "mg2p_internal.h"
#include "mg2p_normalize.h"
#include <stdio.h>
#include <string.h>

static int expect_phonemization(mg2p_handle_t handle, const char* word,
                                const char* expected) {
    char output[64];
    mg2p_err_t err = mg2p_phonemize(handle, word, output, sizeof(output), true);
    if (err != MG2P_OK || strcmp(output, expected) != 0) {
        fprintf(stderr, "%s: expected '%s', got '%s' (error %d)\n",
                word, expected, output, err);
        return 1;
    }
    return 0;
}

int main(void) {
    mg2p_config_t config = MG2P_CONFIG_DEFAULT();
    mg2p_handle_t de_DE = NULL;
    mg2p_handle_t en_US = NULL;
    char output[32];
    mg2p_err_t err;
    int failed = 0;

    if (!mg2p_locale_available("de-DE") || mg2p_locale_available("de") ||
        mg2p_locale_available("de_DE") ||
        mg2p_locale_available("de-DE-standard") ||
        !mg2p_locale_available("en-US") || mg2p_locale_available("en") ||
        mg2p_locale_available("en_US")) {
        fprintf(stderr, "Locale availability does not match the canonical BCP 47 identifiers\n");
        return 1;
    }
    size_t locale_count = 0;
    const char** locales = mg2p_get_locales(&locale_count);
    if (!locales || locale_count < 2 ||
        strcmp(locales[0], "de-DE") != 0 ||
        strcmp(locales[1], "en-US") != 0) {
        fprintf(stderr, "Locale enumeration does not return canonical BCP 47 identifiers\n");
        return 1;
    }
    mg2p_handle_t alias_german = NULL;
    if (mg2p_init("de", &config, &alias_german) != MG2P_ERR_INVALID_LANG ||
        mg2p_init("de_DE", &config, &alias_german) != MG2P_ERR_INVALID_LANG ||
        mg2p_init("de-DE-standard", &config, &alias_german) != MG2P_ERR_INVALID_LANG) {
        fprintf(stderr, "German aliases and underscore IDs should not be accepted as locales\n");
        mg2p_deinit(alias_german);
        return 1;
    }
    mg2p_handle_t ambiguous_english = NULL;
    if (mg2p_init("en", &config, &ambiguous_english) != MG2P_ERR_INVALID_LANG ||
        mg2p_init("en_US", &config, &ambiguous_english) != MG2P_ERR_INVALID_LANG) {
        fprintf(stderr, "English aliases and underscore IDs should not select the en-US pilot\n");
        mg2p_deinit(ambiguous_english);
        return 1;
    }

    char mutable_locale[] = "de-DE";
    if (mg2p_init(mutable_locale, &config, &de_DE) != MG2P_OK ||
        mg2p_init("en-US", &config, &en_US) != MG2P_OK) {
        fprintf(stderr, "Failed to initialize concurrent DE/EN pilot handles\n");
        mg2p_deinit(de_DE);
        mg2p_deinit(en_US);
        return 1;
    }
    memcpy(mutable_locale, "en-US", sizeof(mutable_locale));

    failed |= expect_phonemization(en_US, "bad", "bˈæd");
    failed |= expect_phonemization(en_US, "hello", "həlˈoʊ");
    failed |= expect_phonemization(en_US, "HELLO", "həlˈoʊ");
    failed |= expect_phonemization(en_US, "world", "wˈɜːld");
    failed |= expect_phonemization(en_US, "yes", "jˈɛs");
    err = mg2p_phonemize(de_DE, "bad", output, sizeof(output), true);
    if (err != MG2P_OK || strcmp(output, "bˈaːt") != 0) {
        fprintf(stderr, "German 'bad' should remain distinct from English: '%s' (error %d)\n",
                output, err);
        failed = 1;
    }

    err = mg2p_render(en_US, "a", output, sizeof(output), true);
    if (err != MG2P_OK || strcmp(output, "æ") != 0) {
        fprintf(stderr, "English renderer did not use its language map\n");
        failed = 1;
    }
    err = mg2p_render(de_DE, "a", output, sizeof(output), true);
    if (err != MG2P_OK || strcmp(output, "a") != 0) {
        fprintf(stderr, "German renderer changed while English handle was active\n");
        failed = 1;
    }
    err = mg2p_render(en_US, "A", output, sizeof(output), true);
    if (err != MG2P_ERR_NOT_FOUND || output[0] != '\0') {
        fprintf(stderr, "English renderer unexpectedly used a German-only mapping\n");
        failed = 1;
    }
    err = mg2p_render(en_US, "_^_ EN", output, sizeof(output), true);
    if (err != MG2P_ERR_NOT_SUPPORTED || output[0] != '\0') {
        fprintf(stderr, "English renderer did not reject an inline language switch\n");
        failed = 1;
    }
    /* Full rule-first en-US handles open-vocabulary unlisted words cleanly */
    err = mg2p_phonemize(en_US, "unlisted", output, sizeof(output), true);
    if (err != MG2P_OK || output[0] == '\0') {
        fprintf(stderr, "English rule-first engine failed on open-vocabulary word 'unlisted' (err %d)\n", err);
        failed = 1;
    }

    /* Test English text normalization */
    char en_norm[128];
    if (mg2p_normalize_text("en-US", "Dr. Smith", en_norm, sizeof(en_norm)) != MG2P_OK ||
        strcmp(en_norm, "Doctor Smith") != 0) {
        fprintf(stderr, "English normalization failed for 'Dr. Smith': got '%s'\n", en_norm);
        failed = 1;
    }
    if (mg2p_normalize_text("en-US", "42", en_norm, sizeof(en_norm)) != MG2P_OK ||
        strcmp(en_norm, "forty-two") != 0) {
        fprintf(stderr, "English number normalization failed for '42': got '%s'\n", en_norm);
        failed = 1;
    }

    mg2p_phoneme_table_t* de_table = NULL;
    mg2p_phoneme_table_t* en_US_table = NULL;
    if (mg2p_phoneme_table_init("de-DE", &config, &de_table) != MG2P_OK ||
        mg2p_phoneme_table_init("en-US", &config, &en_US_table) != MG2P_OK) {
        fprintf(stderr, "Failed to initialize locale-specific phoneme tables\n");
        failed = 1;
    } else if (!mg2p_phoneme_lookup(de_table, "pF") ||
               mg2p_phoneme_lookup(en_US_table, "pF") ||
               !mg2p_phoneme_lookup(en_US_table, "oU") ||
               mg2p_phoneme_lookup(de_table, "oU")) {
        fprintf(stderr, "English phoneme inventory reused German-only entries\n");
        failed = 1;
    }
    mg2p_phoneme_table_deinit(en_US_table);
    mg2p_phoneme_table_deinit(de_table);

    mg2p_deinit(en_US);
    mg2p_deinit(de_DE);

    for (size_t i = 0; i < 3; i++) {
        en_US = NULL;
        if (mg2p_init("en-US", &config, &en_US) != MG2P_OK) {
            fprintf(stderr, "English pilot reinitialization failed on iteration %zu\n", i);
            failed = 1;
            break;
        }
        failed |= expect_phonemization(en_US, "hello", "həlˈoʊ");
        mg2p_deinit(en_US);
    }
    return failed;
}
