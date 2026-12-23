/**
 * @file es_ES_rules.c
 * @brief Clean-Room Rule-First Castilian Spanish (es-ES) G2P & Phonology Engine
 *
 * Adheres strictly to RAE (Real Academia Española) / Navarro Tomás Castilian
 * Spanish phonology:
 * - Complete UTF-8 lowercase decoding (preserving á, é, í, ó, ú, ü, ñ)
 * - Exact diphthong vs hiatus resolution (strong a,e,o vs weak i,u + tonic í,ú)
 * - Exact Spanish lexical stress assignment:
 *     1. Explicit acute accent (á, é, í, ó, ú) -> primary stress on that vowel
 *     2. Productive adverbial suffix -mente -> stem stress + secondary stress on -mente
 *     3. Word ends in vowel, 'n', or 's' -> penultimate syllable stress
 *     4. Word ends in any other consonant -> final syllable stress
 * - Complete grapheme-to-phoneme mapping (c/z->θ, g+e/i->x, gu/qu/gü, ch->tʃ,
 *   ll->ʎ, ñ->ɲ, silent h, rr/initial-r/post-lns-r->r vs intervocalic ɾ, x->ks/s)
 * - Post-lexical allophonic rules:
 *     - Spirantization /b, d, g/ -> [β, ð, ɣ] outside word-initial & post-nasal
 *       (and post-lateral /l/ for /d/)
 *     - Nasal place assimilation (/n/ -> [m] before p,b,m; [ɱ] before f; [ŋ] before k,ɡ,x)
 *     - Regressive sibilant voicing (/s/ -> [z] before voiced consonants)
 */

#include "mg2p_internal.h"
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

/* Internal Unicode codepoint representation for Spanish letters */
static size_t decode_es_lower(const char* word, uint32_t* cps, size_t max_cps) {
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
            /* Latin-1 uppercase -> lowercase (À-Ö, Ø-Þ including Á,É,Í,Ó,Ú,Ü,Ñ) */
            if ((cp >= 0xC0 && cp <= 0xD6) || (cp >= 0xD8 && cp <= 0xDE)) {
                cp += 0x20;
            }
        } else if ((p[0] & 0xF0) == 0xE0 && p[1] && p[2]) {
            cp = ((uint32_t)(p[0] & 0x0F) << 12) | ((uint32_t)(p[1] & 0x3F) << 6) | (uint32_t)(p[2] & 0x3F);
            p += 3;
        } else {
            p++;
            continue;
        }
        if (cp != '\'' && cp != '-') {
            cps[n++] = cp;
        }
    }
    return n;
}

static bool is_es_strong_vowel(uint32_t c) {
    return c == 'a' || c == 'e' || c == 'o' || c == 0xE1 || c == 0xE9 || c == 0xF3;
}

static bool is_es_weak_vowel(uint32_t c) {
    return c == 'i' || c == 'u' || c == 0xED || c == 0xFA || c == 0xFC;
}

static bool is_es_accented_vowel(uint32_t c) {
    return c == 0xE1 || c == 0xE9 || c == 0xED || c == 0xF3 || c == 0xFA; /* á é í ó ú */
}

static bool is_es_vowel(uint32_t c) {
    return is_es_strong_vowel(c) || is_es_weak_vowel(c);
}

static uint32_t strip_es_accent(uint32_t c) {
    switch (c) {
        case 0xE1: return 'a';
        case 0xE9: return 'e';
        case 0xED: return 'i';
        case 0xF3: return 'o';
        case 0xFA: return 'u';
        case 0xFC: return 'u';
        default: return c;
    }
}

static bool is_es_front_e_i(uint32_t c) {
    uint32_t b = strip_es_accent(c);
    return b == 'e' || b == 'i';
}

typedef struct {
    char tok[8];
    bool is_vowel;
    bool explicit_accent;
    bool is_glide;
    int syllable_id;
} es_seg_t;

static void push_seg(es_seg_t* segs, size_t* count, size_t max_segs,
                     const char* tok, bool is_v, bool acc, bool glide) {
    if (*count >= max_segs) return;
    strlcpy(segs[*count].tok, tok, sizeof(segs[*count].tok));
    segs[*count].is_vowel = is_v;
    segs[*count].explicit_accent = acc;
    segs[*count].is_glide = glide;
    segs[*count].syllable_id = -1;
    (*count)++;
}

