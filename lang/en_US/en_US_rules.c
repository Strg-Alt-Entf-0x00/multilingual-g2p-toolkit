/**
 * @file en_US_rules.c
 * @brief Rule-First General American English (en-US) G2P Engine
 *
 * Implements a zero-heap, deterministic General American English letter-to-sound
 * engine with:
 * - Multi-layer productive English derivational & inflectional morphology
 *   (-ational, -ations, -tional, -tions, -sions, -ization, -ability, -ibility,
 *    -ically, -ological, -ology, -graphy, -metry, -ture, -sure, -cial, -tial,
 *    -cious, -tious, -ious, -eous, -ian, -ial, -ium, -able, -ible, -ment,
 *    -ness, -less, -ful, -ous, -ive, -ity, -ize, -ism, -ist, -ette, -ique,
 *    -esque, -eer, -ward, -some, -age, -ing, -ed, -es, -s, -er, -ers, -or, -ly)
 * - Exact English inflectional allomorphy (-ed -> /t, d, ɪd/, -s -> /s, z, ɪz/)
 * - Stem-aware silent-e (magic-e) & open-syllable vowel prediction
 * - Vowel teams (ee, ea, oa, oo, ai, ay, oi, oy, ou, ow, au, aw, ie, ei, ue, ui, ae, oe, eu)
 * - R-controlled vowels with rr degemination (ar, er, ir, or, ur, air, ear, eer, are, ore, ire, ure)
 * - Consonant digraphs, trigraphs, Greek/Germanic clusters & silent letters
 *   (sch, Greek ch->k, th, sh, ch, tch, dge, ph, wh, ng, nk, nc->ŋk, ck, cc, cq,
 *    xc, gh, kn, wr, gn, ps, pn, pt, rh, mb#, -gue#, -que#, -h#, qu, x, soft c/g)
 * - Morphologically informed General American lexical stress & open-syllable
 *   unstressed vowel reduction
 */

#include "mg2p_internal.h"
#include <string.h>
#include <ctype.h>
#include <stdbool.h>

static bool en_is_vowel(char c) {
    return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u';
}

static bool en_is_front(char c) {
    return c == 'e' || c == 'i' || c == 'y';
}

static bool en_is_cons(char c) {
    return (c >= 'a' && c <= 'z') && !en_is_vowel(c);
}

typedef struct {
    char tok[8];
    bool is_vowel;
    bool open_syl;      /* True if vowel came from an open, reducible syllable */
    bool locked;        /* True if vowel quality must not be schwa-reduced */
} en_seg_t;

static void en_push_ex(en_seg_t* segs, size_t* sc, size_t max_s,
                       const char* tok, bool is_v, bool open_syl, bool locked) {
    if (*sc >= max_s) return;
    strlcpy(segs[*sc].tok, tok, sizeof(segs[*sc].tok));
    segs[*sc].is_vowel = is_v;
    segs[*sc].open_syl = open_syl;
    segs[*sc].locked = locked;
    (*sc)++;
}

static void en_push(en_seg_t* segs, size_t* sc, size_t max_s, const char* tok, bool is_v) {
    en_push_ex(segs, sc, max_s, tok, is_v, false, false);
}

static bool en_ends_with(const char* w, size_t len, const char* suf) {
    size_t slen = strlen(suf);
    if (slen > len) return false;
    return memcmp(w + len - slen, suf, slen) == 0;
}

static bool en_starts_with(const char* w, size_t len, const char* pre) {
    size_t plen = strlen(pre);
    if (plen > len) return false;
    return memcmp(w, pre, plen) == 0;
}

static bool en_tok_is_sibilant(const char* t) {
    return strcmp(t, "s") == 0 || strcmp(t, "z") == 0 ||
           strcmp(t, "S") == 0 || strcmp(t, "Z") == 0 ||
           strcmp(t, "tS") == 0 || strcmp(t, "dZ") == 0;
}

static bool en_tok_is_voiceless(const char* t) {
    return strcmp(t, "p") == 0 || strcmp(t, "t") == 0 || strcmp(t, "k") == 0 ||
           strcmp(t, "f") == 0 || strcmp(t, "T") == 0 || strcmp(t, "s") == 0 ||
           strcmp(t, "S") == 0 || strcmp(t, "tS") == 0;
}

static void en_push_plural_s(en_seg_t* segs, size_t* sc, size_t max_s) {
    if (*sc > 0 && en_tok_is_sibilant(segs[*sc - 1].tok)) {
        en_push_ex(segs, sc, max_s, "I", true, false, true);
        en_push(segs, sc, max_s, "z", false);
    } else if (*sc > 0 && en_tok_is_voiceless(segs[*sc - 1].tok)) {
        en_push(segs, sc, max_s, "s", false);
    } else {
        en_push(segs, sc, max_s, "z", false);
    }
}

/* Check if letter at pos i has a magic silent-e pattern: V + single C + final silent 'e' */
static bool has_magic_e(const char* w, size_t len, size_t i) {
    if (i + 2 >= len) return false;
    char c1 = w[i + 1];
    if (!en_is_cons(c1) || c1 == 'r' || c1 == 'w' || c1 == 'x' || c1 == 'y') return false;
    /* True word-final V + C + e (make, time, hope, cube, theme) */
    if (i + 2 == len - 1 && w[i + 2] == 'e') return true;
    /* V + C + l + e at end (table, title, noble) */
    if (i + 3 == len - 1 && w[i + 2] == 'l' && w[i + 3] == 'e') return true;
    /* V + C + e + consonant-initial derivational suffix (safely, movement, aliveness, acquirement, usefulness, careless, awesome) */
    if (i + 4 < len && w[i + 2] == 'e') {
        const char* tail = w + i + 3;
        size_t tlen = len - (i + 3);
        if ((tlen == 2 && memcmp(tail, "ly", 2) == 0) ||
            (tlen == 4 && (memcmp(tail, "ment", 4) == 0 || memcmp(tail, "ness", 4) == 0 ||
                           memcmp(tail, "less", 4) == 0 || memcmp(tail, "some", 4) == 0)) ||
            (tlen == 5 && (memcmp(tail, "ments", 5) == 0 || memcmp(tail, "fully", 5) == 0)) ||
            (tlen == 6 && (memcmp(tail, "nesses", 6) == 0 || memcmp(tail, "lessly", 6) == 0)) ||
            (tlen == 3 && memcmp(tail, "ful", 3) == 0)) {
            return true;
        }
    }
    /* V + C + e + s/d/r at end (makes, hoped, paper, super, computer) */
    if (i + 3 == len - 1 && w[i + 2] == 'e' &&
        (w[i + 3] == 's' || w[i + 3] == 'd' || w[i + 3] == 'r')) {
        if (i >= 1 || len <= 5) return true;
    }
    /* V + C + e + rs at end (makers, papers, computers) */
    if (i >= 1 && i + 4 == len - 1 && memcmp(w + i + 2, "ers", 3) == 0) {
        return true;
    }
    /* V + C + ing at end on short stems (making, hoping, using, biting) */
    if (i >= 1 && i + 4 == len - 1 && len <= 7 && c1 != 'v' &&
        memcmp(w + i + 2, "ing", 3) == 0) {
        return true;
    }
    /* Open stressed syllable in short 2-syllable words (music, total, robot, human, nature) */
    if (i >= 1 && i <= 2 && len <= 6 && c1 != 'v' && en_is_vowel(w[i + 2]) && w[i + 2] != 'e') {
        if (w[i] == 'u' || w[i] == 'o') return true;
        if (w[i] == 'a' && i + 5 == len && memcmp(w + i + 2, "ure", 3) == 0) return true;
    }
    return false;
}

/* Check if 'ch' at pos i is Greek /k/ rather than English /tS/ */
static bool is_greek_ch(const char* w, size_t len, size_t i) {
    char n2 = (i + 2 < len) ? w[i + 2] : '\0';
    /* ch before r, l, n, t, s is almost always /k/ (chrome, chlorine, technical, fuchsia) */
    if (n2 == 'r' || n2 == 'l' || n2 == 'n' || n2 == 't') return true;
    /* Known high-frequency Greek stems */
    if (i >= 2 && memcmp(w + i - 2, "ar", 2) == 0 && (n2 == 'i' || n2 == 'a' || n2 == 'e' || n2 == 'o' || n2 == '\0')) return true;
    if (i >= 3 && memcmp(w + i - 3, "psy", 3) == 0) return true;
    if (i >= 2 && memcmp(w + i - 2, "te", 2) == 0 && n2 == 'n') return true;
    if (i >= 2 && memcmp(w + i - 2, "me", 2) == 0 && n2 == 'a') return true;
    if (i >= 3 && memcmp(w + i - 3, "syn", 3) == 0) return true;
    if (i >= 3 && memcmp(w + i - 3, "bro", 3) == 0) return true;
    if (i >= 2 && memcmp(w + i - 2, "or", 2) == 0 && (n2 == 'e' || n2 == 'i')) return true;
    if (i == 0 && len >= 4 && (memcmp(w, "chem", 4) == 0 || memcmp(w, "chol", 4) == 0 ||
                               memcmp(w, "chor", 4) == 0 || (memcmp(w, "char", 4) == 0 && len >= 7 && w[4] == 'a'))) {
        return true;
    }
    if (i == 1 && w[0] == 'e' && n2 == 'o') return true; /* echo */
    return false;
}

