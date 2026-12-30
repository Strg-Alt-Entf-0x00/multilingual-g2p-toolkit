/**
 * @file pt_BR_pack.c
 * @brief Complete Rule-First Brazilian Portuguese (pt-BR) G2P Locale Pack
 *
 * Implements standard Brazilian Portuguese (São Paulo / Rio consensus) G2P:
 * - Oral + 5 nasal vowels (ɐ̃, ẽ, ĩ, õ, ũ) + nasal diphthongs (-ão -> ɐ̃w̃, -õe -> õj̃)
 * - Digraphs: lh -> ʎ, nh -> ɲ, ch -> ʃ, rr / initial r -> ʁ, intervocalic r -> ɾ
 * - Palatalization of /t, d/ before [i] (including unstressed final -te/-de) -> [tʃ, dʒ]
 * - Coda-L vocalization (/l/ -> [w] in syllable coda, e.g. Brasil -> [bɾaˈziw])
 * - Unstressed final vowel raising (final -e -> [i], final -o -> [u], final -a -> [ɐ])
 * - Exact Portuguese stress assignment (explicit á/é/í/ó/ú/â/ê/ô/ã/õ > final
 *   vs penultimate rules)
 */

#include "mg2p_internal.h"
#include "mg2p_normalize.h"
#include <string.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>

