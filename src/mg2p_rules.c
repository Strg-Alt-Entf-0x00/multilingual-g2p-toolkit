#include "mg2p_internal.h"
#include "mg2p_locale.h"
#include "mg2p_compiled_rules.h"
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <limits.h>

// VM Opcodes
#define RULE_PRE 1
#define RULE_POST 2
#define RULE_CONDITION 5
#define RULE_PRE_ATSTART 8
#define RULE_STRESSED 10
#define RULE_DOUBLE 11
#define RULE_INC_SCORE 12
#define RULE_ENDING 14
#define RULE_DIGIT 15
#define RULE_LETTERGP 17
#define RULE_LETTERGP2 18
#define RULE_SYLLABLE 21
#define RULE_NO_SUFFIX 24
#define RULE_NOTVOWEL 25
#define RULE_DOLLAR 28
#define RULE_NOVOWELS 29
#define RULE_SPACE 32

static inline bool is_ascii_vowel(unsigned char c) {
    return c != 0 && strchr("aeiouy", c) != NULL;
}

static inline bool is_umlaut_codepoint(unsigned char cp) {
    return cp == 0xE4 || cp == 0xF6 || cp == 0xFC; // ä, ö, ü
}

static inline bool is_vowel_codepoint(unsigned char cp) {
    return is_ascii_vowel(cp) || is_umlaut_codepoint(cp);
}

static inline bool is_vowel_at(const unsigned char* word, size_t word_len, int idx) {
    if (idx < 0 || (size_t)idx >= word_len) return false;
    unsigned char c = word[idx];
    if (is_ascii_vowel(c)) return true;
    if (c == 0xC3 && (size_t)(idx + 1) < word_len) {
        unsigned char c2 = word[idx + 1];
        return (c2 == 0xA4 || c2 == 0xB6 || c2 == 0xBC);
    }
    if ((c == 0xA4 || c == 0xB6 || c == 0xBC) && idx > 0 && word[idx - 1] == 0xC3) {
        return true;
    }
    return false;
}

static inline unsigned char step_char_pre(const unsigned char* word, int* pre_ptr) {
    if (*pre_ptr < 0) return 0;
    if (*pre_ptr >= 1 && word[*pre_ptr - 1] == 0xC3) {
        unsigned char c2 = word[*pre_ptr];
        *pre_ptr -= 2;
        return (unsigned char)(c2 + 0x40); // C3 A4->E4(ä), B6->F6(ö), BC->FC(ü), 9F->DF(ß)
    }
    return word[(*pre_ptr)--];
}

static inline unsigned char step_char_post(const unsigned char* word, size_t word_len, int* post_ptr) {
    if (*post_ptr < 0 || (size_t)(*post_ptr) >= word_len) return 0;
    if (word[*post_ptr] == 0xC3 && (size_t)(*post_ptr + 1) < word_len) {
        unsigned char c2 = word[*post_ptr + 1];
        *post_ptr += 2;
        return (unsigned char)(c2 + 0x40);
    }
    return word[(*post_ptr)++];
}

/* True if lower[pos..stem_end) consists of >=1 consonants followed ONLY by a bare unstressed German ending
 * (proving initial be-/ge-/er-/ver-/zer-/ent-/emp- is part of the simplex root, as in geben, gehen, gelbe, gerne,
 * beste, beten, besen, betteln, erde, erben, ernte, ernst, erste, erker, ente, engel, enkel, ferse, ferkel, vers, zerren). */
static bool has_no_root_vowel_after_prefix(const unsigned char* lower, size_t stem_end, size_t pos, unsigned char first_ch) {
    if (pos >= stem_end) return true;
    size_t p = pos;
    size_t n_cons = 0;
    while (p < stem_end) {
        if (lower[p] == 0xC3 && p + 1 < stem_end) {
            unsigned char c2 = lower[p + 1];
            if (c2 == 0xA4 || c2 == 0xB6 || c2 == 0xBC) return false; /* ä/ö/ü is a full stem vowel */
            if (c2 == 0x9F) { n_cons += 2; p += 2; continue; }        /* ß counts as consonant cluster */
        }
        if (is_ascii_vowel(lower[p])) break;
        n_cons++;
        p++;
    }
    if (n_cons == 0) return false;
    if (p >= stem_end) return true; /* zero vowels after consonants (e.g. vers, fern, ernst, erst) */
    size_t tail_len = stem_end - p;
    char tail[16];
    if (tail_len >= sizeof(tail)) return false;
    memcpy(tail, lower + p, tail_len);
    tail[tail_len] = '\0';
    return (strcmp(tail, "e") == 0 || strcmp(tail, "en") == 0 || strcmp(tail, "er") == 0 ||
            strcmp(tail, "ern") == 0 || strcmp(tail, "el") == 0 || strcmp(tail, "eln") == 0 ||
            strcmp(tail, "es") == 0 || strcmp(tail, "em") == 0 ||
            strcmp(tail, "ete") == 0 || strcmp(tail, "eten") == 0 || strcmp(tail, "etet") == 0 ||
            (first_ch == 'b' && strcmp(tail, "et") == 0));
}

/* Returns byte length (2 or 3) of a genuine German inseparable prefix (be-, ge-, er-, ver-, zer-, ent-, emp-)
 * at lower[stem_start..stem_end), or 0 if lower[stem_start..] is a simplex root. */
