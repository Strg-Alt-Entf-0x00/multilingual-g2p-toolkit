/**
 * @file tr_TR_pack.c
 * @brief Complete Rule-First Standard Turkish (tr-TR) G2P Locale Pack
 *
 * Implements standard Istanbul Turkish G2P:
 * - True Turkish case folding (İ -> i, I -> ı, Ç -> ç, Ğ -> ğ, Ö -> ö, Ş -> ş, Ü -> ü)
 * - Complete 8-vowel Turkish inventory (a, e, ɯ, i, o, ø, u, y)
 * - Exact grapheme rules (c->dʒ, ç->tʃ, ş->ʃ, j->ʒ, y->j, r->ɾ)
 * - Yumuşak g (ğ) compensatory lengthening (dağ -> daː) & front glide
 * - Front-vowel palatalization allophony (/k, ɡ, l/ -> [c, ɟ, lʲ] next to front vowels e, i, ö, ü)
 * - Final-syllable stress default + ultra-minimal exception list for non-final place names
 */

#include "mg2p_internal.h"
#include "mg2p_normalize.h"
#include <string.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>

const mg2p_phoneme_t MG2P_PHONEMES_TR_TR[40] = {
    {"\x01", 1,  MG2P_PHONEME_INVALID,    NULL, 0, 0, NULL},
    {"%",    2,  MG2P_PHONEME_STRESS,     NULL, 1, 0, NULL},
    {",",    4,  MG2P_PHONEME_STRESS,     NULL, 5, 0, NULL},
    {"'",    6,  MG2P_PHONEME_STRESS,     NULL, 4, 0, NULL},
    {"_",    10, MG2P_PHONEME_PAUSE,      NULL, 0, 0, NULL},
    {":",    12, MG2P_PHONEME_INVALID,    NULL, 0, 0, NULL},
    /* 8 Turkish vowels */
    {"a",    20, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"e",    21, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"M",    22, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ɯ (ı) */
    {"i",    23, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"o",    24, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"2",    25, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ø (ö) */
    {"u",    26, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"y",    27, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* y (ü) */
    /* Consonants (including palatalized c, ɟ, lʲ) */
    {"p",    30, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL},
    {"b",    31, MG2P_PHONEME_VSTOP,      NULL, 0, 0, NULL},
    {"t",    32, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL},
    {"d",    33, MG2P_PHONEME_VSTOP,      NULL, 0, 0, NULL},
    {"c",    34, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL}, /* c (palatal k) */
    {"J\\",  35, MG2P_PHONEME_VSTOP,      NULL, 0, 0, NULL}, /* ɟ (palatal g) */
    {"k",    36, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL},
    {"g",    37, MG2P_PHONEME_VSTOP,      NULL, 0, 0, NULL},
    {"tS",   38, MG2P_PHONEME_AFFRICATE,  NULL, 0, 0, NULL}, /* tʃ (ç) */
    {"dZ",   39, MG2P_PHONEME_AFFRICATE,  NULL, 0, 0, NULL}, /* dʒ (c) */
    {"f",    40, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL},
    {"v",    41, MG2P_PHONEME_VFRICATIVE, NULL, 0, 0, NULL},
    {"s",    42, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL},
    {"z",    43, MG2P_PHONEME_VFRICATIVE, NULL, 0, 0, NULL},
    {"S",    44, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL}, /* ʃ (ş) */
    {"Z",    45, MG2P_PHONEME_VFRICATIVE, NULL, 0, 0, NULL}, /* ʒ (j) */
    {"h",    46, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL},
    {"m",    47, MG2P_PHONEME_NASAL,      NULL, 0, 0, NULL},
    {"n",    48, MG2P_PHONEME_NASAL,      NULL, 0, 0, NULL},
    {"l",    49, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL},
    {"lj",   50, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL}, /* lʲ */
    {"r",    51, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL}, /* ɾ */
    {"j",    52, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL},
    {"N",    53, MG2P_PHONEME_NASAL,      NULL, 0, 0, NULL},
    {"w",    54, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL},
    {"G",    55, MG2P_PHONEME_VFRICATIVE, NULL, 0, 0, NULL},
};

const size_t MG2P_NUM_PHONEMES_TR_TR = 40;

static const struct { const char* m; const char* ipa; } TR_IPA_MAP[] = {
    {"a", "a"},   {"e", "e"},   {"M", "ɯ"},   {"i", "i"},
    {"o", "o"},   {"2", "ø"},   {"u", "u"},   {"y", "y"},
    {"p", "p"},   {"b", "b"},   {"t", "t"},   {"d", "d"},
    {"c", "c"},   {"J\\", "ɟ"}, {"k", "k"},   {"g", "ɡ"},
    {"tS", "tʃ"}, {"dZ", "dʒ"}, {"f", "f"},   {"v", "v"},
    {"s", "s"},   {"z", "z"},   {"S", "ʃ"},   {"Z", "ʒ"},
    {"h", "h"},   {"m", "m"},   {"n", "n"},   {"l", "l"},
    {"lj", "lʲ"}, {"r", "ɾ"},   {"j", "j"},   {":", "ː"},
};

const char* mg2p_tr_TR_ipa_lookup(const char* mnemonic) {
    if (!mnemonic) return NULL;
    for (size_t i = 0; i < sizeof(TR_IPA_MAP) / sizeof(TR_IPA_MAP[0]); i++) {
        if (strcmp(TR_IPA_MAP[i].m, mnemonic) == 0) return TR_IPA_MAP[i].ipa;
    }
    return NULL;
}

/* Only non-final stressed proper names & adverbs */
const mg2p_dict_entry_t DICT_TR_TR[] = {
    {"ankara",   "' a n k a r a",       0},
    {"avrupa",   "a v r ' u p a",       0},
    {"istanbul", "i s t ' a n b u l",   0},
    {"izmir",    "' i z m i r",         0},
    {"merhaba",  "m ' e r h a b a",     0},
    {"türkiye",  "t ' y r c i j e",     0},
    {"yalnız",   "j ' a l n M z",       0},
    {"şimdi",    "S ' i m d i",         0},
};

const size_t DICT_TR_TR_SIZE = sizeof(DICT_TR_TR) / sizeof(DICT_TR_TR[0]);

static const mg2p_abbrev_entry_t TR_ABBREVS[] = {
    {"Dr.", "doktor", false},
    {"Prof.", "profesör", false},
    {"vb.", "ve benzeri", false},
    {"örn.", "örneğin", false},
    {"km/s", "kilometre saat", false},
    {"TB", "terabayt", true},
    {"GB", "gigabayt", true},
    {"MB", "megabayt", true},
    {"KB", "kilobayt", true},
    {"kB", "kilobayt", true},
    {"GHz", "gigahertz", true},
    {"MHz", "megahertz", true},
    {"kHz", "kilohertz", true},
    {"Hz", "hertz", true},
    {"ms", "milisaniye", true},
    {"dB", "desibel", true},
    {"km", "kilometre", true},
    {"cm", "santimetre", true},
    {"mm", "milimetre", true},
    {"kg", "kilogram", true},
};

static const char* const TR_UNITS[] = {
    "", "bir", "iki", "üç", "dört", "beş", "altı", "yedi", "sekiz", "dokuz"
};
static const char* const TR_TENS[] = {
    "", "on", "yirmi", "otuz", "kırk", "elli", "altmış", "yetmiş", "seksen", "doksan"
};

static mg2p_err_t tr_sub_1000(int n, char* out, size_t out_size) {
    int h = n / 100, t = (n % 100) / 10, u = n % 10;
    if (h > 0) {
        if (h > 1 && (strlcat(out, TR_UNITS[h], out_size) >= out_size || strlcat(out, " ", out_size) >= out_size))
            return MG2P_ERR_BUFFER_TOO_SMALL;
        if (strlcat(out, "yüz", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        if ((t > 0 || u > 0) && strlcat(out, " ", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
    }
    if (t > 0) {
        if (strlcat(out, TR_TENS[t], out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        if (u > 0 && strlcat(out, " ", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
    }
    if (u > 0 && strlcat(out, TR_UNITS[u], out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
    return MG2P_OK;
}

static mg2p_err_t tr_number_to_words(int64_t number, char* out, size_t out_size) {
    if (!out || out_size == 0) return MG2P_ERR_INVALID_ARG;
    out[0] = '\0';
    if (number == 0) { strlcpy(out, "sıfır", out_size); return MG2P_OK; }
    if (number < 0) { if (strlcat(out, "eksi ", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL; number = -number; }
    if (number > 999999) return MG2P_ERR_NOT_SUPPORTED;
    int th = (int)(number / 1000), rem = (int)(number % 1000);
    if (th > 0) {
        if (th > 1) {
            mg2p_err_t err = tr_sub_1000(th, out, out_size);
            if (err != MG2P_OK) return err;
            if (strlcat(out, " ", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        }
        if (strlcat(out, "bin", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        if (rem > 0 && strlcat(out, " ", out_size) >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
    }
    if (rem > 0) return tr_sub_1000(rem, out, out_size);
    return MG2P_OK;
}

static mg2p_err_t tr_expand_symbol(const char* sym, char* out, size_t out_size, size_t* consumed) {
    if ((unsigned char)sym[0] == 0xE2 && (unsigned char)sym[1] == 0x82 && (unsigned char)sym[2] == 0xBA) {
        *consumed = 3; /* ₺ */
        return (strlcpy(out, "lira", out_size) < out_size) ? MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    }
    if ((unsigned char)sym[0] == 0xE2 && (unsigned char)sym[1] == 0x82 && (unsigned char)sym[2] == 0xAC) {
        *consumed = 3;
        return (strlcpy(out, "avro", out_size) < out_size) ? MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    }
    if (sym[0] == '%') {
        *consumed = 1;
        return (strlcpy(out, "yüzde", out_size) < out_size) ? MG2P_OK : MG2P_ERR_BUFFER_TOO_SMALL;
    }
    return MG2P_ERR_NOT_FOUND;
}

const mg2p_normalize_ops_t MG2P_NORMALIZE_TR_TR = {
    .locale = "tr-TR",
    .abbrevs = TR_ABBREVS,
    .num_abbrevs = sizeof(TR_ABBREVS) / sizeof(TR_ABBREVS[0]),
    .number_to_words = tr_number_to_words,
    .expand_symbol = tr_expand_symbol,
};

static size_t decode_tr_lower(const char* word, uint32_t* cps, size_t max_cps) {
    size_t n = 0;
    const unsigned char* p = (const unsigned char*)word;
    while (*p && n < max_cps) {
        uint32_t cp = 0;
        if (*p < 0x80) {
            cp = *p++;
            /* Turkish dotless I -> ı (U+0131) */
            if (cp == 'I') cp = 0x131;
            else if (cp >= 'A' && cp <= 'Z') cp += ('a' - 'A');
        } else if ((p[0] & 0xE0) == 0xC0 && p[1]) {
            cp = ((uint32_t)(p[0] & 0x1F) << 6) | (uint32_t)(p[1] & 0x3F);
            p += 2;
            if (cp == 0x130) cp = 'i';        /* İ -> i */
            else if (cp == 0x11E) cp = 0x11F; /* Ğ -> ğ */
            else if (cp == 0x15E) cp = 0x15F; /* Ş -> ş */
            else if ((cp >= 0xC0 && cp <= 0xD6) || (cp >= 0xD8 && cp <= 0xDE)) cp += 0x20;
        } else { p++; continue; }
        if (cp != '\'' && cp != '-') cps[n++] = cp;
    }
    return n;
}

static bool tr_is_front_vowel(uint32_t c) {
    return c == 'e' || c == 'i' || c == 0xF6 || c == 0xFC;
}

typedef struct { char tok[8]; bool is_v; } tr_seg_t;
static void tr_push(tr_seg_t* s, size_t* n, size_t max_n, const char* tok, bool is_v) {
    if (*n >= max_n) return;
    strlcpy(s[*n].tok, tok, sizeof(s[*n].tok));
    s[*n].is_v = is_v;
    (*n)++;
}

mg2p_err_t mg2p_tr_TR_text_to_phonemes(const char* text, char* out, size_t out_size) {
    if (!text || !out || out_size == 0) return MG2P_ERR_INVALID_ARG;
    out[0] = '\0';

    uint32_t cps[128];
    size_t len = decode_tr_lower(text, cps, 127);
    if (len == 0) return MG2P_OK;

    tr_seg_t segs[128];
    size_t sc = 0;

    for (size_t i = 0; i < len; i++) {
        uint32_t c = cps[i];
        uint32_t n1 = (i + 1 < len) ? cps[i + 1] : 0;
        uint32_t p1 = (i > 0) ? cps[i - 1] : 0;

        if (c == 'a') { tr_push(segs, &sc, 128, "a", true); continue; }
        if (c == 0xE2) { tr_push(segs, &sc, 128, "a", true); tr_push(segs, &sc, 128, ":", false); continue; } /* â */
        if (c == 'e') { tr_push(segs, &sc, 128, "e", true); continue; }
        if (c == 0x131) { tr_push(segs, &sc, 128, "M", true); continue; } /* ı -> ɯ */
        if (c == 'i') { tr_push(segs, &sc, 128, "i", true); continue; }
        if (c == 0xEE) { tr_push(segs, &sc, 128, "i", true); tr_push(segs, &sc, 128, ":", false); continue; }
        if (c == 'o') { tr_push(segs, &sc, 128, "o", true); continue; }
        if (c == 0xF6) { tr_push(segs, &sc, 128, "2", true); continue; } /* ö -> ø */
        if (c == 'u') { tr_push(segs, &sc, 128, "u", true); continue; }
        if (c == 0xFB) { tr_push(segs, &sc, 128, "u", true); tr_push(segs, &sc, 128, ":", false); continue; }
        if (c == 0xFC) { tr_push(segs, &sc, 128, "y", true); continue; } /* ü -> y */

        /* Yumuşak g (ğ): palatal glide /j/ between front vowels; compensatory lengthening elsewhere */
        if (c == 0x11F) {
            if (tr_is_front_vowel(p1) && tr_is_front_vowel(n1)) {
                tr_push(segs, &sc, 128, "j", false);
            } else if (sc > 0 && segs[sc - 1].is_v) {
                tr_push(segs, &sc, 128, ":", false);
            }
            continue;
        }
        if (c == 'c') { tr_push(segs, &sc, 128, "dZ", false); continue; }
        if (c == 0xE7) { tr_push(segs, &sc, 128, "tS", false); continue; } /* ç */
        if (c == 0x15F) { tr_push(segs, &sc, 128, "S", false); continue; } /* ş */
        if (c == 'j') { tr_push(segs, &sc, 128, "Z", false); continue; }
        if (c == 'y') { tr_push(segs, &sc, 128, "j", false); continue; }
        if (c == 'k') {
            bool gem = (n1 == 'k');
            uint32_t next_v = gem ? ((i + 2 < len) ? cps[i + 2] : 0) : n1;
            bool pal = tr_is_front_vowel(next_v) || tr_is_front_vowel(p1) || next_v == 0xE2 || next_v == 0xFB;
            tr_push(segs, &sc, 128, pal ? "c" : "k", false);
            if (gem) { tr_push(segs, &sc, 128, ":", false); i++; }
            continue;
        }
        if (c == 'g') {
            bool gem = (n1 == 'g');
            uint32_t next_v = gem ? ((i + 2 < len) ? cps[i + 2] : 0) : n1;
            bool pal = tr_is_front_vowel(next_v) || tr_is_front_vowel(p1) || next_v == 0xE2 || next_v == 0xFB;
            tr_push(segs, &sc, 128, pal ? "J\\" : "g", false);
            if (gem) { tr_push(segs, &sc, 128, ":", false); i++; }
            continue;
        }
        if (c == 'l') {
            bool gem = (n1 == 'l');
            /* Palatal lʲ in word-final front-vowel coda (gül, güzel) or before front circumflex */
            bool pal = (i == len - 1 && tr_is_front_vowel(p1)) || n1 == 0xE2 || n1 == 0xFB;
            tr_push(segs, &sc, 128, pal ? "lj" : "l", false);
            if (gem) { tr_push(segs, &sc, 128, ":", false); i++; }
            continue;
        }
        if (c=='p'||c=='b'||c=='t'||c=='d'||c=='f'||c=='v'||c=='s'||c=='z'||c=='h'||c=='m'||c=='n'||c=='r') {
            bool gem = (n1 == c);
            char cb[2] = {(char)c, '\0'};
            tr_push(segs, &sc, 128, cb, false);
            if (gem) { tr_push(segs, &sc, 128, ":", false); i++; }
        }
    }

    /* Turkish default word-final stress */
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

mg2p_err_t mg2p_tr_TR_apply_phonology(char* phonemes, size_t buf_size) {
    if (!phonemes || buf_size == 0) return MG2P_ERR_INVALID_ARG;
    return MG2P_OK;
}
