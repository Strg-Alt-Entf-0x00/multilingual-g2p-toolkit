/**
 * @file it_IT_pack.c
 * @brief Complete Rule-First Standard Italian (it-IT) G2P Locale Pack
 *
 * Includes static Flash ROM phoneme table, IPA renderer map, minimal exception
 * dictionary (~10 non-Italian loanwords), full Italian text normalizer,
 * context-sensitive letter-to-sound rules (c/g palatalization, ch/gh, gl->ʎ,
 * gn->ɲ, sc->ʃ, qu->kw, intervocalic s-voicing, true consonant gemination ː),
 * and stress assignment (explicit grave/acute accent + proparoxytone suffixes
 * + penultimate default).
 */

#include "mg2p_internal.h"
#include "mg2p_normalize.h"
#include <string.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>

/* ========================================================================
 * 1. Static Flash ROM Phoneme Inventory & IPA Lookup
 * ======================================================================== */

const mg2p_phoneme_t MG2P_PHONEMES_IT_IT[42] = {
    {"\x01", 1,  MG2P_PHONEME_INVALID,    NULL, 0, 0, NULL},
    {"%",    2,  MG2P_PHONEME_STRESS,     NULL, 1, 0, NULL},
    {",",    4,  MG2P_PHONEME_STRESS,     NULL, 5, 0, NULL},
    {"'",    6,  MG2P_PHONEME_STRESS,     NULL, 4, 0, NULL},
    {"_",    10, MG2P_PHONEME_PAUSE,      NULL, 0, 0, NULL},
    {":",    12, MG2P_PHONEME_INVALID,    NULL, 0, 0, NULL},
    /* 7 Italian vowels + 2 glides */
    {"a",    20, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"e",    21, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"E",    22, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ɛ */
    {"i",    23, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"o",    24, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"O",    25, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ɔ */
    {"u",    26, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"j",    27, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL},
    {"w",    28, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL},
    /* Plosives */
    {"p",    30, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL},
    {"b",    31, MG2P_PHONEME_VSTOP,      NULL, 0, 0, NULL},
    {"t",    32, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL},
    {"d",    33, MG2P_PHONEME_VSTOP,      NULL, 0, 0, NULL},
    {"k",    34, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL},
    {"g",    35, MG2P_PHONEME_VSTOP,      NULL, 0, 0, NULL},
    /* Affricates */
    {"ts",   36, MG2P_PHONEME_AFFRICATE,  NULL, 0, 0, NULL},
    {"dz",   37, MG2P_PHONEME_AFFRICATE,  NULL, 0, 0, NULL},
    {"tS",   38, MG2P_PHONEME_AFFRICATE,  NULL, 0, 0, NULL},
    {"dZ",   39, MG2P_PHONEME_AFFRICATE,  NULL, 0, 0, NULL},
    /* Fricatives */
    {"f",    40, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL},
    {"v",    41, MG2P_PHONEME_VFRICATIVE, NULL, 0, 0, NULL},
    {"s",    42, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL},
    {"z",    43, MG2P_PHONEME_VFRICATIVE, NULL, 0, 0, NULL},
    {"S",    44, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL},
    /* Nasals */
    {"m",    45, MG2P_PHONEME_NASAL,      NULL, 0, 0, NULL},
    {"n",    46, MG2P_PHONEME_NASAL,      NULL, 0, 0, NULL},
    {"J",    47, MG2P_PHONEME_NASAL,      NULL, 0, 0, NULL}, /* ɲ */
    {"N",    48, MG2P_PHONEME_NASAL,      NULL, 0, 0, NULL}, /* ŋ */
    /* Liquids */
    {"l",    49, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL},
    {"L",    50, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL}, /* ʎ */
    {"r",    51, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL},
    /* Geminates / auxiliary */
    {"p:",   52, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL},
    {"t:",   53, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL},
    {"k:",   54, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL},
    {"l:",   55, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL},
    {"r:",   56, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL},
};

const size_t MG2P_NUM_PHONEMES_IT_IT = 42;

static const struct { const char* m; const char* ipa; } IT_IPA_MAP[] = {
    {"a", "a"},   {"e", "e"},   {"E", "ɛ"},   {"i", "i"},
    {"o", "o"},   {"O", "ɔ"},   {"u", "u"},   {"j", "j"},   {"w", "w"},
    {"p", "p"},   {"b", "b"},   {"t", "t"},   {"d", "d"},
    {"k", "k"},   {"g", "ɡ"},   {"ts", "ts"}, {"dz", "dz"},
    {"tS", "tʃ"}, {"dZ", "dʒ"}, {"f", "f"},   {"v", "v"},
    {"s", "s"},   {"z", "z"},   {"S", "ʃ"},   {"m", "m"},
    {"n", "n"},   {"J", "ɲ"},   {"N", "ŋ"},   {"l", "l"},
    {"L", "ʎ"},   {"r", "r"},   {":", "ː"},
    {"p:", "pː"}, {"t:", "tː"}, {"k:", "kː"}, {"l:", "lː"}, {"r:", "rː"},
};

const char* mg2p_it_IT_ipa_lookup(const char* mnemonic) {
    if (!mnemonic) return NULL;
    for (size_t i = 0; i < sizeof(IT_IPA_MAP) / sizeof(IT_IPA_MAP[0]); i++) {
        if (strcmp(IT_IPA_MAP[i].m, mnemonic) == 0) return IT_IPA_MAP[i].ipa;
    }
    return NULL;
}

/* ========================================================================
 * 2. Minimal Exception Dictionary (only non-Italian loans & irregular stress)
 * ======================================================================== */

const mg2p_dict_entry_t DICT_IT_IT[] = {
    {"computer", "k o m p j ' u t e r", 0},
    {"glicine",  "g l ' i tS i n e",    0},
    {"hotel",    "o t ' E l",           0},
    {"internet", "' i n t e r n e t",   0},
    {"numero",   "n ' u m e r o",       0},
    {"sport",    "s p ' O r t",         0},
    {"zucchero", "ts ' u k : e r o",    0},
};

const size_t DICT_IT_IT_SIZE = sizeof(DICT_IT_IT) / sizeof(DICT_IT_IT[0]);

/* ========================================================================
 * 3. Italian Text Normalizer
 * ======================================================================== */

static const mg2p_abbrev_entry_t IT_ABBREVS[] = {
    {"Sig.ra", "signora", false},
    {"Sig.", "signore", false},
    {"Dott.ssa", "dottoressa", false},
    {"Dott.", "dottore", false},
    {"Prof.", "professore", false},
    {"ecc.", "eccetera", false},
    {"p. es.", "per esempio", false},
    {"es.", "esempio", false},
    {"km/h", "chilometri orari", false},
    {"TB", "terabyte", true},
    {"GB", "gigabyte", true},
    {"MB", "megabyte", true},
    {"KB", "kilobyte", true},
    {"kB", "kilobyte", true},
    {"GHz", "gigahertz", true},
    {"MHz", "megahertz", true},
    {"kHz", "chilohertz", true},
    {"Hz", "hertz", true},
    {"ms", "millisecondi", true},
    {"dB", "decibel", true},
    {"km", "chilometri", true},
    {"cm", "centimetri", true},
    {"mm", "millimetri", true},
    {"kg", "chilogrammi", true},
};

static const char* const IT_UNITS[] = {
    "", "uno", "due", "tre", "quattro", "cinque", "sei", "sette", "otto", "nove",
    "dieci", "undici", "dodici", "tredici", "quattordici", "quindici",
    "sedici", "diciassette", "diciotto", "diciannove"
};
static const char* const IT_TENS[] = {
    "", "", "venti", "trenta", "quaranta", "cinquanta",
    "sessanta", "settanta", "ottanta", "novanta"
};

static mg2p_err_t it_sub_1000(int n, char* out, size_t out_size) {
    int h = n / 100;
    int rem = n % 100;
    if (h > 0) {
        if (h > 1 && strlcat(out, IT_UNITS[h], out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        if (strlcat(out, "cento", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
    }
    if (rem > 0) {
        if (rem < 20) {
            if (strlcat(out, IT_UNITS[rem], out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        } else {
            int t = rem / 10;
            int u = rem % 10;
            char tbuf[24];
            strlcpy(tbuf, IT_TENS[t], sizeof(tbuf));
            if ((u == 1 || u == 8) && strlen(tbuf) > 0) {
                tbuf[strlen(tbuf) - 1] = '\0'; /* ventuno, ventotto */
            }
            if (strlcat(out, tbuf, out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
            if (u > 0 && strlcat(out, IT_UNITS[u], out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        }
    }
    return MG2P_OK;
}

static mg2p_err_t it_number_to_words(int64_t number, char* out, size_t out_size) {
    if (!out || out_size == 0) return MG2P_ERR_INVALID_ARG;
    out[0] = '\0';
    if (number == 0) { strlcpy(out, "zero", out_size); return MG2P_OK; }
    if (number < 0) { if (strlcat(out, "meno ", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL; number = -number; }
    if (number > 999999) return MG2P_ERR_NOT_SUPPORTED;
    int th = (int)(number / 1000);
    int rem = (int)(number % 1000);
    if (th > 0) {
        if (th == 1) {
            if (strlcat(out, "mille", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        } else {
            mg2p_err_t err = it_sub_1000(th, out, out_size);
            if (err != MG2P_OK) return err;
            if (strlcat(out, "mila", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        }
    }
    if (rem > 0) return it_sub_1000(rem, out, out_size);
    return MG2P_OK;
}

static mg2p_err_t it_expand_symbol(const char* sym, char* out, size_t out_size, size_t* consumed) {
    if ((unsigned char)sym[0] == 0xE2 && (unsigned char)sym[1] == 0x82 && (unsigned char)sym[2] == 0xAC) {
        *consumed = 3;
        return (strlcpy(out, "euro", out_size) < out_size) ? MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    }
    if (sym[0] == '%') {
        *consumed = 1;
        return (strlcpy(out, "per cento", out_size) < out_size) ? MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    }
    return MG2P_ERR_NOT_FOUND;
}

const mg2p_normalize_ops_t MG2P_NORMALIZE_IT_IT = {
    .locale = "it-IT",
    .abbrevs = IT_ABBREVS,
    .num_abbrevs = sizeof(IT_ABBREVS) / sizeof(IT_ABBREVS[0]),
    .number_to_words = it_number_to_words,
    .expand_symbol = it_expand_symbol,
};

/* ========================================================================
 * 4. Rule-First Italian G2P & Phonology Engine
 * ======================================================================== */

static size_t decode_it_lower(const char* word, uint32_t* cps, size_t max_cps) {
    size_t n = 0;
    const unsigned char* p = (const unsigned char*)word;
    while (*p && n < max_cps) {
        uint32_t cp = 0;
        if (*p < 0x80) {
            cp = *p++;
            if (cp >= 'A' && cp <= 'Z') cp += ('a' - 'A');
        } else if ((p[0] & 0xE0) == 0xC0 && p[1]) {
            cp = ((uint32_t)(p[0] & 0x1F) << 6) | (uint32_t)(p[1] & 0x3F);
            p += 2;
            if ((cp >= 0xC0 && cp <= 0xD6) || (cp >= 0xD8 && cp <= 0xDE)) cp += 0x20;
        } else {
            p++;
            continue;
        }
        if (cp != '\'' && cp != '-') cps[n++] = cp;
    }
    return n;
}

static bool it_is_accented(uint32_t c) {
    return c == 0xE0 || c == 0xE8 || c == 0xE9 || c == 0xEC || c == 0xED ||
           c == 0xF2 || c == 0xF3 || c == 0xF9 || c == 0xFA;
}

static uint32_t it_base_v(uint32_t c) {
    switch (c) {
        case 0xE0: return 'a';
        case 0xE8: case 0xE9: return 'e';
        case 0xEC: case 0xED: return 'i';
        case 0xF2: case 0xF3: return 'o';
        case 0xF9: case 0xFA: return 'u';
        default: return c;
    }
}

static bool it_is_vowel(uint32_t c) {
    uint32_t b = it_base_v(c);
    return b == 'a' || b == 'e' || b == 'i' || b == 'o' || b == 'u';
}

static bool it_is_front(uint32_t c) {
    uint32_t b = it_base_v(c);
    return b == 'e' || b == 'i';
}

typedef struct { char tok[8]; bool is_v; bool acc; } it_seg_t;

static void it_push(it_seg_t* s, size_t* n, size_t max_n, const char* tok, bool is_v, bool acc) {
    if (*n >= max_n) return;
    strlcpy(s[*n].tok, tok, sizeof(s[*n].tok));
    s[*n].is_v = is_v;
    s[*n].acc = acc;
    (*n)++;
}

static bool it_ends_with_ascii(const uint32_t* cps, size_t len, const char* suf) {
    size_t sl = strlen(suf);
    if (len < sl) return false;
    for (size_t k = 0; k < sl; k++) {
        if (cps[len - sl + k] != (uint32_t)(unsigned char)suf[k]) return false;
    }
    return true;
}

static bool it_has_stressed_ia_suffix(const uint32_t* cps, size_t len) {
    static const char* const SUFS[] = {
        "logia", "logie", "grafia", "grafie", "sofia", "sofie", "nomia", "nomie",
        "patia", "patie", "fobia", "fobie", "mania", "manie", "crazia", "crazie",
        "metria", "metrie", "scopia", "scopie", "tomia", "tomie", "teria", "terie",
        "eria", "erie", "adia", "adie", "asia", "asie", "esia", "esie",
        "isia", "isie", "osia", "osie", "usia", "usie", "urgia", "urgie",
        "algia", "algie", "archia", "archie", "fagia", "fagie", "filia", "filie",
        "gamia", "gamie", "genia", "genie", "latria", "latrie", "pedia", "pedie",
        "plasia", "plasie", "rragia", "rragie", "stasia", "stasie", "tropia", "tropie",
        NULL
    };
    if (it_ends_with_ascii(cps, len, "materia") || it_ends_with_ascii(cps, len, "materie") ||
        it_ends_with_ascii(cps, len, "batteria") || it_ends_with_ascii(cps, len, "arteria")) {
        /* materia/arteria have antepenultimate stress (matˈɛrja); batteria is stressed on i */
        if (!it_ends_with_ascii(cps, len, "batteria")) return false;
    }
    for (size_t k = 0; SUFS[k] != NULL; k++) {
        if (it_ends_with_ascii(cps, len, SUFS[k])) return true;
    }
    return false;
}

mg2p_err_t mg2p_it_IT_text_to_phonemes(const char* text, char* out, size_t out_size) {
    if (!text || !out || out_size == 0) return MG2P_ERR_INVALID_ARG;
    out[0] = '\0';

    uint32_t cps[128];
    size_t len = decode_it_lower(text, cps, 127);
    if (len == 0) return MG2P_OK;

    bool stressed_ia = it_has_stressed_ia_suffix(cps, len);
    it_seg_t segs[128];
    size_t sc = 0;

    for (size_t i = 0; i < len; ) {
        uint32_t c = cps[i];
        uint32_t n1 = (i + 1 < len) ? cps[i + 1] : 0;
        uint32_t n2 = (i + 2 < len) ? cps[i + 2] : 0;
        uint32_t n3 = (i + 3 < len) ? cps[i + 3] : 0;
        uint32_t p1 = (i > 0) ? cps[i - 1] : 0;

        if (it_is_vowel(c)) {
            bool acc = it_is_accented(c);
            uint32_t b = it_base_v(c);
            if (stressed_ia && b == 'i' && i + 2 == len) {
                it_push(segs, &sc, 128, "i", true, true);
                i++; continue;
            }
            if (!acc && b == 'i' && it_is_vowel(n1) && it_base_v(n1) != 'i') {
                it_push(segs, &sc, 128, "j", false, false);
                i++; continue;
            }
            if (!acc && b == 'u' && it_is_vowel(n1) && it_base_v(n1) != 'u') {
                it_push(segs, &sc, 128, "w", false, false);
                i++; continue;
            }
            if (c == 0xE8) { it_push(segs, &sc, 128, "E", true, true); i++; continue; } /* è -> ɛ */
            if (c == 0xF2) { it_push(segs, &sc, 128, "O", true, true); i++; continue; } /* ò -> ɔ */
            char vb[2] = {(char)b, '\0'};
            it_push(segs, &sc, 128, vb, true, acc);
            i++; continue;
        }

        if (c == 'h') { i++; continue; } /* Silent h */

        /* sc + e/i -> ʃ (or sc + i + a/o/u -> ʃ) */
        if (c == 's' && n1 == 'c' && it_is_front(n2)) {
            it_push(segs, &sc, 128, "S", false, false);
            if (i > 0 && it_is_vowel(p1)) it_push(segs, &sc, 128, ":", false, false);
            if (it_base_v(n2) == 'i' && !it_is_accented(n2) && it_is_vowel(n3) && it_base_v(n3) != 'i') {
                i += 3; /* scienza, fascia */
            } else {
                i += 2;
            }
            continue;
        }

        /* gl + i -> ʎ */
        if (c == 'g' && n1 == 'l' && it_base_v(n2) == 'i') {
            it_push(segs, &sc, 128, "L", false, false);
            if (i > 0 && it_is_vowel(p1)) it_push(segs, &sc, 128, ":", false, false);
            if (!it_is_accented(n2) && it_is_vowel(n3) && it_base_v(n3) != 'i') {
                i += 3; /* figlio, famiglia */
            } else {
                i += 2; /* gli, figli */
            }
            continue;
        }

        /* gn -> ɲ */
        if (c == 'g' && n1 == 'n') {
            it_push(segs, &sc, 128, "J", false, false);
            if (i > 0 && it_is_vowel(p1)) it_push(segs, &sc, 128, ":", false, false);
            i += 2; continue;
        }

        /* c / cc / cq */
        if (c == 'c' && n1 == 'q') {
            it_push(segs, &sc, 128, "k", false, false);
            it_push(segs, &sc, 128, ":", false, false);
            i += 2; continue;
        }
        if (c == 'c') {
            bool gem = (n1 == 'c');
            size_t adv = gem ? 2 : 1;
            uint32_t after = (i + adv < len) ? cps[i + adv] : 0;
            uint32_t after2 = (i + adv + 1 < len) ? cps[i + adv + 1] : 0;
            if (after == 'h' && it_is_front(after2)) {
                it_push(segs, &sc, 128, "k", false, false);
                if (gem) it_push(segs, &sc, 128, ":", false, false);
                i += adv + 1;
            } else if (it_is_front(after)) {
                if (gem) {
                    /* Geminate affricate cc+e/i -> [ttʃ] (accessi, accento, uccello, braccio) */
                    it_push(segs, &sc, 128, "t", false, false);
                }
                it_push(segs, &sc, 128, "tS", false, false);
                if (it_base_v(after) == 'i' && !it_is_accented(after) && it_is_vowel(after2) && it_base_v(after2) != 'i') {
                    i += adv + 1; /* ciao, cielo -> absorb silent orthographic i */
                } else {
                    i += adv;
                }
            } else {
                it_push(segs, &sc, 128, "k", false, false);
                if (gem) it_push(segs, &sc, 128, ":", false, false);
                i += adv;
            }
            continue;
        }

        /* g / gg */
        if (c == 'g') {
            bool gem = (n1 == 'g');
            size_t adv = gem ? 2 : 1;
            uint32_t after = (i + adv < len) ? cps[i + adv] : 0;
            uint32_t after2 = (i + adv + 1 < len) ? cps[i + adv + 1] : 0;
            if (after == 'h' && it_is_front(after2)) {
                it_push(segs, &sc, 128, "g", false, false);
                if (gem) it_push(segs, &sc, 128, ":", false, false);
                i += adv + 1;
            } else if (it_is_front(after)) {
                if (gem) {
                    /* Geminate affricate gg+e/i -> [ddʒ] (oggi, maggio, oggetto, viaggio) */
                    it_push(segs, &sc, 128, "d", false, false);
                }
                it_push(segs, &sc, 128, "dZ", false, false);
                if (it_base_v(after) == 'i' && !it_is_accented(after) && it_is_vowel(after2) && it_base_v(after2) != 'i' &&
                    !(stressed_ia && i + adv + 2 == len)) {
                    i += adv + 1; /* giorno, giusto (not -logia / -urgia / -algia / -fagia!) */
                } else {
                    i += adv;
                }
            } else {
                it_push(segs, &sc, 128, "g", false, false);
                if (gem) it_push(segs, &sc, 128, ":", false, false);
                i += adv;
            }
            continue;
        }

        if (c == 'q') {
            it_push(segs, &sc, 128, "k", false, false);
            i++; continue;
        }
        if (c == 'z') {
            bool gem = (n1 == 'z');
            uint32_t after = gem ? n2 : n1;
            bool intervocalic = (i > 0 && it_is_vowel(p1) && it_is_vowel(after));
            /* Productive Italian -izzare / -izz- verbs are voiced [ddz]; initial z before vowel often voiced */
            bool is_izz = (gem && i >= 1 && it_base_v(p1) == 'i' &&
                           (after == 'a' || after == 'e' || after == 'i' || after == 'o' || after == 0xE0 || after == 0xF2));
            bool voiced = is_izz || (i == 0 && len >= 4 && (n1 == 'e' || n1 == 'o' || n1 == 'a'));
            if (gem || intervocalic) {
                /* Standard Italian intervocalic z and zz are always geminate ([tːs] / [dːz]) */
                it_push(segs, &sc, 128, voiced ? "d" : "t", false, false);
                it_push(segs, &sc, 128, ":", false, false);
                it_push(segs, &sc, 128, voiced ? "z" : "s", false, false);
            } else {
                it_push(segs, &sc, 128, voiced ? "dz" : "ts", false, false);
            }
            i += gem ? 2 : 1; continue;
        }
        if (c == 's') {
            if (n1 == 's') {
                it_push(segs, &sc, 128, "s", false, false);
                it_push(segs, &sc, 128, ":", false, false);
                i += 2; continue;
            }
            /* Intervocalic single s or s before voiced consonant -> z */
            bool voiced = (i > 0 && it_is_vowel(p1) && it_is_vowel(n1)) ||
                          (n1 == 'b' || n1 == 'd' || n1 == 'g' || n1 == 'l' || n1 == 'm' || n1 == 'n' || n1 == 'r' || n1 == 'v');
            it_push(segs, &sc, 128, voiced ? "z" : "s", false, false);
            i++; continue;
        }
        if (c == 'p' || c == 'b' || c == 't' || c == 'd' || c == 'k' ||
            c == 'f' || c == 'v' || c == 'm' || c == 'n' || c == 'l' || c == 'r') {
            bool gem = (n1 == c);
            char cb[2] = {(char)c, '\0'};
            it_push(segs, &sc, 128, cb, false, false);
            if (gem) it_push(segs, &sc, 128, ":", false, false);
            i += gem ? 2 : 1; continue;
        }
        i++;
    }

    /* Italian Stress Assignment:
     * 1. Explicit orthographic accent (città, perché, più)
     * 2. Productive antepenultimate (sdrucciole) suffixes (-ico/-ica/-ici/-iche, -bile/-bili, -logia excluded)
     * 3. Default penultimate (piana)
     */
    int v_idxs[64];
    int vcount = 0;
    int exp_v = -1;
    for (size_t i = 0; i < sc && vcount < 64; i++) {
        if (segs[i].is_v) {
            v_idxs[vcount] = (int)i;
            if (segs[i].acc) exp_v = vcount;
            vcount++;
        }
    }

    int primary_v = 0;
    if (exp_v >= 0) {
        primary_v = exp_v;
    } else if (vcount >= 3) {
        /* Check common proparoxytone suffixes: -ico, -ica, -ici, -bile, -bili, -olo, -ola, -udine */
        bool sdrucciola = false;
        if (len >= 5) {
            if ((cps[len-3]=='i' && cps[len-2]=='c' && (cps[len-1]=='o' || cps[len-1]=='a' || cps[len-1]=='i')) ||
                (len >= 6 && cps[len-4]=='b' && cps[len-3]=='i' && cps[len-2]=='l' && (cps[len-1]=='e' || cps[len-1]=='i')) ||
                (len >= 6 && cps[len-4]=='i' && cps[len-3]=='c' && cps[len-2]=='h' && cps[len-1]=='e') ||
                (len >= 6 && cps[len-4]=='f' && cps[len-3]=='o' && cps[len-2]=='n' && (cps[len-1]=='o' || cps[len-1]=='i'))) {
                sdrucciola = true;
            }
        }
        primary_v = sdrucciola ? (vcount - 3) : (vcount - 2);
    } else if (vcount == 2) {
        primary_v = 0;
    }

    int primary_seg = (vcount > 0) ? v_idxs[primary_v] : -1;

    /* Italian stressed mid-vowel lowering (ɛ / ɔ in stressed ie/uo diphthongs and before geminates) */
    if (primary_seg >= 0) {
        bool after_glide = (primary_seg > 0 &&
            (strcmp(segs[primary_seg - 1].tok, "j") == 0 || strcmp(segs[primary_seg - 1].tok, "w") == 0));
        bool before_gem = (primary_seg + 2 < (int)sc && strcmp(segs[primary_seg + 2].tok, ":") == 0);
        if (after_glide || before_gem) {
            if (strcmp(segs[primary_seg].tok, "e") == 0) strlcpy(segs[primary_seg].tok, "E", sizeof(segs[primary_seg].tok));
            else if (strcmp(segs[primary_seg].tok, "o") == 0) strlcpy(segs[primary_seg].tok, "O", sizeof(segs[primary_seg].tok));
        }
    }
    size_t opos = 0;
    for (size_t i = 0; i < sc; i++) {
        if (opos > 0) {
            if (opos + 1 >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
            out[opos++] = ' ';
        }
        if ((int)i == primary_seg) {
            if (opos + 2 >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
            out[opos++] = '\'';
            out[opos++] = ' ';
        }
        size_t tl = strlen(segs[i].tok);
        if (opos + tl >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        memcpy(out + opos, segs[i].tok, tl);
        opos += tl;
    }
    out[opos] = '\0';
    return MG2P_OK;
}

mg2p_err_t mg2p_it_IT_apply_phonology(char* phonemes, size_t buf_size) {
    if (!phonemes || buf_size == 0) return MG2P_ERR_INVALID_ARG;
    /* Velar nasal assimilation: n before k/g -> N (ŋ) */
    char toks[128][12];
    size_t n = 0;
    const char* p = phonemes;
    while (*p && n < 128) {
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;
        const char* s = p;
        while (*p && *p != ' ' && *p != '\t') p++;
        size_t l = (size_t)(p - s);
        if (l >= 12) l = 11;
        memcpy(toks[n], s, l);
        toks[n][l] = '\0';
        n++;
    }
    for (size_t i = 0; i + 1 < n; i++) {
        if (strcmp(toks[i], "n") == 0) {
            size_t nxt = i + 1;
            while (nxt < n && strcmp(toks[nxt], "'") == 0) nxt++;
            if (nxt < n && (strcmp(toks[nxt], "k") == 0 || strcmp(toks[nxt], "g") == 0)) {
                strlcpy(toks[i], "N", 12);
            }
        }
    }
    size_t pos = 0;
    for (size_t i = 0; i < n; i++) {
        size_t tl = strlen(toks[i]);
        if (pos + tl + (i > 0 ? 1 : 0) + 1 > buf_size) { phonemes[0] = '\0'; return MG2P_ERR_BUFFER_TOO_SMALL; }
        if (i > 0) phonemes[pos++] = ' ';
        memcpy(phonemes + pos, toks[i], tl);
        pos += tl;
    }
    phonemes[pos] = '\0';
    return MG2P_OK;
}