/* Check if word ends with a Latinate verb root that takes root stress after a prefix */
static bool has_latinate_verb_root(const char* w, size_t len) {
    static const char* const ROOTS[] = {
        "ect", "ects", "ected", "ecting",
        "ict", "icts", "icted", "icting",
        "uct", "ucts", "ucted", "ucting",
        "mit", "mits", "mitted", "mitting",
        "pel", "pels", "pelled", "pelling",
        "fer", "fers", "ferred", "ferring",
        "tain", "tains", "tained", "taining",
        "sume", "sumes", "sumed", "suming",
        "clude", "cludes", "cluded", "cluding",
        "duce", "duces", "duced", "ducing",
        "fess", "gress", "press", "sist",
        "tend", "tends", "tended", "tending",
        "pend", "pends", "pended", "pending",
        "vent", "vert", "ceive", "cede", "ceed",
        "pose", "poses", "posed", "posing",
        "scribe", "serve", "solve", "volve", "voke",
        "fuse", "rupt", "lect", "ject", "spect",
        "struct", "tract", "quire", "quit", "quitted",
        "scend", "scribe", "spire", "stroy", "spond",
        "fend", "flect", "flate", "flict", "fract",
        "plore", "ploy", "ply", "pare", "pear",
        "pute", "vide", "vince", "vise", "vite",
        "volve", "voke", "cide", "cite", "claim",
        "cline", "cuse", "mand", "mote", "nounce",
        "sume", "sult", "sume", "tact", "tect",
        "test", "tort", "tribute", "trude", "turb",
        "vade", "vail", "vene", "verse", "voke"
    };
    /* Check both raw word and stem stripped of common inflectional/derivational endings */
    size_t slen = len;
    if (slen >= 8 && (en_ends_with(w, slen, "able") || en_ends_with(w, slen, "ible") ||
                      en_ends_with(w, slen, "ment") || en_ends_with(w, slen, "ness") ||
                      en_ends_with(w, slen, "ance") || en_ends_with(w, slen, "ence"))) slen -= 4;
    else if (slen >= 7 && (en_ends_with(w, slen, "ing") || en_ends_with(w, slen, "ive") ||
                           en_ends_with(w, slen, "ers") || en_ends_with(w, slen, "ors"))) slen -= 3;
    else if (slen >= 5 && (en_ends_with(w, slen, "er") || en_ends_with(w, slen, "or") ||
                           en_ends_with(w, slen, "ed") || en_ends_with(w, slen, "es") ||
                           en_ends_with(w, slen, "ly") || en_ends_with(w, slen, "al"))) slen -= 2;
    else if (slen >= 5 && w[slen - 1] == 's') slen -= 1;

    for (size_t k = 0; k < sizeof(ROOTS) / sizeof(ROOTS[0]); k++) {
        if (en_ends_with(w, len, ROOTS[k])) return true;
        if (slen != len) {
            size_t rlen = strlen(ROOTS[k]);
            if (rlen <= slen && memcmp(w + slen - rlen, ROOTS[k], rlen) == 0) return true;
            /* Silent-e dropped before -er/-ing/-ed (comput+er -> pute, produc+er -> duce) */
            if (rlen >= 2 && ROOTS[k][rlen - 1] == 'e' && rlen - 1 <= slen &&
                memcmp(w + slen - (rlen - 1), ROOTS[k], rlen - 1) == 0) return true;
        }
    }
    return false;
}

