#include "mg2p.h"
#include "mg2p_normalize.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TEST_ASSERT(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL: %s at %s:%d\n", #cond, __FILE__, __LINE__); \
        exit(1); \
    } \
} while(0)

#define TEST_STREQ(actual, expected) do { \
    if (strcmp((actual), (expected)) != 0) { \
        fprintf(stderr, "FAIL at %s:%d:\n  actual  : '%s'\n  expected: '%s'\n", __FILE__, __LINE__, (actual), (expected)); \
        exit(1); \
    } \
} while(0)

static void test_number_to_words(void) {
    char buf[128];

    TEST_ASSERT(mg2p_number_to_german_words(0, buf, sizeof(buf)) == MG2P_OK);
    TEST_ASSERT(strcmp(buf, "null") == 0);

    TEST_ASSERT(mg2p_number_to_german_words(1, buf, sizeof(buf)) == MG2P_OK);
    TEST_ASSERT(strcmp(buf, "eins") == 0);

    TEST_ASSERT(mg2p_number_to_german_words(12, buf, sizeof(buf)) == MG2P_OK);
    TEST_ASSERT(strcmp(buf, "zwölf") == 0);

    TEST_ASSERT(mg2p_number_to_german_words(21, buf, sizeof(buf)) == MG2P_OK);
    TEST_ASSERT(strcmp(buf, "einundzwanzig") == 0);

    TEST_ASSERT(mg2p_number_to_german_words(100, buf, sizeof(buf)) == MG2P_OK);
    TEST_ASSERT(strcmp(buf, "einhundert") == 0);

    TEST_ASSERT(mg2p_number_to_german_words(105, buf, sizeof(buf)) == MG2P_OK);
    TEST_ASSERT(strcmp(buf, "einhundertfünf") == 0);

    TEST_ASSERT(mg2p_number_to_german_words(999, buf, sizeof(buf)) == MG2P_OK);
    TEST_ASSERT(strcmp(buf, "neunhundertneunundneunzig") == 0);

    TEST_ASSERT(mg2p_number_to_german_words(1000, buf, sizeof(buf)) == MG2P_OK);
    TEST_ASSERT(strcmp(buf, "eintausend") == 0);

    TEST_ASSERT(mg2p_number_to_german_words(1001, buf, sizeof(buf)) == MG2P_OK);
    TEST_ASSERT(strcmp(buf, "eintausendeins") == 0);

    TEST_ASSERT(mg2p_number_to_german_words(1999, buf, sizeof(buf)) == MG2P_OK);
    TEST_ASSERT(strcmp(buf, "eintausendneunhundertneunundneunzig") == 0);

    TEST_ASSERT(mg2p_number_to_german_words(42000, buf, sizeof(buf)) == MG2P_OK);
    TEST_ASSERT(strcmp(buf, "zweiundvierzigtausend") == 0);

    printf("[PASS] test_number_to_words\n");
}

