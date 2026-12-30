#include "mg2p_morph.h"
#include "mg2p_internal.h"

#include <string.h>

#define INF_SCORE (-1000000)

typedef struct {
    int score;
    int next_i;
    int root_end;
    int link_len;
} dp_state_t;

static const mg2p_morph_language_data_t* get_language_data(const char* lang) {
#ifdef CONFIG_MG2P_LOCALE_DE_DE
    if (lang && strcmp(lang, "de-DE") == 0) {
        return mg2p_morph_data_de_DE();
    }
#else
    (void)lang;
#endif
    return NULL;
}

static uint8_t byte_tolower(uint8_t byte) {
    if (byte >= 'A' && byte <= 'Z') {
        return (uint8_t)(byte + ('a' - 'A'));
    }
    return byte;
}

static bool is_blocked_pseudo_root(const char* str, size_t len) {
    static const char* const BLOCKED[] = {
        "stag", "stage", "stags", "stagen", "stages",
        "ans", "ins", "ums", "aufs", "vors", "fürs", "durchs",
        "ref", "etisch", "etische", "etischen", "etischer", "etisches",
        "ster", "stes", "stem", "sten", "gest",
        "ben", "ner", "der", "den", "des", "dem", "ter", "ten", "tes", "tem",
        "ger", "gen", "ler", "len", "ken", "ker", "aache",
        "nem", "unt", "schri", "geschri", "beschri", "verschri", "leich"
    };
    for (size_t i = 0; i < sizeof(BLOCKED) / sizeof(BLOCKED[0]); i++) {
        if (strlen(BLOCKED[i]) == len) {
            bool match = true;
            for (size_t j = 0; j < len; j++) {
                if (byte_tolower((uint8_t)str[j]) != (uint8_t)BLOCKED[i][j]) {
                    match = false;
                    break;
                }
            }
            if (match) return true;
        }
    }
    return false;
}

static bool is_prefix_without_fuge(const char* str, size_t len) {
    static const char* const NO_FUGE_PREFIXES[] = {
        "ab", "an", "auf", "aus", "be", "bei", "da", "dar", "durch", "ein", "emp",
        "ent", "er", "fort", "ge", "her", "hin", "hinter", "mit", "nach", "nieder",
        "ober", "um", "un", "unter", "ur", "ver", "vor", "voran", "voraus", "vorbei",
        "weg", "weiter", "wider", "wieder", "zer", "zu", "zurecht", "zurueck",
        "zusammen", "zwischen"
    };
    for (size_t i = 0; i < sizeof(NO_FUGE_PREFIXES) / sizeof(NO_FUGE_PREFIXES[0]); i++) {
        if (strlen(NO_FUGE_PREFIXES[i]) == len) {
            bool match = true;
            for (size_t j = 0; j < len; j++) {
                if (byte_tolower((uint8_t)str[j]) != (uint8_t)NO_FUGE_PREFIXES[i][j]) {
                    match = false;
                    break;
                }
            }
            if (match) return true;
        }
    }
    return false;
}

static bool is_allowed_i_loan_prefix(const char* str, size_t len) {
    static const char* const I_LOAN_PREFIXES[] = {
        "anti", "multi", "mini", "maxi", "midi", "semi", "quasi",
        "uni", "poli", "taxi", "profi", "gummi", "krimi", "navi", "kombi"
    };
    for (size_t i = 0; i < sizeof(I_LOAN_PREFIXES) / sizeof(I_LOAN_PREFIXES[0]); i++) {
        if (strlen(I_LOAN_PREFIXES[i]) == len) {
            bool match = true;
            for (size_t j = 0; j < len; j++) {
                if (byte_tolower((uint8_t)str[j]) != (uint8_t)I_LOAN_PREFIXES[i][j]) {
                    match = false;
                    break;
                }
            }
            if (match) return true;
        }
    }
    return false;
}

static bool is_valid_root(const mg2p_morph_language_data_t* data,
                          const char* str, size_t len) {
    if (len == 0 || data->root_trie_count == 0) {
        return false;
    }
    if (is_blocked_pseudo_root(str, len)) {
        return false;
    }

    uint32_t state = 0;
    for (size_t i = 0; i < len; i++) {
        if (state >= data->root_trie_count) {
            return false;
        }

        const mg2p_morph_trie_node_t* node = &data->root_trie[state];
        uint32_t next_state = node->next_state;
        uint16_t child_count = node->child_count;
        if (next_state > data->root_trie_count ||
            child_count > data->root_trie_count - next_state) {
            return false;
        }

        bool found = false;
        uint8_t byte = byte_tolower((uint8_t)str[i]);
        for (uint16_t j = 0; j < child_count; j++) {
            if (data->root_trie[next_state + j].byte_val == byte) {
                state = next_state + j;
                found = true;
                break;
            }
        }
        if (!found) {
            return false;
        }
    }

    return state < data->root_trie_count && data->root_trie[state].is_end;
}