mg2p_err_t mg2p_en_US_text_to_phonemes(const char* text, char* out, size_t out_size) {
    if (!text || !out || out_size == 0) return MG2P_ERR_INVALID_ARG;
    out[0] = '\0';

    char w[128];
    size_t len = 0;
    for (const char* p = text; *p && len < sizeof(w) - 1; p++) {
        unsigned char ch = (unsigned char)*p;
        if (ch >= 'A' && ch <= 'Z') {
            w[len++] = (char)(ch + ('a' - 'A'));
        } else if ((ch >= 'a' && ch <= 'z') || ch == '-' || ch == '\'') {
            w[len++] = (char)ch;
        }
    }
    w[len] = '\0';
    if (len == 0) return MG2P_OK;

    /* Handle hyphenated compounds recursively (e.g. "forty-two") */
    char* hyphen = strchr(w, '-');
    if (hyphen && hyphen > w && hyphen[1] != '\0') {
        *hyphen = '\0';
        char left_ph[128], right_ph[128];
        mg2p_err_t e1 = mg2p_en_US_text_to_phonemes(w, left_ph, sizeof(left_ph));
        mg2p_err_t e2 = mg2p_en_US_text_to_phonemes(hyphen + 1, right_ph, sizeof(right_ph));
        if (e1 == MG2P_OK && e2 == MG2P_OK) {
            for (char* q = right_ph; *q; q++) {
                if (*q == '\'') *q = ',';
            }
            if (strlen(left_ph) + 1 + strlen(right_ph) >= out_size) {
                return MG2P_ERR_BUFFER_TOO_SMALL;
            }
            snprintf(out, out_size, "%s %s", left_ph, right_ph);
            return MG2P_OK;
        }
    }

    char clean[128];
    size_t clen = 0;
    for (size_t i = 0; i < len; i++) {
        if (w[i] != '\'' && w[i] != '-') clean[clen++] = w[i];
    }
    clean[clen] = '\0';
    len = clen;
    if (len == 0) return MG2P_OK;

    /* Stress tracking hooks populated by productive suffixes */
    int stress_before_vowel_idx = -1; /* Stress vowel strictly before this segment index */
    int stress_exact_seg = -1;        /* Exact segment index of primary stressed vowel */

    en_seg_t segs[128];
    size_t sc = 0;

    size_t i = 0;
    while (i < len) {
        size_t rem = len - i;
        char c = clean[i];
        char n1 = (i + 1 < len) ? clean[i + 1] : '\0';
        char n2 = (i + 2 < len) ? clean[i + 2] : '\0';
        char n3 = (i + 3 < len) ? clean[i + 3] : '\0';
        char p1 = (i > 0) ? clean[i - 1] : '\0';

        /* ---- Multi-layer & terminal productive suffixes (longest first) ---- */
        if (i >= 1 && rem >= 5 && memcmp(clean + i, "ation", 5) == 0 &&
            (rem == 5 || (rem == 6 && clean[i+5] == 's') ||
             (rem == 7 && memcmp(clean + i + 5, "al", 2) == 0) ||
             (rem == 8 && (memcmp(clean + i + 5, "ist", 3) == 0 || memcmp(clean + i + 5, "ary", 3) == 0)) ||
             (rem == 9 && (memcmp(clean + i + 5, "ally", 4) == 0 || memcmp(clean + i + 5, "ists", 4) == 0)))) {
            en_push_ex(segs, &sc, 128, "eI", true, false, true);
            stress_exact_seg = (int)sc - 1;
            en_push(segs, &sc, 128, "S", false);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "n", false);
            if (rem == 6) {
                en_push(segs, &sc, 128, "z", false);
            } else if (rem == 7) {
                en_push_ex(segs, &sc, 128, "@", true, false, true);
                en_push(segs, &sc, 128, "l", false);
            } else if (rem == 8 && clean[i+5] == 'i') {
                en_push_ex(segs, &sc, 128, "I", true, false, true);
                en_push(segs, &sc, 128, "s", false);
                en_push(segs, &sc, 128, "t", false);
            } else if (rem == 8) {
                en_push_ex(segs, &sc, 128, "E", true, false, true);
                en_push(segs, &sc, 128, "r", false);
                en_push_ex(segs, &sc, 128, "i", true, false, true);
            } else if (rem == 9 && clean[i+5] == 'i') {
                en_push_ex(segs, &sc, 128, "I", true, false, true);
                en_push(segs, &sc, 128, "s", false);
                en_push(segs, &sc, 128, "t", false);
                en_push(segs, &sc, 128, "s", false);
            } else if (rem == 9) {
                en_push_ex(segs, &sc, 128, "@", true, false, true);
                en_push(segs, &sc, 128, "l", false);
                en_push_ex(segs, &sc, 128, "i", true, false, true);
            }
            i += rem; continue;
        }
        if (i >= 2 && rem >= 4 && memcmp(clean + i, "tion", 4) == 0 &&
            (rem == 4 || (rem == 5 && clean[i+4] == 's') ||
             (rem == 6 && (memcmp(clean + i + 4, "al", 2) == 0 || memcmp(clean + i + 4, "ed", 2) == 0 ||
                           memcmp(clean + i + 4, "er", 2) == 0)) ||
             (rem == 7 && (memcmp(clean + i + 4, "ing", 3) == 0 || memcmp(clean + i + 4, "ist", 3) == 0 ||
                           memcmp(clean + i + 4, "ism", 3) == 0 || memcmp(clean + i + 4, "ary", 3) == 0 ||
                           memcmp(clean + i + 4, "ers", 3) == 0)) ||
             (rem == 8 && (memcmp(clean + i + 4, "ally", 4) == 0 || memcmp(clean + i + 4, "ists", 4) == 0 ||
                           memcmp(clean + i + 4, "able", 4) == 0 || memcmp(clean + i + 4, "less", 4) == 0)))) {
            stress_before_vowel_idx = (int)sc;
            en_push(segs, &sc, 128, (p1 == 's') ? "tS" : "S", false);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "n", false);
            if (rem == 4) {
                i += 4; continue;
            } else if (rem == 5) {
                en_push(segs, &sc, 128, "z", false);
                i += 5; continue;
            } else if (rem == 6 && clean[i+4] == 'a') {
                en_push_ex(segs, &sc, 128, "@", true, false, true);
                en_push(segs, &sc, 128, "l", false);
                i += 6; continue;
            } else if (rem == 8 && clean[i+4] == 'a' && clean[i+5] == 'l') {
                en_push_ex(segs, &sc, 128, "@", true, false, true);
                en_push(segs, &sc, 128, "l", false);
                en_push_ex(segs, &sc, 128, "i", true, false, true);
                i += 8; continue;
            } else {
                /* Let trailing -ed, -ing, -ist(s), -ism, -ary, -able, -less, -er(s) parse via existing suffix rules */
                i += 4; continue;
            }
        }
        if (i >= 2 && rem >= 4 && memcmp(clean + i, "sion", 4) == 0 &&
            (rem == 4 || (rem == 5 && clean[i+4] == 's') ||
             (rem == 6 && memcmp(clean + i + 4, "al", 2) == 0))) {
            stress_before_vowel_idx = (int)sc;
            bool voiced = en_is_vowel(p1) || p1 == 'r';
            en_push(segs, &sc, 128, voiced ? "Z" : "S", false);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "n", false);
            if (rem == 5) en_push(segs, &sc, 128, "z", false);
            else if (rem == 6) {
                en_push_ex(segs, &sc, 128, "@", true, false, true);
                en_push(segs, &sc, 128, "l", false);
            }
            i += rem; continue;
        }
        if (i >= 2 && (rem == 4 || (rem == 5 && clean[i+4] == 's')) && memcmp(clean + i, "cian", 4) == 0) {
            stress_before_vowel_idx = (int)sc;
            en_push(segs, &sc, 128, "S", false);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "n", false);
            if (rem == 5) en_push(segs, &sc, 128, "z", false);
            i += rem; continue;
        }
        if (i >= 3 && (rem == 7 || (rem == 9 && memcmp(clean + i + 6, "ies", 3) == 0)) &&
            (memcmp(clean + i, "abilit", 6) == 0 || memcmp(clean + i, "ibilit", 6) == 0) &&
            (rem == 9 || clean[i+6] == 'y')) {
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "b", false);
            en_push_ex(segs, &sc, 128, "I", true, false, true);
            stress_exact_seg = (int)sc - 1;
            en_push(segs, &sc, 128, "l", false);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "t", false);
            en_push_ex(segs, &sc, 128, "i", true, false, true);
            if (rem == 9) en_push(segs, &sc, 128, "z", false);
            i += rem; continue;
        }
        if (i >= 3 && (rem == 7 || (rem == 8 && clean[i+7] == 's')) && memcmp(clean + i, "ization", 7) == 0) {
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "z", false);
            en_push_ex(segs, &sc, 128, "eI", true, false, true);
            stress_exact_seg = (int)sc - 1;
            en_push(segs, &sc, 128, "S", false);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "n", false);
            if (rem == 8) en_push(segs, &sc, 128, "z", false);
            i += rem; continue;
        }
        if (i >= 3 && (rem == 8 || (rem == 10 && memcmp(clean + i + 8, "ly", 2) == 0)) &&
            memcmp(clean + i, "ological", 8) == 0) {
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "l", false);
            en_push_ex(segs, &sc, 128, "aa", true, false, true);
            stress_exact_seg = (int)sc - 1;
            en_push(segs, &sc, 128, "dZ", false);
            en_push_ex(segs, &sc, 128, "I", true, false, true);
            en_push(segs, &sc, 128, "k", false);
            if (rem == 10) {
                en_push(segs, &sc, 128, "l", false);
                en_push_ex(segs, &sc, 128, "i", true, false, true);
            } else {
                en_push_ex(segs, &sc, 128, "@", true, false, true);
                en_push(segs, &sc, 128, "l", false);
            }
            i += rem; continue;
        }
        if (i >= 3 && (rem == 5 || (rem == 7 && memcmp(clean + i + 4, "ies", 3) == 0) ||
                       (rem == 7 && memcmp(clean + i + 4, "ist", 3) == 0) ||
                       (rem == 8 && memcmp(clean + i + 4, "ists", 4) == 0)) &&
            memcmp(clean + i, "olog", 4) == 0 && (rem != 5 || clean[i+4] == 'y')) {
            en_push_ex(segs, &sc, 128, "aa", true, false, true);
            stress_exact_seg = (int)sc - 1;
            en_push(segs, &sc, 128, "l", false);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "dZ", false);
            if (rem == 5) {
                en_push_ex(segs, &sc, 128, "i", true, false, true);
            } else if (clean[i+5] == 'e') {
                en_push_ex(segs, &sc, 128, "i", true, false, true);
                en_push(segs, &sc, 128, "z", false);
            } else {
                en_push_ex(segs, &sc, 128, "I", true, false, true);
                en_push(segs, &sc, 128, "s", false);
                en_push(segs, &sc, 128, "t", false);
                if (rem == 8) en_push(segs, &sc, 128, "s", false);
            }
            i += rem; continue;
        }
        if (i >= 3 && rem == 6 && memcmp(clean + i, "graphy", 6) == 0) {
            stress_before_vowel_idx = (int)sc;
            en_push(segs, &sc, 128, "g", false);
            en_push(segs, &sc, 128, "r", false);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "f", false);
            en_push_ex(segs, &sc, 128, "i", true, false, true);
            i += 6; continue;
        }
        if (i >= 3 && rem == 6 && memcmp(clean + i, "ically", 6) == 0) {
            stress_before_vowel_idx = (int)sc;
            en_push_ex(segs, &sc, 128, "I", true, false, true);
            en_push(segs, &sc, 128, "k", false);
            en_push(segs, &sc, 128, "l", false);
            en_push_ex(segs, &sc, 128, "i", true, false, true);
            i += 6; continue;
        }
        if (i >= 3 && rem == 4 && memcmp(clean + i, "ical", 4) == 0) {
            stress_before_vowel_idx = (int)sc;
            en_push_ex(segs, &sc, 128, "I", true, false, true);
            en_push(segs, &sc, 128, "k", false);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "l", false);
            i += 4; continue;
        }
        if (i >= 2 && (rem == 4 || (rem == 5 && clean[i+4] == 's')) && memcmp(clean + i, "ture", 4) == 0) {
            en_push(segs, &sc, 128, "tS", false);
            en_push_ex(segs, &sc, 128, "3r", true, false, true);
            if (rem == 5) en_push(segs, &sc, 128, "z", false);
            i += rem; continue;
        }
        if (i >= 2 && rem >= 5 && memcmp(clean + i, "tural", 5) == 0 &&
            (rem == 5 || (rem == 7 && memcmp(clean + i + 5, "ly", 2) == 0))) {
            en_push(segs, &sc, 128, "tS", false);
            en_push_ex(segs, &sc, 128, "3r", true, false, true);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "l", false);
            if (rem == 7) en_push_ex(segs, &sc, 128, "i", true, false, true);
            i += rem; continue;
        }
        if (i >= 2 && ((rem == 5 && memcmp(clean + i, "tured", 5) == 0) ||
                       (rem == 6 && memcmp(clean + i, "turing", 6) == 0))) {
            en_push(segs, &sc, 128, "tS", false);
            en_push_ex(segs, &sc, 128, "3r", true, false, true);
            if (rem == 5) en_push(segs, &sc, 128, "d", false);
            else {
                en_push_ex(segs, &sc, 128, "I", true, false, true);
                en_push(segs, &sc, 128, "N", false);
            }
            i += rem; continue;
        }
        if (i >= 3 && (rem == 4 || (rem == 5 && (clean[i+4] == 's' || clean[i+4] == 'd')) ||
                       (rem == 6 && memcmp(clean + i + 4, "ng", 2) == 0 && clean[i+3] == 'i')) &&
            memcmp(clean + i, "sure", 4) == 0) {
            en_push(segs, &sc, 128, en_is_vowel(p1) ? "Z" : "S", false);
            en_push_ex(segs, &sc, 128, "3r", true, false, true);
            if (rem == 5 && clean[i+4] == 's') en_push(segs, &sc, 128, "z", false);
            else if (rem == 5 && clean[i+4] == 'd') en_push(segs, &sc, 128, "d", false);
            i += rem; continue;
        }
        if (i >= 2 && (rem == 4 || (rem == 6 && memcmp(clean + i + 4, "ly", 2) == 0)) &&
            (memcmp(clean + i, "cial", 4) == 0 || memcmp(clean + i, "tial", 4) == 0)) {
            stress_before_vowel_idx = (int)sc;
            en_push(segs, &sc, 128, "S", false);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "l", false);
            if (rem == 6) en_push_ex(segs, &sc, 128, "i", true, false, true);
            i += rem; continue;
        }
        if (i >= 2 && (rem == 6 || (rem == 8 && memcmp(clean + i + 6, "ly", 2) == 0) ||
                       (rem == 10 && memcmp(clean + i + 6, "ness", 4) == 0)) &&
            (memcmp(clean + i, "aceous", 6) == 0 || memcmp(clean + i, "acious", 6) == 0 ||
             memcmp(clean + i, "atious", 6) == 0)) {
            en_push_ex(segs, &sc, 128, "eI", true, false, true);
            stress_exact_seg = (int)sc - 1;
            en_push(segs, &sc, 128, "S", false);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "s", false);
            if (rem == 8) {
                en_push(segs, &sc, 128, "l", false);
                en_push_ex(segs, &sc, 128, "i", true, false, true);
            } else if (rem == 10) {
                en_push(segs, &sc, 128, "n", false);
                en_push_ex(segs, &sc, 128, "@", true, false, true);
                en_push(segs, &sc, 128, "s", false);
            }
            i += rem; continue;
        }
        if (i >= 2 && (rem == 5 || (rem == 7 && memcmp(clean + i + 5, "ly", 2) == 0) ||
                       (rem == 9 && memcmp(clean + i + 5, "ness", 4) == 0)) &&
            (memcmp(clean + i, "cious", 5) == 0 || memcmp(clean + i, "tious", 5) == 0)) {
            stress_before_vowel_idx = (int)sc;
            en_push(segs, &sc, 128, "S", false);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "s", false);
            if (rem == 7) {
                en_push(segs, &sc, 128, "l", false);
                en_push_ex(segs, &sc, 128, "i", true, false, true);
            } else if (rem == 9) {
                en_push(segs, &sc, 128, "n", false);
                en_push_ex(segs, &sc, 128, "@", true, false, true);
                en_push(segs, &sc, 128, "s", false);
            }
            i += rem; continue;
        }
        if (i >= 3 && (rem == 4 || rem == 5) &&
            (memcmp(clean + i, "ette", 4) == 0 && (rem == 4 || clean[i+4] == 's'))) {
            en_push_ex(segs, &sc, 128, "E", true, false, true);
            stress_exact_seg = (int)sc - 1;
            en_push(segs, &sc, 128, "t", false);
            if (rem == 5) en_push(segs, &sc, 128, "s", false);
            i += rem; continue;
        }
        if (i >= 3 && rem == 4 && memcmp(clean + i, "ique", 4) == 0) {
            en_push_ex(segs, &sc, 128, "i:", true, false, true);
            stress_exact_seg = (int)sc - 1;
            en_push(segs, &sc, 128, "k", false);
            i += 4; continue;
        }
        if (i >= 3 && rem == 5 && memcmp(clean + i, "esque", 5) == 0) {
            en_push_ex(segs, &sc, 128, "E", true, false, true);
            stress_exact_seg = (int)sc - 1;
            en_push(segs, &sc, 128, "s", false);
            en_push(segs, &sc, 128, "k", false);
            i += 5; continue;
        }
        if (i >= 3 && (rem == 4 || (rem == 5 && clean[i+4] == 's') ||
                       (rem == 8 && memcmp(clean + i + 4, "ness", 4) == 0)) &&
            (memcmp(clean + i, "able", 4) == 0 || memcmp(clean + i, "ible", 4) == 0)) {
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "b", false);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "l", false);
            if (rem == 5) {
                en_push(segs, &sc, 128, "z", false);
            } else if (rem == 8) {
                en_push(segs, &sc, 128, "n", false);
                en_push_ex(segs, &sc, 128, "@", true, false, true);
                en_push(segs, &sc, 128, "s", false);
            }
            i += rem; continue;
        }
        if (i >= 3 && rem == 4 && (memcmp(clean + i, "ably", 4) == 0 || memcmp(clean + i, "ibly", 4) == 0)) {
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "b", false);
            en_push(segs, &sc, 128, "l", false);
            en_push_ex(segs, &sc, 128, "i", true, false, true);
            i += 4; continue;
        }
        if (i >= 3 && (rem == 4 || (rem == 5 && clean[i+4] == 's')) && memcmp(clean + i, "ment", 4) == 0) {
            en_push(segs, &sc, 128, "m", false);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "n", false);
            en_push(segs, &sc, 128, "t", false);
            if (rem == 5) en_push(segs, &sc, 128, "s", false);
            i += rem; continue;
        }
        if (i >= 3 && (rem == 4 || (rem == 6 && memcmp(clean + i + 4, "es", 2) == 0)) && memcmp(clean + i, "ness", 4) == 0) {
            en_push(segs, &sc, 128, "n", false);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "s", false);
            if (rem == 6) {
                en_push_ex(segs, &sc, 128, "I", true, false, true);
                en_push(segs, &sc, 128, "z", false);
            }
            i += rem; continue;
        }
        if (i >= 3 && (rem == 4 || (rem == 6 && memcmp(clean + i + 4, "ly", 2) == 0)) && memcmp(clean + i, "less", 4) == 0) {
            en_push(segs, &sc, 128, "l", false);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "s", false);
            if (rem == 6) {
                en_push(segs, &sc, 128, "l", false);
                en_push_ex(segs, &sc, 128, "i", true, false, true);
            }
            i += rem; continue;
        }
        if (i >= 3 && (rem == 3 || (rem == 5 && memcmp(clean + i + 3, "ly", 2) == 0)) && memcmp(clean + i, "ful", 3) == 0) {
            en_push(segs, &sc, 128, "f", false);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "l", false);
            if (rem == 5) en_push_ex(segs, &sc, 128, "i", true, false, true);
            i += rem; continue;
        }
        if (i >= 3 && (rem == 3 || (rem == 5 && memcmp(clean + i + 3, "ly", 2) == 0) ||
                       (rem == 7 && memcmp(clean + i + 3, "ness", 4) == 0)) && memcmp(clean + i, "ous", 3) == 0) {
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "s", false);
            if (rem == 5) {
                en_push(segs, &sc, 128, "l", false);
                en_push_ex(segs, &sc, 128, "i", true, false, true);
            } else if (rem == 7) {
                en_push(segs, &sc, 128, "n", false);
                en_push_ex(segs, &sc, 128, "@", true, false, true);
                en_push(segs, &sc, 128, "s", false);
            }
            i += rem; continue;
        }
        if (i >= 3 && (rem == 3 || (rem == 4 && clean[i+3] == 's') ||
                       (rem == 5 && memcmp(clean + i + 3, "ly", 2) == 0) ||
                       (rem == 7 && memcmp(clean + i + 3, "ness", 4) == 0)) &&
            memcmp(clean + i, "ive", 3) == 0) {
            en_push_ex(segs, &sc, 128, "I", true, false, true);
            en_push(segs, &sc, 128, "v", false);
            if (rem == 4) en_push(segs, &sc, 128, "z", false);
            else if (rem == 5) {
                en_push(segs, &sc, 128, "l", false);
                en_push_ex(segs, &sc, 128, "i", true, false, true);
            } else if (rem == 7) {
                en_push(segs, &sc, 128, "n", false);
                en_push_ex(segs, &sc, 128, "@", true, false, true);
                en_push(segs, &sc, 128, "s", false);
            }
            i += rem; continue;
        }
        if (i >= 3 && (rem == 3 && memcmp(clean + i, "ity", 3) == 0)) {
            stress_before_vowel_idx = (int)sc;
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "t", false);
            en_push_ex(segs, &sc, 128, "i", true, false, true);
            i += 3; continue;
        }
        if (i >= 3 && rem == 5 && memcmp(clean + i, "ities", 5) == 0) {
            stress_before_vowel_idx = (int)sc;
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "t", false);
            en_push_ex(segs, &sc, 128, "i", true, false, true);
            en_push(segs, &sc, 128, "z", false);
            i += 5; continue;
        }
        if (i >= 3 && rem == 4 && memcmp(clean + i, "ally", 4) == 0) {
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "l", false);
            en_push_ex(segs, &sc, 128, "i", true, false, true);
            i += 4; continue;
        }
        if (i >= 3 && (rem == 4 || (rem == 6 && memcmp(clean + i + 4, "ly", 2) == 0)) && memcmp(clean + i, "ated", 4) == 0) {
            en_push_ex(segs, &sc, 128, "eI", true, false, true);
            en_push(segs, &sc, 128, "t", false);
            en_push_ex(segs, &sc, 128, "I", true, false, true);
            en_push(segs, &sc, 128, "d", false);
            if (rem == 6) {
                en_push(segs, &sc, 128, "l", false);
                en_push_ex(segs, &sc, 128, "i", true, false, true);
            }
            i += rem; continue;
        }
        if (i >= 3 && rem == 4 && memcmp(clean + i, "ates", 4) == 0) {
            en_push_ex(segs, &sc, 128, "eI", true, false, true);
            en_push(segs, &sc, 128, "t", false);
            en_push(segs, &sc, 128, "s", false);
            i += 4; continue;
        }
        if (i >= 3 && (rem == 5 || (rem == 7 && memcmp(clean + i + 5, "ly", 2) == 0)) && memcmp(clean + i, "ating", 5) == 0) {
            en_push_ex(segs, &sc, 128, "eI", true, false, true);
            en_push(segs, &sc, 128, "t", false);
            en_push_ex(segs, &sc, 128, "I", true, false, true);
            en_push(segs, &sc, 128, "N", false);
            if (rem == 7) {
                en_push(segs, &sc, 128, "l", false);
                en_push_ex(segs, &sc, 128, "i", true, false, true);
            }
            i += rem; continue;
        }
        if (i >= 3 && (rem == 4 || (rem == 6 && memcmp(clean + i + 4, "ly", 2) == 0) ||
                       (rem == 8 && memcmp(clean + i + 4, "ness", 4) == 0)) &&
            (memcmp(clean + i, "ious", 4) == 0 || memcmp(clean + i, "eous", 4) == 0)) {
            stress_before_vowel_idx = (int)sc;
            en_push_ex(segs, &sc, 128, "i", true, false, true);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "s", false);
            if (rem == 6) {
                en_push(segs, &sc, 128, "l", false);
                en_push_ex(segs, &sc, 128, "i", true, false, true);
            } else if (rem == 8) {
                en_push(segs, &sc, 128, "n", false);
                en_push_ex(segs, &sc, 128, "@", true, false, true);
                en_push(segs, &sc, 128, "s", false);
            }
            i += rem; continue;
        }
        if (i >= 3 && (rem == 4 || (rem == 5 && clean[i+4] == 's')) &&
            (memcmp(clean + i, "ance", 4) == 0 || memcmp(clean + i, "ence", 4) == 0)) {
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "n", false);
            en_push(segs, &sc, 128, "s", false);
            if (rem == 5) {
                en_push_ex(segs, &sc, 128, "I", true, false, true);
                en_push(segs, &sc, 128, "z", false);
            }
            i += rem; continue;
        }
        if (i >= 3 && (rem == 4 || (rem == 5 && clean[i+4] == 's')) && memcmp(clean + i, "ward", 4) == 0) {
            en_push(segs, &sc, 128, "w", false);
            en_push_ex(segs, &sc, 128, "3r", true, false, true);
            en_push(segs, &sc, 128, "d", false);
            if (rem == 5) en_push(segs, &sc, 128, "z", false);
            i += rem; continue;
        }
        if (i >= 3 && rem == 4 && memcmp(clean + i, "some", 4) == 0) {
            en_push(segs, &sc, 128, "s", false);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "m", false);
            i += 4; continue;
        }
        if (i >= 3 && (rem == 3 || (rem == 4 && clean[i+3] == 's')) && memcmp(clean + i, "ism", 3) == 0) {
            en_push_ex(segs, &sc, 128, "I", true, false, true);
            en_push(segs, &sc, 128, "z", false);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "m", false);
            if (rem == 4) en_push(segs, &sc, 128, "z", false);
            i += rem; continue;
        }
        if (i >= 3 && (rem == 3 || (rem == 4 && clean[i+3] == 's')) && memcmp(clean + i, "ist", 3) == 0) {
            en_push_ex(segs, &sc, 128, "I", true, false, true);
            en_push(segs, &sc, 128, "s", false);
            en_push(segs, &sc, 128, "t", false);
            if (rem == 4) en_push(segs, &sc, 128, "s", false);
            i += rem; continue;
        }
        if (i >= 3 && (rem == 3 || (rem == 4 && (clean[i+3] == 'd' || clean[i+3] == 's' || clean[i+3] == 'r'))) &&
            (memcmp(clean + i, "ize", 3) == 0 || memcmp(clean + i, "ise", 3) == 0)) {
            en_push_ex(segs, &sc, 128, "aI", true, false, true);
            en_push(segs, &sc, 128, "z", false);
            if (rem == 4 && clean[i+3] == 'd') en_push(segs, &sc, 128, "d", false);
            else if (rem == 4 && clean[i+3] == 's') {
                en_push_ex(segs, &sc, 128, "I", true, false, true);
                en_push(segs, &sc, 128, "z", false);
            } else if (rem == 4 && clean[i+3] == 'r') {
                en_push_ex(segs, &sc, 128, "3r", true, false, true);
            }
            i += rem; continue;
        }
        if (i >= 3 && rem == 5 && (memcmp(clean + i, "izing", 5) == 0 || memcmp(clean + i, "ising", 5) == 0)) {
            en_push_ex(segs, &sc, 128, "aI", true, false, true);
            en_push(segs, &sc, 128, "z", false);
            en_push_ex(segs, &sc, 128, "I", true, false, true);
            en_push(segs, &sc, 128, "N", false);
            i += 5; continue;
        }
        if (i >= 3 && (rem == 3 || (rem == 4 && clean[i+3] == 's')) && memcmp(clean + i, "ium", 3) == 0) {
            stress_before_vowel_idx = (int)sc;
            en_push_ex(segs, &sc, 128, "i", true, false, true);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "m", false);
            if (rem == 4) en_push(segs, &sc, 128, "z", false);
            i += rem; continue;
        }
        if (i >= 3 && (rem == 3 || (rem == 4 && clean[i+3] == 's')) && memcmp(clean + i, "ian", 3) == 0) {
            stress_before_vowel_idx = (int)sc;
            en_push_ex(segs, &sc, 128, "i", true, false, true);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "n", false);
            if (rem == 4) en_push(segs, &sc, 128, "z", false);
            i += rem; continue;
        }
        if (i >= 3 && (rem == 3 || (rem == 4 && clean[i+3] == 's')) && memcmp(clean + i, "ial", 3) == 0) {
            stress_before_vowel_idx = (int)sc;
            en_push_ex(segs, &sc, 128, "i", true, false, true);
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "l", false);
            if (rem == 4) en_push(segs, &sc, 128, "z", false);
            i += rem; continue;
        }
        if (i >= 4 && (rem == 3 || (rem == 4 && clean[i+3] == 's')) && memcmp(clean + i, "age", 3) == 0 && en_is_cons(p1)) {
            /* Unstressed polysyllabic -age (village, message, language, package) -> /ɪdʒ/ */
            en_push_ex(segs, &sc, 128, "I", true, false, true);
            en_push(segs, &sc, 128, "dZ", false);
            if (rem == 4) {
                en_push_ex(segs, &sc, 128, "I", true, false, true);
                en_push(segs, &sc, 128, "z", false);
            }
            i += rem; continue;
        }
        if (i >= 3 && rem == 3 && memcmp(clean + i, "ing", 3) == 0) {
            en_push_ex(segs, &sc, 128, "I", true, false, true);
            en_push(segs, &sc, 128, "N", false);
            i += 3; continue;
        }
        if (i >= 3 && (rem == 2 || (rem == 3 && clean[i+2] == 's')) && memcmp(clean + i, "ic", 2) == 0) {
            stress_before_vowel_idx = (int)sc;
            en_push_ex(segs, &sc, 128, "I", true, false, true);
            en_push(segs, &sc, 128, "k", false);
            if (rem == 3) en_push(segs, &sc, 128, "s", false);
            i += rem; continue;
        }
        if (i >= 3 && rem == 2 && memcmp(clean + i, "ly", 2) == 0) {
            en_push(segs, &sc, 128, "l", false);
            en_push_ex(segs, &sc, 128, "i", true, false, true);
            i += 2; continue;
        }
        if (i >= 3 && rem == 2 && memcmp(clean + i, "ed", 2) == 0) {
            if (sc > 0 && (strcmp(segs[sc - 1].tok, "t") == 0 || strcmp(segs[sc - 1].tok, "d") == 0)) {
                en_push_ex(segs, &sc, 128, "I", true, false, true);
                en_push(segs, &sc, 128, "d", false);
            } else if (sc > 0 && en_tok_is_voiceless(segs[sc - 1].tok)) {
                en_push(segs, &sc, 128, "t", false);
            } else {
                en_push(segs, &sc, 128, "d", false);
            }
            i += 2; continue;
        }
        if (i >= 3 && rem == 2 && memcmp(clean + i, "es", 2) == 0 && sc > 0) {
            en_push_plural_s(segs, &sc, 128);
            i += 2; continue;
        }
        if (i >= 3 && rem == 3 && (memcmp(clean + i, "ers", 3) == 0 || memcmp(clean + i, "ors", 3) == 0)) {
            en_push_ex(segs, &sc, 128, "3r", true, false, true);
            en_push(segs, &sc, 128, "z", false);
            i += 3; continue;
        }
        if (i >= 3 && rem == 2 && (memcmp(clean + i, "er", 2) == 0 || memcmp(clean + i, "or", 2) == 0)) {
            en_push_ex(segs, &sc, 128, "3r", true, false, true);
            i += 2; continue;
        }
        if (i >= 3 && rem == 2 && memcmp(clean + i, "al", 2) == 0 && en_is_cons(p1)) {
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "l", false);
            i += 2; continue;
        }
        if (i >= 3 && rem == 2 && memcmp(clean + i, "le", 2) == 0 && en_is_cons(p1)) {
            en_push_ex(segs, &sc, 128, "@", true, false, true);
            en_push(segs, &sc, 128, "l", false);
            i += 2; continue;
        }
        if (i >= 2 && rem == 3 && memcmp(clean + i, "gue", 3) == 0) {
            en_push(segs, &sc, 128, "g", false);
            i += 3; continue;
        }
        if (i >= 2 && rem == 3 && memcmp(clean + i, "que", 3) == 0) {
            en_push(segs, &sc, 128, "k", false);
            i += 3; continue;
        }

        /* ---- Trigraphs & silent letter clusters ---- */
        if (i == 0 && rem >= 4 && memcmp(clean, "aero", 4) == 0) {
            en_push_ex(segs, &sc, 128, "E", true, false, true);
            en_push(segs, &sc, 128, "r", false);
            en_push_ex(segs, &sc, 128, "oU", true, false, true);
            i += 4; continue;
        }
        if (rem >= 3 && memcmp(clean + i, "sch", 3) == 0) {
            /* Germanic sch+C (schmidt, schneider) -> /S/; Greek/Latin sch+V (school, scheme) -> /sk/ */
            if (n3 && en_is_cons(n3) && n3 != 'r' && n3 != 'l') {
                en_push(segs, &sc, 128, "S", false);
            } else if (i == 0 && (n3 == 'w' || n3 == 'n' || n3 == 'm' || n3 == 'l' || n3 == 'r' || n3 == 't' || n3 == 'p')) {
                en_push(segs, &sc, 128, "S", false);
            } else {
                en_push(segs, &sc, 128, "s", false);
                en_push(segs, &sc, 128, "k", false);
            }
            i += 3; continue;
        }
        if (rem >= 3 && memcmp(clean + i, "igh", 3) == 0) {
            en_push_ex(segs, &sc, 128, "aI", true, false, true);
            i += 3; continue;
        }
        if (rem >= 3 && memcmp(clean + i, "tch", 3) == 0) {
            en_push(segs, &sc, 128, "tS", false);
            i += 3; continue;
        }
        if (rem >= 3 && memcmp(clean + i, "dge", 3) == 0) {
            en_push(segs, &sc, 128, "dZ", false);
            i += 3; continue;
        }
        if (rem >= 3 && memcmp(clean + i, "air", 3) == 0) {
            en_push_ex(segs, &sc, 128, "E", true, false, true);
            en_push(segs, &sc, 128, "r", false);
            i += 3; continue;
        }
        if (rem >= 3 && memcmp(clean + i, "eer", 3) == 0) {
            en_push_ex(segs, &sc, 128, "I", true, false, true);
            if (i >= 3 && (rem == 3 || (rem == 4 && n3 == 's'))) {
                stress_exact_seg = (int)sc - 1;
            }
            en_push(segs, &sc, 128, "r", false);
            i += 3; continue;
        }
        if (rem >= 3 && memcmp(clean + i, "ear", 3) == 0) {
            if (i + 3 < len && en_is_cons(clean[i + 3])) {
                en_push_ex(segs, &sc, 128, "3:", true, false, true);
                en_push(segs, &sc, 128, "r", false);
            } else {
                en_push_ex(segs, &sc, 128, "I", true, false, true);
                en_push(segs, &sc, 128, "r", false);
            }
            i += 3; continue;
        }
        if (rem >= 3 && memcmp(clean + i, "are", 3) == 0 && i + 3 == len) {
            en_push_ex(segs, &sc, 128, "E", true, false, true);
            en_push(segs, &sc, 128, "r", false);
            i += 3; continue;
        }
        if (rem >= 3 && memcmp(clean + i, "ore", 3) == 0 && i + 3 == len) {
            en_push_ex(segs, &sc, 128, "O:", true, false, true);
            en_push(segs, &sc, 128, "r", false);
            i += 3; continue;
        }
        if (rem >= 3 && memcmp(clean + i, "ire", 3) == 0 && i + 3 == len) {
            en_push_ex(segs, &sc, 128, "aI", true, false, true);
            en_push_ex(segs, &sc, 128, "3r", true, false, true);
            i += 3; continue;
        }
        if (rem >= 3 && memcmp(clean + i, "ure", 3) == 0 && i + 3 == len) {
            en_push_ex(segs, &sc, 128, "U", true, false, true);
            en_push(segs, &sc, 128, "r", false);
            i += 3; continue;
        }
        if (rem >= 3 && memcmp(clean + i, "all", 3) == 0 &&
            (i + 3 == len || (en_is_cons(clean[i + 3]) && clean[i + 3] != 'y'))) {
            en_push_ex(segs, &sc, 128, "O:", true, false, true);
            en_push(segs, &sc, 128, "l", false);
            i += 3; continue;
        }
        if (rem >= 3 && memcmp(clean + i, "alk", 3) == 0) {
            en_push_ex(segs, &sc, 128, "O:", true, false, true);
            en_push(segs, &sc, 128, "k", false);
            i += 3; continue;
        }

        /* ---- Consonant digraphs & silent clusters ---- */
        if (i == 0 && c == 'k' && n1 == 'n') { en_push(segs, &sc, 128, "n", false); i += 2; continue; }
        if (i == 0 && c == 'w' && n1 == 'r') { en_push(segs, &sc, 128, "r", false); i += 2; continue; }
        if (i == 0 && c == 'g' && n1 == 'n') { en_push(segs, &sc, 128, "n", false); i += 2; continue; }
        if (i == 0 && c == 'p' && (n1 == 's' || n1 == 'n' || n1 == 't')) {
            char cb[2] = {n1, '\0'};
            en_push(segs, &sc, 128, cb, false);
            i += 2; continue;
        }
        if (i == 0 && c == 'r' && n1 == 'h') { en_push(segs, &sc, 128, "r", false); i += 2; continue; }
        if (c == 'm' && n1 == 'b' && i + 2 == len) { en_push(segs, &sc, 128, "m", false); i += 2; continue; }
        if (c == 's' && n1 == 'c' && en_is_front(n2)) { en_push(segs, &sc, 128, "s", false); i += 2; continue; }
        if (c == 'x' && n1 == 'c' && en_is_front(n2)) {
            en_push(segs, &sc, 128, "k", false);
            en_push(segs, &sc, 128, "s", false);
            i += 2; continue;
        }
        if (c == 'c' && n1 == 'q') {
            /* acquire, acquit, acquaint -> single /k/ before qu */
            i++; continue;
        }
        if (c == 's' && n1 == 'h') { en_push(segs, &sc, 128, "S", false); i += 2; continue; }
        if (c == 'c' && n1 == 'h') {
            en_push(segs, &sc, 128, is_greek_ch(clean, len, i) ? "k" : "tS", false);
            i += 2; continue;
        }
        if (c == 'p' && n1 == 'h') { en_push(segs, &sc, 128, "f", false); i += 2; continue; }
        if (c == 'w' && n1 == 'h') { en_push(segs, &sc, 128, "w", false); i += 2; continue; }
        if (c == 'c' && n1 == 'k') { en_push(segs, &sc, 128, "k", false); i += 2; continue; }
        if (c == 't' && n1 == 'h') {
            bool voiced = (i > 0 && en_is_vowel(p1) && (n2 == 'e' || n2 == 'i') &&
                          (i + 2 == len - 1 || (i + 3 < len && clean[i + 3] == 'r')));
            en_push(segs, &sc, 128, voiced ? "D" : "T", false);
            i += 2; continue;
        }
        if (c == 'n' && n1 == 'g') {
            bool soft_ng = (n2 == 'e' && (i + 3 == len || n3 == 'n' || n3 == 'l' || n3 == 's' || n3 == 'd' || n3 == 't' || n3 == 'o')) ||
                           (n2 == 'i' && (n3 == 'n' || n3 == 'b' || n3 == 'c' || n3 == 'v'));
            if (soft_ng) {
                en_push(segs, &sc, 128, "n", false);
                en_push(segs, &sc, 128, "dZ", false);
            } else {
                en_push(segs, &sc, 128, "N", false);
                if (n2 && en_is_vowel(n2) && !(i + 2 == len - 2 && n2 == 'e' && clean[i + 3] == 'r')) {
                    en_push(segs, &sc, 128, "g", false);
                }
            }
            i += 2; continue;
        }
        if (c == 'n' && n1 == 'k') {
            en_push(segs, &sc, 128, "N", false);
            en_push(segs, &sc, 128, "k", false);
            i += 2; continue;
        }
        if (c == 'n' && n1 == 'c' && n2 && !en_is_front(n2) && n2 != 'h') {
            en_push(segs, &sc, 128, "N", false);
            en_push(segs, &sc, 128, "k", false);
            i += 2; continue;
        }
        if (c == 'g' && n1 == 'h') {
            if (i == 0) en_push(segs, &sc, 128, "g", false);
            i += 2; continue;
        }
        if (c == 'q' && n1 == 'u') {
            en_push(segs, &sc, 128, "k", false);
            en_push(segs, &sc, 128, "w", false);
            i += 2; continue;
        }

        /* ---- Vowel teams & R-controlled vowels ---- */
        if (c == 'e' && n1 == 'e') {
            en_push_ex(segs, &sc, 128, "i:", true, false, true);
            if (i >= 3 && i + 2 == len && len >= 6) stress_exact_seg = (int)sc - 1; /* employee, refugee */
            i += 2; continue;
        }
        if (c == 'e' && n1 == 'a') {
            /* Closed -ead/-ealth/-eant/-eath/-eav- often /E/, default /i:/ */
            bool short_ea = (n2 == 'd' && i + 3 == len && p1 != 'r' && p1 != 'l' && p1 != 'b') ||
                            (n2 == 'l' && n3 == 't') ||
                            (n2 == 'v' && (n3 == 'y' || n3 == 'e')) ||
                            (n2 == 't' && n3 == 'h' && i + 4 == len);
            en_push_ex(segs, &sc, 128, short_ea ? "E" : "i:", true, false, true);
            i += 2; continue;
        }
        if (c == 'a' && n1 == 'e') { en_push_ex(segs, &sc, 128, "i:", true, false, true); i += 2; continue; }
        if (c == 'o' && n1 == 'e') { en_push_ex(segs, &sc, 128, (i + 2 == len) ? "oU" : "i:", true, false, true); i += 2; continue; }
        if (c == 'a' && n1 == 'a') { en_push_ex(segs, &sc, 128, "aa", true, false, true); i += 2; continue; }
        if (c == 'o' && n1 == 'a') { en_push_ex(segs, &sc, 128, "oU", true, false, true); i += 2; continue; }
        if (c == 'o' && n1 == 'o') {
            bool short_oo = (n2 == 'k') || (n2 == 'd' && (p1 == 'g' || p1 == 'w' || p1 == 'h'));
            en_push_ex(segs, &sc, 128, short_oo ? "U" : "u:", true, false, true);
            i += 2; continue;
        }
        if (c == 'a' && (n1 == 'i' || n1 == 'y')) { en_push_ex(segs, &sc, 128, "eI", true, false, true); i += 2; continue; }
        if (c == 'o' && (n1 == 'i' || n1 == 'y')) { en_push_ex(segs, &sc, 128, "OI", true, false, true); i += 2; continue; }
        if (c == 'a' && (n1 == 'u' || n1 == 'w')) { en_push_ex(segs, &sc, 128, "O:", true, false, true); i += 2; continue; }
        if (c == 'e' && (n1 == 'w' || n1 == 'u')) { en_push_ex(segs, &sc, 128, "u:", true, false, true); i += 2; continue; }
        if (c == 'o' && n1 == 'u') { en_push_ex(segs, &sc, 128, "aU", true, false, true); i += 2; continue; }
        if (c == 'o' && n1 == 'w') {
            bool is_oU = (i + 2 == len && i >= 2 && (p1 == 'n' || p1 == 'l' || p1 == 'r' || p1 == 'h' || i >= 3)) ||
                         (n2 == 'n' && p1 == 'h');
            en_push_ex(segs, &sc, 128, is_oU ? "oU" : "aU", true, false, true);
            i += 2; continue;
        }
        if (c == 'i' && n1 == 'e') {
            /* -fy verb inflections (-ifies, -ified, -ifier, -ifiers) and short -ie# (die, tie, lie, pie) -> /aI/ */
            bool is_fy_infl = (i >= 2 && p1 == 'f' &&
                               ((rem == 3 && (n2 == 's' || n2 == 'd' || n2 == 'r')) ||
                                (rem == 4 && n2 == 'r' && n3 == 's')));
            if (is_fy_infl) {
                en_push_ex(segs, &sc, 128, "aI", true, false, true);
                if (n2 == 's') en_push(segs, &sc, 128, "z", false);
                else if (n2 == 'd') en_push(segs, &sc, 128, "d", false);
                else if (n2 == 'r') {
                    en_push_ex(segs, &sc, 128, "3r", true, false, true);
                    if (rem == 4) en_push(segs, &sc, 128, "z", false);
                }
                i += rem; continue;
            }
            en_push_ex(segs, &sc, 128, (i + 2 == len && len <= 4) ? "aI" : "i:", true, false, true);
            i += 2; continue;
        }
        if (c == 'e' && n1 == 'i') { en_push_ex(segs, &sc, 128, (n2 == 'g') ? "eI" : "i:", true, false, true); i += 2; continue; }
        if (c == 'e' && n1 == 'y') { en_push_ex(segs, &sc, 128, (i + 2 == len && len >= 4) ? "i:" : "eI", true, false, true); i += 2; continue; }
        if (c == 'u' && n1 == 'e') { en_push_ex(segs, &sc, 128, "u:", true, false, true); i += 2; continue; }
        if (c == 'u' && n1 == 'i') { en_push_ex(segs, &sc, 128, "u:", true, false, true); i += 2; continue; }

        /* R-controlled vowels (when r is not followed by another vowel, nor geminate rr+V like erroneous/berry/sorry/carry) */
        if (n1 == 'r' && (!n2 || !en_is_vowel(n2)) && !(n2 == 'r' && n3 && en_is_vowel(n3))) {
            size_t adv = (n2 == 'r') ? 3 : 2;
            if (c == 'a') {
                en_push_ex(segs, &sc, 128, (p1 == 'w') ? "O:" : "aa", true, false, true);
                en_push(segs, &sc, 128, "r", false);
                i += adv; continue;
            }
            if (c == 'o') {
                en_push_ex(segs, &sc, 128, "O:", true, false, true);
                en_push(segs, &sc, 128, "r", false);
                i += adv; continue;
            }
            if (c == 'e' || c == 'i' || c == 'u') {
                en_push_ex(segs, &sc, 128, "3:", true, false, true);
                en_push(segs, &sc, 128, "r", false);
                i += adv; continue;
            }
        }

        /* ---- Single vowels ---- */
        bool next_open = (n1 && en_is_cons(n1) && n2 && en_is_vowel(n2));
        if (c == 'a') {
            if (i == len - 1 && len >= 3) {
                /* Word-final -a (sofa, extra, area, data, drama) -> /ə/ */
                en_push_ex(segs, &sc, 128, "@", true, true, true);
            } else if (i == len - 2 && n1 == 'h') {
                /* Word-final -ah (sarah, abdullah, utah) -> /ə/ */
                en_push_ex(segs, &sc, 128, "@", true, true, true);
                i += 2; continue;
            } else if (p1 == 'w' && (n1 == 'n' || n1 == 's' || n1 == 't' || n1 == 'd' || n1 == 'p')) {
                en_push_ex(segs, &sc, 128, "aa", true, false, true);
            } else if (has_magic_e(clean, len, i)) {
                en_push_ex(segs, &sc, 128, "eI", true, false, true);
            } else {
                en_push_ex(segs, &sc, 128, "a", true, next_open, false);
            }
            i++; continue;
        }
        if (c == 'e') {
            if (i == len - 1) {
                bool has_prior_v = false;
                for (size_t k = 0; k < sc; k++) if (segs[k].is_vowel) { has_prior_v = true; break; }
                if (has_prior_v) { i++; continue; }
                en_push_ex(segs, &sc, 128, "i:", true, false, true);
            } else if (i >= 2 && en_is_cons(p1) && p1 != 'l' && sc > 0 &&
                       ((rem == 3 && memcmp(clean + i + 1, "ly", 2) == 0) ||
                        (rem == 5 && (memcmp(clean + i + 1, "ment", 4) == 0 || memcmp(clean + i + 1, "ness", 4) == 0 ||
                                      memcmp(clean + i + 1, "less", 4) == 0 || memcmp(clean + i + 1, "some", 4) == 0)) ||
                        (rem == 6 && (memcmp(clean + i + 1, "ments", 5) == 0 || memcmp(clean + i + 1, "fully", 5) == 0)) ||
                        (rem == 7 && (memcmp(clean + i + 1, "nesses", 6) == 0 || memcmp(clean + i + 1, "lessly", 6) == 0)) ||
                        (rem == 4 && memcmp(clean + i + 1, "ful", 3) == 0))) {
                /* Silent stem-final 'e' before consonant-initial suffixes (safely, movement, aliveness, acquirement, abstrusely) */
                i++; continue;
            } else if (has_magic_e(clean, len, i)) {
                en_push_ex(segs, &sc, 128, "i:", true, false, true);
            } else {
                en_push_ex(segs, &sc, 128, "E", true, next_open, false);
            }
            i++; continue;
        }
        if (c == 'i') {
            if (i == len - 1 || (n1 && en_is_vowel(n1))) {
                /* Word-final -i (taxi, safari) and prevocalic -ia/-io/-iu- (abbreviation, radio, studio, audio) -> /i/ */
                en_push_ex(segs, &sc, 128, "i", true, false, true);
            } else if (has_magic_e(clean, len, i) ||
                       ((n1 == 'n' || n1 == 'l') && n2 == 'd' && i + 3 == len)) {
                /* magic-e or -ind/-ild (find, kind, wild, child) */
                en_push_ex(segs, &sc, 128, "aI", true, false, true);
            } else {
                en_push_ex(segs, &sc, 128, "I", true, next_open, false);
            }
            i++; continue;
        }
        if (c == 'o') {
            bool o_long_cluster = (n1 == 'l' && (n2 == 'd' || n2 == 't' || n2 == 'l')) ||
                                  (n1 == 's' && n2 == 't' && i + 3 == len);
            if (i == len - 1 || has_magic_e(clean, len, i) || o_long_cluster ||
                (i + 2 == len && n1 == 's' && len >= 4 && p1 != 'o' && !(len == 5 && memcmp(clean, "chaos", 5) == 0))) {
                en_push_ex(segs, &sc, 128, "oU", true, false, true);
            } else if (next_open && n1 != 'v' && n1 != 'r' && n1 != 'b' && n1 != 'p' &&
                       !(i + 3 == len && n1 == 'n' && n2 == 'e') && len >= 5) {
                /* Open syllable -o- before single C + V (photo, local, global, vocal, motor, motion, open, over, focus) */
                en_push_ex(segs, &sc, 128, "oU", true, true, false);
            } else if (n1 == 'g' || (n1 == 'n' && n2 == 'g')) {
                en_push_ex(segs, &sc, 128, "O:", true, false, true);
            } else {
                en_push_ex(segs, &sc, 128, "aa", true, next_open, false);
            }
            i++; continue;
        }
        if (c == 'u') {
            bool palatal_onset = (p1 == 'c' || p1 == 'f' || p1 == 'h' || p1 == 'm' || p1 == 'p' || p1 == 'b' || p1 == 'v');
            if (i == len - 1 || (n1 && en_is_vowel(n1))) {
                /* Word-final -u (menu, guru, tofu) and prevocalic -ua-/-uo- (evacuation, situation, annual, visual) */
                if (palatal_onset || p1 == 'k' || p1 == 'n' || p1 == 't') {
                    if (palatal_onset) en_push(segs, &sc, 128, "j", false);
                }
                en_push_ex(segs, &sc, 128, "u:", true, false, true);
            } else if (has_magic_e(clean, len, i)) {
                if (palatal_onset) en_push(segs, &sc, 128, "j", false);
                en_push_ex(segs, &sc, 128, "u:", true, false, true);
            } else if (palatal_onset && n1 == 'l' && n2 && en_is_vowel(n2)) {
                en_push(segs, &sc, 128, "j", false);
                en_push_ex(segs, &sc, 128, "@", true, true, true);
            } else if (next_open && i >= 1 && len >= 5 && n1 != 'r') {
                if (palatal_onset) en_push(segs, &sc, 128, "j", false);
                en_push_ex(segs, &sc, 128, "u:", true, true, false);
            } else {
                en_push_ex(segs, &sc, 128, "V", true, next_open, false);
            }
            i++; continue;
        }
        if (c == 'y') {
            if (i == 0) {
                en_push(segs, &sc, 128, "j", false);
            } else if (i == len - 1) {
                bool has_prior_v = false;
                for (size_t k = 0; k < sc; k++) if (segs[k].is_vowel) { has_prior_v = true; break; }
                en_push_ex(segs, &sc, 128, has_prior_v ? "i" : "aI", true, false, true);
            } else {
                en_push_ex(segs, &sc, 128, has_magic_e(clean, len, i) ? "aI" : "I", true, next_open, false);
            }
            i++; continue;
        }

        /* ---- Single consonants (simplify geminates in English) ---- */
        if (c == n1 && en_is_cons(c) && c != 'c') {
            i++;
            continue;
        }
        if (c == 'c') {
            if (n1 == 'c') {
                if (en_is_front(n2)) {
                    en_push(segs, &sc, 128, "k", false);
                    en_push(segs, &sc, 128, "s", false);
                } else {
                    /* account, accommodate, occur -> single /k/ */
                    en_push(segs, &sc, 128, "k", false);
                }
                i += 2; continue;
            }
            en_push(segs, &sc, 128, en_is_front(n1) ? "s" : "k", false);
            i++; continue;
        }
        if (c == 'g') {
            bool soft = en_is_front(n1) && (n1 == 'y' || (i > 0 && n1 == 'e') || (n1 == 'i' && n2 != 'r' && n2 != 'v'));
            en_push(segs, &sc, 128, soft ? "dZ" : "g", false);
            i++; continue;
        }
        if (c == 'j') { en_push(segs, &sc, 128, "dZ", false); i++; continue; }
        if (c == 'h' && i == len - 1) {
            /* Word-final -h is silent in English (sarah, utah, messiah) */
            i++; continue;
        }
        if (c == 'x') {
            if (i == 0) {
                en_push(segs, &sc, 128, "z", false);
            } else if (i == 1 && p1 == 'e' && en_is_vowel(n1)) {
                en_push(segs, &sc, 128, "g", false);
                en_push(segs, &sc, 128, "z", false);
            } else {
                en_push(segs, &sc, 128, "k", false);
                en_push(segs, &sc, 128, "s", false);
            }
            i++; continue;
        }
        if (c == 's' && i == len - 1 && sc > 0 && !en_tok_is_voiceless(segs[sc - 1].tok) && p1 != 's' && p1 != 'u') {
            en_push(segs, &sc, 128, "z", false);
            i++; continue;
        }
        if (c == 's' && i > 0 && i + 1 < len && en_is_vowel(p1) && en_is_vowel(n1) &&
            ((n1 == 'e' && i + 1 == len - 1) ||
             (i >= 2 && (n1 == 'i' || n1 == 'o') && (n2 == 'c' || n2 == 'n' || n2 == 't' || n2 == 'd' || n2 == 'b')))) {
            /* Intervocalic voiced /z/: V+s+e# (rose, use) and Latinate -sic/-sin/-sit/-son/-sid/-sib (music, visit, prison, reason, president, visible) */
            en_push(segs, &sc, 128, "z", false);
            i++; continue;
        }
        if (c == 'b' || c == 'd' || c == 'f' || c == 'h' || c == 'k' ||
            c == 'l' || c == 'm' || c == 'n' || c == 'p' || c == 'r' ||
            c == 's' || c == 't' || c == 'v' || c == 'w' || c == 'z') {
            char cb[2] = {c, '\0'};
            en_push(segs, &sc, 128, cb, false);
            i++; continue;
        }
        i++;
    }

    /* ---- Affix- & Morphology-Aware General American Lexical Stress ---- */
    int v_idxs[64];
    int vcount = 0;
    for (size_t k = 0; k < sc && vcount < 64; k++) {
        if (segs[k].is_vowel) v_idxs[vcount++] = (int)k;
    }

    int primary_v = 0;
    if (vcount > 1) {
        if (stress_exact_seg >= 0) {
            for (int v = 0; v < vcount; v++) {
                if (v_idxs[v] == stress_exact_seg) {
                    primary_v = v;
                    break;
                }
            }
        } else if (stress_before_vowel_idx > 0) {
            for (int v = vcount - 1; v >= 0; v--) {
                if (v_idxs[v] < stress_before_vowel_idx) {
                    primary_v = v;
                    break;
                }
            }
        } else {
            /* Truly unstressed English prefixes (be-, a-+C in 2-syl) */
            bool is_unstressed_pre = false;
            if (len >= 5 && en_starts_with(clean, len, "be") &&
                !en_ends_with(clean, len, "ter") && !en_ends_with(clean, len, "ry")) {
                is_unstressed_pre = true;
            } else if (vcount == 2 && len >= 4 && clean[0] == 'a' && en_is_cons(clean[1]) &&
                       (en_is_vowel(clean[2]) ||
                        (clean[1] == 'b' && clean[2] == 'r') || (clean[1] == 'f' && clean[2] == 'r') ||
                        (clean[1] == 'g' && clean[2] == 'r') || (clean[1] == 'c' && clean[2] == 'r') ||
                        (clean[1] == 's' && (clean[2] == 'l' || clean[2] == 't' || clean[2] == 'k')) ||
                        (clean[1] == 'w' && (clean[2] == 'h' || clean[2] == 'r'))) &&
                       clean[1] != 'l' && clean[1] != 'n' && clean[1] != 'r' && clean[1] != 's' &&
                       !en_ends_with(clean, len, "er") && !en_ends_with(clean, len, "or") &&
                       !en_ends_with(clean, len, "le") && !en_ends_with(clean, len, "al") &&
                       !en_ends_with(clean, len, "ic") && !en_ends_with(clean, len, "ive") &&
                       !en_ends_with(clean, len, "ives") && !en_ends_with(clean, len, "an") &&
                       !en_ends_with(clean, len, "en") && !en_ends_with(clean, len, "on") &&
                       !en_ends_with(clean, len, "in") && !en_ends_with(clean, len, "is") &&
                       !en_ends_with(clean, len, "us") && !en_ends_with(clean, len, "um") &&
                       !en_ends_with(clean, len, "et") && !en_ends_with(clean, len, "ot")) {
                is_unstressed_pre = true;
            } else if (vcount >= 3 && len >= 7 && clean[0] == 'a' && clean[1] == clean[2] &&
                       (clean[1] == 'c' || clean[1] == 'f' || clean[1] == 'g' || clean[1] == 'l' ||
                        clean[1] == 'p' || clean[1] == 'r' || clean[1] == 's' || clean[1] == 't') &&
                       (en_ends_with(clean, len, "able") || en_ends_with(clean, len, "ible") ||
                        en_ends_with(clean, len, "ated") || en_ends_with(clean, len, "ating") ||
                        en_ends_with(clean, len, "ates") || en_ends_with(clean, len, "ative") ||
                        en_ends_with(clean, len, "ive") || en_ends_with(clean, len, "ance") ||
                        en_ends_with(clean, len, "ence") || en_ends_with(clean, len, "ing") ||
                        en_ends_with(clean, len, "ed"))) {
                /* Latinate assimilated ad- verbal/deverbal derivatives (accountable, appreciated, associated, accusative) */
                is_unstressed_pre = true;
            } else if (has_latinate_verb_root(clean, len)) {
                /* Latinate prefix + verb root (abduct, compress, permit, provide, require, inspect) */
                static const char* const VERB_PRE[] = {
                    "de", "re", "pre", "pro", "con", "com", "ex", "en",
                    "em", "in", "im", "dis", "mis", "per", "sub", "ad",
                    "ac", "ap", "as", "at", "ab", "ob", "su", "trans"
                };
                for (size_t p = 0; p < sizeof(VERB_PRE) / sizeof(VERB_PRE[0]); p++) {
                    size_t plen = strlen(VERB_PRE[p]);
                    if (len >= plen + 3 && en_starts_with(clean, len, VERB_PRE[p])) {
                        is_unstressed_pre = true;
                        break;
                    }
                }
            }

            if (is_unstressed_pre && vcount >= 2) {
                primary_v = 1;
            } else if (vcount >= 3 && (en_ends_with(clean, len, "ella") || en_ends_with(clean, len, "elli") ||
                                       en_ends_with(clean, len, "ello") ||
                                       en_ends_with(clean, len, "etta") || en_ends_with(clean, len, "etti"))) {
                primary_v = vcount - 2;
            } else if (vcount >= 3 && (en_ends_with(clean, len, "ary") || en_ends_with(clean, len, "ory") ||
                                       en_ends_with(clean, len, "ize") || en_ends_with(clean, len, "ate"))) {
                primary_v = (vcount >= 4) ? vcount - 3 : 0;
            } else {
                primary_v = 0;
            }
        }
    }

    int primary_seg = (vcount > 0) ? v_idxs[primary_v] : -1;

    /* Selective General American unstressed vowel & rhotic reduction */
    if (vcount >= 2) {
        for (int v = 0; v < vcount; v++) {
            if (v == primary_v) continue;
            int si = v_idxs[v];

            /* Unstressed coda r-controlled vowel reduction (information, general, dollar, doctor -> ɚ; never prevocalic -oring/-ory) */
            if (si + 1 < (int)sc && strcmp(segs[si + 1].tok, "r") == 0 &&
                (si + 2 >= (int)sc || !segs[si + 2].is_vowel) &&
                (strcmp(segs[si].tok, "O:") == 0 || strcmp(segs[si].tok, "3:") == 0 ||
                 (strcmp(segs[si].tok, "aa") == 0 && v > primary_v))) {
                if (v > primary_v || (v == primary_v - 1 && v > 0)) {
                    strlcpy(segs[si].tok, "3r", sizeof(segs[si].tok));
                    /* Remove redundant following 'r' segment */
                    for (size_t m = (size_t)(si + 1); m + 1 < sc; m++) segs[m] = segs[m + 1];
                    sc--;
                    if (primary_seg > si) primary_seg--;
                    for (int u = v + 1; u < vcount; u++) v_idxs[u]--;
                    continue;
                }
            }

            if (segs[si].locked) continue;
            bool before_r = (si + 1 < (int)sc && strcmp(segs[si + 1].tok, "r") == 0);
            if (before_r) continue;

            bool is_pretonic = (v == primary_v - 1);
            bool is_posttonic = (v > primary_v);
            bool is_initial_unstressed = (v == 0 && primary_v == 1);
            bool is_final_v = (v == vcount - 1);

            /* Unstressed initial be-/de-/re-/pre- reduces /E/ -> /I/ */
            if (is_initial_unstressed && strcmp(segs[si].tok, "E") == 0 &&
                (en_starts_with(clean, len, "be") || en_starts_with(clean, len, "de") ||
                 en_starts_with(clean, len, "re") || en_starts_with(clean, len, "pre"))) {
                strlcpy(segs[si].tok, "I", sizeof(segs[si].tok));
                continue;
            }

            /* Unstressed final closed-syllable schwa (-en, -em, -el, -et, -on, -om, -ol, -ot, -an, -am, -at, -ant, -ent, -us, -um) */
            if (is_final_v && is_posttonic &&
                (strcmp(segs[si].tok, "a") == 0 || strcmp(segs[si].tok, "aa") == 0 ||
                 strcmp(segs[si].tok, "E") == 0 || strcmp(segs[si].tok, "V") == 0)) {
                bool weak_coda = (si + 1 < (int)sc) &&
                    (strcmp(segs[si + 1].tok, "n") == 0 || strcmp(segs[si + 1].tok, "m") == 0 ||
                     strcmp(segs[si + 1].tok, "l") == 0 || strcmp(segs[si + 1].tok, "t") == 0 ||
                     strcmp(segs[si + 1].tok, "s") == 0 || strcmp(segs[si + 1].tok, "d") == 0 ||
                     strcmp(segs[si + 1].tok, "k") == 0);
                if (weak_coda) {
                    strlcpy(segs[si].tok, "@", sizeof(segs[si].tok));
                    continue;
                }
            }

            /* Initial unstressed a-/o-/u- before primary stress, or open unstressed medial syllables */
            if (is_initial_unstressed &&
                (strcmp(segs[si].tok, "a") == 0 || strcmp(segs[si].tok, "aa") == 0 ||
                 strcmp(segs[si].tok, "V") == 0)) {
                strlcpy(segs[si].tok, "@", sizeof(segs[si].tok));
            } else if (segs[si].open_syl && (is_pretonic || is_posttonic)) {
                if (strcmp(segs[si].tok, "a") == 0 ||
                    strcmp(segs[si].tok, "aa") == 0 ||
                    strcmp(segs[si].tok, "V") == 0) {
                    strlcpy(segs[si].tok, "@", sizeof(segs[si].tok));
                } else if (strcmp(segs[si].tok, "oU") == 0 && !is_final_v && v > 0 && vcount >= 3) {
                    /* Unstressed medial open -o- reduces to schwa (abolition, abrogation, advocated) */
                    strlcpy(segs[si].tok, "@", sizeof(segs[si].tok));
                } else if (strcmp(segs[si].tok, "E") == 0 && (is_posttonic || (is_pretonic && v > 0))) {
                    strlcpy(segs[si].tok, "@", sizeof(segs[si].tok));
                }
            }
        }
    }

    size_t opos = 0;
    for (size_t k = 0; k < sc; k++) {
        if (opos > 0) {
            if (opos + 1 >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
            out[opos++] = ' ';
        }
        if ((int)k == primary_seg) {
            if (opos + 2 >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
            out[opos++] = '\'';
            out[opos++] = ' ';
        }
        size_t tl = strlen(segs[k].tok);
        if (opos + tl >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
        memcpy(out + opos, segs[k].tok, tl);
        opos += tl;
    }
    out[opos] = '\0';
    return MG2P_OK;
}

mg2p_err_t mg2p_en_US_apply_phonology(char* phonemes, size_t buf_size) {
    if (!phonemes || buf_size == 0) return MG2P_ERR_INVALID_ARG;
    return MG2P_OK;
}