const mg2p_phoneme_t MG2P_PHONEMES_PT_BR[46] = {
    {"\x01", 1,  MG2P_PHONEME_INVALID,    NULL, 0, 0, NULL},
    {"%",    2,  MG2P_PHONEME_STRESS,     NULL, 1, 0, NULL},
    {",",    4,  MG2P_PHONEME_STRESS,     NULL, 5, 0, NULL},
    {"'",    6,  MG2P_PHONEME_STRESS,     NULL, 4, 0, NULL},
    {"_",    10, MG2P_PHONEME_PAUSE,      NULL, 0, 0, NULL},
    {":",    12, MG2P_PHONEME_INVALID,    NULL, 0, 0, NULL},
    /* Oral vowels */
    {"a",    20, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"6",    21, MG2P_PHONEME_VOWEL,      NULL, 0, MG2P_PHONEME_FLAG_UNSTRESSED, NULL}, /* ɐ */
    {"e",    22, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"E",    23, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ɛ */
    {"i",    24, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"o",    25, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"O",    26, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ɔ */
    {"u",    27, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    /* Nasal vowels */
    {"6~",   28, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ɐ̃ */
    {"e~",   29, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ẽ */
    {"i~",   30, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ĩ */
    {"o~",   31, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* õ */
    {"u~",   32, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ũ */
    /* Glides */
    {"j",    33, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL},
    {"w",    34, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL},
    {"j~",   35, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL}, /* j̃ */
    {"w~",   36, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL}, /* w̃ */
    /* Consonants */
    {"p",    40, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL},
    {"b",    41, MG2P_PHONEME_VSTOP,      NULL, 0, 0, NULL},
    {"t",    42, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL},
    {"d",    43, MG2P_PHONEME_VSTOP,      NULL, 0, 0, NULL},
    {"k",    44, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL},
    {"g",    45, MG2P_PHONEME_VSTOP,      NULL, 0, 0, NULL},
    {"tS",   46, MG2P_PHONEME_AFFRICATE,  NULL, 0, 0, NULL}, /* tʃ */
    {"dZ",   47, MG2P_PHONEME_AFFRICATE,  NULL, 0, 0, NULL}, /* dʒ */
    {"f",    48, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL},
    {"v",    49, MG2P_PHONEME_VFRICATIVE, NULL, 0, 0, NULL},
    {"s",    50, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL},
    {"z",    51, MG2P_PHONEME_VFRICATIVE, NULL, 0, 0, NULL},
    {"S",    52, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL}, /* ʃ */
    {"Z",    53, MG2P_PHONEME_VFRICATIVE, NULL, 0, 0, NULL}, /* ʒ */
    {"m",    54, MG2P_PHONEME_NASAL,      NULL, 0, 0, NULL},
    {"n",    55, MG2P_PHONEME_NASAL,      NULL, 0, 0, NULL},
    {"J",    56, MG2P_PHONEME_NASAL,      NULL, 0, 0, NULL}, /* ɲ */
    {"l",    57, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL},
    {"L",    58, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL}, /* ʎ */
    {"r",    59, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL}, /* ɾ */
    {"R",    60, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL}, /* ʁ */
    {"ks",   61, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL},
    {"h",    62, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL},
};

const size_t MG2P_NUM_PHONEMES_PT_BR = 46;

static const struct { const char* m; const char* ipa; } PT_IPA_MAP[] = {
    {"a", "a"},   {"6", "ɐ"},   {"e", "e"},   {"E", "ɛ"},   {"i", "i"},
    {"o", "o"},   {"O", "ɔ"},   {"u", "u"},
    {"6~", "ɐ̃"},  {"e~", "ẽ"},  {"i~", "ĩ"},  {"o~", "õ"},  {"u~", "ũ"},
    {"j", "j"},   {"w", "w"},   {"j~", "j̃"},  {"w~", "w̃"},
    {"p", "p"},   {"b", "b"},   {"t", "t"},   {"d", "d"},   {"k", "k"},  {"g", "ɡ"},
    {"tS", "tʃ"}, {"dZ", "dʒ"}, {"f", "f"},   {"v", "v"},   {"s", "s"},  {"z", "z"},
    {"S", "ʃ"},   {"Z", "ʒ"},   {"m", "m"},   {"n", "n"},   {"J", "ɲ"},
    {"l", "l"},   {"L", "ʎ"},   {"r", "ɾ"},   {"R", "ʁ"},   {"ks", "ks"}, {"h", "h"},
};

const char* mg2p_pt_BR_ipa_lookup(const char* mnemonic) {
    if (!mnemonic) return NULL;
    for (size_t i = 0; i < sizeof(PT_IPA_MAP) / sizeof(PT_IPA_MAP[0]); i++) {
        if (strcmp(PT_IPA_MAP[i].m, mnemonic) == 0) return PT_IPA_MAP[i].ipa;
    }
    return NULL;
}

const mg2p_dict_entry_t DICT_PT_BR[] = {
    {"fixo",     "f ' i k s u",     0},
    {"internet", "i~ t e R n ' E tS i", 0},
    {"muito",    "m ' u~ j~ t u",   0},
    {"próximo",  "p r ' O s i m u", 0},
    {"software", "s ' O f tS i w E R", 0},
    {"texto",    "t ' e s t u",     0},
    {"trouxe",   "t r ' o w s i",   0},
    {"táxi",     "t ' a k s i",     0},
};

const size_t DICT_PT_BR_SIZE = sizeof(DICT_PT_BR) / sizeof(DICT_PT_BR[0]);

static const mg2p_abbrev_entry_t PT_ABBREVS[] = {
    {"Sra.", "senhora", false},
    {"Sr.", "senhor", false},
    {"Dra.", "doutora", false},
    {"Dr.", "doutor", false},
    {"Prof.", "professor", false},
    {"p. ex.", "por exemplo", false},
    {"etc.", "etcétera", false},
    {"km/h", "quilômetros por hora", false},
    {"TB", "terabytes", true},
    {"GB", "gigabytes", true},
    {"MB", "megabytes", true},
    {"KB", "quilobytes", true},
    {"kB", "quilobytes", true},
    {"GHz", "gigahertz", true},
    {"MHz", "megahertz", true},
    {"kHz", "quilohertz", true},
    {"Hz", "hertz", true},
    {"ms", "milissegundos", true},
    {"dB", "decibéis", true},
    {"km", "quilômetros", true},
    {"cm", "centímetros", true},
    {"mm", "milímetros", true},
    {"kg", "quilogramas", true},
};

static const char* const PT_UNITS[] = {
    "", "um", "dois", "três", "quatro", "cinco", "seis", "sete", "oito", "nove",
    "dez", "onze", "doze", "treze", "catorze", "quinze", "dezesseis", "dezessete", "dezoito", "dezenove"
};
static const char* const PT_TENS[] = {
    "", "", "vinte", "trinta", "quarenta", "cinquenta", "sessenta", "setenta", "oitenta", "noventa"
};
static const char* const PT_HUNDREDS[] = {
    "", "cento", "duzentos", "trezentos", "quatrocentos", "quinhentos",
    "seiscentos", "setecentos", "oitocentos", "novecentos"
};

static mg2p_err_t pt_sub_1000(int n, char* out, size_t out_size) {
    if (n == 100) return (strlcat(out, "cem", out_size) < out_size) ? MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    int h = n / 100, rem = n % 100;
    if (h > 0) {
        if (strlcat(out, PT_HUNDREDS[h], out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        if (rem > 0 && strlcat(out, " e ", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
    }
    if (rem > 0) {
        if (rem < 20) {
            if (strlcat(out, PT_UNITS[rem], out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        } else {
            int t = rem / 10, u = rem % 10;
            if (strlcat(out, PT_TENS[t], out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
            if (u > 0 && (strlcat(out, " e ", out_size) >= out_size || strlcat(out, PT_UNITS[u], out_size) >= out_size))
                return MG2P_ERR_BUFFER_TOO_SMALL;
        }
    }
    return MG2P_OK;
}

static mg2p_err_t pt_number_to_words(int64_t number, char* out, size_t out_size) {
    if (!out || out_size == 0) return MG2P_ERR_INVALID_ARG;
    out[0] = '\0';
    if (number == 0) { strlcpy(out, "zero", out_size); return MG2P_OK; }
    if (number < 0) { if (strlcat(out, "menos ", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL; number = -number; }
    if (number > 999999) return MG2P_ERR_NOT_SUPPORTED;
    int th = (int)(number / 1000), rem = (int)(number % 1000);
    if (th > 0) {
        if (th > 1) {
            mg2p_err_t err = pt_sub_1000(th, out, out_size);
            if (err != MG2P_OK) return err;
            if (strlcat(out, " ", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        }
        if (strlcat(out, "mil", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        if (rem > 0 && strlcat(out, " ", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
    }
    if (rem > 0) return pt_sub_1000(rem, out, out_size);
    return MG2P_OK;
}

static mg2p_err_t pt_expand_symbol(const char* sym, char* out, size_t out_size, size_t* consumed) {
    if (sym[0] == 'R' && sym[1] == '$') {
        *consumed = 2;
        return (strlcpy(out, "reais", out_size) < out_size) ? MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    }
    if ((unsigned char)sym[0] == 0xE2 && (unsigned char)sym[1] == 0x82 && (unsigned char)sym[2] == 0xAC) {
        *consumed = 3;
        return (strlcpy(out, "euros", out_size) < out_size) ? MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    }
    if (sym[0] == '%') {
        *consumed = 1;
        return (strlcpy(out, "por cento", out_size) < out_size) ? MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    }
    return MG2P_ERR_NOT_FOUND;
}

const mg2p_normalize_ops_t MG2P_NORMALIZE_PT_BR = {
    .locale = "pt-BR",
    .abbrevs = PT_ABBREVS,
    .num_abbrevs = sizeof(PT_ABBREVS) / sizeof(PT_ABBREVS[0]),
    .number_to_words = pt_number_to_words,
    .expand_symbol = pt_expand_symbol,
};

static size_t decode_pt_lower(const char* word, uint32_t* cps, size_t max_cps) {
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
        } else { p++; continue; }
        if (cp != '\'' && cp != '-') cps[n++] = cp;
    }
    return n;
}

static bool pt_is_vowel(uint32_t c) {
    return c=='a'||c=='e'||c=='i'||c=='o'||c=='u'||
           c==0xE0||c==0xE1||c==0xE2||c==0xE3||
           c==0xE9||c==0xEA||c==0xED||
           c==0xF3||c==0xF4||c==0xF5||c==0xFA;
}

static bool pt_is_accented(uint32_t c) {
    return c==0xE1||c==0xE2||c==0xE9||c==0xEA||c==0xED||c==0xF3||c==0xF4||c==0xFA;
}

static bool pt_is_front(uint32_t c) {
    return c=='e'||c=='i'||c==0xE9||c==0xEA||c==0xED;
}

typedef struct { char tok[8]; bool is_v; bool acc; bool nasal_stress; } pt_seg_t;
static void pt_push(pt_seg_t* s, size_t* n, size_t max_n, const char* tok, bool is_v, bool acc, bool ns) {
    if (*n >= max_n) return;
    strlcpy(s[*n].tok, tok, sizeof(s[*n].tok));
    s[*n].is_v = is_v;
    s[*n].acc = acc;
    s[*n].nasal_stress = ns;
    (*n)++;
}

mg2p_err_t mg2p_pt_BR_text_to_phonemes(const char* text, char* out, size_t out_size) {
    if (!text || !out || out_size == 0) return MG2P_ERR_INVALID_ARG;
    out[0] = '\0';

    uint32_t cps[128];
    size_t len = decode_pt_lower(text, cps, 127);
    if (len == 0) return MG2P_OK;

    pt_seg_t segs[128];
    size_t sc = 0;

    for (size_t i = 0; i < len; ) {
        uint32_t c = cps[i];
        uint32_t n1 = (i + 1 < len) ? cps[i + 1] : 0;
        uint32_t n2 = (i + 2 < len) ? cps[i + 2] : 0;
        uint32_t p1 = (i > 0) ? cps[i - 1] : 0;

        /* Nasal diphthongs with tilde */
        if (c == 0xE3 && n1 == 'o') { /* ão */
            pt_push(segs, &sc, 128, "6~", true, false, true);
            pt_push(segs, &sc, 128, "w~", false, false, false);
            i += 2; continue;
        }
        if (c == 0xE3 && n1 == 'e') { /* ãe */
            pt_push(segs, &sc, 128, "6~", true, false, true);
            pt_push(segs, &sc, 128, "j~", false, false, false);
            i += 2; continue;
        }
        if (c == 0xF5 && n1 == 'e') { /* õe */
            pt_push(segs, &sc, 128, "o~", true, false, true);
            pt_push(segs, &sc, 128, "j~", false, false, false);
            i += 2; continue;
        }
        if (c == 0xE3) { pt_push(segs, &sc, 128, "6~", true, false, true); i++; continue; }
        if (c == 0xF5) { pt_push(segs, &sc, 128, "o~", true, false, true); i++; continue; }

        /* Nasalization before palatal nh (banho, manhã, caminho, -inho/-inha, sonho, punho) */
        if (pt_is_vowel(c) && n1 == 'n' && n2 == 'h') {
            bool acc = pt_is_accented(c);
            if (c=='a'||c==0xE1||c==0xE2) pt_push(segs, &sc, 128, "6~", true, acc, false);
            else if (c=='e'||c==0xE9||c==0xEA) pt_push(segs, &sc, 128, "e~", true, acc, false);
            else if (c=='i'||c==0xED) pt_push(segs, &sc, 128, "i~", true, acc, false);
            else if (c=='o'||c==0xF3||c==0xF4) pt_push(segs, &sc, 128, "o~", true, acc, false);
            else pt_push(segs, &sc, 128, "u~", true, acc, false);
            i++; continue;
        }
        /* Circumflex vowels â/ê/ô before intervocalic m/n are nasalized in Brazilian Portuguese (abadiânia, câmara, ânimo) */
        if ((c == 0xE2 || c == 0xEA || c == 0xF4) && (n1 == 'm' || n1 == 'n') && pt_is_vowel(n2)) {
            const char* nt = (c == 0xE2) ? "6~" : (c == 0xEA ? "e~" : "o~");
            pt_push(segs, &sc, 128, nt, true, true, false);
            i++; continue;
        }

        /* Coda nasalization (V + m/n not followed by vowel or h) */
        if (pt_is_vowel(c) && (n1 == 'm' || n1 == 'n') && (!n2 || (!pt_is_vowel(n2) && n2 != 'h'))) {
            bool acc = pt_is_accented(c);
            if (c=='a'||c==0xE1||c==0xE2) {
                pt_push(segs, &sc, 128, "6~", true, acc, false);
                /* Portuguese word-final -am# (falam, acatam, riam, estavam) -> [ɐ̃w̃] */
                if (n1 == 'm' && i + 2 == len && len >= 3) {
                    pt_push(segs, &sc, 128, "w~", false, false, false);
                }
            }
            else if (c=='e'||c==0xE9||c==0xEA) {
                pt_push(segs, &sc, 128, "e~", true, acc, false);
                if (n1 == 'm' && i + 2 == len) pt_push(segs, &sc, 128, "j~", false, false, false); /* bem, também */
            }
            else if (c=='i'||c==0xED) pt_push(segs, &sc, 128, "i~", true, acc, false);
            else if (c=='o'||c==0xF3||c==0xF4) pt_push(segs, &sc, 128, "o~", true, acc, false);
            else pt_push(segs, &sc, 128, "u~", true, acc, false);
            i += 2; continue;
        }

        /* Oral vowels */
        if (pt_is_vowel(c)) {
            bool acc = pt_is_accented(c);
            if (c == 0xE9) { pt_push(segs, &sc, 128, "E", true, true, false); i++; continue; }
            if (c == 0xF3) { pt_push(segs, &sc, 128, "O", true, true, false); i++; continue; }
            if (c == 0xEA) { pt_push(segs, &sc, 128, "e", true, true, false); i++; continue; }
            if (c == 0xF4) { pt_push(segs, &sc, 128, "o", true, true, false); i++; continue; }
            if (c == 0xE1 || c == 0xE0) { pt_push(segs, &sc, 128, "a", true, acc, false); i++; continue; }
            if (c == 0xE2) { pt_push(segs, &sc, 128, "6", true, true, false); i++; continue; }
            if (c == 0xED) { pt_push(segs, &sc, 128, "i", true, true, false); i++; continue; }
            if (c == 0xFA) { pt_push(segs, &sc, 128, "u", true, true, false); i++; continue; }
            /* Diphthong glides after vowel */
            if ((c == 'i' || c == 'u') && sc > 0 && segs[sc - 1].is_v) {
                pt_push(segs, &sc, 128, (c == 'i') ? "j" : "w", false, false, false);
                i++; continue;
            }
            char vb[2] = {(char)c, '\0'};
            pt_push(segs, &sc, 128, vb, true, acc, false);
            i++; continue;
        }

        /* Digraphs */
        if (c == 'l' && n1 == 'h') { pt_push(segs, &sc, 128, "L", false, false, false); i += 2; continue; }
        if (c == 'n' && n1 == 'h') { pt_push(segs, &sc, 128, "J", false, false, false); i += 2; continue; }
        if (c == 'c' && n1 == 'h') { pt_push(segs, &sc, 128, "S", false, false, false); i += 2; continue; }
        if (c == 'r' && n1 == 'r') { pt_push(segs, &sc, 128, "R", false, false, false); i += 2; continue; }
        if (c == 's' && n1 == 's') { pt_push(segs, &sc, 128, "s", false, false, false); i += 2; continue; }
        if (c == 'q' && n1 == 'u') {
            pt_push(segs, &sc, 128, "k", false, false, false);
            if (pt_is_front(n2)) { i += 2; } else { pt_push(segs, &sc, 128, "w", false, false, false); i += 2; }
            continue;
        }
        if (c == 'g' && n1 == 'u') {
            pt_push(segs, &sc, 128, "g", false, false, false);
            if (pt_is_front(n2)) {
                i += 2;
            } else if (n2 == 'a' || n2 == 'o') {
                pt_push(segs, &sc, 128, "w", false, false, false);
                i += 2;
            } else {
                i += 1;
            }
            continue;
        }
        if (c == 'h') { i++; continue; }

        if (c == 0xE7) { pt_push(segs, &sc, 128, "s", false, false, false); i++; continue; } /* ç */
        if (c == 'c') { pt_push(segs, &sc, 128, pt_is_front(n1) ? "s" : "k", false, false, false); i++; continue; }
        if (c == 'g') { pt_push(segs, &sc, 128, pt_is_front(n1) ? "Z" : "g", false, false, false); i++; continue; }
        if (c == 'j') { pt_push(segs, &sc, 128, "Z", false, false, false); i++; continue; }
        if (c == 'x') {
            bool ex_v = (i == 1 && p1 == 'e' && pt_is_vowel(n1));
            pt_push(segs, &sc, 128, ex_v ? "z" : "S", false, false, false);
            i++; continue;
        }
        if (c == 's') {
            bool intervocalic = (i > 0 && pt_is_vowel(p1) && pt_is_vowel(n1));
            bool before_voiced = (n1 == 'b' || n1 == 'd' || n1 == 'g' || n1 == 'm' ||
                                  n1 == 'n' || n1 == 'l' || n1 == 'r' || n1 == 'v' || n1 == 'z');
            pt_push(segs, &sc, 128, (intervocalic || before_voiced) ? "z" : "s", false, false, false);
            i++; continue;
        }
        if (c == 'r') {
            bool strong = (i == 0 || i == len - 1 || !pt_is_vowel(n1) || p1 == 'n' || p1 == 'l' || p1 == 's');
            pt_push(segs, &sc, 128, strong ? "R" : "r", false, false, false);
            i++; continue;
        }
        if (c == 'l') {
            /* Brazilian Portuguese coda-L vocalization -> [w] (Brasil, sol, papel) */
            bool coda = (i == len - 1 || !pt_is_vowel(n1));
            pt_push(segs, &sc, 128, coda ? "w" : "l", false, false, false);
            i++; continue;
        }
        if (c=='p'||c=='b'||c=='t'||c=='d'||c=='k'||c=='f'||c=='v'||c=='z'||c=='m'||c=='n') {
            char cb[2] = {(char)c, '\0'};
            pt_push(segs, &sc, 128, cb, false, false, false);
            i++; continue;
        }
        i++;
    }

    /* Portuguese Stress Assignment */
    int v_idxs[64];
    int vcount = 0;
    int exp_v = -1;
    int nasal_v = -1;
    for (size_t i = 0; i < sc && vcount < 64; i++) {
        if (segs[i].is_v) {
            v_idxs[vcount] = (int)i;
            if (segs[i].acc) exp_v = vcount;
            if (segs[i].nasal_stress) nasal_v = vcount;
            vcount++;
        }
    }

    int primary_v = 0;
    if (exp_v >= 0) {
        primary_v = exp_v;
    } else if (nasal_v >= 0) {
        primary_v = nasal_v;
    } else if (vcount >= 2) {
        uint32_t last = cps[len - 1];
        uint32_t prev = (len >= 2) ? cps[len - 2] : 0;
        /* Final stress on words ending in i, u, r, l, z, im, um */
        bool oxitona = (last=='r' || last=='l' || last=='z' || last=='i' || last=='u' ||
                        (last=='m' && (prev=='i' || prev=='u')));
        primary_v = oxitona ? (vcount - 1) : (vcount - 2);
    }

    /* Brazilian Portuguese unstressed final vowel raising: -e -> [i], -o -> [u], -a -> [ɐ] */
    if (vcount >= 2 && primary_v < vcount - 1) {
        int last_vi = v_idxs[vcount - 1];
        if (last_vi == (int)sc - 1 || (last_vi == (int)sc - 2 && strcmp(segs[sc - 1].tok, "s") == 0)) {
            if (strcmp(segs[last_vi].tok, "e") == 0) strlcpy(segs[last_vi].tok, "i", sizeof(segs[last_vi].tok));
            else if (strcmp(segs[last_vi].tok, "o") == 0) strlcpy(segs[last_vi].tok, "u", sizeof(segs[last_vi].tok));
            else if (strcmp(segs[last_vi].tok, "a") == 0) strlcpy(segs[last_vi].tok, "6", sizeof(segs[last_vi].tok));
        }
    }

    /* Palatalization of /t, d/ before [i]/[i~] (dia, noite, cidade) and in syllable coda before non-liquid consonant (admiração, advogado, ritmo) */
    for (size_t i = 0; i + 1 < sc; i++) {
        const char* nt = segs[i + 1].tok;
        bool before_i = (strcmp(nt, "i") == 0 || strcmp(nt, "i~") == 0);
        bool coda_cons = (!segs[i + 1].is_v &&
                          strcmp(nt, "r") != 0 && strcmp(nt, "R") != 0 &&
                          strcmp(nt, "l") != 0 && strcmp(nt, "w") != 0 &&
                          strcmp(nt, "j") != 0);
        if (before_i || coda_cons) {
            if (strcmp(segs[i].tok, "t") == 0) strlcpy(segs[i].tok, "tS", sizeof(segs[i].tok));
            else if (strcmp(segs[i].tok, "d") == 0) strlcpy(segs[i].tok, "dZ", sizeof(segs[i].tok));
        }
    }

    /* Stressed /a/ nasalization before intervocalic /m, n/ (cama, banana, americano) */
    int primary_seg = (vcount > 0) ? v_idxs[primary_v] : -1;
    if (primary_seg >= 0 && primary_seg + 2 < (int)sc &&
        strcmp(segs[primary_seg].tok, "a") == 0 &&
        (strcmp(segs[primary_seg + 1].tok, "n") == 0 || strcmp(segs[primary_seg + 1].tok, "m") == 0) &&
        segs[primary_seg + 2].is_v) {
        strlcpy(segs[primary_seg].tok, "6~", sizeof(segs[primary_seg].tok));
    }

    /* Open mid vowels before final vocalized -l (sol, papel, hotel) */
    if (primary_seg >= 0 && primary_seg + 1 == (int)sc - 1 && strcmp(segs[primary_seg + 1].tok, "w") == 0) {
        if (strcmp(segs[primary_seg].tok, "e") == 0) strlcpy(segs[primary_seg].tok, "E", sizeof(segs[primary_seg].tok));
        else if (strcmp(segs[primary_seg].tok, "o") == 0) strlcpy(segs[primary_seg].tok, "O", sizeof(segs[primary_seg].tok));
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

mg2p_err_t mg2p_pt_BR_apply_phonology(char* phonemes, size_t buf_size) {
    if (!phonemes || buf_size == 0) return MG2P_ERR_INVALID_ARG;
    return MG2P_OK;
}