static void test_text_normalization(void) {
    char out[384];

    TEST_ASSERT(mg2p_normalize_text("de-DE", "z. B.", out, sizeof(out)) == MG2P_OK);
    TEST_ASSERT(strcmp(out, "zum Beispiel") == 0);

    TEST_ASSERT(mg2p_normalize_text("de-DE", "ggf. z. T.", out, sizeof(out)) == MG2P_OK);
    TEST_ASSERT(strcmp(out, "gegebenenfalls zum Teil") == 0);

    TEST_ASSERT(mg2p_normalize_text("de-DE", "Dr. Müller", out, sizeof(out)) == MG2P_OK);
    TEST_ASSERT(strcmp(out, "Doktor Müller") == 0);

    TEST_ASSERT(mg2p_normalize_text("de-DE", "42 €", out, sizeof(out)) == MG2P_OK);
    TEST_ASSERT(strcmp(out, "zweiundvierzig Euro") == 0);

    TEST_ASSERT(mg2p_normalize_text("de-DE", "50%", out, sizeof(out)) == MG2P_OK);
    TEST_ASSERT(strcmp(out, "fünfzig Prozent") == 0);

    TEST_ASSERT(mg2p_normalize_text("de-DE", "08/15", out, sizeof(out)) == MG2P_OK);
    TEST_ASSERT(strcmp(out, "nullachtfünfzehn") == 0);

    TEST_ASSERT(mg2p_normalize_text("de-DE", "\"Hallo!\"", out, sizeof(out)) == MG2P_OK);
    TEST_ASSERT(strcmp(out, "Hallo") == 0);

    TEST_ASSERT(mg2p_normalize_text("de-DE", "Im Jahr 1820", out, sizeof(out)) == MG2P_OK);
    TEST_ASSERT(strcmp(out, "Im Jahr achtzehnhundertzwanzig") == 0);

    TEST_ASSERT(mg2p_normalize_text("de-DE", "seit 1984", out, sizeof(out)) == MG2P_OK);
    TEST_ASSERT(strcmp(out, "seit neunzehnhundertvierundachtzig") == 0);

    TEST_ASSERT(mg2p_normalize_text("de-DE", "1800 Euro", out, sizeof(out)) == MG2P_OK);
    TEST_ASSERT(strcmp(out, "eintausendachthundert Euro") == 0);

    /* German Ordinals & Declension + IT Units */
    TEST_ASSERT(mg2p_normalize_text("de-DE", "der 24. und am 24. Dezember", out, sizeof(out)) == MG2P_OK);
    TEST_ASSERT(strcmp(out, "der vierundzwanzigste und am vierundzwanzigsten Dezember") == 0);

    TEST_ASSERT(mg2p_normalize_text("de-DE", "wann man „der 24.“ und wann „am 24.“ schreibt", out, sizeof(out)) == MG2P_OK);
    TEST_ASSERT(strcmp(out, "wann man der vierundzwanzigste und wann am vierundzwanzigsten schreibt") == 0);

    TEST_ASSERT(mg2p_normalize_text("de-DE", "im 21. Jahrhundert und in der 1. Reihe", out, sizeof(out)) == MG2P_OK);
    TEST_ASSERT(strcmp(out, "im einundzwanzigsten Jahrhundert und in der ersten Reihe") == 0);

    TEST_ASSERT(mg2p_normalize_text("de-DE", "am 3. und 7. sowie 8. Tag", out, sizeof(out)) == MG2P_OK);
    TEST_STREQ(out, "am dritten und siebten sowie achten Tag");

    TEST_ASSERT(mg2p_normalize_text("de-DE", "(24.)", out, sizeof(out)) == MG2P_OK);
    TEST_ASSERT(strcmp(out, "vierundzwanzigste") == 0);

    TEST_ASSERT(mg2p_normalize_text("de-DE", "Es waren 24.", out, sizeof(out)) == MG2P_OK);
    TEST_ASSERT(strcmp(out, "Es waren vierundzwanzig") == 0);

    TEST_ASSERT(mg2p_normalize_text("de-DE", "15 MB und 1 MB bei 24kHz in 1 ms", out, sizeof(out)) == MG2P_OK);
    TEST_ASSERT(strcmp(out, "fünfzehn Megabyte und ein Megabyte bei vierundzwanzig Kilohertz in eine Millisekunde") == 0);

    TEST_ASSERT(mg2p_normalize_text("de-DE", "• Ordinalzahlen -te oder -ste", out, sizeof(out)) == MG2P_OK);
    TEST_ASSERT(strcmp(out, "Ordinalzahlen te oder ste") == 0);

    /* Multilingual Ordinals & Units */
    TEST_ASSERT(mg2p_normalize_text("en-US", "On the 24th with 15 MB and 1st place at 3.14 GHz", out, sizeof(out)) == MG2P_OK);
    TEST_ASSERT(strcmp(out, "On the twenty-fourth with fifteen megabytes and first place at three point one four gigahertz") == 0);

    TEST_ASSERT(mg2p_normalize_text("fr-FR", "Le 1er mai et le 24e jour avec 15 Mo", out, sizeof(out)) == MG2P_OK);
    TEST_ASSERT(strcmp(out, "Le premier mai et le vingt quatrième jour avec quinze mégaoctets") == 0);

    TEST_ASSERT(mg2p_normalize_text("es-ES", "El 1er lugar y 3.º con 15 MB", out, sizeof(out)) == MG2P_OK);
    TEST_ASSERT(strcmp(out, "El primer lugar y tercero con quince megabytes") == 0);

    TEST_ASSERT(mg2p_normalize_text("it-IT", "Il 1º posto e 24º giorno con 15 MB", out, sizeof(out)) == MG2P_OK);
    TEST_ASSERT(strcmp(out, "Il primo posto e ventiquattresimo giorno con quindici megabyte") == 0);

    TEST_ASSERT(mg2p_normalize_text("pt-BR", "O 1º lugar com 15 MB", out, sizeof(out)) == MG2P_OK);
    TEST_ASSERT(strcmp(out, "O primeiro lugar com quinze megabytes") == 0);

    TEST_ASSERT(mg2p_normalize_text("tr-TR", "24. sokak ve 15 MB", out, sizeof(out)) == MG2P_OK);
    TEST_ASSERT(strcmp(out, "yirmi dördüncü sokak ve on beş megabayt") == 0);

    printf("[PASS] test_text_normalization\n");
}

static void test_e2e_phonemization_with_normalization(void) {
    mg2p_handle_t handle = NULL;
    mg2p_config_t config = MG2P_CONFIG_DEFAULT();
    config.use_psram = false;

    TEST_ASSERT(mg2p_init("de-DE", &config, &handle) == MG2P_OK);

    char ipa[256];
    TEST_ASSERT(mg2p_phonemize(handle, "42", ipa, sizeof(ipa), true) == MG2P_OK);
    TEST_ASSERT(strlen(ipa) > 0);
    printf("Phonemized '42': %s\n", ipa);

    TEST_ASSERT(mg2p_phonemize(handle, "Dr.", ipa, sizeof(ipa), true) == MG2P_OK);
    TEST_ASSERT(strlen(ipa) > 0);
    printf("Phonemized 'Dr.': %s\n", ipa);

    TEST_ASSERT(mg2p_phonemize(handle, "15 MB am 24. Dezember", ipa, sizeof(ipa), true) == MG2P_OK);
    TEST_ASSERT(strlen(ipa) > 0);
    printf("Phonemized '15 MB am 24. Dezember': %s\n", ipa);

    mg2p_deinit(handle);
    printf("[PASS] test_e2e_phonemization_with_normalization\n");
}

int main(void) {
    test_number_to_words();
    test_text_normalization();
    test_e2e_phonemization_with_normalization();
    printf("ALL NORMALIZATION TESTS PASSED\n");
    return 0;
}