static size_t detect_german_inseparable_prefix_len(const unsigned char* lower, size_t word_len, size_t stem_start) {
    size_t stem_end = stem_start;
    while (stem_end < word_len && lower[stem_end] != ' ' && lower[stem_end] != '-') {
        stem_end++;
    }
    size_t rem = stem_end - stem_start;
    if (rem < 5) return 0;
    const char* s = (const char*)(lower + stem_start);

    /* 3-letter inseparable prefixes: ver-, zer-, ent-, emp- */
    if (strncmp(s, "ver", 3) == 0 || strncmp(s, "zer", 3) == 0 ||
        strncmp(s, "ent", 3) == 0 || strncmp(s, "emp", 3) == 0) {
        if (has_no_root_vowel_after_prefix(lower, stem_end, stem_start + 3, (unsigned char)s[0])) {
            return 0;
        }
        if (strncmp(s, "ver", 3) == 0 &&
            (strncmp(s, "versen", 6) == 0 && rem == 6)) {
            return 0; /* Versen (dative plural of Vers) */
        }
        if (strncmp(s, "zer", 3) == 0 && strncmp(s, "zerr", 4) == 0 &&
            has_no_root_vowel_after_prefix(lower, stem_end, stem_start + 4, 'z')) {
            return 0; /* zerren, zerrte, zerrten */
        }
        if (strncmp(s, "ent", 3) == 0 &&
            (strncmp(s, "ente", 4) == 0 && (rem == 4 || (rem == 5 && s[4] == 'n')))) {
            return 0; /* Ente, Enten */
        }
        return 3;
    }

    /* 2-letter inseparable prefixes: be-, ge-, er- */
    if (strncmp(s, "be", 2) == 0 || strncmp(s, "ge", 2) == 0) {
        if (has_no_root_vowel_after_prefix(lower, stem_end, stem_start + 2, (unsigned char)s[0])) {
            return 0;
        }
        /* Exclude simplex vowel-digraph roots starting with be-/ge- (Beere, Beet, Bein, Beil, Beute, Geier, Geist, Geige, Geiz) */
        static const char* const SIMPLEX_BE_GE[] = {
            "beer", "beet", "beil", "bein", "beut", "beug", "beul",
            "geier", "geist", "geig", "geiz", "gei\xc3\x9f", "geil"
        };
        for (size_t k = 0; k < sizeof(SIMPLEX_BE_GE) / sizeof(SIMPLEX_BE_GE[0]); k++) {
            size_t sl = strlen(SIMPLEX_BE_GE[k]);
            if (rem >= sl && strncmp(s, SIMPLEX_BE_GE[k], sl) == 0) return 0;
        }
        return 2;
    }

    if (strncmp(s, "er", 2) == 0) {
        if (has_no_root_vowel_after_prefix(lower, stem_end, stem_start + 2, 'e')) {
            return 0;
        }
        /* Exclude simplex German er- roots and their derivatives (Erde/erdig, Erbe/Erbse/Erbschaft/erblich, Ernte, Ernst, Erste, Erzbischof) */
        static const char* const SIMPLEX_ER[] = {
            "erd", "erbse", "erbsch", "erbgut", "erbfolg", "erblich", "erbte", "erbten",
            "erker", "ernte", "ernst", "erst", "erzbischof", "erzfeind", "erzherzog", "erzengel", "erika", "erich"
        };
        for (size_t k = 0; k < sizeof(SIMPLEX_ER) / sizeof(SIMPLEX_ER[0]); k++) {
            size_t sl = strlen(SIMPLEX_ER[k]);
            if (rem >= sl && strncmp(s, SIMPLEX_ER[k], sl) == 0) return 0;
        }
        return 2;
    }

    return 0;
}

static int count_stem_vowels_pre(const unsigned char* word, size_t word_len, int pre_ptr) {
    if (pre_ptr < 0) return 0;
    if ((size_t)pre_ptr >= word_len) pre_ptr = (int)word_len - 1;
    int stem_start = pre_ptr;
    while (stem_start >= 0 && word[stem_start] != ' ' && word[stem_start] != '-') {
        stem_start--;
    }
    stem_start++;

    /* Do not count an unstressed German inseparable prefix (be-, ge-, er-, ver-, zer-, ent-, emp-)
     * as a preceding root vowel, so root stems (Bemerkung, Entfernung, Versenkung, erlebt, bequem)
     * never falsely trigger post-tonic vowel reduction! */
    size_t insep_len = detect_german_inseparable_prefix_len(word, word_len, (size_t)stem_start);
    if (insep_len > 0 && pre_ptr >= stem_start + (int)insep_len) {
        stem_start += (int)insep_len;
    }

    int vowel_count = 0;
    bool in_vowel = false;
    for (int j = stem_start; j <= pre_ptr; j++) {
        bool v = false;
        if (word[j] == 0xC3 && j + 1 <= pre_ptr) {
            unsigned char c2 = word[j + 1];
            v = (c2 == 0xA4 || c2 == 0xB6 || c2 == 0xBC);
            j++;
        } else {
            v = is_ascii_vowel(word[j]);
        }
        if (v && !in_vowel) vowel_count++;
        in_vowel = v;
    }
    return vowel_count;
}

static int count_stem_vowels_post(const unsigned char* word, size_t word_len, int post_ptr) {
    if (post_ptr < 0 || (size_t)post_ptr >= word_len) return 0;
    int vowel_count = 0;
    bool in_vowel = false;
    for (int j = post_ptr; j < (int)word_len && word[j] != ' ' && word[j] != '-'; j++) {
        bool v = false;
        if (word[j] == 0xC3 && j + 1 < (int)word_len) {
            unsigned char c2 = word[j + 1];
            v = (c2 == 0xA4 || c2 == 0xB6 || c2 == 0xBC);
            j++;
        } else {
            v = is_ascii_vowel(word[j]);
        }
        if (v && !in_vowel) vowel_count++;
        in_vowel = v;
    }
    return vowel_count;
}

static bool check_letter_group(unsigned char letter, unsigned char group) {
    bool is_sharp_s = (letter == 0xDF);
    if (group == 'A') return is_vowel_codepoint(letter); // aeiouy + äöü
    if (group == 'B') return (letter && strchr("bcdfgjklmnpqstvxz", letter) != NULL) || is_sharp_s;
    if (group == 'C') return (letter && strchr("bcdfghjklmnpqrstvwxz", letter) != NULL) || is_sharp_s;
    if (group == 'D') return letter && strchr("hlmnr", letter) != NULL;
    if (group == 'E') return (letter && strchr("cfhkpqstx", letter) != NULL) || is_sharp_s;
    if (group == 'F') return letter && strchr("bdgjlmnrvwyz", letter) != NULL;
    if (group == 'G') return letter && strchr("eiy", letter) != NULL;
    if (group == 'H') return is_vowel_codepoint(letter); // aeiouy + äöü
    return false;
}

static bool check_lang_letter_group(unsigned char letter, unsigned char group) {
    if (!letter) return false;
    bool is_sharp_s = (letter == 0xDF);
    if (group == 'B') return strchr("lr", letter) != NULL; // .L01
    if (group == 'C') return (strchr("cfhkpqstz", letter) != NULL) || is_sharp_s; // .L02 unvoiced
    if (group == 'D') return letter == 'a' || letter == 0xE4 || letter == 0xA4; // .L03
    if (group == 'E') return letter == 'o' || letter == 0xF6 || letter == 0xB6; // .L04
    if (group == 'F') return letter >= '0' && letter <= '9'; // .L05
    if (group == 'G') return letter >= '0' && letter <= '5'; // .L06
    return check_letter_group(letter, group);
}

