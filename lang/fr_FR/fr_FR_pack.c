/**
 * @file fr_FR_pack.c
 * @brief Complete Rule-First Metropolitan French (fr-FR) G2P Locale Pack
 *
 * Implements standard Metropolitan French G2P with:
 * - Complete French vowel system including 4 nasal vowels (ɑ̃, ɛ̃, ɔ̃, œ̃),
 *   front rounded (y, ø, œ), glides (j, w, ɥ), uvular ʁ, palatal ɲ
 * - Context-sensitive French nasalization (blocked before vowel or double nasal)
 * - Vowel digraphs/trigraphs (eau/au->o, ou->u, oi->wa, ai/ei->ɛ, eu/œu->ø/œ)
 * - Silent final e (e muet), silent final consonants (CaReFuL rule), -er->[e],
 *   -tion->[sjɔ̃], -ment->[mɑ̃], gn->[ɲ], ill->[j], qu->[k], ch->[ʃ], ph->[f]
 * - French oxytonic (final pronounced syllable) stress assignment
 * - Lean exception dictionary (~38 truly irregular French words)
 */

#include "mg2p_internal.h"
#include "mg2p_normalize.h"
#include <string.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>

/* ========================================================================
 * 1. Static Flash ROM Phoneme Inventory & IPA Map
 * ======================================================================== */

