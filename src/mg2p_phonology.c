/**
 * @file mg2p_phonology.c
 * @brief Native phonological rules engine for deterministic sound changes
 *
 * Implements:
 * - Auslautverhärtung (Final Devoicing of voiced obstruents in syllable codas)
 * - Suffix -ig Spirantization and Dissimilation
 * - Ich-Laut vs. Ach-Laut Distribution
 * - Coda-r Vocalization (Tiefschwa [ɐ])
 */

#include "mg2p_phonology.h"
#include "mg2p_internal.h"
#include "mg2p_locale.h"
#include <string.h>
#include <stdbool.h>


#define MAX_TOKENS 128
#define MAX_TOKEN_LEN 16

static bool is_stress_mark(const char* t) {
    if (!t) return false;
    return (strcmp(t, "'") == 0 || strcmp(t, ",") == 0 || strcmp(t, "%") == 0);
}

static bool is_boundary_mark(const char* t) {
    if (!t) return false;
    return (strcmp(t, "=") == 0 || strcmp(t, "_") == 0 ||
            strcmp(t, "_|") == 0 || strcmp(t, ".") == 0 ||
            strcmp(t, "-") == 0);
}

static bool is_glottal_stop(const char* t) {
    if (!t) return false;
    return (strcmp(t, "_!") == 0 || strcmp(t, "!") == 0 || strcmp(t, "?") == 0);
}

static bool is_stress_or_boundary(const char* t) {
    return is_stress_mark(t) || is_boundary_mark(t);
}

static bool is_valid_german_voiced_onset_cluster(const char* c1, const char* c2) {
    if (!c1 || !c2) return false;
    if (strcmp(c1, "b") == 0) {
        return (strcmp(c2, "r") == 0 || strcmp(c2, "l") == 0);
    }
    if (strcmp(c1, "d") == 0) {
        return (strcmp(c2, "r") == 0);
    }
    if (strcmp(c1, "g") == 0) {
        return (strcmp(c2, "r") == 0 || strcmp(c2, "l") == 0 || strcmp(c2, "n") == 0);
    }
    if (strcmp(c1, "v") == 0) {
        return (strcmp(c2, "r") == 0);
    }
    return false;
}

static bool is_german_vowel(const char* t) {
    if (!t) return false;
    while (*t == '\'' || *t == ',' || *t == '%' || *t == '=') t++;
    static const char* const VOWELS[] = {
        "a", "a:", "A", "A:", "e", "e:", "E", "E:",
        "i", "i:", "I", "o", "o:", "O", "O:",
        "u", "u:", "U", "y", "y:", "Y", "Y:",
        "2", "2:", "9", "9:", "W", "W:", "3", "3:",
        "@", "@-", "@n", "@st", "@r", "@m", "@l",
        "aI", "aU", "OY", "eI", "oU", "@U", "6"
    };
    for (size_t i = 0; i < sizeof(VOWELS) / sizeof(VOWELS[0]); i++) {
        if (strcmp(t, VOWELS[i]) == 0) return true;
    }
    return false;
}

static bool is_german_front_vowel(const char* t) {
    if (!t) return false;
    while (*t == '\'' || *t == ',' || *t == '%' || *t == '=') t++;
    static const char* const FRONT_VOWELS[] = {
        "i", "i:", "I", "e", "e:", "E", "E:",
        "y", "y:", "Y", "Y:", "2", "2:", "9", "9:",
        "W", "W:", "aI", "OY", "eI"
    };
    for (size_t i = 0; i < sizeof(FRONT_VOWELS) / sizeof(FRONT_VOWELS[0]); i++) {
        if (strcmp(t, FRONT_VOWELS[i]) == 0) return true;
    }
    return false;
}