// VM execution
static int match_rule(const unsigned char* word, size_t word_len, size_t pos, const mg2p_compiled_rule_t* rule) {
    size_t match_len = strlen(rule->match_str);
    if (pos > (size_t)INT_MAX ||
        match_len > (size_t)INT_MAX - pos) {
        return -1;
    }

    const uint8_t* prog = rule->prog;
    size_t klen = rule->prog_len;
    size_t k = 0;

    int match_type = 0; // 0=CONSUME, 1=PRE, 2=POST
    bool check_atstart = false;

    int pre_ptr = (int)pos - 1;
    int post_ptr = (int)(pos + match_len);

    int points = 1;

    while (k < klen) {
        uint8_t rb = prog[k++];

        if (rb <= 32) {
            if (rb == RULE_PRE_ATSTART) {
                check_atstart = true;
                match_type = 1; // PRE
                points += 20;
            } else if (rb == RULE_PRE) {
                match_type = 1; // PRE
            } else if (rb == RULE_POST) {
                match_type = 2; // POST
            } else if (rb == RULE_CONDITION) {
                k++; // Skip condition number
            } else if (rb == RULE_STRESSED) {
                if (match_type == 1 && count_stem_vowels_pre(word, word_len, pre_ptr) < 1) {
                    return -1;
                }
                points += 19;
            } else if (rb == RULE_DOUBLE) {
                unsigned char c1 = (match_type == 1) ? (pre_ptr >= 0 ? word[pre_ptr] : 0) : (post_ptr < (int)word_len ? word[post_ptr-1] : 0);
                unsigned char c2 = (match_type == 1) ? (pre_ptr >= 1 ? word[pre_ptr-1] : 0) : (post_ptr < (int)word_len ? word[post_ptr] : 0);
                if (c1 != c2 || c1 == 0) return -1;
                if (match_type == 1) pre_ptr--; else post_ptr++;
                points += 60; // Doubled consonant is a decisive German short-vowel marker (beats generic BB_)
            } else if (rb == RULE_INC_SCORE) {
                points += 20;
            } else if (rb == RULE_ENDING) {
                k += 3;
            } else if (rb == RULE_DIGIT) {
                unsigned char c = (match_type == 1) ? (pre_ptr >= 0 ? word[pre_ptr--] : 0) : (post_ptr < (int)word_len ? word[post_ptr++] : 0);
                if (!(c >= '0' && c <= '9')) return -1;
                points += 20;
            } else if (rb == RULE_LETTERGP) {
                uint8_t grp = prog[k++];
                unsigned char c = (match_type == 1) ? step_char_pre(word, &pre_ptr) : step_char_post(word, word_len, &post_ptr);
                if (!check_letter_group(c, grp)) return -1;
                points += 20;
            } else if (rb == RULE_LETTERGP2) {
                uint8_t grp = prog[k++];
                unsigned char c = (match_type == 1) ? step_char_pre(word, &pre_ptr) : step_char_post(word, word_len, &post_ptr);
                if (!check_lang_letter_group(c, grp)) return -1;
                points += 20;
            } else if (rb == RULE_SYLLABLE) {
                int syllable_count = 1;
                while (k < klen && prog[k] == RULE_SYLLABLE) {
                    k++;
                    syllable_count++;
                }
                int vowel_count = 0;
                if (match_type == 1) {
                    vowel_count = count_stem_vowels_pre(word, word_len, pre_ptr);
                } else if (match_type == 2) {
                    vowel_count = count_stem_vowels_post(word, word_len, post_ptr);
                }
                if (syllable_count > vowel_count) return -1;
                points += 20;
            } else if (rb == RULE_NOTVOWEL) {
                unsigned char c = (match_type == 1) ? step_char_pre(word, &pre_ptr) : step_char_post(word, word_len, &post_ptr);
                if (is_vowel_codepoint(c) || c == 0) return -1;
                points += 20;
            } else if (rb == RULE_NO_SUFFIX) {
                points += 5;
            } else if (rb == RULE_DOLLAR) {
                k++; // skip command
            } else if (rb == RULE_NOVOWELS) {
                if (match_type == 2 && count_stem_vowels_post(word, word_len, post_ptr) > 0) {
                    return -1;
                } else if (match_type == 1 && count_stem_vowels_pre(word, word_len, pre_ptr) > 0) {
                    return -1;
                }
                points += 19;
            } else if (rb == RULE_SPACE) {
                unsigned char c = (match_type == 1) ? (pre_ptr >= 0 ? word[pre_ptr--] : 0) : (post_ptr < (int)word_len ? word[post_ptr++] : 0);
                if (c != ' ' && c != '\0' && c != '-') return -1;
                points += 20;
            }
        } else {
            // Literal character match
            if (match_type == 0) {
                // Already matched by strncmp!
                points += 21;
            } else {
                unsigned char c = (match_type == 1) ? (pre_ptr >= 0 ? word[pre_ptr--] : 0) : (post_ptr < (int)word_len ? word[post_ptr++] : 0);
                if (c != rb) {
                    /* if (pos==0) printf("fail literal %c != %c\n", c, rb); */
                    return -1;
                }
                points += 21;
            }
        }
    }

    if (check_atstart && pre_ptr >= 0 && word[pre_ptr] != ' ' && word[pre_ptr] != '\0' && word[pre_ptr] != '-') {
        return -1; // Failed RULE_PRE_ATSTART
    }

    return points;
}

static const char* resolve_foreign_switch_rule(const char* match_str, const char* orig_ph) {
    if (!match_str || !orig_ph) return NULL;
    static const struct { const char* m; const char* ph; } MAP[] = {
        {"air", "E:6"}, {"baby", "'be:bi:"}, {"bike", "baIk"}, {"blue", "blu:"},
        {"board", "bo:6d"}, {"boom", "bu:m"}, {"coat", "koUt"}, {"cow", "kaU"},
        {"crew", "kru:"}, {"cup", "kap"}, {"deal", "di:l"}, {"dge", "dZ"},
        {"drive", "draIv"}, {"drug", "drag"}, {"entert", "Ent6t"}, {"free", "fri:"},
        {"ght", "t"}, {"green", "gri:n"}, {"guide", "gaId"}, {"high", "haI"},
        {"igh", "aI"}, {"lady", "'le:di:"}, {"load", "loUd"}, {"micro", "maIkro:"},
        {"ms", "mIs"}, {"nce", "ns"}, {"nces", "ns@s"}, {"ness", "nEs"},
        {"new", "nju:"}, {"pool", "pu:l"}, {"safe", "seIf"}, {"screen", "skri:n"},
        {"shop", "SOp"}, {"sky", "skaI"}, {"speed", "spi:d"}, {"street", "stri:t"},
        {"style", "staIl"}, {"synthesi", "zYnt@saI"}, {"talk", "to:k"}, {"teen", "ti:n"},
        {"touch", "tatS"}, {"thrill", "trIl"}, {"trail", "treIl"}, {"tranqu", "trankv"},
        {"translat", "transleIt"}, {"tw", "tv"}, {"under", "and6"}, {"user", "'ju:z6"},
        {"wh", "v"}, {"ware", "vE:6"}, {"work", "vY:6k"}, {"y", "i"},
        {"\xc4\x85", "o"}, {"\xc4\x87", "tS"}, {"\xc4\x99", "E"}, {"\xc5\x82", "l"},
        {"\xc5\x84", "n"}, {"\xc5\x9b", "S"}, {"\xc5\xbc", "Z"}, {"\xc5\xba", "Z"}
    };
    for (size_t k = 0; k < sizeof(MAP) / sizeof(MAP[0]); k++) {
        if (strcmp(match_str, MAP[k].m) == 0) {
            return MAP[k].ph;
        }
    }
    return NULL;
}