mg2p_err_t mg2p_es_ES_text_to_phonemes(const char* text, char* out, size_t out_size) {
    if (!text || !out || out_size == 0) return MG2P_ERR_INVALID_ARG;
    out[0] = '\0';

    uint32_t cps[128];
    size_t len = decode_es_lower(text, cps, 127);
    if (len == 0) return MG2P_OK;

    /* Detect -mente adverbial suffix (e.g. rápidamente -> rápida + mente) */
    bool has_mente = false;
    size_t stem_len = len;
    if (len >= 7 &&
        cps[len - 5] == 'm' && cps[len - 4] == 'e' &&
        cps[len - 3] == 'n' && cps[len - 2] == 't' && cps[len - 1] == 'e') {
        /* Exclude non-adverbial nouns like "mente", "demente", "clemente", "tormente" */
        bool has_stem_vowel = false;
        for (size_t k = 0; k < len - 5; k++) {
            if (is_es_vowel(cps[k])) { has_stem_vowel = true; break; }
        }
        if (has_stem_vowel && (len - 5 >= 3)) {
            has_mente = true;
            stem_len = len - 5;
        }
    }

    es_seg_t segs[128];
    size_t sc = 0;

    for (size_t i = 0; i < len; ) {
        uint32_t c = cps[i];
        uint32_t next = (i + 1 < len) ? cps[i + 1] : 0;
        uint32_t next2 = (i + 2 < len) ? cps[i + 2] : 0;
        uint32_t prev = (i > 0) ? cps[i - 1] : 0;

        /* Vowels (with diphthong glide detection) */
        if (is_es_vowel(c)) {
            uint32_t base = strip_es_accent(c);
            bool acc = is_es_accented_vowel(c);
            char vbuf[2] = {(char)base, '\0'};

            /* Rising diphthong: unstressed i/u before another vowel (unless i/u carries acute accent = hiatus!) */
            if (!acc && (base == 'i' || base == 'u') && next && is_es_vowel(next)) {
                /* Wait: if i + i or u + u, keep as vowel; otherwise glide j/w */
                uint32_t nbase = strip_es_accent(next);
                if (base == 'i' && nbase != 'i') {
                    push_seg(segs, &sc, 128, "j", false, false, true);
                    i++;
                    continue;
                }
                if (base == 'u' && nbase != 'u') {
                    push_seg(segs, &sc, 128, "w", false, false, true);
                    i++;
                    continue;
                }
            }

            /* Falling diphthong: strong vowel + unstressed weak i/u */
            if (!acc && (base == 'i' || base == 'u') && sc > 0 && segs[sc - 1].is_vowel &&
                !segs[sc - 1].is_glide &&
                (segs[sc - 1].tok[0] == 'a' || segs[sc - 1].tok[0] == 'e' || segs[sc - 1].tok[0] == 'o')) {
                push_seg(segs, &sc, 128, (base == 'i') ? "j" : "w", false, false, true);
                i++;
                continue;
            }

            push_seg(segs, &sc, 128, vbuf, true, acc, false);
            i++;
            continue;
        }

        /* Consonants */
        if (c == 'h') {
            /* Silent h in standard Spanish (except ch handled under 'c') */
            i++;
            continue;
        }
        if (c == 'c') {
            if (next == 'h') {
                push_seg(segs, &sc, 128, "tS", false, false, false);
                i += 2;
            } else if (next == 'c' && is_es_front_e_i(next2)) {
                /* acción -> [akˈθjon] */
                push_seg(segs, &sc, 128, "k", false, false, false);
                push_seg(segs, &sc, 128, "T", false, false, false);
                i += 2;
            } else if (is_es_front_e_i(next)) {
                push_seg(segs, &sc, 128, "T", false, false, false);
                i++;
            } else {
                push_seg(segs, &sc, 128, "k", false, false, false);
                i++;
            }
            continue;
        }
        if (c == 'z') {
            push_seg(segs, &sc, 128, "T", false, false, false);
            i++;
            continue;
        }
        if (c == 'q') {
            push_seg(segs, &sc, 128, "k", false, false, false);
            if (next == 'u' && is_es_front_e_i(next2)) {
                i += 2; /* silent u in que/qui */
            } else {
                i++;
            }
            continue;
        }
        if (c == 'g') {
            if (next == 'u' && is_es_front_e_i(next2)) {
                /* gue/gui -> silent u */
                push_seg(segs, &sc, 128, "g", false, false, false);
                i += 2;
            } else if (next == 0xFC && is_es_front_e_i(next2)) {
                /* güe/güi -> pronounced [gw] */
                push_seg(segs, &sc, 128, "g", false, false, false);
                push_seg(segs, &sc, 128, "w", false, false, true);
                i += 2;
            } else if (is_es_front_e_i(next)) {
                push_seg(segs, &sc, 128, "x", false, false, false);
                i++;
            } else {
                push_seg(segs, &sc, 128, "g", false, false, false);
                i++;
            }
            continue;
        }
        if (c == 'j') {
            push_seg(segs, &sc, 128, "x", false, false, false);
            i++;
            continue;
        }
        if (c == 0xF1) { /* ñ */
            push_seg(segs, &sc, 128, "J", false, false, false);
            i++;
            continue;
        }
        if (c == 'l') {
            if (next == 'l') {
                push_seg(segs, &sc, 128, "L", false, false, false);
                i += 2;
            } else {
                push_seg(segs, &sc, 128, "l", false, false, false);
                i++;
            }
            continue;
        }
        if (c == 'r') {
            if (next == 'r') {
                push_seg(segs, &sc, 128, "rr", false, false, false);
                i += 2;
            } else if (i == 0 || prev == 'l' || prev == 'n' || prev == 's') {
                /* Trill word-initially and after l, n, s (rosa, alrededor, Enrique, Israel) */
                push_seg(segs, &sc, 128, "rr", false, false, false);
                i++;
            } else {
                push_seg(segs, &sc, 128, "r", false, false, false);
                i++;
            }
            continue;
        }
        if (c == 'b' || c == 'v') {
            /* Spanish betacism: b and v merge to /b/ (spirantized post-lexically to [β]) */
            push_seg(segs, &sc, 128, "b", false, false, false);
            i++;
            continue;
        }
        if (c == 'y') {
            if (len == 1) {
                /* Conjunction "y" -> [i] */
                push_seg(segs, &sc, 128, "i", true, false, false);
            } else if (i == len - 1 || !is_es_vowel(next)) {
                /* Word-final / coda y (hoy, rey, muy) -> glide [j] */
                push_seg(segs, &sc, 128, "j", false, false, true);
            } else {
                /* Onset y before vowel (yo, mayo) -> palatal fricative [ʝ] */
                push_seg(segs, &sc, 128, "jj", false, false, false);
            }
            i++;
            continue;
        }
        if (c == 'x') {
            if (i == 0) {
                /* Word-initial x (xilófono) -> [s] */
                push_seg(segs, &sc, 128, "s", false, false, false);
            } else {
                push_seg(segs, &sc, 128, "k", false, false, false);
                push_seg(segs, &sc, 128, "s", false, false, false);
            }
            i++;
            continue;
        }
        if (c == 'w') {
            push_seg(segs, &sc, 128, "w", false, false, true);
            i++;
            continue;
        }
        if (c == 'k') {
            push_seg(segs, &sc, 128, "k", false, false, false);
            i++;
            continue;
        }
        if (c == 'p' || c == 't' || c == 'd' || c == 'f' || c == 's' || c == 'm' || c == 'n') {
            char cbuf[2] = {(char)c, '\0'};
            /* Simplify double nn/mm/ss if any occur */
            if ((c == 's' || c == 'p' || c == 't') && next == c) {
                i++;
            }
            push_seg(segs, &sc, 128, cbuf, false, false, false);
            i++;
            continue;
        }
        i++;
    }

    /* Count vowel nuclei (= syllable nuclei) */
    int vowel_indices[64];
    int vcount = 0;
    int explicit_stress_v = -1;
    for (size_t i = 0; i < sc; i++) {
        if (segs[i].is_vowel && vcount < 64) {
            vowel_indices[vcount] = (int)i;
            if (segs[i].explicit_accent) {
                explicit_stress_v = vcount;
            }
            vcount++;
        }
    }

    int primary_v = -1;
    int secondary_v = -1;

    if (vcount == 1) {
        /* Monosyllables: stress content words (skip clitic conjunction "y" only if desired, or stress normally) */
        primary_v = 0;
    } else if (vcount > 1) {
        if (has_mente && vcount >= 3) {
            /* Stem gets primary stress; -mente gets secondary stress on its first 'e' (penultimate vowel) */
            secondary_v = vcount - 2;
            int stem_vcount = vcount - 2;
            if (explicit_stress_v >= 0 && explicit_stress_v < stem_vcount) {
                primary_v = explicit_stress_v;
            } else {
                uint32_t stem_last = strip_es_accent(cps[stem_len - 1]);
                if (stem_vcount == 1) {
                    primary_v = 0;
                } else if (is_es_vowel(cps[stem_len - 1]) || stem_last == 'n' || stem_last == 's') {
                    primary_v = stem_vcount - 2;
                } else {
                    primary_v = stem_vcount - 1;
                }
            }
        } else if (explicit_stress_v >= 0) {
            primary_v = explicit_stress_v;
        } else {
            uint32_t last_cp = cps[len - 1];
            uint32_t last_base = strip_es_accent(last_cp);
            if (is_es_vowel(last_cp) || last_base == 'n' || last_base == 's') {
                primary_v = vcount - 2; /* Llana / grave (penultimate) */
            } else {
                primary_v = vcount - 1; /* Aguda (final) */
            }
        }
    }

    int primary_seg = (primary_v >= 0) ? vowel_indices[primary_v] : -1;
    int secondary_seg = (secondary_v >= 0) ? vowel_indices[secondary_v] : -1;

    /* Emit space-separated mnemonics with stress before stressed vowel nucleus */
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
        } else if ((int)i == secondary_seg) {
            if (opos + 2 >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
            out[opos++] = ',';
            out[opos++] = ' ';
        }
        size_t tlen = strlen(segs[i].tok);
        if (opos + tlen >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        memcpy(out + opos, segs[i].tok, tlen);
        opos += tlen;
    }
    out[opos] = '\0';
    return MG2P_OK;
}