static bool is_german_long_vowel(const char* t) {
    if (!t) return false;
    while (*t == '\'' || *t == ',' || *t == '%' || *t == '=') t++;
    static const char* const LONG_VOWELS[] = {
        "a:", "A:", "e:", "E:", "i:", "o:", "O:",
        "u:", "y:", "Y:", "W:", "2:", "9:", "3:"
    };
    for (size_t i = 0; i < sizeof(LONG_VOWELS) / sizeof(LONG_VOWELS[0]); i++) {
        if (strcmp(t, LONG_VOWELS[i]) == 0) return true;
    }
    return false;
}

static bool is_liquid_or_nasal(const char* t) {
    if (!t) return false;
    return (strcmp(t, "l") == 0 || strcmp(t, "r") == 0 ||
            strcmp(t, "m") == 0 || strcmp(t, "n") == 0 ||
            strcmp(t, "N") == 0);
}

/**
 * @brief Apply German phonological sound change rules
 */
static mg2p_err_t apply_german_phonology(char tokens[MAX_TOKENS][MAX_TOKEN_LEN], size_t *token_count) {
    size_t n = *token_count;
    if (n == 0) return MG2P_OK;

    /* Pass 0: Glottal Stop and Stress Alignment & Deduplication
     * - Word-initial glottal stops (_!, !, ?) are omitted in standard German IPA
     * - Glottal stops must be immediately before a vowel; glottal before consonant is removed
     * - Glottal stop before stress marker is swapped so stress marker comes first
     * - Consecutive glottal stops and consecutive stress marks are deduplicated
     */
    /* Step 0a: Remove word-initial glottal stops */
    for (size_t i = 0; i < n; i++) {
        if (is_glottal_stop(tokens[i])) {
            bool has_prev_sound = false;
            for (int p = (int)i - 1; p >= 0; p--) {
                if (!is_stress_or_boundary(tokens[p])) {
                    has_prev_sound = true;
                    break;
                }
            }
            if (!has_prev_sound) {
                for (size_t k = i; k + 1 < n; k++) {
                    strlcpy(tokens[k], tokens[k + 1], MAX_TOKEN_LEN);
                }
                n--;
                i--;
            }
        }
    }

    /* Step 0b: Remove glottal stops not followed by a vowel */
    for (size_t i = 0; i < n; i++) {
        if (is_glottal_stop(tokens[i])) {
            bool followed_by_vowel = false;
            for (size_t next = i + 1; next < n; next++) {
                if (is_stress_mark(tokens[next])) continue;
                if (is_german_vowel(tokens[next])) {
                    followed_by_vowel = true;
                }
                break;
            }
            if (!followed_by_vowel) {
                for (size_t k = i; k + 1 < n; k++) {
                    strlcpy(tokens[k], tokens[k + 1], MAX_TOKEN_LEN);
                }
                n--;
                i--;
            }
        }
    }

    /* Step 0c: Ensure stress marker precedes glottal stop */
    for (size_t i = 0; i + 1 < n; i++) {
        if (is_glottal_stop(tokens[i]) && is_stress_mark(tokens[i + 1])) {
            char tmp[MAX_TOKEN_LEN];
            strlcpy(tmp, tokens[i], MAX_TOKEN_LEN);
            strlcpy(tokens[i], tokens[i + 1], MAX_TOKEN_LEN);
            strlcpy(tokens[i + 1], tmp, MAX_TOKEN_LEN);
        }
    }

    /* Step 0d: Deduplicate consecutive glottal stops */
    for (size_t i = 0; i + 1 < n; i++) {
        if (is_glottal_stop(tokens[i]) && is_glottal_stop(tokens[i + 1])) {
            for (size_t k = i + 1; k + 1 < n; k++) {
                strlcpy(tokens[k], tokens[k + 1], MAX_TOKEN_LEN);
            }
            n--;
            i--;
        }
    }

    /* Step 0e: Deduplicate consecutive stress marks */
    for (size_t i = 0; i + 1 < n; i++) {
        if (is_stress_mark(tokens[i]) && is_stress_mark(tokens[i + 1])) {
            if (strcmp(tokens[i], "'") == 0 || strcmp(tokens[i + 1], "'") == 0) {
                strlcpy(tokens[i], "'", MAX_TOKEN_LEN);
            } else {
                strlcpy(tokens[i], ",", MAX_TOKEN_LEN);
            }
            for (size_t k = i + 1; k + 1 < n; k++) {
                strlcpy(tokens[k], tokens[k + 1], MAX_TOKEN_LEN);
            }
            n--;
            i--;
        }
    }

    /* Step 0f: Handle 'l 2' (-lich suffix boundary devoicing, e.g. täglich, lieblich) & strip '2' */
    for (size_t i = 0; i < n; i++) {
        if (strcmp(tokens[i], "2") == 0) {
            if (i >= 2 && strcmp(tokens[i - 1], "l") == 0) {
                int prev = (int)i - 2;
                while (prev >= 0 && is_stress_mark(tokens[prev])) prev--;
                if (prev >= 0) {
                    if (strcmp(tokens[prev], "b") == 0) strlcpy(tokens[prev], "p", MAX_TOKEN_LEN);
                    else if (strcmp(tokens[prev], "d") == 0) strlcpy(tokens[prev], "t", MAX_TOKEN_LEN);
                    else if (strcmp(tokens[prev], "g") == 0 && !(prev >= 1 && strcmp(tokens[prev - 1], "I") == 0)) {
                        strlcpy(tokens[prev], "k", MAX_TOKEN_LEN);
                    }
                    else if (strcmp(tokens[prev], "v") == 0) strlcpy(tokens[prev], "f", MAX_TOKEN_LEN);
                    else if (strcmp(tokens[prev], "z") == 0) strlcpy(tokens[prev], "s", MAX_TOKEN_LEN);
                }
            }
            for (size_t k = i; k + 1 < n; k++) {
                strlcpy(tokens[k], tokens[k + 1], MAX_TOKEN_LEN);
            }
            n--;
            i--;
        }
    }

    /* Step 0g: Open-syllable stressed German 'A' lengthening ('A -> 'A:) and short closed-syllable 'y' laxing (y -> Y) */
    for (size_t i = 0; i < n; i++) {
        if (strcmp(tokens[i], "'A") == 0) {
            strlcpy(tokens[i], "'A:", MAX_TOKEN_LEN);
        } else if (strcmp(tokens[i], "''A") == 0) {
            strlcpy(tokens[i], "''A:", MAX_TOKEN_LEN);
        } else if (strcmp(tokens[i], ",A") == 0) {
            strlcpy(tokens[i], ",A:", MAX_TOKEN_LEN);
        } else if (strcmp(tokens[i], "A") == 0 && i > 0 &&
                   (is_stress_mark(tokens[i - 1]) || strcmp(tokens[i - 1], "''") == 0)) {
            strlcpy(tokens[i], "A:", MAX_TOKEN_LEN);
        } else {
            /* Short German 'ü' (emitted as bare "y" without ":") is lax [ʏ] ("Y") when followed by a consonant */
            const char* t = tokens[i];
            const char* bare = t;
            while (*bare == '\'' || *bare == ',' || *bare == '%' || *bare == '=') bare++;
            if (strcmp(bare, "y") == 0 && i + 1 < n && strcmp(tokens[i + 1], ":") != 0 &&
                !is_german_vowel(tokens[i + 1])) {
                size_t pref_len = (size_t)(bare - t);
                if (pref_len + 2 < MAX_TOKEN_LEN) {
                    tokens[i][pref_len] = 'Y';
                    tokens[i][pref_len + 1] = '\0';
                }
            }
        }
    }
    /* Deduplicate consecutive vocalized coda-r (6 6 -> 6, e.g. Büchern, Manager) */
    for (size_t i = 0; i + 1 < n; i++) {
        if (strcmp(tokens[i], "6") == 0 && strcmp(tokens[i + 1], "6") == 0) {
            for (size_t k = i + 1; k + 1 < n; k++) {
                strlcpy(tokens[k], tokens[k + 1], MAX_TOKEN_LEN);
            }
            n--;
            i--;
        }
    }

    /* Pass 1: Ich-Laut vs. Ach-Laut (/x/ -> [ç] after front vowels, liquids, nasals) */
    for (size_t i = 0; i < n; i++) {
        if (strcmp(tokens[i], "x") == 0) {
            /* Look back to find preceding sound (skipping stress/boundary markers) */
            int prev = (int)i - 1;
            while (prev >= 0 && is_stress_or_boundary(tokens[prev])) {
                prev--;
            }
            if (prev >= 0) {
                if (is_german_front_vowel(tokens[prev]) || is_liquid_or_nasal(tokens[prev])) {
                    strlcpy(tokens[i], "C", MAX_TOKEN_LEN);
                }
            }
        }
    }

    /* Pass 2: Suffix -ig Spirantization & Dissimilation */
    for (size_t i = 1; i < n; i++) {
        if (strcmp(tokens[i - 1], "I") == 0 && strcmp(tokens[i], "g") == 0) {
            /* Check what follows 'g' */
            size_t next = i + 1;
            while (next < n && is_stress_or_boundary(tokens[next])) {
                next++;
            }
            if (next >= n) {
                /* End of word: König -> [køːnɪç], wenig -> [veːnɪç] */
                strlcpy(tokens[i], "C", MAX_TOKEN_LEN);
            } else if (strcmp(tokens[next], "l") == 0) {
                /* Before suffix -lich: königlich -> [køːnɪklɪç] (dissimilation) */
                strlcpy(tokens[i], "k", MAX_TOKEN_LEN);
            } else if (!is_german_vowel(tokens[next])) {
                /* Before consonant: wichtigste -> [vɪçtɪçstə] */
                strlcpy(tokens[i], "C", MAX_TOKEN_LEN);
            }
            /* Note: If next is a vowel (e.g. Könige: I g @), plosive [ɡ] is preserved! */
        }
    }

    /* Pass 2.5: Tautomorphemic Velar Nasal Assimilation (/nk/ -> [ŋk], /ng/ -> [ŋ]) */
    for (size_t i = 0; i + 1 < n; i++) {
        if (strcmp(tokens[i], "n") == 0) {
            /* Guard word-initial German prefixes un-, ein-, an- before stem-initial g/k */
            if (i == 1 && (strcmp(tokens[i + 1], "g") == 0 || strcmp(tokens[i + 1], "k") == 0)) {
                const char* p0 = tokens[0];
                while (*p0 == '\'' || *p0 == ',' || *p0 == '%' || *p0 == '=') p0++;
                if (strcmp(p0, "U") == 0 || strcmp(p0, "aI") == 0) {
                    /* un- (unglaublich, unklar), ein- (einkaufen, eingeben) */
                    continue;
                }
                if (strcmp(p0, "a") == 0 && i + 2 < n) {
                    const char* t2 = tokens[i + 2];
                    /* Keep velar [ŋ] in simplex Angst, Anker, Angel(n); protect prefix an-ge..., an-kl... */
                    bool is_simplex_ang_ank =
                        (strcmp(t2, "s") == 0) ||
                        ((strcmp(t2, "6") == 0 || strcmp(t2, "@r") == 0 || strcmp(t2, "@l") == 0) &&
                         (i + 3 >= n || (i + 4 == n && (strcmp(tokens[i + 3], "n") == 0 || strcmp(tokens[i + 3], "s") == 0))));
                    if (!is_simplex_ang_ank) {
                        continue;
                    }
                }
            }
            if (strcmp(tokens[i + 1], "k") == 0) {
                strlcpy(tokens[i], "N", MAX_TOKEN_LEN);
            } else if (strcmp(tokens[i + 1], "g") == 0) {
                bool coalesce_g = false;
                if (i + 2 >= n || !is_german_vowel(tokens[i + 2])) {
                    coalesce_g = true;
                } else {
                    const char* vnext = tokens[i + 2];
                    if (strcmp(vnext, "@") == 0 || strcmp(vnext, "@-") == 0 ||
                        strcmp(vnext, "@n") == 0 || strcmp(vnext, "@l") == 0 ||
                        strcmp(vnext, "@m") == 0 || strcmp(vnext, "@r") == 0 ||
                        strcmp(vnext, "@st") == 0 || strcmp(vnext, "6") == 0 ||
                        strcmp(vnext, "3") == 0 || strcmp(vnext, "I") == 0) {
                        coalesce_g = true;
                    }
                }
                strlcpy(tokens[i], "N", MAX_TOKEN_LEN);
                if (coalesce_g) {
                    for (size_t k = i + 1; k + 1 < n; k++) {
                        strlcpy(tokens[k], tokens[k + 1], MAX_TOKEN_LEN);
                    }
                    n--;
                }
            }
        }
    }

    /* Pass 3: Coda-r Vokalisation (/ʁ/ -> [ɐ] = "6" in syllable coda) */
    for (size_t i = 0; i < n; i++) {
        if (strcmp(tokens[i], "@r") == 0) {
            /* Unstressed @r is always vocalized tiefschwa [ɐ] in German */
            strlcpy(tokens[i], "6", MAX_TOKEN_LEN);
            continue;
        }
        if (strcmp(tokens[i], "r") == 0) {
            /* Check what follows 'r' */
            size_t next = i + 1;
            while (next < n && is_stress_or_boundary(tokens[next])) {
                next++;
            }
            bool is_coda = (next >= n) || (!is_german_vowel(tokens[next]));

            if (is_coda) {
                int prev = (int)i - 1;
                while (prev >= 0 && is_stress_or_boundary(tokens[prev])) {
                    prev--;
                }
                if (prev >= 0) {
                    if (strcmp(tokens[prev], "@") == 0 || strcmp(tokens[prev], "@-") == 0) {
                        /* Unstressed schwa + r (Mutter -> [mʊtɐ], Kinder -> [kɪndɐ]) */
                        /* Replace "@" with "6" and remove "r" */
                        strlcpy(tokens[prev], "6", MAX_TOKEN_LEN);
                        /* Shift remaining tokens left to delete token i */
                        for (size_t k = i; k + 1 < n; k++) {
                            strlcpy(tokens[k], tokens[k + 1], MAX_TOKEN_LEN);
                        }
                        n--;
                        i--;
                    } else if ((strcmp(tokens[prev], "E") == 0 || strcmp(tokens[prev], "''E") == 0) &&
                               next < n && strcmp(tokens[next], "n") == 0 && prev >= 3) {
                        /* Post-tonic unstressed -ern / -ernd (abklappernd, wandern, klettern) -> vocalized 6 */
                        bool had_earlier_primary = false;
                        for (int q = 0; q < prev; q++) {
                            if (tokens[q][0] == '\'' && tokens[q][1] != '\'') {
                                had_earlier_primary = true;
                                break;
                            }
                        }
                        if (had_earlier_primary) {
                            strlcpy(tokens[prev], "6", MAX_TOKEN_LEN);
                            for (size_t k = i; k + 1 < n; k++) {
                                strlcpy(tokens[k], tokens[k + 1], MAX_TOKEN_LEN);
                            }
                            n--;
                            i--;
                        } else {
                            strlcpy(tokens[i], "6", MAX_TOKEN_LEN);
                        }
                    } else if (is_german_long_vowel(tokens[prev]) || is_german_vowel(tokens[prev]) ||
                               (strcmp(tokens[prev], ":") == 0 && prev > 0 && is_german_vowel(tokens[prev - 1]))) {
                        /* Postvocalic r after long/short vowel (Uhr -> [uːɐ̯], sehr -> [zeːɐ̯]) */
                        strlcpy(tokens[i], "6", MAX_TOKEN_LEN);
                    }
                }
            }
        }
    }

    /* Pass 3.5: Standard German intervocalic -ause / -ausen voicing (Hause -> [haʊzə], Zuhause -> [tsuːhaʊzə])
     * When 'aU' is preceded by a stem onset consonant (not word-initial "aus-" / "außen") and followed
     * directly by 's' + unstressed schwa ('@' / '@n'), orthographic single 's' is voiced [z]. */
    for (size_t i = 1; i + 1 < n; i++) {
        if (strcmp(tokens[i], "s") == 0) {
            const char* nxt = tokens[i + 1];
            if (strcmp(nxt, "@") == 0 || strcmp(nxt, "@n") == 0) {
                int prev = (int)i - 1;
                while (prev >= 0 && is_stress_mark(tokens[prev])) prev--;
                if (prev >= 1) {
                    const char* pv = tokens[prev];
                    while (*pv == '\'' || *pv == ',' || *pv == '%' || *pv == '=') pv++;
                    if (strcmp(pv, "aU") == 0) {
                        int before_au = prev - 1;
                        while (before_au >= 0 && is_stress_mark(tokens[before_au])) before_au--;
                        if (before_au >= 0 && !is_boundary_mark(tokens[before_au]) &&
                            !is_glottal_stop(tokens[before_au]) && !is_german_vowel(tokens[before_au])) {
                            strlcpy(tokens[i], "z", MAX_TOKEN_LEN);
                        }
                    }
                }
            }
        }
    }

    /* Pass 4: Auslautverhärtung (Final Devoicing of voiced obstruents in coda) */
    for (size_t i = 0; i < n; i++) {
        const char* t = tokens[i];
        const char* devoiced = NULL;

        if (strcmp(t, "b") == 0) devoiced = "p";
        else if (strcmp(t, "d") == 0) devoiced = "t";
        else if (strcmp(t, "g") == 0) devoiced = "k";
        else if (strcmp(t, "v") == 0) devoiced = "f";
        else if (strcmp(t, "z") == 0) devoiced = "s";

        if (devoiced) {
            /* Check 1: Syllable onset without preceding vowel in this morpheme */
            bool has_prev_vowel = false;
            int prev = (int)i - 1;
            while (prev >= 0) {
                if (is_boundary_mark(tokens[prev])) {
                    break;
                }
                if (is_german_vowel(tokens[prev])) {
                    has_prev_vowel = true;
                    break;
                }
                prev--;
            }

            if (!has_prev_vowel) {
                /* Consonant precedes the first vowel of the morpheme/word -> ONSET! */
                continue;
            }

            /* Check 2: Simplex onset directly before a vowel (skipping stress marks) */
            size_t next = i + 1;
            while (next < n && is_stress_mark(tokens[next])) {
                next++;
            }

            if (next < n && is_german_vowel(tokens[next])) {
                /* Followed directly by a vowel -> ONSET! */
                continue;
            }

            /* Check 3: Complex onset cluster (Maximal Onset Principle) */
            if (next < n && !is_boundary_mark(tokens[next])) {
                const char* c2 = tokens[next];
                if (is_valid_german_voiced_onset_cluster(t, c2)) {
                    /* Check if c2 is followed by a vowel */
                    size_t after_c2 = next + 1;
                    while (after_c2 < n && is_stress_mark(tokens[after_c2])) {
                        after_c2++;
                    }
                    if (after_c2 < n && is_german_vowel(tokens[after_c2])) {
                        /* c1 + c2 form a valid onset cluster before vowel -> ONSET! */
                        continue;
                    }
                }
            }

            /* If not an onset, the obstruent is in the syllable CODA -> Auslautverhärtung */
            strlcpy(tokens[i], devoiced, MAX_TOKEN_LEN);
        }
    }

    /* Pass 5: Stem-Initial st- / sp- Palatalization (/s/ -> [ʃ] = "S")
     * German phonotactics strictly require [ʃt] and [ʃp] at the onset of root stems,
     * including after inseparable prefixes (be-, ge-, ver-, zer-, ent-, er-)
     * and compound/morpheme boundaries.
     */
    for (size_t i = 0; i + 1 < n; i++) {
        if (strcmp(tokens[i], "s") == 0 &&
            (strcmp(tokens[i + 1], "t") == 0 || strcmp(tokens[i + 1], "p") == 0)) {
            size_t next = i + 2;
            while (next < n && is_stress_mark(tokens[next])) {
                next++;
            }
            if (next < n && (is_german_vowel(tokens[next]) ||
                             strcmp(tokens[next], "r") == 0 ||
                             strcmp(tokens[next], "l") == 0)) {
                int prev = (int)i - 1;
                while (prev >= 0 && is_stress_mark(tokens[prev])) {
                    prev--;
                }

                bool is_stem_initial = false;
                if (prev < 0 || is_boundary_mark(tokens[prev])) {
                    is_stem_initial = true;
                } else if (prev >= 1) {
                    const char* ptok = tokens[prev];
                    while (*ptok == '\'' || *ptok == ',' || *ptok == '%' || *ptok == '=') ptok++;

                    /* Check inseparable prefixes: be-, ge- */
                    if (strcmp(ptok, "@") == 0) {
                        int pprev = prev - 1;
                        while (pprev >= 0 && is_stress_mark(tokens[pprev])) pprev--;
                        if (pprev >= 0) {
                            const char* pptok = tokens[pprev];
                            while (*pptok == '\'' || *pptok == ',' || *pptok == '%' || *pptok == '=') pptok++;
                            if (strcmp(pptok, "b") == 0 || strcmp(pptok, "g") == 0) {
                                is_stem_initial = true;
                            }
                        }
                    }
                    /* Check ver-, zer-, er- (f E r, f 6, ts E r, ts 6, E 6) */
                    else if (strcmp(ptok, "r") == 0 || strcmp(ptok, "6") == 0) {
                        int pprev = prev - 1;
                        const char* pptok = (pprev >= 0) ? tokens[pprev] : "";
                        while (*pptok == '\'' || *pptok == ',' || *pptok == '%' || *pptok == '=') pptok++;
                        if (strcmp(pptok, "E") == 0 && tokens[pprev][0] != '\'' &&
                            (pprev == 0 || (pprev == 1 && is_boundary_mark(tokens[0])))) {
                            /* Word-initial unstressed short er- (erstaunt, erstarken, ersparen) — never long 'e: in erste/ehrlich! */
                            is_stem_initial = true;
                        } else {
                            if (strcmp(pptok, ":") == 0 && pprev > 0) {
                                pprev--;
                                pptok = tokens[pprev];
                                while (*pptok == '\'' || *pptok == ',' || *pptok == '%' || *pptok == '=') pptok++;
                            }
                            if (strcmp(pptok, "E") == 0 || strcmp(pptok, "@") == 0) {
                                pprev--;
                            }
                            while (pprev >= 0 && is_stress_mark(tokens[pprev])) pprev--;
                            if (pprev >= 0) {
                                pptok = tokens[pprev];
                                while (*pptok == '\'' || *pptok == ',' || *pptok == '%' || *pptok == '=') pptok++;
                                if (strcmp(pptok, "f") == 0 || strcmp(pptok, "ts") == 0) {
                                    is_stem_initial = true;
                                }
                            }
                        }
                    }
                    /* Check word-initial ent- (E n t) */
                    else if (strcmp(ptok, "t") == 0 && prev == 2) {
                        const char* p1 = tokens[1];
                        const char* p0 = tokens[0];
                        while (*p1 == '\'' || *p1 == ',' || *p1 == '%' || *p1 == '=') p1++;
                        while (*p0 == '\'' || *p0 == ',' || *p0 == '%' || *p0 == '=') p0++;
                        if (strcmp(p1, "n") == 0 && strcmp(p0, "E") == 0) {
                            is_stem_initial = true;
                        }
                    }
                    /* Check word-initial separable prefixes: ab-, an-, auf-, aus-, ein-, um-, un-, bei-, zu-, mit-, weg- */
                    else if (prev == 1) {
                        const char* p0 = tokens[0];
                        while (*p0 == '\'' || *p0 == ',' || *p0 == '%' || *p0 == '=') p0++;
                        if ((strcmp(p0, "a") == 0 && (strcmp(ptok, "p") == 0 || strcmp(ptok, "n") == 0)) ||
                            (strcmp(p0, "aU") == 0 && (strcmp(ptok, "f") == 0 || strcmp(ptok, "s") == 0)) ||
                            (strcmp(p0, "aI") == 0 && strcmp(ptok, "n") == 0) ||
                            (strcmp(p0, "U") == 0 && (strcmp(ptok, "m") == 0 || strcmp(ptok, "n") == 0)) ||
                            (strcmp(p0, "b") == 0 && strcmp(ptok, "aI") == 0) ||
                            (strcmp(p0, "ts") == 0 && strcmp(ptok, "u:") == 0)) {
                            is_stem_initial = true;
                        }
                    } else if (prev == 2) {
                        const char* p0 = tokens[0];
                        const char* p1 = tokens[1];
                        while (*p0 == '\'' || *p0 == ',' || *p0 == '%' || *p0 == '=') p0++;
                        while (*p1 == '\'' || *p1 == ',' || *p1 == '%' || *p1 == '=') p1++;
                        if ((strcmp(p0, "m") == 0 && strcmp(p1, "I") == 0 && strcmp(ptok, "t") == 0) ||
                            (strcmp(p0, "v") == 0 && strcmp(p1, "E") == 0 && strcmp(ptok, "k") == 0) ||
                            (strcmp(p0, "ts") == 0 && strcmp(p1, "u") == 0 && strcmp(ptok, ":") == 0)) {
                            is_stem_initial = true;
                        }
                    }
                    /* Never palatalize st after S (e.g. -ischste -> I S s t @) */
                    if (strcmp(ptok, "S") == 0) {
                        is_stem_initial = false;
                    }
                }

                if (is_stem_initial) {
                    strlcpy(tokens[i], "S", MAX_TOKEN_LEN);
                }
            }
        }
    }

    *token_count = n;
    return MG2P_OK;
}