/* True if the substring lower[pos..len) consists of >=1 consonants followed ONLY by a bare inflectional e/er/es/em/et/ete/eten
 * (i.e. zero lexical stem vowels after initial "be"/"ge", proving "be"/"ge" is the root as in beste, bester, bete, betete, gebe, gelbe, gerne). */
static bool has_no_stem_vowel_after_be_ge(const unsigned char* lower, size_t len, size_t pos) {
    if (pos >= len) return true;
    /* Must start with at least one consonant (so be-ehren / be-enden stay prefixes) */
    size_t p = pos;
    size_t n_cons = 0;
    while (p < len) {
        if (lower[p] == 0xC3 && p + 1 < len) {
            unsigned char c2 = lower[p + 1];
            if (c2 == 0xA4 || c2 == 0xB6 || c2 == 0xBC) return false; /* ä/ö/ü is a full stem vowel */
            if (c2 == 0x9F) { n_cons += 2; p += 2; continue; }        /* ß counts as consonant cluster */
        }
        if (is_ascii_vowel(lower[p])) break;
        n_cons++;
        p++;
    }
    if (n_cons == 0 || p >= len) return false;
    const char* tail = (const char*)(lower + p);
    return (strcmp(tail, "e") == 0 || strcmp(tail, "er") == 0 || strcmp(tail, "es") == 0 ||
            strcmp(tail, "em") == 0 || strcmp(tail, "ete") == 0 || strcmp(tail, "eten") == 0 ||
            (lower[0] == 'b' && strcmp(tail, "et") == 0));
}

/* Morphophonological stem-vowel quantity preservation before German inflectional/derivational consonant suffixes
 * (-t/-te/-ten/-st/-ste/-sten/-chen/-lein/-lich/-heit/-keit/-sam) and short a before -rt (warten, Garten, Karte, hart). */