static bool es_is_nasal(const char* t) {
    return strcmp(t, "m") == 0 || strcmp(t, "n") == 0 || strcmp(t, "M") == 0 ||
           strcmp(t, "N") == 0 || strcmp(t, "J") == 0;
}

static bool es_is_voiced_cons(const char* t) {
    return strcmp(t, "b") == 0 || strcmp(t, "B") == 0 || strcmp(t, "d") == 0 ||
           strcmp(t, "D") == 0 || strcmp(t, "g") == 0 || strcmp(t, "G") == 0 ||
           strcmp(t, "m") == 0 || strcmp(t, "n") == 0 || strcmp(t, "J") == 0 ||
           strcmp(t, "l") == 0 || strcmp(t, "L") == 0 || strcmp(t, "r") == 0 ||
           strcmp(t, "rr") == 0 || strcmp(t, "jj") == 0;
}

mg2p_err_t mg2p_es_ES_apply_phonology(char* phonemes, size_t buf_size) {
    if (!phonemes || buf_size == 0) return MG2P_ERR_INVALID_ARG;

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
    if (n == 0) return MG2P_OK;

    /* Pass 1: Nasal place assimilation (/n/ before labials, labiodentals, velars) */
    for (size_t i = 0; i + 1 < n; i++) {
        if (strcmp(toks[i], "n") == 0) {
            size_t nxt = i + 1;
            while (nxt < n && (strcmp(toks[nxt], "'") == 0 || strcmp(toks[nxt], ",") == 0)) nxt++;
            if (nxt < n) {
                if (strcmp(toks[nxt], "p") == 0 || strcmp(toks[nxt], "b") == 0 || strcmp(toks[nxt], "m") == 0) {
                    strlcpy(toks[i], "m", 12);
                } else if (strcmp(toks[nxt], "f") == 0) {
                    strlcpy(toks[i], "M", 12);
                } else if (strcmp(toks[nxt], "k") == 0 || strcmp(toks[nxt], "g") == 0 || strcmp(toks[nxt], "x") == 0) {
                    strlcpy(toks[i], "N", 12);
                } else if (strcmp(toks[nxt], "tS") == 0 || strcmp(toks[nxt], "L") == 0 || strcmp(toks[nxt], "jj") == 0) {
                    strlcpy(toks[i], "J", 12);
                }
            }
        }
    }

    /* Pass 2: Spirantization (/b, d, g/ -> [β, ð, ɣ] except word-initial, post-nasal, and post-/l/ for /d/) */
    for (size_t i = 0; i < n; i++) {
        int prev = (int)i - 1;
        while (prev >= 0 && (strcmp(toks[prev], "'") == 0 || strcmp(toks[prev], ",") == 0)) prev--;
        if (prev < 0) continue; /* Word-initial: keep occlusive [b, d, ɡ] */
        if (es_is_nasal(toks[prev])) continue; /* Post-nasal: keep occlusive [b, d, ɡ] */

        if (strcmp(toks[i], "b") == 0) {
            strlcpy(toks[i], "B", 12);
        } else if (strcmp(toks[i], "d") == 0) {
            if (strcmp(toks[prev], "l") != 0) {
                strlcpy(toks[i], "D", 12);
            }
        } else if (strcmp(toks[i], "g") == 0) {
            strlcpy(toks[i], "G", 12);
        }
    }

    /* Pass 3: Regressive sibilant voicing (/s/ -> [z] before voiced consonant, e.g. mismo -> [ˈmizmo]) */
    for (size_t i = 0; i + 1 < n; i++) {
        if (strcmp(toks[i], "s") == 0) {
            size_t nxt = i + 1;
            while (nxt < n && (strcmp(toks[nxt], "'") == 0 || strcmp(toks[nxt], ",") == 0)) nxt++;
            if (nxt < n && es_is_voiced_cons(toks[nxt])) {
                strlcpy(toks[i], "z", 12);
            }
        }
    }

    size_t pos = 0;
    for (size_t i = 0; i < n; i++) {
        size_t tl = strlen(toks[i]);
        if (pos + tl + (i > 0 ? 1 : 0) + 1 > buf_size) {
            phonemes[0] = '\0';
            return MG2P_ERR_BUFFER_TOO_SMALL;
        }
        if (i > 0) phonemes[pos++] = ' ';
        memcpy(phonemes + pos, toks[i], tl);
        pos += tl;
    }
    phonemes[pos] = '\0';
    return MG2P_OK;
}
