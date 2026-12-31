/**
 * @file mg2p_normalize.c
 * @brief Stage 1: Text Normalization Engine implementation
 *
 * Language-independent normalization pipeline:
 * - Locale dispatch via mg2p_normalize_get_ops()
 * - Abbreviation & technical unit expansion (spaced and digit-attached)
 * - Context-sensitive ordinal & cardinal number-to-words expansion (7 locales)
 * - Decimal & historical year expansion
 * - Currency/symbol expansion
 * - Punctuation isolation and UTF-8 sanitization
 */

#include "mg2p_normalize.h"
#include "mg2p_internal.h"
#include "mg2p_locale.h"
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <stdbool.h>

const mg2p_normalize_ops_t* mg2p_normalize_get_ops(const char *locale) {
    if (!locale) return NULL;
    const mg2p_locale_desc_t* desc = mg2p_locale_find(locale);
    if (desc && desc->normalize_ops) {
        return desc->normalize_ops;
    }
    /* Short-code convenience lookup for direct mg2p_normalize_get_ops callers */
    if (strcmp(locale, "de") == 0) {
        desc = mg2p_locale_find("de-DE");
        return desc ? desc->normalize_ops : NULL;
    }
    if (strcmp(locale, "en") == 0) {
        desc = mg2p_locale_find("en-US");
        return desc ? desc->normalize_ops : NULL;
    }
    if (strcmp(locale, "es") == 0) {
        desc = mg2p_locale_find("es-ES");
        return desc ? desc->normalize_ops : NULL;
    }
    if (strcmp(locale, "fr") == 0) {
        desc = mg2p_locale_find("fr-FR");
        return desc ? desc->normalize_ops : NULL;
    }
    if (strcmp(locale, "it") == 0) {
        desc = mg2p_locale_find("it-IT");
        return desc ? desc->normalize_ops : NULL;
    }
    if (strcmp(locale, "pt") == 0) {
        desc = mg2p_locale_find("pt-BR");
        return desc ? desc->normalize_ops : NULL;
    }
    if (strcmp(locale, "tr") == 0) {
        desc = mg2p_locale_find("tr-TR");
        return desc ? desc->normalize_ops : NULL;
    }
    return NULL;
}

static bool is_word_punct(char c) {
    return (c == '.' || c == ',' || c == '!' || c == '?' ||
            c == ':' || c == ';' || c == '"' || c == '\'' ||
            c == '(' || c == ')' || c == '[' || c == ']' ||
            c == '{' || c == '}');
}