static bool is_in_set(const mg2p_morph_string_set_t* set,
                      const char* str, size_t len) {
    for (size_t i = 0; i < set->count; i++) {
        const char* candidate = set->items[i];
        if (strlen(candidate) != len) {
            continue;
        }

        bool match = true;
        for (size_t j = 0; j < len; j++) {
            if (byte_tolower((uint8_t)str[j]) != (uint8_t)candidate[j]) {
                match = false;
                break;
            }
        }
        if (match) {
            return true;
        }
    }
    return false;
}

static bool ci_equals(const char* a, size_t len, const char* b) {
    if (strlen(b) != len) return false;
    for (size_t i = 0; i < len; i++) {
        if (byte_tolower((uint8_t)a[i]) != (uint8_t)b[i]) return false;
    }
    return true;
}

static bool ci_starts_with(const char* str, size_t len, const char* pref) {
    size_t plen = strlen(pref);
    if (plen > len) return false;
    return ci_equals(str, plen, pref);
}

static bool ci_ends_with(const char* str, size_t len, const char* suf) {
    size_t slen = strlen(suf);
    if (slen > len) return false;
    return ci_equals(str + (len - slen), slen, suf);
}

static bool is_unsplit_german_particle_or_french_age(const char* word, size_t n) {
    /* 1. Closed-class German stress-shifting particle adverbs & pronouns that must NOT receive
     *    initial-stressed noun compound segmentation (e.g. den-noch, über-haupt, wahr-scheinlich). */
    static const char* const UNSPLIT_EXACT[] = {
        "dennoch", "jedoch", "allein", "alleine", "allerlei", "allm\xc3\xa4hlich", "alsbald",
        "sogar", "sofort", "sobald", "solange", "soviel", "sogleich", "sowie", "sowohl", "soeben",
        "zugleich", "zun\xc3\xa4" "chst", "zufrieden", "zusammen", "zur\xc3\xbc" "ck", "zurecht", "zuweilen", "zuwider", "zumal",
        "\xc3\xbc" "berhaupt", "\xc3\xbc" "berall", "\xc3\xbc" "beraus", "\xc3\xbc" "berdies", "\xc3\xbc" "berein",
        "unterwegs", "unterdessen", "mitunter", "gegen\xc3\xbc" "ber", "einander", "beiseite", "seitdem",
        "dazwischen", "inzwischen", "augenblicklich", "wahrscheinlich", "wom\xc3\xb6glich",
        "dergleichen", "desgleichen", "derselbe", "dieselbe", "dasselbe",
        "desselben", "derselben", "denselben", "demselben", "dieselben",
        "unterbrach", "unterbrechen", "unterbrochen", "unterbrechung",
        "unterhalten", "unterhaltung", "untersuchen", "untersuchung", "unterst\xc3\xbctzen"
    };
    for (size_t i = 0; i < sizeof(UNSPLIT_EXACT) / sizeof(UNSPLIT_EXACT[0]); i++) {
        if (ci_equals(word, n, UNSPLIT_EXACT[i])) return true;
    }

    /* De-verbal un-...-lich / un-...-bar adjectives shift primary stress onto the verbal root */
    static const char* const UN_SHIFT_STEMS[] = {
        "unendlich", "unm\xc3\xb6glich", "unglaublich", "unertr\xc3\xa4glich",
        "unaufh\xc3\xb6rlich", "unbeschreiblich", "unvermeidlich", "undenkbar", "unmittelbar"
    };
    for (size_t i = 0; i < sizeof(UN_SHIFT_STEMS) / sizeof(UN_SHIFT_STEMS[0]); i++) {
        if (ci_starts_with(word, n, UN_SHIFT_STEMS[i])) return true;
    }

    /* 2. French/Latin -age / -agen loanwords (Plantage, Etage, Reportage, Sabotage, Blamage, Passage...)
     *    must NOT be falsely split into German <stem>-tage ("days") unless preceded by a genuine day/time modifier! */
    size_t tage_suf = 0;
    if (ci_ends_with(word, n, "tage")) tage_suf = 4;
    else if (ci_ends_with(word, n, "tagen")) tage_suf = 5;
    if (tage_suf > 0 && n > tage_suf + 1) {
        size_t stem_len = n - tage_suf;
        static const char* const DAY_MODIFIERS[] = {
            "sonn", "mon", "diens", "donners", "frei", "sams", "feier", "werk", "all",
            "fest", "geburts", "jahres", "leb", "urlaubs", "arbeits", "sommer", "winter",
            "herbst", "fr\xc3\xbchlings", "wochen", "schul", "wahl", "zahl", "namen",
            "hochzeits", "kriegs", "schicksals", "handels", "sitzungs", "pr\xc3\xbc" "fungs"
        };
        bool is_german_days = false;
        for (size_t i = 0; i < sizeof(DAY_MODIFIERS) / sizeof(DAY_MODIFIERS[0]); i++) {
            if (ci_ends_with(word, stem_len, DAY_MODIFIERS[i])) {
                is_german_days = true;
                break;
            }
        }
        if (!is_german_days) {
            return true;
        }
    }
    return false;
}