static bool match_german_stem_quantity(const unsigned char* lower, size_t text_len, size_t pos,
                                       const char** out_ph, size_t* out_consume) {
    static const struct {
        const char* pat;
        size_t      v_off;      /* byte offset of target vowel inside pat */
        size_t      v_consume;  /* bytes to consume starting at v_off */
        const char* ph;
        bool        at_stem_or_prefix_only;
    } STEMS[] = {
        /* Long [øː] ("Y:") stems */
        {"h\xc3\xb6rt",      1, 2, "Y:", false}, /* hörte, hörten, gehört, gehörten, aufhörte */
        {"geh\xc3\xb6r",     3, 2, "Y:", false}, /* gehört, gehörte, gehörten */
        {"beh\xc3\xb6rd",    3, 2, "Y:", false}, /* Behörde, Behörden */
        {"gr\xc3\xb6\xc3\x9f", 2, 2, "Y:", false}, /* Größe, größer, größte, größten */
        {"sch\xc3\xb6nst",   3, 2, "Y:", false}, /* schönste, schönsten, schönster */
        {"sch\xc3\xb6nheit", 3, 2, "Y:", false}, /* Schönheit */
        {"h\xc3\xb6" "chst", 1, 2, "Y:", false}, /* höchste, höchsten, höchstens */
        {"h\xc3\xb6" "flich",1, 2, "Y:", false}, /* höflich, Höflichkeit */
        {"m\xc3\xb6glich",   1, 2, "Y:", false}, /* möglich, mögliche, möglichst, Möglichkeit, unmöglich */
        {"tr\xc3\xb6st",     2, 2, "Y:", false}, /* trösten, tröstete, getröstet */
        {"st\xc3\xb6rt",     2, 2, "Y:", false}, /* störte, gestört, zerstört */
        {"l\xc3\xb6st",      1, 2, "Y:", false}, /* löste, gelöst, Erlösung */
        {"gew\xc3\xb6hn",    3, 2, "Y:", false}, /* gewöhnt, gewöhnlich */
        {"str\xc3\xb6mt",    3, 2, "Y:", false}, /* strömte */
        {"fr\xc3\xb6hlich",  2, 3, "Y:", false}, /* fröhlich (consumes öh) */
        /* Long [ɛː] ("E:") / Mädchen ("e:") stems */
        {"m\xc3\xa4" "dchen",1, 2, "e:", false}, /* Mädchen (/ˈmeːtçən/) */
        {"m\xc3\xa4rchen",   1, 2, "E:", false}, /* Märchen */
        {"st\xc3\xa4" "bchen",2,2, "E:", false}, /* Stäbchen */
        {"n\xc3\xa4" "chst", 1, 2, "E:", false}, /* nächste, nächsten, zunächst */
        {"n\xc3\xa4mlich",   1, 2, "E:", false}, /* nämlich */
        {"t\xc3\xa4glich",   1, 2, "E:", false}, /* täglich, alltäglich */
        {"m\xc3\xa4hlich",   1, 3, "E:", false}, /* allmählich (consumes äh) */
        {"kl\xc3\xa4rt",     2, 2, "E:", false}, /* klärte, erklärt, erklärte */
        {"z\xc3\xa4hlt",     1, 3, "E:", false}, /* zählte, erzählt, erzählte */
        {"w\xc3\xa4hlt",     1, 3, "E:", false}, /* wählte, gewählt */
        {"tr\xc3\xa4gheit",  2, 2, "E:", false}, /* Trägheit */
        {"tr\xc3\xa4glich",  2, 2, "E:", false}, /* erträglich, unerträglich, verträglich, zuträglich */
        {"m\xc3\xa4\xc3\x9fig", 1, 2, "E:", false}, /* mäßig, regelmäßig */
        {"geb\xc3\xa4rd",    3, 2, "E:", false}, /* Gebärde, Gebärden */
        /* Long [yː] ("y:") stems */
        {"f\xc3\xbcgte",     1, 2, "y:", false}, /* fügte, fügten */
        {"gef\xc3\xbcgt",    3, 2, "y:", false}, /* gefügt, hinzugefügt */
        {"sp\xc3\xbcrt",     2, 2, "y:", false}, /* spürte, spürten, gespürt */
        {"f\xc3\xbchrt",     1, 3, "y:", false}, /* führte, geführt */
        {"r\xc3\xbchrt",     1, 3, "y:", false}, /* rührte, berührt */
        {"gr\xc3\xbc\xc3\x9ft", 2, 2, "y:", false}, /* grüßte, begrüßte */
        {"b\xc3\xbc\xc3\x9ft",  1, 2, "y:", false}, /* büßte */
        {"\xc3\xbc" "bte",   0, 2, "y:", true},  /* übte, übten, geübte, verübte */
        {"ge\xc3\xbc" "bt",  2, 2, "y:", false}, /* geübt */
        /* Long [aː] ("A:"), [eː] ("e:"), [oː] ("o:"), [uː] ("u:") stems */
        {"fragt",            2, 1, "A:", false}, /* fragte, fragten, gefragt */
        {"wagt",             1, 1, "A:", true},  /* wagte, wagten, gewagt */
        {"gewagt",           3, 1, "A:", false},
        {"klagt",            2, 1, "A:", false}, /* klagte, beklagte, angeklagt */
        {"plagt",            2, 1, "A:", false}, /* plagte, geplagt */
        {"behagl",           3, 1, "A:", false}, /* behaglich */
        {"atmet",            0, 1, "A:", true},  /* atmete, atmeten, geatmet */
        {"geatmet",          2, 1, "A:", false},
        {"sparsam",          2, 1, "A:", false}, /* sparsam */
        {"mutma\xc3\x9f",    1, 1, "u:", false}, /* mutmaßlich (first u: long!) */
        {"ma\xc3\x9flich",   1, 1, "A:", false}, /* mutmaßlich, maßlich (a: long!) */
        {"legt",             1, 1, "e:", true},  /* legte, legten, überlegte */
        {"gelegt",           3, 1, "e:", false},
        {"\xc3\xbc" "berlegt", 5, 1, "e:", false},
        {"pflegt",           3, 1, "e:", false}, /* pflegte, gepflegt */
        {"bewegt",           3, 1, "e:", false}, /* bewegte, bewegt */
        {"lebt",             1, 1, "e:", true},  /* lebte, lebten, erlebt, gelebt */
        {"gelebt",           3, 1, "e:", false},
        {"erlebt",           3, 1, "e:", false},
        {"klebt",            2, 1, "e:", false}, /* klebte, geklebt */
        {"schwebt",          4, 1, "e:", false}, /* schwebte */
        {"strebt",           3, 1, "e:", false}, /* strebte */
        {"vergebl",          4, 1, "e:", false}, /* vergeblich */
        {"erstes",           0, 1, "e:", true},  /* erstes, erster, ersten, erste, erstens */
        {"erster",           0, 1, "e:", true},
        {"ersten",           0, 1, "e:", true},
        {"erste",            0, 1, "e:", true},
        {"lobt",             1, 1, "o:", true},  /* lobte, lobten, gelobt */
        {"gelobt",           3, 1, "o:", false},
        {"tobt",             1, 1, "o:", true},  /* tobte */
        {"torheit",          1, 1, "o:", false}, /* Torheit, Torheiten */
        {"klugheit",         2, 1, "u:", false}, /* Klugheit */
        {"kuchen",           1, 1, "u:", false}, /* Kuchen */
        {"ursach",           0, 1, "u:", true},  /* Ursache, Ursachen, verursachte */
        {"verursach",        3, 1, "u:", false},
        {"urspr",            0, 1, "u:", true},  /* Ursprung, ursprünglich */
        {"urwald",           0, 1, "u:", true},  /* Urwald */
        {"uralt",            0, 1, "u:", true},  /* uralt */
        /* Short [a] ("a") before -rt and short [ɔ] ("O") in Hochzeit* */
        {"wartet",           1, 1, "a",  false}, /* wartete, gewartet, erwartet, erwartete */
        {"warten",           1, 1, "a",  false}, /* warten, erwarten */
        {"warte",            1, 1, "a",  false}, /* warte, erwarte */
        {"garten",           1, 1, "a",  false}, /* Garten, Kindergarten */
        {"karte",            1, 1, "a",  false}, /* Karte, Karten */
        {"startet",          2, 1, "a",  false}, /* startete, gestartet */
        {"starten",          2, 1, "a",  false}, /* starten */
        {"hochzeit",         1, 1, "O",  false}, /* Hochzeit, Hochzeitsreise, Hochzeitstag */
    };

    for (size_t k = 0; k < sizeof(STEMS) / sizeof(STEMS[0]); k++) {
        size_t v_off = STEMS[k].v_off;
        if (pos < v_off) continue;
        size_t start = pos - v_off;
        size_t plen = strlen(STEMS[k].pat);
        if (start + plen > text_len) continue;
        if (STEMS[k].at_stem_or_prefix_only && start != 0 && lower[start - 1] != '-') {
            continue;
        }
        if (strncmp((const char*)(lower + start), STEMS[k].pat, plen) == 0) {
            *out_ph = STEMS[k].ph;
            *out_consume = STEMS[k].v_consume;
            return true;
        }
    }
    /* Exact word-form "hart" / "harte" / "harten" / "hartem" / "hartes" / "harter" (not zart/Bart/Art/Fahrt) */
    if (pos >= 1 && lower[pos - 1] == 'h' && (pos - 1 == 0 || lower[pos - 2] == '-') &&
        pos + 3 <= text_len && strncmp((const char*)(lower + pos), "art", 3) == 0) {
        size_t after = pos + 3;
        if (after == text_len ||
            (after + 1 == text_len && lower[after] == 'e') ||
            (after + 2 == text_len && lower[after] == 'e' &&
             (lower[after + 1] == 'n' || lower[after + 1] == 'm' || lower[after + 1] == 's' || lower[after + 1] == 'r'))) {
            *out_ph = "a";
            *out_consume = 1;
            return true;
        }
    }
    return false;
}
/* True if phonemes_out emitted so far contains at least one non-schwa vowel (so a root vowel already exists). */
static bool emitted_has_full_vowel(const char* ph_out) {
    for (size_t k = 0; ph_out[k] != '\0'; ++k) {
        char c = ph_out[k];
        if (c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 'y' ||
            c == 'A' || c == 'E' || c == 'I' || c == 'O' || c == 'U' || c == 'W' || c == 'Y') {
            return true;
        }
    }
    return false;
}