static bool is_boundary_after(const char *s) {
    if (!s || *s == '\0') return true;
    if (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r' || is_word_punct(*s)) return true;
    if ((unsigned char)s[0] == 0xC2 && ((unsigned char)s[1] == 0xAB || (unsigned char)s[1] == 0xBB)) return true;
    if ((unsigned char)s[0] == 0xE2 && (unsigned char)s[1] == 0x80) return true;
    return false;
}

static bool is_locale_prefix(const char *locale, const char *lang2) {
    return locale && lang2 &&
           tolower((unsigned char)locale[0]) == lang2[0] &&
           tolower((unsigned char)locale[1]) == lang2[1] &&
           (locale[2] == '\0' || locale[2] == '-' || locale[2] == '_');
}

static void extract_last_two_words(const char *out_so_far, size_t out_pos,
                                   char *w1, size_t w1_sz,
                                   char *w2, size_t w2_sz) {
    w1[0] = '\0';
    w2[0] = '\0';
    size_t end2 = out_pos;
    while (end2 > 0 && out_so_far[end2 - 1] == ' ') end2--;
    size_t start2 = end2;
    while (start2 > 0 && out_so_far[start2 - 1] != ' ') start2--;
    if (end2 > start2) {
        size_t len2 = end2 - start2;
        if (len2 >= w2_sz) len2 = w2_sz - 1;
        memcpy(w2, out_so_far + start2, len2);
        w2[len2] = '\0';
    }
    size_t end1 = start2;
    while (end1 > 0 && out_so_far[end1 - 1] == ' ') end1--;
    size_t start1 = end1;
    while (start1 > 0 && out_so_far[start1 - 1] != ' ') start1--;
    if (end1 > start1) {
        size_t len1 = end1 - start1;
        if (len1 >= w1_sz) len1 = w1_sz - 1;
        memcpy(w1, out_so_far + start1, len1);
        w1[len1] = '\0';
    }
}

static void extract_next_word(const char *p, char *nw, size_t nw_sz) {
    nw[0] = '\0';
    while (*p == ' ' || *p == '\t') p++;
    size_t k = 0;
    while (p[k] && p[k] != ' ' && p[k] != '\t' && p[k] != '\n' && p[k] != '\r' && !is_word_punct(p[k])) {
        if ((unsigned char)p[k] == 0xE2 && (unsigned char)p[k + 1] == 0x80) break;
        if (k + 1 < nw_sz) nw[k] = p[k];
        k++;
    }
    if (k < nw_sz) nw[k] = '\0';
    else if (nw_sz > 0) nw[nw_sz - 1] = '\0';
}

static bool match_any_ci(const char *word, const char * const *list, size_t count) {
    if (!word || !word[0]) return false;
    size_t wlen = strlen(word);
    for (size_t i = 0; i < count; i++) {
        if (strlen(list[i]) == wlen && mg2p_strncasecmp(word, list[i], wlen) == 0) {
            return true;
        }
    }
    return false;
}

static bool is_german_year_context(const char *out_so_far, size_t out_pos, const char *after_num) {
    const char *q = after_num;
    while (*q == ' ' || *q == '\t') q++;
    if (*q == '%' || ((unsigned char)q[0] == 0xE2 && (unsigned char)q[1] == 0x82 && (unsigned char)q[2] == 0xAC)) {
        return false;
    }
    static const char* const NON_YEAR_FOLLOWERS[] = {
        "Euro", "Dollar", "Cent", "Prozent", "Grad", "Meter", "Kilometer", "Zentimeter",
        "Millimeter", "Gramm", "Kilogramm", "Tonnen", "Liter", "Watt", "Volt", "Hertz",
        "Kilohertz", "Megahertz", "Gigahertz", "Byte", "Kilobyte", "Megabyte", "Gigabyte",
        "Terabyte", "Bit", "MB", "GB", "KB", "TB", "Hz", "kHz", "MHz", "GHz", "ms", "dB",
        "Uhr", "Stück", "Seiten", "Mann", "Leute", "Menschen", "Personen", "Gäste",
        "Teilnehmer", "Einwohner"
    };
    for (size_t k = 0; k < sizeof(NON_YEAR_FOLLOWERS) / sizeof(NON_YEAR_FOLLOWERS[0]); k++) {
        size_t ulen = strlen(NON_YEAR_FOLLOWERS[k]);
        if (mg2p_strncasecmp(q, NON_YEAR_FOLLOWERS[k], ulen) == 0 &&
            is_boundary_after(q + ulen)) {
            return false;
        }
    }
    char w1[48], w2[48];
    extract_last_two_words(out_so_far, out_pos, w1, sizeof(w1), w2, sizeof(w2));
    static const char* const YEAR_CUES[] = {
        "Jahr", "Jahre", "Jahren", "Jahres", "seit", "ab", "um", "von", "bis", "anno",
        "geboren", "gestorben", "erbaut", "gegründet", "erschienen", "entdeckt",
        "Januar", "Februar", "März", "April", "Mai", "Juni", "Juli", "August",
        "September", "Oktober", "November", "Dezember", "Frühjahr", "Sommer", "Herbst", "Winter"
    };
    return match_any_ci(w2, YEAR_CUES, sizeof(YEAR_CUES) / sizeof(YEAR_CUES[0]));
}

static bool format_german_historical_year(int year, const mg2p_normalize_ops_t *ops, char *buf, size_t buf_size) {
    if (year < 1100 || year > 1999 || !ops || !ops->number_to_words) return false;
    int century = year / 100;
    int rem = year % 100;
    char cent_w[64] = {0};
    char rem_w[64] = {0};
    if (ops->number_to_words(century, cent_w, sizeof(cent_w)) != MG2P_OK) return false;
    if (rem == 0) {
        snprintf(buf, buf_size, "%shundert", cent_w);
        return true;
    }
    if (ops->number_to_words(rem, rem_w, sizeof(rem_w)) != MG2P_OK) return false;
    snprintf(buf, buf_size, "%shundert%s", cent_w, rem_w);
    return true;
}

/* ========================================================================
 * German Ordinal Formation & Context-Sensitive Declension (1. .. 999.)
 * ======================================================================== */

static bool format_german_ordinal_stem(int n, const mg2p_normalize_ops_t *ops, char *out, size_t out_size) {
    if (n <= 0 || n > 999 || !ops || !ops->number_to_words) return false;
    static const char* const IRREG_1_19[] = {
        "", "erst", "zweit", "dritt", "viert", "fünft", "sechst", "siebt", "acht", "neunt",
        "zehnt", "elft", "zwölft", "dreizehnt", "vierzehnt", "fünfzehnt",
        "sechzehnt", "siebzehnt", "achtzehnt", "neunzehnt"
    };
    if (n < 20) {
        return strlcpy(out, IRREG_1_19[n], out_size) < out_size;
    }
    int rem100 = n % 100;
    if (rem100 > 0 && rem100 < 20) {
        char base_h[96] = {0};
        if (ops->number_to_words(n - rem100, base_h, sizeof(base_h)) != MG2P_OK) return false;
        int written = snprintf(out, out_size, "%s%s", base_h, IRREG_1_19[rem100]);
        return written > 0 && (size_t)written < out_size;
    }
    char card[96] = {0};
    if (ops->number_to_words(n, card, sizeof(card)) != MG2P_OK) return false;
    int written = snprintf(out, out_size, "%sst", card);
    return written > 0 && (size_t)written < out_size;
}

static const char* detect_german_ordinal_suffix(const char *out_so_far, size_t out_pos,
                                                const char *after_dot, bool had_open_paren) {
    char w1[48], w2[48], nw[48];
    extract_last_two_words(out_so_far, out_pos, w1, sizeof(w1), w2, sizeof(w2));
    extract_next_word(after_dot, nw, sizeof(nw));

    static const char* const EN_TRIGGERS[] = {
        "am", "im", "vom", "zum", "beim", "vorm", "unterm", "überm",
        "dem", "den", "des",
        "einem", "einen", "eines", "keinem", "keinen", "keines",
        "meinem", "meinen", "meines", "deinem", "deinen", "deines",
        "seinem", "seinen", "seines", "ihrem", "ihren", "ihres",
        "unserem", "unseren", "unseres", "eurem", "euren", "eures",
        "diesem", "diesen", "dieses", "jedem", "jeden", "jedes",
        "welchem", "welchen", "welches"
    };
    static const char* const DAT_GEN_PREPS[] = {
        "in", "an", "auf", "aus", "bei", "mit", "nach", "seit", "von", "vor",
        "zu", "während", "wegen", "trotz", "unter", "über", "hinter", "neben", "zwischen"
    };
    static const char* const WEAK_E_TRIGGERS[] = {
        "der", "die", "das", "diese", "jede", "welche",
        "eine", "keine", "meine", "deine", "seine", "ihre", "unsere", "eure"
    };
    static const char* const STRONG_NOM_TRIGGERS[] = {
        "ein", "kein", "mein", "dein", "sein", "ihr", "unser", "euer"
    };
    static const char* const MONTHS[] = {
        "Januar", "Jänner", "Februar", "März", "April", "Mai", "Juni",
        "Juli", "August", "September", "Oktober", "November", "Dezember"
    };
    static const char* const MASC_NOUNS[] = {
        "Platz", "Rang", "Stock", "Preis", "Teil", "Band", "Abschnitt", "Schritt",
        "Versuch", "Tag", "Weltkrieg", "Akt", "Satz", "Fall", "Gang", "Grad", "Offizier"
    };
    static const char* const FEM_NOUNS[] = {
        "Liga", "Reihe", "Runde", "Stufe", "Klasse", "Wahl", "Hälfte",
        "Woche", "Etage", "Stimme", "Person", "Gruppe", "Gelegenheit"
    };
    static const char* const NEUT_NOUNS[] = {
        "Jahrhundert", "Jahrtausend", "Kapitel", "Quartal", "Semester",
        "Obergeschoss", "OG", "Mal", "Buch", "Spiel", "Drittel", "Viertel", "Tor", "Jahr"
    };

    if (match_any_ci(w2, EN_TRIGGERS, sizeof(EN_TRIGGERS) / sizeof(EN_TRIGGERS[0]))) {
        return "en";
    }
    if ((mg2p_strncasecmp(w2, "ab", 3) == 0 || mg2p_strncasecmp(w2, "seit", 5) == 0 ||
         mg2p_strncasecmp(w2, "bis", 4) == 0) &&
        match_any_ci(nw, MONTHS, sizeof(MONTHS) / sizeof(MONTHS[0]))) {
        return "en";
    }
    if (mg2p_strncasecmp(w2, "der", 4) == 0 &&
        match_any_ci(w1, DAT_GEN_PREPS, sizeof(DAT_GEN_PREPS) / sizeof(DAT_GEN_PREPS[0]))) {
        return "en";
    }
    if (match_any_ci(w2, WEAK_E_TRIGGERS, sizeof(WEAK_E_TRIGGERS) / sizeof(WEAK_E_TRIGGERS[0]))) {
        return "e";
    }
    if (match_any_ci(w2, STRONG_NOM_TRIGGERS, sizeof(STRONG_NOM_TRIGGERS) / sizeof(STRONG_NOM_TRIGGERS[0]))) {
        if (match_any_ci(nw, NEUT_NOUNS, sizeof(NEUT_NOUNS) / sizeof(NEUT_NOUNS[0]))) return "es";
        return "er";
    }
    /* Coordinated ordinals ("am 3. und 7. sowie 8. Tag", "der 1. oder 2. Platz") inherit w1's ordinal case suffix! */
    static const char* const COORD_CONJS[] = {"und", "oder", "sowie", "bis", "beziehungsweise"};
    if (match_any_ci(w2, COORD_CONJS, sizeof(COORD_CONJS) / sizeof(COORD_CONJS[0]))) {
        size_t l1 = strlen(w1);
        if (l1 >= 4 && strcmp(w1 + l1 - 3, "ten") == 0) return "en";
        if (l1 >= 4 && strcmp(w1 + l1 - 3, "ter") == 0) return "er";
        if (l1 >= 4 && strcmp(w1 + l1 - 3, "tes") == 0) return "es";
        if (l1 >= 3 && strcmp(w1 + l1 - 2, "te") == 0)  return "e";
    }
    if (had_open_paren && *after_dot == ')') {
        return "e";
    }
    if (match_any_ci(nw, MONTHS, sizeof(MONTHS) / sizeof(MONTHS[0])) ||
        match_any_ci(nw, MASC_NOUNS, sizeof(MASC_NOUNS) / sizeof(MASC_NOUNS[0]))) {
        return "er";
    }
    if (match_any_ci(nw, FEM_NOUNS, sizeof(FEM_NOUNS) / sizeof(FEM_NOUNS[0]))) {
        return "e";
    }
    if (match_any_ci(nw, NEUT_NOUNS, sizeof(NEUT_NOUNS) / sizeof(NEUT_NOUNS[0]))) {
        return "es";
    }
    return NULL;
}

static bool is_german_ein_unit_follower(const char *p, bool *is_feminine_out, size_t *unit_consumed_out, const char **fem_override_out) {
    while (*p == ' ' || *p == '\t') p++;
    if (is_feminine_out) *is_feminine_out = false;
    if (unit_consumed_out) *unit_consumed_out = 0;
    if (fem_override_out) *fem_override_out = NULL;

    /* Feminine singular overrides ("1 ms" -> "eine Millisekunde", "1 Mio." -> "eine Million") */
    if (strncmp(p, "ms", 2) == 0 && is_boundary_after(p + 2)) {
        if (is_feminine_out) *is_feminine_out = true;
        if (unit_consumed_out) *unit_consumed_out = 2;
        if (fem_override_out) *fem_override_out = "Millisekunde";
        return true;
    }
    if (mg2p_strncasecmp(p, "Mio.", 4) == 0 && is_boundary_after(p + 4)) {
        if (is_feminine_out) *is_feminine_out = true;
        if (unit_consumed_out) *unit_consumed_out = 4;
        if (fem_override_out) *fem_override_out = "Million";
        return true;
    }
    if (mg2p_strncasecmp(p, "Mrd.", 4) == 0 && is_boundary_after(p + 4)) {
        if (is_feminine_out) *is_feminine_out = true;
        if (unit_consumed_out) *unit_consumed_out = 4;
        if (fem_override_out) *fem_override_out = "Milliarde";
        return true;
    }

    if (*p == '$' || *p == '%' ||
        ((unsigned char)p[0] == 0xE2 && (unsigned char)p[1] == 0x82 && (unsigned char)p[2] == 0xAC)) {
        return true;
    }
    static const char* const EIN_UNITS[] = {
        "Euro", "Dollar", "Prozent", "Bit", "Byte", "KB", "kB", "MB", "GB", "TB",
        "KiB", "MiB", "GiB", "Kilobyte", "Megabyte", "Gigabyte", "Terabyte",
        "Hz", "kHz", "MHz", "GHz", "Hertz", "Kilohertz", "Megahertz", "Gigahertz",
        "dB", "dBFS", "Dezibel", "km", "cm", "mm", "kg", "mg", "ml", "kW", "mV", "mA",
        "Meter", "Kilometer", "Zentimeter", "Millimeter", "Gramm", "Kilogramm", "Liter",
        "Volt", "Watt", "Kilowatt"
    };
    for (size_t i = 0; i < sizeof(EIN_UNITS) / sizeof(EIN_UNITS[0]); i++) {
        size_t ulen = strlen(EIN_UNITS[i]);
        if (strncmp(p, EIN_UNITS[i], ulen) == 0 && is_boundary_after(p + ulen)) {
            return true;
        }
    }
    return false;
}

/* ========================================================================
 * Multilingual Ordinal Helpers (en-US, es-ES, fr-FR, it-IT, pt-BR, tr-TR)
 * ======================================================================== */

static bool try_parse_english_ordinal(int64_t val, const char *p, const mg2p_normalize_ops_t *ops,
                                      char *out, size_t out_size, size_t *consumed_out) {
    if (val <= 0 || val > 999 || !ops || !ops->number_to_words) return false;
    if (!((mg2p_strncasecmp(p, "st", 2) == 0 || mg2p_strncasecmp(p, "nd", 2) == 0 ||
           mg2p_strncasecmp(p, "rd", 2) == 0 || mg2p_strncasecmp(p, "th", 2) == 0) &&
          is_boundary_after(p + 2))) {
        return false;
    }
    static const char* const EN_ORD_1_19[] = {
        "", "first", "second", "third", "fourth", "fifth", "sixth", "seventh", "eighth", "ninth",
        "tenth", "eleventh", "twelfth", "thirteenth", "fourteenth", "fifteenth",
        "sixteenth", "seventeenth", "eighteenth", "nineteenth"
    };
    static const char* const EN_ORD_TENS[] = {
        "", "", "twentieth", "thirtieth", "fortieth", "fiftieth",
        "sixtieth", "seventieth", "eightieth", "ninetieth"
    };
    static const char* const EN_CARD_TENS[] = {
        "", "", "twenty", "thirty", "forty", "fifty", "sixty", "seventy", "eighty", "ninety"
    };

    out[0] = '\0';
    int n = (int)val;
    int h = n / 100;
    int rem = n % 100;
    if (h > 0) {
        char h_w[64] = {0};
        if (ops->number_to_words(h * 100, h_w, sizeof(h_w)) != MG2P_OK) return false;
        if (rem == 0) {
            int wr = snprintf(out, out_size, "%sth", h_w);
            *consumed_out = 2;
            return wr > 0 && (size_t)wr < out_size;
        }
        if (strlcat(out, h_w, out_size) >= out_size ||
            strlcat(out, " and ", out_size) >= out_size) return false;
    }
    if (rem < 20) {
        if (strlcat(out, EN_ORD_1_19[rem], out_size) >= out_size) return false;
    } else if (rem % 10 == 0) {
        if (strlcat(out, EN_ORD_TENS[rem / 10], out_size) >= out_size) return false;
    } else {
        char sub[64];
        snprintf(sub, sizeof(sub), "%s-%s", EN_CARD_TENS[rem / 10], EN_ORD_1_19[rem % 10]);
        if (strlcat(out, sub, out_size) >= out_size) return false;
    }
    *consumed_out = 2;
    return true;
}

static bool match_romance_ord_marker(const char *p, bool *is_fem_out, size_t *consumed_out) {
    /* º = 0xC2 0xBA, ª = 0xC2 0xAA, or .º / .ª */
    if ((unsigned char)p[0] == 0xC2 && ((unsigned char)p[1] == 0xBA || (unsigned char)p[1] == 0xAA) &&
        is_boundary_after(p + 2)) {
        *is_fem_out = ((unsigned char)p[1] == 0xAA);
        *consumed_out = 2;
        return true;
    }
    if (p[0] == '.' && (unsigned char)p[1] == 0xC2 &&
        ((unsigned char)p[2] == 0xBA || (unsigned char)p[2] == 0xAA) &&
        is_boundary_after(p + 3)) {
        *is_fem_out = ((unsigned char)p[2] == 0xAA);
        *consumed_out = 3;
        return true;
    }
    return false;
}

static bool try_parse_romance_or_turkish_ordinal(const char *locale, int64_t val, const char *p,
                                                 const mg2p_normalize_ops_t *ops,
                                                 char *out, size_t out_size, size_t *consumed_out) {
    if (val <= 0 || val > 999 || !ops || !ops->number_to_words) return false;

    /* French: 1er, 1re, 1ère, 2e, 2ème, 24e */
    if (is_locale_prefix(locale, "fr") && val <= 99) {
        size_t cons = 0;
        bool fem = false;
        if (val == 1 && mg2p_strncasecmp(p, "er", 2) == 0 && is_boundary_after(p + 2)) {
            cons = 2; fem = false;
        } else if (val == 1 && mg2p_strncasecmp(p, "re", 2) == 0 && is_boundary_after(p + 2)) {
            cons = 2; fem = true;
        } else if (val == 1 && (unsigned char)p[0] == 0xC3 && (unsigned char)p[1] == 0xA8 &&
                   mg2p_strncasecmp(p + 2, "re", 2) == 0 && is_boundary_after(p + 4)) {
            cons = 4; fem = true;
        } else if ((p[0] == 'e' || p[0] == 'E') && is_boundary_after(p + 1)) {
            cons = 1;
        } else if ((unsigned char)p[0] == 0xC3 && (unsigned char)p[1] == 0xA8 &&
                   mg2p_strncasecmp(p + 2, "me", 2) == 0 && is_boundary_after(p + 4)) {
            cons = 4;
        }
        if (cons > 0) {
            if (val == 1) {
                strlcpy(out, fem ? "première" : "premier", out_size);
                *consumed_out = cons;
                return true;
            }
            char card[96] = {0};
            if (ops->number_to_words(val, card, sizeof(card)) != MG2P_OK) return false;
            size_t clen = strlen(card);
            if (clen > 0 && card[clen - 1] == 'e') card[clen - 1] = '\0';
            else if (clen > 0 && card[clen - 1] == 'q') strlcat(card, "u", sizeof(card));
            else if (clen > 0 && card[clen - 1] == 'f') card[clen - 1] = 'v';
            snprintf(out, out_size, "%sième", card);
            *consumed_out = cons;
            return true;
        }
    }

    /* Spanish / Portuguese / Italian: º, ª, .º, .ª (plus Spanish 1er / 3er) */
    if ((is_locale_prefix(locale, "es") || is_locale_prefix(locale, "pt") || is_locale_prefix(locale, "it")) && val <= 30) {
        bool fem = false;
        size_t cons = 0;
        if (is_locale_prefix(locale, "es") && (val == 1 || val == 3) &&
            mg2p_strncasecmp(p, "er", 2) == 0 && is_boundary_after(p + 2)) {
            strlcpy(out, (val == 1) ? "primer" : "tercer", out_size);
            *consumed_out = 2;
            return true;
        }
        if (match_romance_ord_marker(p, &fem, &cons)) {
            if (is_locale_prefix(locale, "es") && val <= 10) {
                static const char* const ES_M[] = {"", "primero", "segundo", "tercero", "cuarto", "quinto", "sexto", "séptimo", "octavo", "noveno", "décimo"};
                static const char* const ES_F[] = {"", "primera", "segunda", "tercera", "cuarta", "quinta", "sexta", "séptima", "octava", "novena", "décima"};
                strlcpy(out, fem ? ES_F[val] : ES_M[val], out_size);
                *consumed_out = cons;
                return true;
            }
            if (is_locale_prefix(locale, "pt") && val <= 10) {
                static const char* const PT_M[] = {"", "primeiro", "segundo", "terceiro", "quarto", "quinto", "sexto", "sétimo", "oitavo", "nono", "décimo"};
                static const char* const PT_F[] = {"", "primeira", "segunda", "terceira", "quarta", "quinta", "sexta", "sétima", "oitava", "nona", "décima"};
                strlcpy(out, fem ? PT_F[val] : PT_M[val], out_size);
                *consumed_out = cons;
                return true;
            }
            if (is_locale_prefix(locale, "it")) {
                if (val <= 10) {
                    static const char* const IT_M[] = {"", "primo", "secondo", "terzo", "quarto", "quinto", "sesto", "settimo", "ottavo", "nono", "decimo"};
                    static const char* const IT_F[] = {"", "prima", "seconda", "terza", "quarta", "quinta", "sesta", "settima", "ottava", "nona", "decima"};
                    strlcpy(out, fem ? IT_F[val] : IT_M[val], out_size);
                } else {
                    char card[96] = {0};
                    if (ops->number_to_words(val, card, sizeof(card)) != MG2P_OK) return false;
                    size_t clen = strlen(card);
                    if (clen > 1 && (card[clen - 1] == 'a' || card[clen - 1] == 'e' || card[clen - 1] == 'i' || card[clen - 1] == 'o') &&
                        !(clen >= 3 && strcmp(card + clen - 3, "tre") == 0)) {
                        card[clen - 1] = '\0';
                    }
                    snprintf(out, out_size, "%s%s", card, fem ? "esima" : "esimo");
                }
                *consumed_out = cons;
                return true;
            }
        }
    }

    /* Turkish: <number>. followed by whitespace + word (e.g. "24. sokak" -> "yirmi dördüncü sokak", "1." -> "birinci") */
    if (is_locale_prefix(locale, "tr") && p[0] == '.' && !isdigit((unsigned char)p[1])) {
        const char *q = p + 1;
        while (*q == ' ' || *q == '\t') q++;
        if (*q != '\0') {
            char card[96] = {0};
            if (ops->number_to_words(val, card, sizeof(card)) != MG2P_OK) return false;
            size_t clen = strlen(card);
            const char *suf = "inci";
            const size_t l_dort = strlen("dört");
            const size_t l_alti = strlen("altı");
            if (clen >= l_dort && strcmp(card + clen - l_dort, "dört") == 0) {
                card[clen - 1] = 'd';
                suf = "üncü";
            } else if (clen >= l_alti && strcmp(card + clen - l_alti, "altı") == 0) {
                suf = "ncı";
            } else if (clen >= 3 && strcmp(card + clen - 3, "iki") == 0) {
                suf = "nci";
            } else if (clen >= 4 && strcmp(card + clen - 4, "yedi") == 0) {
                suf = "nci";
            } else if (clen >= 5 && strcmp(card + clen - 5, "yirmi") == 0) {
                suf = "nci";
            } else if (clen >= 4 && strcmp(card + clen - 4, "elli") == 0) {
                suf = "nci";
            } else if (val % 10 == 6) {
                suf = "ncı";
            } else if (val % 10 == 9 || (val % 10 == 0 && (val % 100 == 10 || val % 100 == 30))) {
                suf = "uncu";
            } else if (val % 10 == 3 || val % 10 == 4 || (val % 100 == 0 && val >= 100 && val < 1000)) {
                suf = "üncü";
            } else if (val % 100 == 40 || val % 100 == 60 || val % 100 == 90) {
                suf = "ıncı";
            }
            snprintf(out, out_size, "%s%s", card, suf);
            *consumed_out = 1;
            return true;
        }
    }
    return false;
}

static const char* decimal_word_for_locale(const char *locale) {
    if (is_locale_prefix(locale, "de")) return "Komma";
    if (is_locale_prefix(locale, "en")) return "point";
    if (is_locale_prefix(locale, "es")) return "coma";
    if (is_locale_prefix(locale, "fr")) return "virgule";
    if (is_locale_prefix(locale, "it")) return "virgola";
    if (is_locale_prefix(locale, "pt")) return "vírgula";
    if (is_locale_prefix(locale, "tr")) return "virgül";
    return "point";
}

mg2p_err_t mg2p_normalize_text(const char *locale,
                               const char *input,
                               char *output,
                               size_t out_size) {
    if (!input || !output || out_size == 0) return MG2P_ERR_INVALID_ARG;
    output[0] = '\0';

    const mg2p_locale_desc_t *desc = mg2p_locale_find(locale);
    const mg2p_normalize_ops_t *ops = mg2p_normalize_get_ops(locale);
    bool preserve_diacritics = desc ? desc->preserve_diacritics : false;

    if (!ops) {
        strlcpy(output, input, out_size);
        return MG2P_OK;
    }

    const char *p = input;
    size_t out_pos = 0;

    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') {
            p++;
        }
        if (!*p) break;

        /* Skip typographic list bullets (• U+2022, · U+00B7, → U+2192) and standalone dashes cleanly */
        if ((unsigned char)p[0] == 0xE2 && (unsigned char)p[1] == 0x80 &&
            ((unsigned char)p[2] == 0xA2 || (unsigned char)p[2] == 0x93 || (unsigned char)p[2] == 0x94)) {
            p += 3;
            continue;
        }
        if ((unsigned char)p[0] == 0xE2 && (unsigned char)p[1] == 0x86 && (unsigned char)p[2] == 0x92) {
            p += 3;
            continue;
        }
        if ((unsigned char)p[0] == 0xC2 && (unsigned char)p[1] == 0xB7) {
            p += 2;
            continue;
        }
        if (*p == '-' && !isdigit((unsigned char)p[1])) {
            p++;
            continue;
        }

        /* 1. Check for locale-specific symbol expansions */
        if (ops->expand_symbol) {
            char sym_buf[64];
            size_t consumed = 0;
            if (ops->expand_symbol(p, sym_buf, sizeof(sym_buf), &consumed) == MG2P_OK && consumed > 0) {
                if (out_pos > 0 && output[out_pos - 1] != ' ') {
                    if (out_pos + 1 >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
                    output[out_pos++] = ' ';
                }
                size_t rlen = strlen(sym_buf);
                if (out_pos + rlen >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
                memcpy(output + out_pos, sym_buf, rlen);
                out_pos += rlen;
                p += consumed;
                continue;
            }
        }

        /* 2. Check for multi-word or single-word abbreviations / units */
        bool matched_abbrev = false;
        if (ops->abbrevs && ops->num_abbrevs > 0) {
            for (size_t a = 0; a < ops->num_abbrevs; a++) {
                size_t alen = strlen(ops->abbrevs[a].abbrev);
                bool match = ops->abbrevs[a].case_sensitive
                    ? (strncmp(p, ops->abbrevs[a].abbrev, alen) == 0)
                    : (mg2p_strncasecmp(p, ops->abbrevs[a].abbrev, alen) == 0);

                if (match && is_boundary_after(p + alen)) {
                    if (out_pos > 0 && output[out_pos - 1] != ' ') {
                        if (out_pos + 1 >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
                        output[out_pos++] = ' ';
                    }
                    size_t explen = strlen(ops->abbrevs[a].expansion);
                    if (out_pos + explen >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
                    memcpy(output + out_pos, ops->abbrevs[a].expansion, explen);
                    out_pos += explen;
                    p += alen;
                    /* Consume trailing closing bracket/quote if immediately attached (e.g. "(z. B.)") */
                    while (*p == ')' || *p == ']' || *p == '}' || *p == '"') p++;
                    matched_abbrev = true;
                    break;
                }
            }
        }
        if (matched_abbrev) continue;

        /* Strip leading quotes/brackets before digit or word parsing so "(1820)", "(24.)", "„der 24.“" expand cleanly */
        bool had_open_paren = false;
        {
            const char* p_before_q = p;
            while (*p && (*p == '"' || *p == '\'' || *p == '(' || *p == '[' || *p == '{' ||
                          (unsigned char)*p == 0xC2 || (unsigned char)*p == 0xE2)) {
                if ((unsigned char)p[0] == 0xC2 && p[1] != '\0' &&
                    ((unsigned char)p[1] == 0xAB || (unsigned char)p[1] == 0xBB ||
                     (unsigned char)p[1] == 0xA1 || (unsigned char)p[1] == 0xBF)) {
                    p += 2;
                } else if ((unsigned char)p[0] == 0xE2 && (unsigned char)p[1] == 0x80 && p[2] != '\0') {
                    p += 3;
                } else if (*p == '"' || *p == '\'' || *p == '(' || *p == '[' || *p == '{') {
                    if (*p == '(') had_open_paren = true;
                    p++;
                } else {
                    break;
                }
            }
            if (p > p_before_q && (*p == '\0' || *p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) {
                continue;
            }
        }

        /* 3. Check for numbers (ordinals, decimals, historical years, cardinals) */
        if (isdigit((unsigned char)*p) && ops->number_to_words) {
            int64_t val = 0;
            bool overflow = false;
            const char *num_start = p;
            while (isdigit((unsigned char)*p)) {
                int digit = *p - '0';
                if (val > (INT64_MAX - digit) / 10) {
                    overflow = true;
                } else {
                    val = val * 10 + digit;
                }
                p++;
            }

            if (!overflow) {
                char num_words[192] = {0};

                /* 3a. German Context-Declined Ordinal (1. .. 999.) */
                if (is_locale_prefix(locale, "de") && *p == '.' && !isdigit((unsigned char)p[1]) &&
                    num_start[0] != '0' && val >= 1 && val <= 999) {
                    const char *ord_suf = detect_german_ordinal_suffix(output, out_pos, p + 1, had_open_paren);
                    char stem[128] = {0};
                    if (ord_suf && format_german_ordinal_stem((int)val, ops, stem, sizeof(stem))) {
                        snprintf(num_words, sizeof(num_words), "%s%s", stem, ord_suf);
                        p++; /* consume ordinal dot */
                        while (*p == ')' || *p == ']' || *p == '}' || *p == '"') p++;
                        if (out_pos > 0 && output[out_pos - 1] != ' ') {
                            if (out_pos + 1 >= out_size) { output[out_pos] = '\0'; return MG2P_ERR_BUFFER_TOO_SMALL; }
                            output[out_pos++] = ' ';
                        }
                        size_t wlen = strlen(num_words);
                        if (out_pos + wlen >= out_size) { output[out_pos] = '\0'; return MG2P_ERR_BUFFER_TOO_SMALL; }
                        memcpy(output + out_pos, num_words, wlen);
                        out_pos += wlen;
                        continue;
                    }
                }

                /* 3b. English / Romance / Turkish Ordinals (1st, 2nd, 3rd, 24th, 1.º, 1er, 24e, 24.) */
                size_t ord_cons = 0;
                if ((is_locale_prefix(locale, "en") &&
                     try_parse_english_ordinal(val, p, ops, num_words, sizeof(num_words), &ord_cons)) ||
                    (!is_locale_prefix(locale, "de") &&
                     try_parse_romance_or_turkish_ordinal(locale, val, p, ops, num_words, sizeof(num_words), &ord_cons))) {
                    p += ord_cons;
                    while (*p == ')' || *p == ']' || *p == '}' || *p == '"' || *p == ',' || *p == '.') p++;
                    if (out_pos > 0 && output[out_pos - 1] != ' ') {
                        if (out_pos + 1 >= out_size) { output[out_pos] = '\0'; return MG2P_ERR_BUFFER_TOO_SMALL; }
                        output[out_pos++] = ' ';
                    }
                    size_t wlen = strlen(num_words);
                    if (out_pos + wlen >= out_size) { output[out_pos] = '\0'; return MG2P_ERR_BUFFER_TOO_SMALL; }
                    memcpy(output + out_pos, num_words, wlen);
                    out_pos += wlen;
                    continue;
                }

                /* 3c. Decimals (e.g. "3,14" in DE/FR/ES/IT/PT/TR or "3.14" in EN) */
                bool is_dec_sep = false;
                if (*p == ',' && isdigit((unsigned char)p[1]) && !is_locale_prefix(locale, "en")) {
                    is_dec_sep = true;
                } else if (*p == '.' && isdigit((unsigned char)p[1]) && is_locale_prefix(locale, "en")) {
                    is_dec_sep = true;
                }
                if (is_dec_sep && ops->number_to_words(val, num_words, sizeof(num_words)) == MG2P_OK) {
                    const char *dec_w = decimal_word_for_locale(locale);
                    if (strlcat(num_words, " ", sizeof(num_words)) < sizeof(num_words) &&
                        strlcat(num_words, dec_w, sizeof(num_words)) < sizeof(num_words)) {
                        p++; /* skip ',' or '.' */
                        while (isdigit((unsigned char)*p)) {
                            char dw[32] = {0};
                            if (ops->number_to_words(*p - '0', dw, sizeof(dw)) == MG2P_OK) {
                                strlcat(num_words, " ", sizeof(num_words));
                                strlcat(num_words, dw, sizeof(num_words));
                            }
                            p++;
                        }
                        while (*p == ')' || *p == ']' || *p == '}' || *p == '"') p++;
                        if (out_pos > 0 && output[out_pos - 1] != ' ') {
                            if (out_pos + 1 >= out_size) { output[out_pos] = '\0'; return MG2P_ERR_BUFFER_TOO_SMALL; }
                            output[out_pos++] = ' ';
                        }
                        size_t wlen = strlen(num_words);
                        if (out_pos + wlen >= out_size) { output[out_pos] = '\0'; return MG2P_ERR_BUFFER_TOO_SMALL; }
                        memcpy(output + out_pos, num_words, wlen);
                        out_pos += wlen;
                        continue;
                    }
                }

                /* 3d. German Historical Year (1100..1999) & Singular Unit Agreement ("1 MB" -> "ein Megabyte") */
                bool formatted_special = false;
                if ((p - num_start) == 4 && val >= 1100 && val <= 1999 &&
                    is_locale_prefix(locale, "de") &&
                    (is_german_year_context(output, out_pos, p) || had_open_paren)) {
                    formatted_special = format_german_historical_year((int)val, ops, num_words, sizeof(num_words));
                } else if (val == 1 && is_locale_prefix(locale, "de")) {
                    bool is_fem = false;
                    size_t u_cons = 0;
                    const char *fem_ov = NULL;
                    if (is_german_ein_unit_follower(p, &is_fem, &u_cons, &fem_ov)) {
                        if (is_fem && fem_ov && u_cons > 0) {
                            while (*p == ' ' || *p == '\t') p++;
                            p += u_cons;
                            snprintf(num_words, sizeof(num_words), "eine %s", fem_ov);
                        } else {
                            strlcpy(num_words, "ein", sizeof(num_words));
                        }
                        formatted_special = true;
                    }
                }

                if (formatted_special || ops->number_to_words(val, num_words, sizeof(num_words)) == MG2P_OK) {
                    /* Strip trailing punctuation, but leave attached unit letters (e.g. "15MB", "24kHz") for step 2! */
                    while (*p == '.' || *p == ',' || *p == ')' || *p == ']' || *p == '}' || *p == '"') {
                        p++;
                    }
                    if (out_pos > 0 && output[out_pos - 1] != ' ') {
                        if (out_pos + 1 >= out_size) { output[out_pos] = '\0'; return MG2P_ERR_BUFFER_TOO_SMALL; }
                        output[out_pos++] = ' ';
                    }
                    size_t wlen = strlen(num_words);
                    if (out_pos + wlen >= out_size) { output[out_pos] = '\0'; return MG2P_ERR_BUFFER_TOO_SMALL; }
                    memcpy(output + out_pos, num_words, wlen);
                    out_pos += wlen;
                    continue;
                }
            }
            p = num_start;
        }

        /* 4. Normal word token - isolate word from surrounding quotes/brackets/inverted punct */
        if (out_pos > 0 && output[out_pos - 1] != ' ') {
            if (out_pos + 1 >= out_size) { output[out_pos] = '\0'; return MG2P_ERR_BUFFER_TOO_SMALL; }
            output[out_pos++] = ' ';
        }

        while (*p && (*p == '"' || *p == '\'' || *p == '(' || *p == '[' || *p == '{' ||
                      (unsigned char)*p == 0xC2 || (unsigned char)*p == 0xE2)) {
            if ((unsigned char)p[0] == 0xC2 && p[1] != '\0' &&
                ((unsigned char)p[1] == 0xAB || (unsigned char)p[1] == 0xBB ||
                 (unsigned char)p[1] == 0xA1 || (unsigned char)p[1] == 0xBF)) {
                p += 2;
            } else if ((unsigned char)p[0] == 0xE2 && (unsigned char)p[1] == 0x80 && p[2] != '\0') {
                p += 3;
            } else if (*p == '"' || *p == '\'' || *p == '(' || *p == '[' || *p == '{') {
                p++;
            } else {
                break;
            }
        }

        const char *w_start = p;
        while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r') {
            p++;
        }
        const char *w_end = p;

        while (w_end > w_start) {
            if (is_word_punct(*(w_end - 1))) {
                w_end--;
            } else if (w_end - w_start >= 3 &&
                       (unsigned char)*(w_end - 3) == 0xE2 &&
                       (unsigned char)*(w_end - 2) == 0x80 &&
                       ((unsigned char)*(w_end - 1) >= 0x98 && (unsigned char)*(w_end - 1) <= 0x9F)) {
                w_end -= 3;
            } else if (w_end - w_start >= 2 &&
                       (unsigned char)*(w_end - 2) == 0xC2 &&
                       ((unsigned char)*(w_end - 1) == 0xAB || (unsigned char)*(w_end - 1) == 0xBB)) {
                w_end -= 2;
            } else {
                break;
            }
        }

        /* Copy word token; preserve all phonemic diacritics for Romance/Turkic locales */
        const char *wp = w_start;
        while (wp < w_end) {
            if (out_pos + 4 >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;

            if (wp + 3 <= w_end && (unsigned char)wp[0] == 0xE2 && (unsigned char)wp[1] == 0x80 &&
                ((unsigned char)wp[2] == 0x98 || (unsigned char)wp[2] == 0x99 ||
                 (unsigned char)wp[2] == 0x9A || (unsigned char)wp[2] == 0x9B)) {
                output[out_pos++] = '\'';
                wp += 3;
            } else if (!preserve_diacritics && wp + 2 <= w_end && (unsigned char)wp[0] == 0xC3) {
                unsigned char c2 = (unsigned char)wp[1];
                if (c2 == 0xA4 || c2 == 0xB6 || c2 == 0xBC || c2 == 0x9F ||
                    c2 == 0x84 || c2 == 0x96 || c2 == 0x9C) {
                    output[out_pos++] = *wp++;
                    output[out_pos++] = *wp++;
                } else if (c2 == 0xA8 || c2 == 0xA9 || c2 == 0xAA || c2 == 0xAB) {
                    output[out_pos++] = 'e';
                    wp += 2;
                } else if (c2 == 0x88 || c2 == 0x89 || c2 == 0x8A || c2 == 0x8B) {
                    output[out_pos++] = 'E';
                    wp += 2;
                } else if (c2 == 0xA0 || c2 == 0xA1 || c2 == 0xA2 || c2 == 0xA3) {
                    output[out_pos++] = 'a';
                    wp += 2;
                } else if (c2 == 0x80 || c2 == 0x81 || c2 == 0x82 || c2 == 0x83) {
                    output[out_pos++] = 'A';
                    wp += 2;
                } else if (c2 == 0xB2 || c2 == 0xB3 || c2 == 0xB4 || c2 == 0xB5) {
                    output[out_pos++] = 'o';
                    wp += 2;
                } else if (c2 == 0x92 || c2 == 0x93 || c2 == 0x94 || c2 == 0x95) {
                    output[out_pos++] = 'O';
                    wp += 2;
                } else if (c2 == 0xB9 || c2 == 0xBA || c2 == 0xBB) {
                    output[out_pos++] = 'u';
                    wp += 2;
                } else if (c2 == 0x99 || c2 == 0x9A || c2 == 0x9B) {
                    output[out_pos++] = 'U';
                    wp += 2;
                } else if (c2 == 0xAC || c2 == 0xAD || c2 == 0xAE || c2 == 0xAF) {
                    output[out_pos++] = 'i';
                    wp += 2;
                } else if (c2 == 0x8C || c2 == 0x8D || c2 == 0x8E || c2 == 0x8F) {
                    output[out_pos++] = 'I';
                    wp += 2;
                } else if (c2 == 0xA7) {
                    output[out_pos++] = 'c';
                    wp += 2;
                } else if (c2 == 0x87) {
                    output[out_pos++] = 'C';
                    wp += 2;
                } else {
                    output[out_pos++] = *wp++;
                    output[out_pos++] = *wp++;
                }
            } else {
                output[out_pos++] = *wp++;
            }
        }
        /* Trim trailing space if word became empty after stripping punctuation */
        while (out_pos > 0 && output[out_pos - 1] == ' ') out_pos--;
    }

    output[out_pos] = '\0';
    return MG2P_OK;
}