bool mg2p_morph_split(const char* lang, const char* word,
                        char* out_buffer, size_t max_len) {
    if (!word || !out_buffer || max_len == 0) {
        return false;
    }

    const mg2p_morph_language_data_t* data = get_language_data(lang);
    if (!data) {
        strlcpy(out_buffer, word, max_len);
        return false;
    }

    size_t n = strlen(word);
    if (n >= 128 || n < 5 || max_len < n + 10 ||
        (strcmp(lang, "de-DE") == 0 && is_unsplit_german_particle_or_french_age(word, n))) {
        strlcpy(out_buffer, word, max_len);
        return false;
    }

    const bool is_capitalized =
        (((uint8_t)word[0] >= 'A' && (uint8_t)word[0] <= 'Z') ||
         (n >= 2 && (uint8_t)word[0] == 0xC3 &&
          ((uint8_t)word[1] == 0x84 || (uint8_t)word[1] == 0x96 || (uint8_t)word[1] == 0x9C)));

    dp_state_t dp[128];
    for (size_t i = 0; i <= n; i++) {
        dp[i].score = INF_SCORE;
        dp[i].next_i = -1;
        dp[i].root_end = -1;
        dp[i].link_len = 0;
    }
    dp[n].score = 0;

    for (int i = (int)n - 1; i >= 0; i--) {
        int best_score = INF_SCORE;
        int best_next = -1;
        int best_root_end = -1;
        int best_link_len = 0;

        for (int j = i + 1; j <= (int)n; j++) {
            int root_len = j - i;
            bool valid = false;
            if (root_len >= 3) {
                bool trie_root = is_valid_root(data, word + i, (size_t)root_len);
                /* Inseparable prefixes ("ent", "emp", "ver", "zer", "be", "ge", "er")
                 * are never valid standalone final roots at i > 0 (e.g. Mom-ent, Tal-ent). */
                if (trie_root && i > 0 && j == (int)n &&
                    is_in_set(&data->inseparable_prefixes, word + i, (size_t)root_len)) {
                    trie_root = false;
                }
                valid = trie_root ||
                        (i == 0 && is_in_set(&data->initial_candidates, word + i, (size_t)root_len)) ||
                        is_in_set(&data->medial_candidates, word + i, (size_t)root_len) ||
                        (j == (int)n &&
                         is_in_set(&data->terminal_candidates, word + i, (size_t)root_len));
            } else if (root_len == 2) {
                bool allow_short_root = is_in_set(&data->short_roots, word + i, 2);
                /* Never split 2-letter short_roots ("ei", "au", "öl") inside "ein..." (einem/einen/einer/einig)
                 * or short lowercase words <= 6 bytes! */
                if (allow_short_root) {
                    if ((!is_capitalized && n <= 6) ||
                        (j < (int)n &&
                         byte_tolower((uint8_t)word[i]) == 'e' &&
                         byte_tolower((uint8_t)word[i + 1]) == 'i' &&
                         byte_tolower((uint8_t)word[j]) == 'n')) {
                        allow_short_root = false;
                    }
                }
                valid = (i == 0 && is_in_set(&data->initial_candidates, word + i, 2)) ||
                        is_in_set(&data->medial_candidates, word + i, 2) ||
                        (j == (int)n &&
                         is_in_set(&data->terminal_candidates, word + i, 2)) ||
                        allow_short_root;
            } else if (root_len == 1) {
                valid = j == (int)n &&
                        is_in_set(&data->terminal_candidates, word + i, 1);
            }

            if (!valid) {
                continue;
            }

            if (j == (int)n) {
                int score = root_len * root_len;
                /* Capitalized German words are nouns/proper names, not 2nd-person verb inflections (-est/-st/-tet). */
                if (is_capitalized && i > 0 &&
                    ((root_len == 3 &&
                      byte_tolower((uint8_t)word[i]) == 'e' &&
                      byte_tolower((uint8_t)word[i + 1]) == 's' &&
                      byte_tolower((uint8_t)word[i + 2]) == 't') ||
                     (root_len == 2 &&
                      byte_tolower((uint8_t)word[i]) == 's' &&
                      byte_tolower((uint8_t)word[i + 1]) == 't'))) {
                    score -= 12;
                }
                if (score > best_score) {
                    best_score = score;
                    best_next = (int)n;
                    best_root_end = (int)n;
                    best_link_len = 0;
                }
                continue;
            }

            bool forbid_fuge = (i == 0 && is_prefix_without_fuge(word + i, (size_t)root_len));

            for (size_t l = 0; l < data->linking_elements.count; l++) {
                const char* link = data->linking_elements.items[l];
                size_t link_len = strlen(link);
                if (forbid_fuge && link_len > 0) {
                    continue;
                }
                if (link_len > n - (size_t)j) {
                    continue;
                }

                bool link_matches = true;
                for (size_t k = 0; k < link_len; k++) {
                    if (byte_tolower((uint8_t)word[(size_t)j + k]) !=
                        (uint8_t)link[k]) {
                        link_matches = false;
                        break;
                    }
                }
                if (!link_matches) {
                    continue;
                }

                int next_i = (int)((size_t)j + link_len);
                if (dp[next_i].score == INF_SCORE) {
                    continue;
                }
                /* Never tear German 'ie' vowel digraph (geschri|eben, zugeschri|eben) unless left stem is an -i loan prefix! */
                if (link_len == 0 && j >= 2 && next_i < (int)n &&
                    byte_tolower((uint8_t)word[j - 1]) == 'i' &&
                    byte_tolower((uint8_t)word[j]) == 'e' &&
                    !is_allowed_i_loan_prefix(word + i, (size_t)root_len)) {
                    continue;
                }

                int prefix_bonus = (i == 0 && root_len >= 4 &&
                                    is_in_set(&data->initial_candidates, word, (size_t)root_len)) ? 10 : 0;
                int score = root_len * root_len - 10 + prefix_bonus + dp[next_i].score;
                if (score > best_score) {
                    best_score = score;
                    best_next = next_i;
                    best_root_end = j;
                    best_link_len = (int)link_len;
                }
            }
        }
        dp[i].score = best_score;
        dp[i].next_i = best_next;
        dp[i].root_end = best_root_end;
        dp[i].link_len = best_link_len;
    }

    if (dp[0].score != INF_SCORE && dp[0].next_i != (int)n) {
        char result[256];
        size_t result_len = 0;
        bool previous_was_end = false;
        size_t current = 0;

        while (current < n) {
            int root_end = dp[current].root_end;
            int next_i = dp[current].next_i;
            size_t root_len = (size_t)(root_end - (int)current);

            bool is_prefix = is_in_set(&data->initial_candidates,
                                       word + current, root_len);
            bool is_suffix = (current > 0) &&
                (is_in_set(&data->medial_candidates, word + current, root_len) ||
                 is_in_set(&data->terminal_candidates, word + current, root_len));
            /* Capitalized German nouns ending in -test / -tests (Hörtest, Selbsttest, Bluttest)
             * treat "test" as a compound noun stem rather than a 2nd-person preterite verb suffix. */
            if (is_suffix && is_capitalized && current > 0 &&
                ((root_len == 4 &&
                  byte_tolower((uint8_t)word[current]) == 't' &&
                  byte_tolower((uint8_t)word[current + 1]) == 'e' &&
                  byte_tolower((uint8_t)word[current + 2]) == 's' &&
                  byte_tolower((uint8_t)word[current + 3]) == 't') ||
                 (root_len == 5 &&
                  byte_tolower((uint8_t)word[current]) == 't' &&
                  byte_tolower((uint8_t)word[current + 1]) == 'e' &&
                  byte_tolower((uint8_t)word[current + 2]) == 's' &&
                  byte_tolower((uint8_t)word[current + 3]) == 't' &&
                  byte_tolower((uint8_t)word[current + 4]) == 's'))) {
                is_suffix = false;
            }
            bool is_root = !is_prefix && !is_suffix;

            if (result_len > 0 && previous_was_end && !is_suffix &&
                result_len < sizeof(result) - 1) {
                result[result_len++] = '-';
            }

            size_t part_len = (size_t)(next_i - (int)current);
            if (result_len + part_len >= sizeof(result)) {
                break;
            }
            memcpy(result + result_len, word + current, part_len);
            result_len += part_len;

            bool is_inseparable = (current == 0) &&
                                  is_in_set(&data->inseparable_prefixes,
                                            word + current, root_len);
            previous_was_end = !is_inseparable &&
                               (is_root || is_suffix || is_prefix);
            current = (size_t)next_i;
        }
        result[result_len] = '\0';

        if (strchr(result, '-') && result_len < max_len) {
            strlcpy(out_buffer, result, max_len);
            return true;
        }
    }

    strlcpy(out_buffer, word, max_len);
    return false;
}