const mg2p_phoneme_t MG2P_PHONEMES_FR_FR[46] = {
    {"\x01", 1,  MG2P_PHONEME_INVALID,    NULL, 0, 0, NULL},
    {"%",    2,  MG2P_PHONEME_STRESS,     NULL, 1, 0, NULL},
    {",",    4,  MG2P_PHONEME_STRESS,     NULL, 5, 0, NULL},
    {"'",    6,  MG2P_PHONEME_STRESS,     NULL, 4, 0, NULL},
    {"_",    10, MG2P_PHONEME_PAUSE,      NULL, 0, 0, NULL},
    {":",    12, MG2P_PHONEME_INVALID,    NULL, 0, 0, NULL},
    /* Oral vowels */
    {"i",    20, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"y",    21, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"u",    22, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"e",    23, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"E",    24, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ɛ */
    {"2",    25, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ø */
    {"9",    26, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* œ */
    {"@",    27, MG2P_PHONEME_VOWEL,      NULL, 0, MG2P_PHONEME_FLAG_UNSTRESSED, NULL}, /* ə */
    {"o",    28, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"O",    29, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ɔ */
    {"a",    30, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"A",    31, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ɑ */
    /* Nasal vowels */
    {"a~",   32, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ɑ̃ */
    {"e~",   33, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ɛ̃ */
    {"o~",   34, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ɔ̃ */
    {"9~",   35, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* œ̃ */
    /* Glides */
    {"j",    36, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL},
    {"w",    37, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL},
    {"H",    38, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL}, /* ɥ */
    /* Consonants */
    {"p",    40, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL},
    {"b",    41, MG2P_PHONEME_VSTOP,      NULL, 0, 0, NULL},
    {"t",    42, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL},
    {"d",    43, MG2P_PHONEME_VSTOP,      NULL, 0, 0, NULL},
    {"k",    44, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL},
    {"g",    45, MG2P_PHONEME_VSTOP,      NULL, 0, 0, NULL},
    {"f",    46, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL},
    {"v",    47, MG2P_PHONEME_VFRICATIVE, NULL, 0, 0, NULL},
    {"s",    48, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL},
    {"z",    49, MG2P_PHONEME_VFRICATIVE, NULL, 0, 0, NULL},
    {"S",    50, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL}, /* ʃ */
    {"Z",    51, MG2P_PHONEME_VFRICATIVE, NULL, 0, 0, NULL}, /* ʒ */
    {"m",    52, MG2P_PHONEME_NASAL,      NULL, 0, 0, NULL},
    {"n",    53, MG2P_PHONEME_NASAL,      NULL, 0, 0, NULL},
    {"J",    54, MG2P_PHONEME_NASAL,      NULL, 0, 0, NULL}, /* ɲ */
    {"N",    55, MG2P_PHONEME_NASAL,      NULL, 0, 0, NULL}, /* ŋ */
    {"l",    56, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL},
    {"r",    57, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL}, /* ʁ */
    {"tS",   58, MG2P_PHONEME_AFFRICATE,  NULL, 0, 0, NULL},
    {"dZ",   59, MG2P_PHONEME_AFFRICATE,  NULL, 0, 0, NULL},
    {"h",    60, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL},
};

const size_t MG2P_NUM_PHONEMES_FR_FR = 46;

static const struct { const char* m; const char* ipa; } FR_IPA_MAP[] = {
    {"i", "i"},   {"y", "y"},   {"u", "u"},   {"e", "e"},   {"E", "ɛ"},
    {"2", "ø"},   {"9", "œ"},   {"@", "ə"},   {"o", "o"},   {"O", "ɔ"},
    {"a", "a"},   {"A", "ɑ"},
    {"a~", "ɑ̃"},  {"e~", "ɛ̃"},  {"o~", "ɔ̃"},  {"9~", "œ̃"},
    {"j", "j"},   {"w", "w"},   {"H", "ɥ"},
    {"p", "p"},   {"b", "b"},   {"t", "t"},   {"d", "d"},   {"k", "k"},  {"g", "ɡ"},
    {"f", "f"},   {"v", "v"},   {"s", "s"},   {"z", "z"},   {"S", "ʃ"},  {"Z", "ʒ"},
    {"m", "m"},   {"n", "n"},   {"J", "ɲ"},   {"N", "ŋ"},   {"l", "l"},  {"r", "ʁ"},
    {"tS", "tʃ"}, {"dZ", "dʒ"}, {"h", "h"},   {":", "ː"},
};

const char* mg2p_fr_FR_ipa_lookup(const char* mnemonic) {
    if (!mnemonic) return NULL;
    for (size_t i = 0; i < sizeof(FR_IPA_MAP) / sizeof(FR_IPA_MAP[0]); i++) {
        if (strcmp(FR_IPA_MAP[i].m, mnemonic) == 0) return FR_IPA_MAP[i].ipa;
    }
    return NULL;
}

/* ========================================================================
 * 2. Lean French Exception Dictionary (strictly irregular spellings)
 * ======================================================================== */

const mg2p_dict_entry_t DICT_FR_FR[] = {
    {"août",       "' u t",             0},
    {"automne",    "o t ' O n",         0},
    {"bœufs",      "b ' 2",             0},
    {"dix",        "d ' i s",           0},
    {"est",        "' E",               0},
    {"et",         "' e",               0},
    {"femme",      "f ' a m",           0},
    {"fils",       "f ' i s",           0},
    {"fusil",      "f y z ' i",         0},
    {"gentil",     "Z a~ t ' i",        0},
    {"hiver",      "i v ' E r",         0},
    {"huit",       "H ' i t",           0},
    {"monsieur",   "m @ s j ' 2",       0},
    {"oignon",     "O J ' o~",          0},
    {"outil",      "u t ' i",           0},
    {"pays",       "p e ' i",           0},
    {"poêle",      "p w ' a l",         0},
    {"seconde",    "s @ g ' o~ d",      0},
    {"sept",       "s ' E t",           0},
    {"six",        "s ' i s",           0},
    {"tabac",      "t a b ' a",         0},
    {"trop",       "t r ' o",           0},
    {"vingt",      "v ' e~",            0},
    {"œufs",       "' 2",               0},
};

const size_t DICT_FR_FR_SIZE = sizeof(DICT_FR_FR) / sizeof(DICT_FR_FR[0]);

/* ========================================================================
 * 3. French Text Normalizer
 * ======================================================================== */

static const mg2p_abbrev_entry_t FR_ABBREVS[] = {
    {"Mlle.", "mademoiselle", false},
    {"Mlle", "mademoiselle", false},
    {"Mme.", "madame", false},
    {"Mme", "madame", false},
    {"M.", "monsieur", false},
    {"Dr.", "docteur", false},
    {"Prof.", "professeur", false},
    {"p. ex.", "par exemple", false},
    {"etc.", "et cetera", false},
    {"km/h", "kilomètres par heure", false},
    {"To", "téraoctets", true},
    {"Go", "gigaoctets", true},
    {"Mo", "mégaoctets", true},
    {"Ko", "kilooctets", true},
    {"ko", "kilooctets", true},
    {"TB", "térabytes", true},
    {"GB", "gigabytes", true},
    {"MB", "mégabytes", true},
    {"KB", "kilobytes", true},
    {"GHz", "gigahertz", true},
    {"MHz", "mégahertz", true},
    {"kHz", "kilohertz", true},
    {"Hz", "hertz", true},
    {"ms", "millisecondes", true},
    {"dB", "décibels", true},
    {"km", "kilomètres", true},
    {"cm", "centimètres", true},
    {"mm", "millimètres", true},
    {"kg", "kilogrammes", true},
};

static const char* const FR_UNITS[] = {
    "", "un", "deux", "trois", "quatre", "cinq", "six", "sept", "huit", "neuf",
    "dix", "onze", "douze", "treize", "quatorze", "quinze", "seize",
    "dix-sept", "dix-huit", "dix-neuf"
};
static const char* const FR_TENS[] = {
    "", "", "vingt", "trente", "quarante", "cinquante", "soixante"
};

static mg2p_err_t fr_sub_100(int n, char* out, size_t out_size) {
    if (n <= 0 || n >= 100) return MG2P_OK;
    if (n < 20) return (strlcat(out, FR_UNITS[n], out_size) < out_size) ? MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    if (n < 70) {
        int t = n / 10, u = n % 10;
        if (strlcat(out, FR_TENS[t], out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        if (u == 1) {
            if (strlcat(out, " et un", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        } else if (u > 1) {
            if (strlcat(out, " ", out_size) >= out_size || strlcat(out, FR_UNITS[u], out_size) >= out_size)
                return MG2P_ERR_BUFFER_TOO_SMALL;
        }
        return MG2P_OK;
    }
    if (n < 80) {
        if (strlcat(out, "soixante ", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        return (strlcat(out, FR_UNITS[n - 60], out_size) < out_size) ? MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    }
    if (n == 80) return (strlcat(out, "quatre vingt", out_size) < out_size) ? MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    if (strlcat(out, "quatre vingt ", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
    return (strlcat(out, FR_UNITS[n - 80], out_size) < out_size) ? MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
}

static mg2p_err_t fr_sub_1000(int n, char* out, size_t out_size) {
    int h = n / 100, rem = n % 100;
    if (h > 0) {
        if (h > 1) {
            if (strlcat(out, FR_UNITS[h], out_size) >= out_size || strlcat(out, " ", out_size) >= out_size)
                return MG2P_ERR_BUFFER_TOO_SMALL;
        }
        if (strlcat(out, "cent", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        if (rem > 0 && strlcat(out, " ", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
    }
    return fr_sub_100(rem, out, out_size);
}

static mg2p_err_t fr_number_to_words(int64_t number, char* out, size_t out_size) {
    if (!out || out_size == 0) return MG2P_ERR_INVALID_ARG;
    out[0] = '\0';
    if (number == 0) { strlcpy(out, "zéro", out_size); return MG2P_OK; }
    if (number < 0) { if (strlcat(out, "moins ", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL; number = -number; }
    if (number > 999999) return MG2P_ERR_NOT_SUPPORTED;
    int th = (int)(number / 1000), rem = (int)(number % 1000);
    if (th > 0) {
        if (th > 1) {
            mg2p_err_t err = fr_sub_1000(th, out, out_size);
            if (err != MG2P_OK) return err;
            if (strlcat(out, " ", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        }
        if (strlcat(out, "mille", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        if (rem > 0 && strlcat(out, " ", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
    }
    if (rem > 0) return fr_sub_1000(rem, out, out_size);
    return MG2P_OK;
}

static mg2p_err_t fr_expand_symbol(const char* sym, char* out, size_t out_size, size_t* consumed) {
    if ((unsigned char)sym[0] == 0xE2 && (unsigned char)sym[1] == 0x82 && (unsigned char)sym[2] == 0xAC) {
        *consumed = 3;
        return (strlcpy(out, "euros", out_size) < out_size) ? MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    }
    if (sym[0] == '%') {
        *consumed = 1;
        return (strlcpy(out, "pour cent", out_size) < out_size) ? MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    }
    return MG2P_ERR_NOT_FOUND;
}

const mg2p_normalize_ops_t MG2P_NORMALIZE_FR_FR = {
    .locale = "fr-FR",
    .abbrevs = FR_ABBREVS,
    .num_abbrevs = sizeof(FR_ABBREVS) / sizeof(FR_ABBREVS[0]),
    .number_to_words = fr_number_to_words,
    .expand_symbol = fr_expand_symbol,
};

/* ========================================================================
 * 4. Rule-First Metropolitan French G2P Engine
 * ======================================================================== */

static size_t decode_fr_lower(const char* word, uint32_t* cps, size_t max_cps) {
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
            else if (cp == 0x152) cp = 0x153; /* Œ -> œ */
        } else {
            p++;
            continue;
        }
        if (cp != '\'' && cp != '-') cps[n++] = cp;
    }
    return n;
}

static bool fr_is_vowel(uint32_t c) {
    return c=='a'||c=='e'||c=='i'||c=='o'||c=='u'||c=='y'||
           c==0xE0||c==0xE2||c==0xE8||c==0xE9||c==0xEA||c==0xEB||
           c==0xEE||c==0xEF||c==0xF4||c==0xF9||c==0xFB||c==0xFC||c==0x153;
}

static bool fr_is_front(uint32_t c) {
    return c=='e'||c=='i'||c=='y'||c==0xE8||c==0xE9||c==0xEA||c==0xEB||c==0xEE||c==0xEF;
}

static bool fr_nasal_coda_ok(const uint32_t* cps, size_t len, size_t nasal_idx) {
    /* Nasalizes only if n/m is word-final or followed by a consonant != n, m */
    if (nasal_idx + 1 >= len) return true;
    uint32_t after = cps[nasal_idx + 1];
    if (fr_is_vowel(after)) return false;
    if (after == 'n' || after == 'm') return false;
    return true;
}

typedef struct { char tok[8]; bool is_v; } fr_seg_t;
static void fr_push(fr_seg_t* s, size_t* n, size_t max_n, const char* tok, bool is_v) {
    if (*n >= max_n) return;
    strlcpy(s[*n].tok, tok, sizeof(s[*n].tok));
    s[*n].is_v = is_v;
    (*n)++;
}

mg2p_err_t mg2p_fr_FR_text_to_phonemes(const char* text, char* out, size_t out_size) {
    if (!text || !out || out_size == 0) return MG2P_ERR_INVALID_ARG;
    out[0] = '\0';

    uint32_t cps[128];
    size_t len = decode_fr_lower(text, cps, 127);
    if (len == 0) return MG2P_OK;

    fr_seg_t segs[128];
    size_t sc = 0;

    for (size_t i = 0; i < len; ) {
        size_t rem = len - i;
        uint32_t c = cps[i];
        uint32_t n1 = (i + 1 < len) ? cps[i + 1] : 0;
        uint32_t n2 = (i + 2 < len) ? cps[i + 2] : 0;
        uint32_t n3 = (i + 3 < len) ? cps[i + 3] : 0;
        uint32_t p1 = (i > 0) ? cps[i - 1] : 0;

        /* Productive terminal suffixes */
        if (i >= 2 && rem == 4 && c=='t' && n1=='i' && n2=='o' && n3=='n') {
            fr_push(segs, &sc, 128, (p1 == 's') ? "t" : "s", false);
            fr_push(segs, &sc, 128, "j", false);
            fr_push(segs, &sc, 128, "o~", true);
            i += 4; continue;
        }
        if (i >= 2 && rem == 5 && c=='t' && n1=='i' && n2=='o' && n3=='n' && cps[i+4]=='s') {
            fr_push(segs, &sc, 128, (p1 == 's') ? "t" : "s", false);
            fr_push(segs, &sc, 128, "j", false);
            fr_push(segs, &sc, 128, "o~", true);
            i += 5; continue;
        }
        /* 3rd-person plural verb endings: -aient# -> [ɛ], -èrent# -> [ɛʁ], silent -ent# on verbs */
        if (i >= 2 && rem == 5 && c=='a' && n1=='i' && n2=='e' && n3=='n' && cps[i+4]=='t') {
            fr_push(segs, &sc, 128, "E", true);
            i += 5; continue;
        }
        if (i >= 2 && rem == 5 && c==0xE8 && n1=='r' && n2=='e' && n3=='n' && cps[i+4]=='t') {
            fr_push(segs, &sc, 128, "E", true);
            fr_push(segs, &sc, 128, "r", false);
            i += 5; continue;
        }
        if (i >= 3 && rem == 3 && c=='e' && n1=='n' && n2=='t' && p1 != 'm') {
            /* Silent 3pl verb -ent# (when not -ment, and preceded by conjugated stem pattern) */
            uint32_t p2 = (i >= 2) ? cps[i - 2] : 0;
            bool double_c = (p1 == p2 && !fr_is_vowel(p1));
            bool verb_stem = double_c || p1=='i' || p1=='o' || p1=='u' || p1=='y' ||
                             p1=='s' || p1=='r' || p1=='v' || p1=='z' || p1=='g' ||
                             p1=='b' || p1=='f' || p1=='p' || p1=='l' || p1=='n' || p1=='h' ||
                             (p1=='d' && len >= 6) || (p1=='t' && len >= 7) || (p1=='c' && len >= 7);
            if (verb_stem) {
                i += 3; continue;
            }
        }
        /* 2pl -iez# -> [je]/[ije] and 1pl -ions# -> [jɔ̃]/[ijɔ̃] */
        if (i >= 2 && rem == 3 && c=='i' && n1=='e' && n2=='z') {
            uint32_t p2 = cps[i - 2];
            bool obs_liq = ((p1 == 'r' || p1 == 'l') && !fr_is_vowel(p2) && p2 != p1);
            if (obs_liq) fr_push(segs, &sc, 128, "i", true);
            fr_push(segs, &sc, 128, "j", false);
            fr_push(segs, &sc, 128, "e", true);
            i += 3; continue;
        }
        if (i >= 2 && rem == 4 && c=='i' && n1=='o' && n2=='n' && n3=='s') {
            uint32_t p2 = cps[i - 2];
            bool obs_liq = ((p1 == 'r' || p1 == 'l') && !fr_is_vowel(p2) && p2 != p1);
            if (obs_liq) fr_push(segs, &sc, 128, "i", true);
            fr_push(segs, &sc, 128, "j", false);
            fr_push(segs, &sc, 128, "o~", true);
            i += 4; continue;
        }
        /* Medial e-muet syncope before -ment# / -ments# after single onset or vowel (abolissement(s) -> abɔlismɑ̃, aboiements -> abwamɑ̃) */
        if (i >= 3 && (rem == 5 || (rem == 6 && cps[i+5] == 's')) &&
            c=='e' && n1=='m' && n2=='e' && n3=='n' && cps[i+4]=='t') {
            uint32_t p2 = cps[i - 2];
            bool ok_onset = fr_is_vowel(p1) || fr_is_vowel(p2) || (p1 == p2);
            if (ok_onset) {
                fr_push(segs, &sc, 128, "m", false);
                fr_push(segs, &sc, 128, "a~", true);
                i += rem; continue;
            }
        }
        if (i >= 2 && rem == 2 && c=='e' && n1=='r') {
            /* Infinitive / noun -er -> [e] (parler, manger, premier) */
            fr_push(segs, &sc, 128, "e", true);
            i += 2; continue;
        }
        if (i >= 2 && rem == 2 && c=='e' && n1=='z') {
            fr_push(segs, &sc, 128, "e", true);
            i += 2; continue;
        }
        if (i >= 2 && rem == 2 && c=='e' && n1=='s') {
            /* Silent plural -es (tables, livres) */
            i += 2; continue;
        }
        /* Latinate -ti- + vowel -> [sj] (abbatial, national, essentiel, patient) */
        if (i >= 2 && rem >= 4 && c=='t' && n1=='i' && p1 != 's' && p1 != 'x' &&
            ((n2=='a' && n3=='l') || (n2=='e' && (n3=='l' || n3=='n' || n3=='u')) ||
             (n2=='o' && n3=='n') || (n2=='a' && n3=='i'))) {
            fr_push(segs, &sc, 128, "s", false);
            fr_push(segs, &sc, 128, "j", false);
            i += 2; continue;
        }

        /* Trigraphs */
        if (rem >= 3 && c=='e' && n1=='a' && n2=='u') {
            fr_push(segs, &sc, 128, "o", true);
            i += 3; continue;
        }
        if (rem >= 3 && c=='o' && n1=='y' && fr_is_vowel(n2)) {
            fr_push(segs, &sc, 128, "w", false);
            fr_push(segs, &sc, 128, "a", true);
            fr_push(segs, &sc, 128, "j", false);
            i += 2; continue;
        }
        if (rem >= 3 && c=='a' && n1=='y' && fr_is_vowel(n2)) {
            fr_push(segs, &sc, 128, "E", true);
            fr_push(segs, &sc, 128, "j", false);
            i += 2; continue;
        }
        if (rem >= 3 && c=='u' && n1=='y' && fr_is_vowel(n2)) {
            fr_push(segs, &sc, 128, "H", false);
            fr_push(segs, &sc, 128, "i", true);
            fr_push(segs, &sc, 128, "j", false);
            i += 2; continue;
        }
        if (rem >= 3 && ((c=='a'||c=='e') && n1=='i' && (n2=='n'||n2=='m')) && fr_nasal_coda_ok(cps, len, i + 2)) {
            fr_push(segs, &sc, 128, "e~", true);
            i += 3; continue;
        }
        if (rem >= 3 && c=='o' && n1=='i' && n2=='n' && fr_nasal_coda_ok(cps, len, i + 2)) {
            fr_push(segs, &sc, 128, "w", false);
            fr_push(segs, &sc, 128, "e~", true);
            i += 3; continue;
        }
        if (rem >= 3 && c=='i' && n1=='e' && n2=='n' && fr_nasal_coda_ok(cps, len, i + 2)) {
            fr_push(segs, &sc, 128, "j", false);
            fr_push(segs, &sc, 128, "e~", true);
            i += 3; continue;
        }
        if (rem >= 5 && c=='o' && n1=='u' && n2=='i' && n3=='l' && cps[i+4]=='l') {
            fr_push(segs, &sc, 128, "u", true);
            fr_push(segs, &sc, 128, "j", false);
            i += 5; continue;
        }
        if (rem >= 5 && (c=='e' || c==0x153) && n1=='u' && n2=='i' && n3=='l' && cps[i+4]=='l') {
            fr_push(segs, &sc, 128, "9", true);
            fr_push(segs, &sc, 128, "j", false);
            i += 5; continue;
        }
        if (rem >= 4 && c=='a' && n1=='i' && n2=='l' && n3=='l') {
            fr_push(segs, &sc, 128, "a", true);
            fr_push(segs, &sc, 128, "j", false);
            i += 4; continue;
        }
        if (rem >= 4 && c=='e' && n1=='i' && n2=='l' && n3=='l') {
            fr_push(segs, &sc, 128, "E", true);
            fr_push(segs, &sc, 128, "j", false);
            i += 4; continue;
        }
        if (rem == 3 && c=='e' && n1=='i' && n2=='l') {
            fr_push(segs, &sc, 128, "E", true);
            fr_push(segs, &sc, 128, "j", false);
            i += 3; continue;
        }
        if (rem == 3 && c=='a' && n1=='i' && n2=='l') {
            fr_push(segs, &sc, 128, "a", true);
            fr_push(segs, &sc, 128, "j", false);
            i += 3; continue;
        }
        if (rem >= 3 && c=='i' && n1=='l' && n2=='l' && i > 0) {
            bool keep_il = (p1 == 'v') || (p1 == 'm' && (i == 1 || (i >= 2 && cps[i-2] != 'a' && cps[i-2] != 'e'))) ||
                           (i >= 6 && p1 == 'u' && cps[i-2] == 'q' && cps[i-3] == 'n' && cps[i-4] == 'a');
            if (keep_il) {
                fr_push(segs, &sc, 128, "i", true);
                fr_push(segs, &sc, 128, "l", false);
            } else {
                if (!fr_is_vowel(p1)) fr_push(segs, &sc, 128, "i", true);
                fr_push(segs, &sc, 128, "j", false);
            }
            i += 3; continue;
        }
        if (rem >= 3 && (c=='o' && n1=='e' && n2=='u')) {
            fr_push(segs, &sc, 128, (i + 3 < len && !fr_is_vowel(n3)) ? "9" : "2", true);
            i += 3; continue;
        }

        /* Nasal vowel digraphs */
        if (rem >= 2 && (c=='a' || c=='e') && (n1=='n' || n1=='m') && fr_nasal_coda_ok(cps, len, i + 1)) {
            fr_push(segs, &sc, 128, "a~", true);
            i += 2; continue;
        }
        if (rem >= 2 && (c=='i' || c=='y') && (n1=='n' || n1=='m') && fr_nasal_coda_ok(cps, len, i + 1)) {
            fr_push(segs, &sc, 128, "e~", true);
            i += 2; continue;
        }
        if (rem >= 2 && c=='o' && (n1=='n' || n1=='m') && fr_nasal_coda_ok(cps, len, i + 1)) {
            fr_push(segs, &sc, 128, "o~", true);
            i += 2; continue;
        }
        if (rem >= 2 && c=='u' && (n1=='n' || n1=='m') && fr_nasal_coda_ok(cps, len, i + 1)) {
            fr_push(segs, &sc, 128, "9~", true);
            i += 2; continue;
        }

        /* Oral vowel digraphs */
        if (rem >= 2 && c=='o' && n1=='u') {
            fr_push(segs, &sc, 128, (n2 && fr_is_vowel(n2) && n2 != 'e') ? "w" : "u", !(n2 && fr_is_vowel(n2) && n2 != 'e'));
            i += 2; continue;
        }
        if (rem >= 2 && c=='a' && n1=='u') { fr_push(segs, &sc, 128, "o", true); i += 2; continue; }
        if (rem >= 2 && c=='o' && n1=='i') {
            fr_push(segs, &sc, 128, "w", false);
            fr_push(segs, &sc, 128, "a", true);
            i += 2; continue;
        }
        if (rem >= 2 && (c=='a' || c=='e') && n1=='i') { fr_push(segs, &sc, 128, "E", true); i += 2; continue; }
        if (rem >= 2 && (c=='e' || c==0x153) && n1=='u') {
            bool open_eu = (n2 == 'r' || n2 == 'l' || n2 == 'f' || n2 == 'v');
            fr_push(segs, &sc, 128, open_eu ? "9" : "2", true);
            i += 2; continue;
        }
        if (rem >= 2 && c=='u' && n1=='i') {
            fr_push(segs, &sc, 128, "H", false);
            fr_push(segs, &sc, 128, "i", true);
            i += 2; continue;
        }

        /* Consonant digraphs */
        if (rem >= 2 && c=='c' && n1=='h') {
            /* Greek ch before consonant (r, l, n, t, s -> chronique, technique, psychologie, orchestre) -> /k/ */
            bool greek_k = (n2 == 'r' || n2 == 'l' || n2 == 'n' || n2 == 't' || n2 == 's');
            fr_push(segs, &sc, 128, greek_k ? "k" : "S", false);
            i += 2; continue;
        }
        if (rem >= 2 && c=='p' && n1=='h') { fr_push(segs, &sc, 128, "f", false); i += 2; continue; }
        if (rem >= 2 && c=='g' && n1=='n') { fr_push(segs, &sc, 128, "J", false); i += 2; continue; }
        if (rem >= 2 && c=='q' && n1=='u') { fr_push(segs, &sc, 128, "k", false); i += 2; continue; }
        if (rem >= 2 && c=='g' && n1=='u' && fr_is_front(n2)) { fr_push(segs, &sc, 128, "g", false); i += 2; continue; }
        if (rem >= 2 && c=='g' && n1=='e' && (n2=='a' || n2=='o' || n2=='u')) { fr_push(segs, &sc, 128, "Z", false); i += 2; continue; }
        if (c == 'h') { i++; continue; }

        /* Single vowels */
        if (c == 0xE9) { fr_push(segs, &sc, 128, "e", true); i++; continue; } /* é */
        if (c == 0xE8 || c == 0xEA || c == 0xEB) { fr_push(segs, &sc, 128, "E", true); i++; continue; } /* è ê ë */
        if (c == 'a' || c == 0xE0 || c == 0xE2) {
            fr_push(segs, &sc, 128, "a", true);
            if (c == 'a' && n1 == 'a') i += 2; else i++;
            continue;
        }
        if (c == 'e') {
            if (i == len - 1) {
                /* Final e muet (silent if polysyllable, schwa in monosyllables like le, de, je, me, que) */
                bool has_v = false;
                for (size_t k = 0; k < sc; k++) if (segs[k].is_v) { has_v = true; break; }
                if (!has_v) fr_push(segs, &sc, 128, "@", true);
            } else if (!fr_is_vowel(n1) && (n2 && !fr_is_vowel(n2) && (n2 == n1 || (n2 != 'r' && n2 != 'l')))) {
                /* Closed syllable e -> ɛ (merci, belle, terre, guerre) */
                fr_push(segs, &sc, 128, "E", true);
            } else if (i + 1 == len - 1 && (n1 == 't' || n1 == 'l' || n1 == 'r' || n1 == 'c' || n1 == 's')) {
                fr_push(segs, &sc, 128, "E", true);
            } else {
                fr_push(segs, &sc, 128, "@", true);
            }
            i++; continue;
        }
        if (c == 'i' || c == 0xEE || c == 0xEF) {
            /* Glide [j] before pronounced vowel (e.g. -ier, -iel, -ié, -ion, -ia, -io), except silent -ie# / -ies#
             * and learned prefixes (anti-, semi-, multi-, archi-, mini-) before vowel */
            bool silent_final_e = (n1 == 'e' && (i + 2 == len || (i + 3 == len && n2 == 's')));
            uint32_t p2 = (i >= 2) ? cps[i - 2] : 0;
            bool obstruent_liquid = ((p1 == 'r' || p1 == 'l') && i >= 2 && !fr_is_vowel(p2) && p2 != p1);
            bool prefix_i = (i == 3 && cps[0]=='a' && cps[1]=='n' && cps[2]=='t') ||
                            (i == 3 && cps[0]=='s' && cps[1]=='e' && cps[2]=='m') ||
                            (i == 3 && cps[0]=='m' && cps[1]=='i' && cps[2]=='n') ||
                            (i == 4 && cps[0]=='m' && cps[1]=='u' && cps[2]=='l' && cps[3]=='t') ||
                            (i == 4 && cps[0]=='a' && cps[1]=='r' && cps[2]=='c' && cps[3]=='h');
            if (c == 'i' && n1 && fr_is_vowel(n1) && !silent_final_e && !obstruent_liquid && !prefix_i) {
                fr_push(segs, &sc, 128, "j", false);
            } else {
                fr_push(segs, &sc, 128, "i", true);
            }
            i++; continue;
        }
        if (c == 'y') { fr_push(segs, &sc, 128, (n1 && fr_is_vowel(n1)) ? "j" : "i", !(n1 && fr_is_vowel(n1))); i++; continue; }
        if (c == 'o') {
            fr_push(segs, &sc, 128, (i == len - 1 || n1 == 's' || n1 == 'z') ? "o" : "O", true);
            i++; continue;
        }
        if (c == 0xF4) { fr_push(segs, &sc, 128, "o", true); i++; continue; } /* ô */
        if (c == 'u' || c == 0xF9 || c == 0xFB || c == 0xFC) {
            bool silent_final_e = (n1 == 'e' && (i + 2 == len || (i + 3 == len && n2 == 's')));
            if (c == 'u' && n1 && fr_is_vowel(n1) && !silent_final_e && n1 != 'u') {
                fr_push(segs, &sc, 128, "H", false);
            } else {
                fr_push(segs, &sc, 128, "y", true);
            }
            i++; continue;
        }
        if (c == 0x153) { fr_push(segs, &sc, 128, "9", true); i++; continue; } /* œ */

        /* Silent final consonants and plural -ts/-ds/-ps/-gs (chants, parents, grands, champs, longs) */
        if (i == len - 2 && n1 == 's' && (c == 't' || c == 'd' || c == 'p' || c == 'g')) {
            i += 2; continue;
        }
        if (i == len - 1 && (c=='t' || c=='d' || c=='s' || c=='x' || c=='z' || c=='p' || c=='g' ||
                             (c=='c' && p1 == 'n'))) {
            i++; continue;
        }

        /* Simplify double consonants in French */
        if (c == n1 && !fr_is_vowel(c) && c != 'c') { i++; continue; }

        if (c == 0xE7) { fr_push(segs, &sc, 128, "s", false); i++; continue; } /* ç */
        if (c == 'c') {
            if (n1 == 'c') {
                if (fr_is_front(n2)) {
                    fr_push(segs, &sc, 128, "k", false);
                    fr_push(segs, &sc, 128, "s", false);
                } else {
                    /* accommoder, accréditer, accord, occuper -> single /k/ */
                    fr_push(segs, &sc, 128, "k", false);
                }
                i += 2; continue;
            }
            fr_push(segs, &sc, 128, fr_is_front(n1) ? "s" : "k", false);
            i++; continue;
        }
        if (c == 'g') { fr_push(segs, &sc, 128, fr_is_front(n1) ? "Z" : "g", false); i++; continue; }
        if (c == 'j') { fr_push(segs, &sc, 128, "Z", false); i++; continue; }
        if (c == 's') {
            bool intervocalic = (i > 0 && fr_is_vowel(p1) && fr_is_vowel(n1) && n1 != 's');
            fr_push(segs, &sc, 128, intervocalic ? "z" : "s", false);
            i++; continue;
        }
        if (c == 'x') {
            bool gz = (i == 1 && p1 == 'e' && fr_is_vowel(n1));
            fr_push(segs, &sc, 128, gz ? "g" : "k", false);
            fr_push(segs, &sc, 128, gz ? "z" : "s", false);
            i++; continue;
        }
        if (c == 'q') { fr_push(segs, &sc, 128, "k", false); i++; continue; }
        if (c == 'w') { fr_push(segs, &sc, 128, "w", false); i++; continue; }
        if (c=='p'||c=='b'||c=='t'||c=='d'||c=='k'||c=='f'||c=='v'||c=='z'||c=='m'||c=='n'||c=='l'||c=='r') {
            char cb[2] = {(char)c, '\0'};
            fr_push(segs, &sc, 128, cb, false);
            i++; continue;
        }
        i++;
    }

    /* French oxytonic stress: always on the final pronounced vowel */
    int last_v = -1;
    for (size_t i = 0; i < sc; i++) {
        if (segs[i].is_v) last_v = (int)i;
    }

    size_t opos = 0;
    for (size_t i = 0; i < sc; i++) {
        if (opos > 0) {
            if (opos + 1 >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
            out[opos++] = ' ';
        }
        if ((int)i == last_v) {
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

mg2p_err_t mg2p_fr_FR_apply_phonology(char* phonemes, size_t buf_size) {
    if (!phonemes || buf_size == 0) return MG2P_ERR_INVALID_ARG;
    return MG2P_OK;
}