mg2p_err_t mg2p_de_DE_text_to_phonemes(const char* text, char* phonemes_out, size_t out_size) {
    if (!phonemes_out || out_size == 0) {
        return MG2P_ERR_INVALID_ARG;
    }
    phonemes_out[0] = '\0';
    if (!text) {
        return MG2P_ERR_INVALID_ARG;
    }

    // Lowercase ASCII and handle UTF-8 umlauts
    unsigned char lower[256];
    size_t text_len = strlen(text);
    if (text_len > sizeof(lower) - 1) {
        ESP_LOGE("RULES", "Input exceeds the maximum supported length (%zu bytes)",
                 sizeof(lower) - 1);
        return MG2P_ERR_INVALID_SIZE;
    }

    size_t j = 0;
    for (size_t i = 0; i < text_len && j + 2 < sizeof(lower); i++) {
        unsigned char c = (unsigned char)text[i];
        if (c < 0x80) {
            lower[j++] = (unsigned char)tolower(c);
        } else if ((c & 0xE0) == 0xC0 && i + 1 < text_len) {
            uint32_t cp = ((uint32_t)(c & 0x1F) << 6) | (uint32_t)((unsigned char)text[i + 1] & 0x3F);
            i++;
            /* Preserve native German umlauts & sharp s */
            if (cp == 0x00C4 || cp == 0x00E4) { lower[j++] = 0xC3; lower[j++] = 0xA4; }      /* Ä/ä */
            else if (cp == 0x00D6 || cp == 0x00F6) { lower[j++] = 0xC3; lower[j++] = 0xB6; } /* Ö/ö */
            else if (cp == 0x00DC || cp == 0x00FC) { lower[j++] = 0xC3; lower[j++] = 0xBC; } /* Ü/ü */
            else if (cp == 0x00DF) { lower[j++] = 0xC3; lower[j++] = 0x9F; }                 /* ß */
            /* Fold extended Latin loanword diacritics into German orthography */
            else if (cp == 0x00C6 || cp == 0x00E6) { lower[j++] = 0xC3; lower[j++] = 0xA4; } /* Æ/æ -> ä */
            else if (cp == 0x00D8 || cp == 0x00F8 || cp == 0x0152 || cp == 0x0153) {
                lower[j++] = 0xC3; lower[j++] = 0xB6;                                        /* Ø/ø/Œ/œ -> ö */
            }
            else if (cp == 0x00C0 || cp == 0x00C1 || cp == 0x00C2 || cp == 0x00C3 || cp == 0x00C5 ||
                     cp == 0x00E0 || cp == 0x00E1 || cp == 0x00E2 || cp == 0x00E3 || cp == 0x00E5 ||
                     cp == 0x0100 || cp == 0x0101 || cp == 0x0104 || cp == 0x0105) {
                lower[j++] = 'a';
            }
            else if (cp == 0x00C8 || cp == 0x00C9 || cp == 0x00CA || cp == 0x00CB ||
                     cp == 0x00E8 || cp == 0x00E9 || cp == 0x00EA || cp == 0x00EB ||
                     cp == 0x0112 || cp == 0x0113 || cp == 0x0118 || cp == 0x0119 || cp == 0x011A || cp == 0x011B) {
                lower[j++] = 'e';
            }
            else if (cp == 0x00CC || cp == 0x00CD || cp == 0x00CE || cp == 0x00CF ||
                     cp == 0x00EC || cp == 0x00ED || cp == 0x00EE || cp == 0x00EF ||
                     cp == 0x012A || cp == 0x012B || cp == 0x0130 || cp == 0x0131) {
                lower[j++] = 'i';
            }
            else if (cp == 0x00D2 || cp == 0x00D3 || cp == 0x00D4 || cp == 0x00D5 ||
                     cp == 0x00F2 || cp == 0x00F3 || cp == 0x00F4 || cp == 0x00F5 ||
                     cp == 0x014C || cp == 0x014D) {
                lower[j++] = 'o';
            }
            else if (cp == 0x00D9 || cp == 0x00DA || cp == 0x00DB ||
                     cp == 0x00F9 || cp == 0x00FA || cp == 0x00FB ||
                     cp == 0x016A || cp == 0x016B || cp == 0x016E || cp == 0x016F) {
                lower[j++] = 'u';
            }
            else if (cp == 0x00C7 || cp == 0x00E7 || cp == 0x0106 || cp == 0x0107 || cp == 0x010C || cp == 0x010D) {
                lower[j++] = 'c';
            }
            else if (cp == 0x00D1 || cp == 0x00F1 || cp == 0x0143 || cp == 0x0144 || cp == 0x0147 || cp == 0x0148) {
                lower[j++] = 'n';
            }
            else if (cp == 0x0141 || cp == 0x0142) {
                lower[j++] = 'l';
            }
            else if (cp == 0x015A || cp == 0x015B || cp == 0x015E || cp == 0x015F || cp == 0x0160 || cp == 0x0161) {
                lower[j++] = 's';
            }
            else if (cp == 0x0179 || cp == 0x017A || cp == 0x017B || cp == 0x017C || cp == 0x017D || cp == 0x017E) {
                lower[j++] = 'z';
            }
            else if (cp == 0x011E || cp == 0x011F) {
                lower[j++] = 'g';
            }
            else if (cp == 0x00DD || cp == 0x00FD || cp == 0x00FF) {
                lower[j++] = 'y';
            }
            else {
                lower[j++] = c;
                lower[j++] = (unsigned char)text[i];
            }
        } else {
            lower[j++] = c;
        }
    }
    lower[j] = '\0';
    text_len = j;

    size_t out_idx = 0;
    size_t i = 0;

    while (i < text_len) {
        unsigned char c = lower[i];

        // Native Glottal Stop / Secondary Stress Injection at Morpheme Boundaries
        if (c == '-') {
            if (i + 1 < text_len) {
                if (is_vowel_at(lower, text_len, (int)(i + 1))) {
                    const char* glottal = ",_!";
                    size_t gl_len = 3;
                    if (gl_len >= out_size - out_idx) {
                        ESP_LOGE("RULES", "Output buffer too small for glottal boundary");
                        phonemes_out[0] = '\0';
                        return MG2P_ERR_BUFFER_TOO_SMALL;
                    }
                    memcpy(phonemes_out + out_idx, glottal, gl_len);
                    out_idx += gl_len;
                    phonemes_out[out_idx] = '\0';
                } else if (out_idx > 0 && phonemes_out[out_idx - 1] != ',' && phonemes_out[out_idx - 1] != '\'') {
                    if (out_idx + 1 >= out_size) {
                        ESP_LOGE("RULES", "Output buffer too small for boundary");
                        phonemes_out[0] = '\0';
                        return MG2P_ERR_BUFFER_TOO_SMALL;
                    }
                    phonemes_out[out_idx++] = ',';
                    phonemes_out[out_idx] = '\0';
                }
            }
            i++;
            continue;
        }

        /* Orthographic German prefix handling at word/morpheme start:
         *  1. Inseparable prefixes (be-, ge-, er-, ver-, zer-, ent-, emp-) emit unstressed '%'
         *     and inject a glottal stop '_!' before any vowel-initial stem (ereignet -> %E6_!aIgn@t,
         *     geöffnet -> g%@_!Wfn@t, beobachten -> b%@_!o:baxt@n, Verachtung -> f%E6_!axtUN).
         *  2. Stressed prefixes (un-, ur-, auf-, an-, über-) before a vowel-initial stem inject '_!'. */
        if (i == 0 || lower[i - 1] == '-') {
            size_t insep = detect_german_inseparable_prefix_len(lower, text_len, i);
            if (insep > 0) {
                bool next_v = is_vowel_at(lower, text_len, (int)(i + insep));
                bool next_r = (i + insep < text_len && lower[i + insep] == 'r');
                const char* pfx_ph = NULL;
                size_t pfx_consume = insep;
                const char* s = (const char*)(lower + i);
                if (insep == 2 && strncmp(s, "er", 2) == 0) {
                    pfx_ph = next_v ? "%E6_!" : (next_r ? "%E6" : "%Er");
                } else if (insep == 3 && strncmp(s, "ver", 3) == 0) {
                    pfx_ph = next_v ? "f%E6_!" : (next_r ? "f%E6" : "f%Er");
                } else if (insep == 3 && strncmp(s, "zer", 3) == 0) {
                    pfx_ph = next_v ? "ts%E6_!" : (next_r ? "ts%E6" : "ts%Er");
                } else if (insep == 3 && strncmp(s, "ent", 3) == 0) {
                    pfx_ph = next_v ? "%Ent_!" : "%Ent";
                } else if (insep == 3 && strncmp(s, "emp", 3) == 0) {
                    if (i + 3 < text_len && lower[i + 3] == 'f') {
                        pfx_ph = "%EmpF";
                        pfx_consume = 4;
                    } else {
                        pfx_ph = next_v ? "%Emp_!" : "%Emp";
                    }
                } else if (insep == 2 && strncmp(s, "be", 2) == 0 && next_v) {
                    pfx_ph = "b%@_!";
                } else if (insep == 2 && strncmp(s, "ge", 2) == 0 && next_v) {
                    pfx_ph = "g%@_!";
                }
                if (pfx_ph) {
                    size_t plen = strlen(pfx_ph);
                    if (plen >= out_size - out_idx) {
                        phonemes_out[0] = '\0';
                        return MG2P_ERR_BUFFER_TOO_SMALL;
                    }
                    memcpy(phonemes_out + out_idx, pfx_ph, plen + 1);
                    out_idx += plen;
                    i += pfx_consume;
                    continue;
                }
            } else if (i == 0 && text_len >= 6) {
                /* Stressed prefix + vowel-initial stem glottal stop (unangenehm, unerträglich, unendlich, Aufenthalt, Anerkennung, Anordnung) */
                const char* sp_ph = NULL;
                size_t sp_len = 0;
                if (strncmp((const char*)lower, "un", 2) == 0 && is_vowel_at(lower, text_len, 2) &&
                    strncmp((const char*)lower, "unten", 5) != 0 && strncmp((const char*)lower, "unter", 5) != 0 &&
                    strncmp((const char*)lower, "uni", 3) != 0 && strncmp((const char*)lower, "unser", 5) != 0) {
                    bool shift_un = (strncmp((const char*)lower, "unendlich", 9) == 0 ||
                                     strncmp((const char*)lower, "unertr\xc3\xa4glich", 13) == 0 ||
                                     strncmp((const char*)lower, "unaufh\xc3\xb6rlich", 13) == 0 ||
                                     strncmp((const char*)lower, "unab", 4) == 0);
                    sp_ph = shift_un ? ",Un_!'" : "'Un,_!";
                    sp_len = 2;
                } else if (strncmp((const char*)lower, "aufent", 6) == 0) {
                    sp_ph = "'aUf,_!";
                    sp_len = 3;
                } else if ((strncmp((const char*)lower, "anerk", 5) == 0 ||
                            strncmp((const char*)lower, "anord", 5) == 0)) {
                    sp_ph = "'an,_!";
                    sp_len = 2;
                }
                if (sp_ph) {
                    size_t plen = strlen(sp_ph);
                    if (plen >= out_size - out_idx) {
                        phonemes_out[0] = '\0';
                        return MG2P_ERR_BUFFER_TOO_SMALL;
                    }
                    memcpy(phonemes_out + out_idx, sp_ph, plen + 1);
                    out_idx += plen;
                    i += sp_len;
                    continue;
                }
            }
        }

        /* Check morphophonological stem-vowel quantity override before generic context rules */
        {
            const char* qty_ph = NULL;
            size_t qty_consume = 0;
            if (match_german_stem_quantity(lower, text_len, i, &qty_ph, &qty_consume)) {
                size_t plen = strlen(qty_ph);
                if (plen >= out_size - out_idx) {
                    phonemes_out[0] = '\0';
                    return MG2P_ERR_BUFFER_TOO_SMALL;
                }
                memcpy(phonemes_out + out_idx, qty_ph, plen + 1);
                out_idx += plen;
                i += qty_consume;
                continue;
            }
        }

        int best_points = -1;
        const mg2p_compiled_rule_t* best_rule = NULL;

        // 1. Check DE_GROUPS2 (two-byte sequences like 'ch', UTF-8 characters like 'ä')
        if (i + 1 < text_len) {
            uint16_t hkey = ((uint16_t)lower[i] << 8) | lower[i+1];
            for (size_t g2_idx = 0; g2_idx < DE_GROUPS2_COUNT; g2_idx++) {
                if (DE_GROUPS2[g2_idx].key == hkey) {
                    const mg2p_rule_group_t* g2 = &DE_GROUPS2[g2_idx].group;
                    for (size_t r = 0; r < g2->count; r++) {
                        const mg2p_compiled_rule_t* rule = &g2->rules[r];
                        size_t mlen = strlen(rule->match_str);
                        if (strstr(rule->phonemes, "_^_") != NULL && mlen <= 2 && text_len != mlen) {
                            continue;
                        }
                        if (strncmp((const char*)lower + i, rule->match_str, mlen) == 0) {
                            int pts = match_rule(lower, text_len, i, rule);
                            if (pts > 0) pts += 35; // groups2 boost!
                            if (pts != -1 && pts > best_points) {
                                best_points = pts;
                                best_rule = rule;
                            }
                        }
                    }
                    break;
                }
            }
        }

        // 2. Check DE_GROUPS1
        const mg2p_rule_group_t* group = &DE_GROUPS1[c];
        if (group->count == 0) {
            group = &DE_DEFAULT_GROUP;
        }

        ESP_LOGD("RULES", "Char '%c' (0x%02X) -> Group has %zu rules", c, c, group->count);

        for (size_t r = 0; r < group->count; r++) {
            const mg2p_compiled_rule_t* rule = &group->rules[r];
            size_t mlen = strlen(rule->match_str);
            if (strstr(rule->phonemes, "_^_") != NULL && mlen <= 2 && text_len != mlen) {
                continue;
            }
            if (strncmp((const char*)lower + i, rule->match_str, mlen) == 0) {
                int pts = match_rule(lower, text_len, i, rule);
                if (pts != -1 && pts > best_points) {
                    best_points = pts;
                    best_rule = rule;
                }
            }
        }

        if (best_rule && best_points >= 0) {
            ESP_LOGD("RULES", "MATCH: '%s' -> '%s' (pts: %d)", best_rule->match_str, best_rule->phonemes, best_points);
            const char* emit_ph = best_rule->phonemes;
            if (strstr(emit_ph, "_^_") != NULL) {
                emit_ph = resolve_foreign_switch_rule(best_rule->match_str, emit_ph);
                if (!emit_ph) {
                    /* Fallback gracefully to single-character progression instead of aborting phonemization! */
                    if (out_idx + 1 >= out_size) {
                        phonemes_out[0] = '\0';
                        return MG2P_ERR_BUFFER_TOO_SMALL;
                    }
                    phonemes_out[out_idx++] = lower[i++];
                    phonemes_out[out_idx] = '\0';
                    continue;
                }
            } else if (strcmp(best_rule->match_str, "ge") == 0 &&
                       (strncmp(emit_ph, "g@", 2) == 0 || strcmp(emit_ph, "gE2") == 0) &&
                       i + 4 <= text_len && lower[i + 2] == 'l' &&
                       (lower[i + 3] == 't' || lower[i + 3] == 'd' || lower[i + 3] == 'b')) {
                /* Stem "gelt-" / "geld-" / "gelb-" after prefix (vergelten, Vergeltung, Vergeltungsdrang, Entgelt) is [gɛl-], never prefix [gə-]! */
                emit_ph = (i == 3 && (strncmp((const char*)lower, "ver", 3) == 0 || strncmp((const char*)lower, "ent", 3) == 0))
                          ? "g'E" : "gE";
            } else if (strcmp(best_rule->match_str, "e") == 0 &&
                       (emit_ph[0] == '@' || strcmp(emit_ph, "E2") == 0) &&
                       i >= 1 && lower[i - 1] == 'g' && i + 3 <= text_len && lower[i + 1] == 'l' &&
                       (lower[i + 2] == 't' || lower[i + 2] == 'd' || lower[i + 2] == 'b')) {
                emit_ph = (i == 4 && (strncmp((const char*)lower, "ver", 3) == 0 || strncmp((const char*)lower, "ent", 3) == 0))
                          ? "'E" : "E";
            } else if (strcmp(best_rule->match_str, "el") == 0 && strncmp(emit_ph, "@l", 2) == 0 &&
                       i >= 1 && lower[i - 1] == 'g' && i + 3 <= text_len &&
                       (lower[i + 2] == 't' || lower[i + 2] == 'd' || lower[i + 2] == 'b')) {
                emit_ph = (i == 4 && (strncmp((const char*)lower, "ver", 3) == 0 || strncmp((const char*)lower, "ent", 3) == 0))
                          ? "'El" : "El";
            } else if (i == 0 && (strcmp(best_rule->match_str, "be") == 0 || strcmp(best_rule->match_str, "ge") == 0) &&
                       emit_ph[1] == '@' && has_no_stem_vowel_after_be_ge(lower, text_len, 2)) {
                /* Root words starting with be-/ge- + consonants + bare -e/-er/-es/-ete (beste, bester, bestes, bete, betete, gebe, gelbe, gerne) */
                bool single_cons_open = (2 + 1 < text_len && !is_ascii_vowel(lower[2]) && lower[2] != 0xC3 && lower[3] == 'e');
                if (lower[0] == 'b') emit_ph = single_cons_open ? "b'e:" : "b'E";
                else                 emit_ph = single_cons_open ? "g'e:" : "g'E";
            } else if (lower[i] == 'e' && (emit_ph[0] == '@' || strcmp(emit_ph, "E2") == 0) &&
                       i >= 2 && i + 1 < text_len && out_idx >= 2 &&
                       (strncmp((const char*)lower, "be", 2) == 0 || strncmp((const char*)lower, "ge", 2) == 0) &&
                       !emitted_has_full_vowel(phonemes_out)) {
                /* Never reduce the FIRST root vowel after unstressed prefix be-/ge- to schwa (@, @-, @n, @l, E2)!
                 * Fixes beendet (bəʔˈɛndət), belebt (bəlˈeːpt), gelebt (ɡəlˈeːpt), geklebt (ɡəklˈeːpt), Gesetz (ɡəzˈɛts),
                 * bedenke (bədˈɛŋkə), gedenke (ɡədˈɛŋkə), gewendet (ɡəvˈɛndət), gemeldet (ɡəmˈɛldət), gepreßt (ɡəpʁˈɛst). */
                if (strcmp(emit_ph, "@n") == 0) {
                    emit_ph = (i == 2) ? "_!'En" : "'En";
                } else if (strcmp(emit_ph, "@l") == 0) {
                    emit_ph = (i == 2) ? "_!'El" : "'El";
                } else if (strcmp(emit_ph, "@") == 0 || strcmp(emit_ph, "@-") == 0 || strcmp(emit_ph, "E2") == 0) {
                    if (i == 2) {
                        emit_ph = "_!'E";
                    } else {
                        bool open_or_voiced_part =
                            (i + 2 < text_len && !is_ascii_vowel(lower[i + 1]) && lower[i + 1] != 0xC3 && is_ascii_vowel(lower[i + 2]) &&
                             !(lower[i + 1] == 't' && lower[i + 2] == 'z')) ||
                            (i + 3 == text_len && (lower[i + 1] == 'b' || lower[i + 1] == 'g' || lower[i + 1] == 'd') && lower[i + 2] == 't');
                        emit_ph = open_or_voiced_part ? "'e:" : "'E";
                    }
                }
            } else if (lower[i] == 'a' && strlen(best_rule->match_str) == 1 &&
                       i + 6 <= text_len && strncmp((const char*)lower + i, "arbeit", 6) == 0 &&
                       ((i == 2 && (strncmp((const char*)lower, "be", 2) == 0 || strncmp((const char*)lower, "er", 2) == 0)) ||
                        (i == 3 && strncmp((const char*)lower, "ver", 3) == 0))) {
                /* Prefixed -arbeit* (verarbeiten, verarbeitet, bearbeiten, erarbeiten) requires glottal onset + stem stress _!'a */
                emit_ph = "_!'a";
            }
            size_t ph_len = strlen(emit_ph);
            if (ph_len >= out_size - out_idx) {
                ESP_LOGE("RULES", "Output buffer too small while applying rule '%s'",
                         best_rule->match_str);
                phonemes_out[0] = '\0';
                return MG2P_ERR_BUFFER_TOO_SMALL;
            }
            memcpy(phonemes_out + out_idx, emit_ph, ph_len + 1);
            out_idx += ph_len;
            i += strlen(best_rule->match_str);
        } else {
            // Unmatched character, skip or append verbatim
            if (out_idx + 1 >= out_size) {
                ESP_LOGE("RULES", "Output buffer too small for unmatched input");
                phonemes_out[0] = '\0';
                return MG2P_ERR_BUFFER_TOO_SMALL;
            }
            phonemes_out[out_idx++] = lower[i];
            phonemes_out[out_idx] = '\0';
            i++;
        }
    }
    return ESP_OK;
}

mg2p_err_t mg2p_text_to_phonemes(const char* lang, const char* word, char* phonemes_out, size_t out_size) {
    if (!lang || !word || !phonemes_out || out_size == 0) {
        return MG2P_ERR_INVALID_ARG;
    }

    const mg2p_locale_desc_t* desc = mg2p_locale_find(lang);
    if (!desc || !desc->text_to_phonemes) {
        phonemes_out[0] = '\0';
        return MG2P_ERR_NOT_SUPPORTED;
    }
    return desc->text_to_phonemes(word, phonemes_out, out_size);
}