mg2p_err_t mg2p_de_DE_apply_phonology(char *phonemes, size_t buf_size) {
    if (!phonemes || buf_size == 0) {
        return MG2P_ERR_INVALID_ARG;
    }

    char tokens[MAX_TOKENS][MAX_TOKEN_LEN];
    size_t token_count = 0;

    const char *p = phonemes;
    while (*p && token_count < MAX_TOKENS) {
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;

        const char *start = p;
        while (*p && *p != ' ' && *p != '\t') p++;
        size_t len = (size_t)(p - start);

        if (len >= MAX_TOKEN_LEN) len = MAX_TOKEN_LEN - 1;
        memcpy(tokens[token_count], start, len);
        tokens[token_count][len] = '\0';
        token_count++;
    }

    if (token_count == 0) {
        return MG2P_OK;
    }

    mg2p_err_t err = apply_german_phonology(tokens, &token_count);
    if (err != MG2P_OK) {
        return err;
    }

    size_t pos = 0;
    for (size_t i = 0; i < token_count; i++) {
        size_t tlen = strlen(tokens[i]);
        if (pos + tlen + (i > 0 ? 1 : 0) + 1 > buf_size) {
            phonemes[0] = '\0';
            return MG2P_ERR_BUFFER_TOO_SMALL;
        }
        if (i > 0) {
            phonemes[pos++] = ' ';
        }
        memcpy(phonemes + pos, tokens[i], tlen);
        pos += tlen;
    }
    phonemes[pos] = '\0';

    return MG2P_OK;
}

mg2p_err_t mg2p_phonology_apply(const char *locale, char *phonemes, size_t buf_size) {
    if (!locale || !phonemes || buf_size == 0) {
        return MG2P_ERR_INVALID_ARG;
    }

    const mg2p_locale_desc_t* desc = mg2p_locale_find(locale);
    if (!desc || !desc->apply_phonology) {
        return MG2P_OK;
    }
    return desc->apply_phonology(phonemes, buf_size);
}
