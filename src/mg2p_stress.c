#include "mg2p_internal.h"
#include "mg2p_stress.h"
#include <string.h>

#define STRESS_IS_PRIMARY   4
#define STRESS_IS_SECONDARY 3
#define STRESS_IS_UNSTRESSED 1
#define STRESS_IS_DIMINISHED 0
#define STRESS_IS_NOT_STRESSED -1

void mg2p_assign_word_stress(mg2p_phlist_entry_t* plist, size_t plist_len) {
    if (plist_len == 0 || !plist) return;

    size_t vowel_indices[32];
    int vowel_stress[33];
    int vowel_count = 1;

    for (size_t i = 0; i < sizeof(vowel_stress) / sizeof(vowel_stress[0]); i++) {
        vowel_stress[i] = STRESS_IS_NOT_STRESSED;
    }

    int max_stress = STRESS_IS_NOT_STRESSED;

    for (size_t i = 0; i < plist_len; i++) {
        if (plist[i].ph->type == MG2P_PHONEME_VOWEL) {
            if (vowel_count < 32) {
                vowel_indices[vowel_count] = i;
                int current_stress = plist[i].stresslevel;
                if (current_stress == 0) {
                    if ((plist[i].ph->flags & MG2P_PHONEME_FLAG_UNSTRESSED) ||
                        strcmp(plist[i].ph->mnemonic, "@") == 0 ||
                        strcmp(plist[i].ph->mnemonic, "@-") == 0) {
                        current_stress = STRESS_IS_UNSTRESSED;
                    } else {
                        current_stress = STRESS_IS_NOT_STRESSED;
                    }
                } else if (current_stress >= STRESS_PRIMARY) {
                    current_stress = STRESS_IS_PRIMARY;
                } else if (current_stress == STRESS_SECONDARY) {
                    current_stress = STRESS_IS_SECONDARY;
                } else if (current_stress == STRESS_DIMINISHED) {
                    current_stress = STRESS_IS_DIMINISHED;
                }

                vowel_stress[vowel_count] = current_stress;
                if (current_stress > max_stress) {
                    max_stress = current_stress;
                }

                vowel_count++;
            }
        }
    }

    vowel_stress[vowel_count] = STRESS_IS_UNSTRESSED;

    if (vowel_count <= 1) return;

    // Detect German inseparable prefixes (be-, ge-, ver-, zer-, ent-, emp-, er-)
    if (vowel_count >= 2 && vowel_indices[1] < plist_len) {
        bool is_inseparable_prefix = false;

        // Check "be-": starts with 'b' followed by schwa '@'
        if (vowel_indices[1] == 1 && strcmp(plist[0].ph->mnemonic, "b") == 0 &&
            (strcmp(plist[vowel_indices[1]].ph->mnemonic, "@") == 0 ||
             strcmp(plist[vowel_indices[1]].ph->mnemonic, "@-") == 0)) {
            is_inseparable_prefix = true;
        }
        // Check "ge-": starts with 'g' followed by schwa '@'
        else if (vowel_indices[1] == 1 && strcmp(plist[0].ph->mnemonic, "g") == 0 &&
                 (strcmp(plist[vowel_indices[1]].ph->mnemonic, "@") == 0 ||
                  strcmp(plist[vowel_indices[1]].ph->mnemonic, "@-") == 0)) {
            is_inseparable_prefix = true;
        }
        // Check "ver-": de_DE_rules already emits explicit unstressed '%' on true inseparable ver- (f%Er);
        // only treat f + schwa + r as unstressed here so native for-/far-/fahr-/fer-/fir-/für- keep initial stress!
        else if (vowel_indices[1] == 1 && strcmp(plist[0].ph->mnemonic, "f") == 0 &&
                 (strcmp(plist[vowel_indices[1]].ph->mnemonic, "@") == 0 ||
                  strcmp(plist[vowel_indices[1]].ph->mnemonic, "@-") == 0)) {
            size_t r_idx = vowel_indices[1] + 1;
            if (r_idx < plist_len && (strcmp(plist[r_idx].ph->mnemonic, "r") == 0 ||
                                     strcmp(plist[r_idx].ph->mnemonic, "6") == 0)) {
                is_inseparable_prefix = true;
            }
        }
        // Check "zer-" / "er-": orthographic rules in mg2p_rules.c explicitly mark genuine inseparable
        // zer-/er- with STRESS_UNSTRESSED ('%'); never guess from bare phonemes "ts E r" / "E r" because
        // orthographic "zär-" (zärtlich) and "är-" (ärgerlich, ärztlich, Ärger) share the exact same phonemes!
        else if (vowel_indices[1] == 1 && strcmp(plist[0].ph->mnemonic, "ts") == 0 &&
                 strcmp(plist[vowel_indices[1]].ph->mnemonic, "@") == 0) {
            size_t r_idx = vowel_indices[1] + 1;
            if (r_idx < plist_len && (strcmp(plist[r_idx].ph->mnemonic, "r") == 0 ||
                                     strcmp(plist[r_idx].ph->mnemonic, "6") == 0)) {
                is_inseparable_prefix = true;
            }
        }
        // Check "ent-" / "emp-": only when not already stressed and stem has >= 2 vowels
        else if (vowel_indices[1] == 0 && vowel_count >= 3 &&
                 strcmp(plist[0].ph->mnemonic, "E") == 0 &&
                 plist[0].stresslevel <= STRESS_UNSTRESSED) {
            if (plist_len >= 3 && strcmp(plist[1].ph->mnemonic, "n") == 0 &&
                                  strcmp(plist[2].ph->mnemonic, "t") == 0) {
                is_inseparable_prefix = true;
            }
            else if (plist_len >= 3 && strcmp(plist[1].ph->mnemonic, "m") == 0 &&
                                       (strcmp(plist[2].ph->mnemonic, "p") == 0 ||
                                        strcmp(plist[2].ph->mnemonic, "pf") == 0 ||
                                        strcmp(plist[2].ph->mnemonic, "pF") == 0)) {
                is_inseparable_prefix = true;
            }
        }

        bool has_stressable_stem_vowel = false;
        for (int v = 2; v < vowel_count; v++) {
            if (vowel_stress[v] != STRESS_IS_UNSTRESSED) {
                has_stressable_stem_vowel = true;
                break;
            }
        }

        if (is_inseparable_prefix && has_stressable_stem_vowel &&
            vowel_stress[1] <= STRESS_IS_UNSTRESSED) {
            vowel_stress[1] = STRESS_IS_UNSTRESSED;
        }
    }

    /* Detect German productive foreign stress-attracting suffixes (-tion, -ieren/-iert/-ierbar/-ierung, -ismus/-ismen, -ität, -istisch) */
    if (vowel_count >= 3) {
        bool has_compound_boundary = false;
        for (int v = 2; v < vowel_count; v++) {
            if (vowel_stress[v] == STRESS_IS_SECONDARY) {
                has_compound_boundary = true;
                break;
            }
        }
        bool separable_prefix_locked =
            (vowel_stress[1] >= STRESS_IS_PRIMARY) ||
            (vowel_stress[1] == STRESS_IS_NOT_STRESSED && has_compound_boundary);

        int foreign_stress_v = -1;
        bool is_ieren_match = false;
        for (int v = vowel_count - 1; v >= 2; v--) {
            size_t vi = vowel_indices[v];
            const char* vm = plist[vi].ph->mnemonic;
            /* -tion / -tionen: ts j o: n  OR  ts i: o: n */
            if (v >= vowel_count - 2 &&
                (strcmp(vm, "o:") == 0 || (strcmp(vm, "o") == 0 && vi + 1 < plist_len && strcmp(plist[vi + 1].ph->mnemonic, ":") == 0))) {
                if (vi >= 2 && strcmp(plist[vi - 1].ph->mnemonic, "j") == 0 &&
                    strcmp(plist[vi - 2].ph->mnemonic, "ts") == 0) {
                    size_t after_o = (strcmp(vm, "o") == 0) ? vi + 2 : vi + 1;
                    if (after_o < plist_len && strcmp(plist[after_o].ph->mnemonic, "n") == 0) {
                        foreign_stress_v = v;
                        break;
                    }
                }
            }
            /* -ieren / -iere / -iert / -ierende / -ierbar / -ierung */
            if (v >= vowel_count - 3 &&
                (strcmp(vm, "i:") == 0 || (strcmp(vm, "i") == 0 && vi + 1 < plist_len && strcmp(plist[vi + 1].ph->mnemonic, ":") == 0))) {
                size_t after_i = (strcmp(vm, "i") == 0) ? vi + 2 : vi + 1;
                if (after_i < plist_len &&
                    (strcmp(plist[after_i].ph->mnemonic, "r") == 0 || strcmp(plist[after_i].ph->mnemonic, "6") == 0)) {
                    if (after_i + 1 < plist_len &&
                        (strcmp(plist[after_i + 1].ph->mnemonic, "@") == 0 ||
                         strcmp(plist[after_i + 1].ph->mnemonic, "@n") == 0 ||
                         strcmp(plist[after_i + 1].ph->mnemonic, "t") == 0 ||
                         strcmp(plist[after_i + 1].ph->mnemonic, "s") == 0 ||
                         strcmp(plist[after_i + 1].ph->mnemonic, "b") == 0 ||
                         strcmp(plist[after_i + 1].ph->mnemonic, "U") == 0)) {
                        foreign_stress_v = v;
                        is_ieren_match = true;
                        break;
                    }
                }
            }
            /* -ismus / -ismen: I s m U s / I s m @ n */
            if (v == vowel_count - 2 && strcmp(vm, "I") == 0 && vi + 3 < plist_len &&
                strcmp(plist[vi + 1].ph->mnemonic, "s") == 0 &&
                strcmp(plist[vi + 2].ph->mnemonic, "m") == 0) {
                foreign_stress_v = v;
                break;
            }
            /* -istisch* (artistisch, sozialistisch, buddhistisch, optimistisch): I s t I S */
            if (v >= vowel_count - 4 && v <= vowel_count - 2 && strcmp(vm, "I") == 0 && vi + 4 < plist_len &&
                strcmp(plist[vi + 1].ph->mnemonic, "s") == 0 &&
                strcmp(plist[vi + 2].ph->mnemonic, "t") == 0 &&
                strcmp(plist[vi + 3].ph->mnemonic, "I") == 0 &&
                strcmp(plist[vi + 4].ph->mnemonic, "S") == 0) {
                foreign_stress_v = v;
                break;
            }
            /* -ität / -itäten (t E: t) and -itän / -itäne (i(:) t E: n, e.g. Kapitän) */
            if (v >= vowel_count - 2 &&
                (strcmp(vm, "E:") == 0 || (strcmp(vm, "E") == 0 && vi + 1 < plist_len && strcmp(plist[vi + 1].ph->mnemonic, ":") == 0)) &&
                vi >= 1 && strcmp(plist[vi - 1].ph->mnemonic, "t") == 0) {
                size_t after_e = (strcmp(vm, "E") == 0) ? vi + 2 : vi + 1;
                if (after_e < plist_len && strcmp(plist[after_e].ph->mnemonic, "t") == 0) {
                    foreign_stress_v = v;
                    break;
                }
                if (after_e < plist_len && strcmp(plist[after_e].ph->mnemonic, "n") == 0 && vi >= 2) {
                    const char* prev_m = plist[vi - 2].ph->mnemonic;
                    if (strcmp(prev_m, "i:") == 0 || strcmp(prev_m, "I") == 0 ||
                        (strcmp(prev_m, ":") == 0 && vi >= 3 && strcmp(plist[vi - 3].ph->mnemonic, "i") == 0)) {
                        foreign_stress_v = v;
                        break;
                    }
                }
            }
            /* -erweise adverbial suffix (glücklicherweise, möglicherweise, natürlicherweise): v aI z @ */
            if (v == vowel_count - 2 && strcmp(vm, "aI") == 0 && vi >= 2 && vi + 2 < plist_len &&
                strcmp(plist[vi - 1].ph->mnemonic, "v") == 0 &&
                (strcmp(plist[vi - 2].ph->mnemonic, "r") == 0 || strcmp(plist[vi - 2].ph->mnemonic, "6") == 0 ||
                 strcmp(plist[vi - 2].ph->mnemonic, "@r") == 0 || strcmp(plist[vi - 2].ph->mnemonic, "3") == 0) &&
                strcmp(plist[vi + 1].ph->mnemonic, "z") == 0 &&
                strcmp(plist[vi + 2].ph->mnemonic, "@") == 0) {
                foreign_stress_v = v;
                break;
            }
            /* -naut / -nauten (Astronaut, Astronauten, Kosmonaut): n aU t (@ / @n) */
            if (v >= vowel_count - 2 && strcmp(vm, "aU") == 0 && vi >= 1 &&
                strcmp(plist[vi - 1].ph->mnemonic, "n") == 0 && vi + 1 < plist_len &&
                strcmp(plist[vi + 1].ph->mnemonic, "t") == 0 &&
                (vi + 2 == plist_len ||
                 (vi + 3 == plist_len && (strcmp(plist[vi + 2].ph->mnemonic, "@") == 0 || strcmp(plist[vi + 2].ph->mnemonic, "@n") == 0)) ||
                 (vi + 4 == plist_len && strcmp(plist[vi + 2].ph->mnemonic, "@") == 0 && strcmp(plist[vi + 3].ph->mnemonic, "n") == 0))) {
                foreign_stress_v = v;
                break;
            }
            /* -stroph(e/en), -skop(e/en), -soph(e/en), -log(e/en), -nom(e/en), -oren (Katastrophe, Teleskop, Philosoph, Biologe, Astronom, Professoren) */
            if (v >= vowel_count - 2 &&
                (strcmp(vm, "o:") == 0 || (strcmp(vm, "o") == 0 && vi + 1 < plist_len && strcmp(plist[vi + 1].ph->mnemonic, ":") == 0))) {
                size_t after_o = (strcmp(vm, "o") == 0) ? vi + 2 : vi + 1;
                if (after_o < plist_len) {
                    const char* c_after = plist[after_o].ph->mnemonic;
                    bool tail_ok = (after_o + 1 == plist_len) ||
                                   (after_o + 2 == plist_len && (strcmp(plist[after_o + 1].ph->mnemonic, "@") == 0 || strcmp(plist[after_o + 1].ph->mnemonic, "@n") == 0)) ||
                                   (after_o + 3 == plist_len && strcmp(plist[after_o + 1].ph->mnemonic, "@") == 0 && strcmp(plist[after_o + 2].ph->mnemonic, "n") == 0);
                    if (tail_ok) {
                        /* -stroph* (s t r o: f) */
                        if (strcmp(c_after, "f") == 0 && vi >= 3 &&
                            strcmp(plist[vi - 1].ph->mnemonic, "r") == 0 &&
                            strcmp(plist[vi - 2].ph->mnemonic, "t") == 0 &&
                            (strcmp(plist[vi - 3].ph->mnemonic, "s") == 0 || strcmp(plist[vi - 3].ph->mnemonic, "S") == 0)) {
                            foreign_stress_v = v;
                            break;
                        }
                        /* -skop* (s k o: p) */
                        if (strcmp(c_after, "p") == 0 && vi >= 2 &&
                            strcmp(plist[vi - 1].ph->mnemonic, "k") == 0 &&
                            strcmp(plist[vi - 2].ph->mnemonic, "s") == 0) {
                            foreign_stress_v = v;
                            break;
                        }
                        /* -soph* (z o: f) */
                        if (strcmp(c_after, "f") == 0 && vi >= 1 &&
                            strcmp(plist[vi - 1].ph->mnemonic, "z") == 0) {
                            foreign_stress_v = v;
                            break;
                        }
                        /* -log(e/en) (l o: g / l o: k) & -nom(e/en) (n o: m) */
                        if (((strcmp(c_after, "g") == 0 || strcmp(c_after, "k") == 0) && vi >= 1 && strcmp(plist[vi - 1].ph->mnemonic, "l") == 0) ||
                            (strcmp(c_after, "m") == 0 && vi >= 1 && strcmp(plist[vi - 1].ph->mnemonic, "n") == 0)) {
                            foreign_stress_v = v;
                            break;
                        }
                        /* -oren plural (o: r @ n, e.g. Professoren, Doktoren, Autoren, Motoren) */
                        if (strcmp(c_after, "r") == 0 && after_o + 1 < plist_len &&
                            (strcmp(plist[after_o + 1].ph->mnemonic, "@n") == 0 ||
                             (after_o + 2 == plist_len && strcmp(plist[after_o + 1].ph->mnemonic, "@") == 0 &&
                              strcmp(plist[after_o + 2].ph->mnemonic, "n") == 0) ||
                             (after_o + 3 == plist_len && strcmp(plist[after_o + 1].ph->mnemonic, "@") == 0 &&
                              strcmp(plist[after_o + 2].ph->mnemonic, "n") == 0))) {
                            foreign_stress_v = v;
                            break;
                        }
                    }
                }
            }
            /* -age / -agen (Plantage, Etage, Garage, Reportage, Blamage): A: Z @ / a: Z @ */
            if (v == vowel_count - 2 &&
                (strcmp(vm, "A:") == 0 || strcmp(vm, "a:") == 0 ||
                 ((strcmp(vm, "A") == 0 || strcmp(vm, "a") == 0) && vi + 1 < plist_len && strcmp(plist[vi + 1].ph->mnemonic, ":") == 0))) {
                size_t after_a = (strcmp(vm, "A") == 0 || strcmp(vm, "a") == 0) ? vi + 2 : vi + 1;
                if (after_a + 1 < plist_len && strcmp(plist[after_a].ph->mnemonic, "Z") == 0 &&
                    (strcmp(plist[after_a + 1].ph->mnemonic, "@") == 0 || strcmp(plist[after_a + 1].ph->mnemonic, "@n") == 0)) {
                    foreign_stress_v = v;
                    break;
                }
            }
            /* -ist / -isten / -istin / -istinnen (Prokuristen, Polizisten, Optimist, Sozialist, exclude be-/ge-ist verbs like begeistert) */
            if (!has_compound_boundary && v >= vowel_count - 3 && strcmp(vm, "I") == 0 && vi + 2 < plist_len &&
                strcmp(plist[vi + 1].ph->mnemonic, "s") == 0 &&
                strcmp(plist[vi + 2].ph->mnemonic, "t") == 0 &&
                vowel_stress[1] != STRESS_IS_UNSTRESSED) {
                bool tail_ist = (vi + 3 == plist_len) ||
                                (vi + 4 == plist_len && (strcmp(plist[vi + 3].ph->mnemonic, "@n") == 0 || strcmp(plist[vi + 3].ph->mnemonic, "I") == 0)) ||
                                (vi + 5 == plist_len && strcmp(plist[vi + 3].ph->mnemonic, "@") == 0 && strcmp(plist[vi + 4].ph->mnemonic, "n") == 0) ||
                                (vi + 5 == plist_len && strcmp(plist[vi + 3].ph->mnemonic, "I") == 0 && strcmp(plist[vi + 4].ph->mnemonic, "n") == 0);
                if (tail_ist) {
                    foreign_stress_v = v;
                    break;
                }
            }
            /* -ie / -ien at word end in >=3-syllable non-compound nouns (Energie, Harmonie, Theorie, Fantasie, Melodie, Philosophie) */
            if (!has_compound_boundary && v == vowel_count - 1 &&
                (strcmp(vm, "i:") == 0 || (strcmp(vm, "i") == 0 && vi + 1 < plist_len && strcmp(plist[vi + 1].ph->mnemonic, ":") == 0))) {
                size_t after_i = (strcmp(vm, "i") == 0) ? vi + 2 : vi + 1;
                if (after_i == plist_len || (after_i + 1 == plist_len && strcmp(plist[after_i].ph->mnemonic, "n") == 0)) {
                    foreign_stress_v = v;
                    break;
                }
            }
        }
        if (foreign_stress_v > 0) {
            if (separable_prefix_locked && is_ieren_match) {
                vowel_stress[foreign_stress_v] = STRESS_IS_SECONDARY;
            } else {
                for (int v = 1; v < vowel_count; v++) {
                    if (vowel_stress[v] >= STRESS_IS_PRIMARY) {
                        vowel_stress[v] = STRESS_IS_SECONDARY;
                    }
                }
                vowel_stress[foreign_stress_v] = STRESS_IS_PRIMARY;
                max_stress = STRESS_IS_PRIMARY;
            }
        }
    }

    /* Fix Arbeit* root stem initial stress (arb'aIt* -> 'arbaIt*, including ver-arbeit*, be-arbeit*, er-arbeit*) */
    for (int av = 1; av + 1 < vowel_count; av++) {
        size_t ai = vowel_indices[av];
        if (ai + 4 < plist_len &&
            strcmp(plist[ai].ph->mnemonic, "a") == 0 &&
            (strcmp(plist[ai + 1].ph->mnemonic, "r") == 0 || strcmp(plist[ai + 1].ph->mnemonic, "6") == 0) &&
            strcmp(plist[ai + 2].ph->mnemonic, "b") == 0 &&
            strcmp(plist[ai + 3].ph->mnemonic, "aI") == 0 &&
            strcmp(plist[ai + 4].ph->mnemonic, "t") == 0 &&
            (vowel_stress[av + 1] >= STRESS_IS_PRIMARY || vowel_stress[av] >= STRESS_IS_PRIMARY)) {
            vowel_stress[av] = STRESS_IS_PRIMARY;
            vowel_stress[av + 1] = STRESS_IS_UNSTRESSED;
            max_stress = STRESS_IS_PRIMARY;
            break;
        }
    }

    int stress = (max_stress < STRESS_IS_PRIMARY) ? STRESS_IS_PRIMARY : STRESS_IS_SECONDARY;

    for (int v = 1; v < vowel_count; v++) {
        if (vowel_stress[v] < STRESS_IS_DIMINISHED) {
            if ((vowel_stress[v - 1] <= STRESS_IS_UNSTRESSED) &&
                ((vowel_stress[v + 1] <= STRESS_IS_UNSTRESSED) ||
                 (stress == STRESS_IS_PRIMARY && vowel_stress[v + 1] <= STRESS_IS_SECONDARY))) {

                vowel_stress[v] = stress;
                stress = STRESS_IS_SECONDARY;
            }
        }
    }

    /* Guarantee at least one primary stress if the word only has secondary + unstressed vowels,
     * and guarantee at most one primary stress per word (demoting extra primaries to secondary). */
    bool any_primary = false;
    for (int v = 1; v < vowel_count; v++) {
        if (vowel_stress[v] >= STRESS_IS_PRIMARY) {
            if (!any_primary) {
                any_primary = true;
            } else {
                vowel_stress[v] = STRESS_IS_SECONDARY;
            }
        }
    }
    if (!any_primary) {
        for (int v = 1; v < vowel_count; v++) {
            const char* vm = plist[vowel_indices[v]].ph->mnemonic;
            if (vowel_stress[v] == STRESS_IS_SECONDARY &&
                strcmp(vm, "@") != 0 && strcmp(vm, "@-") != 0) {
                vowel_stress[v] = STRESS_IS_PRIMARY;
                any_primary = true;
                break;
            }
        }
    }
    if (!any_primary) {
        for (int v = 1; v < vowel_count; v++) {
            const char* vm = plist[vowel_indices[v]].ph->mnemonic;
            if (strcmp(vm, "@") != 0 && strcmp(vm, "@-") != 0) {
                vowel_stress[v] = STRESS_IS_PRIMARY;
                break;
            }
        }
    }

    for (int v = 1; v < vowel_count; v++) {
        int v_stress = vowel_stress[v];
        if (v_stress <= STRESS_IS_UNSTRESSED) {
            if (v == 1 || v == vowel_count - 1) {
                v_stress = STRESS_IS_UNSTRESSED;
            } else if (v == vowel_count - 2 && vowel_stress[vowel_count - 1] <= STRESS_IS_UNSTRESSED) {
                v_stress = STRESS_IS_UNSTRESSED;
            } else {
                v_stress = STRESS_IS_DIMINISHED;
            }
            vowel_stress[v] = v_stress;
        }

        size_t plist_idx = vowel_indices[v];
        if (v_stress == STRESS_IS_PRIMARY) {
            plist[plist_idx].stresslevel = STRESS_PRIMARY;
        } else if (v_stress == STRESS_IS_SECONDARY) {
            plist[plist_idx].stresslevel = STRESS_SECONDARY;
        } else if (v_stress == STRESS_IS_UNSTRESSED) {
            plist[plist_idx].stresslevel = STRESS_UNSTRESSED;
        } else if (v_stress == STRESS_IS_DIMINISHED) {
            plist[plist_idx].stresslevel = STRESS_DIMINISHED;
        }
    }
}

#define MAX_STRESS_PHONEMES 64

mg2p_err_t mg2p_stress_apply(
    const mg2p_phoneme_table_t* phoneme_table,
    char* phoneme_str,
    size_t buf_size
) {
    if (!phoneme_table || !phoneme_str || buf_size == 0) {
        return MG2P_ERR_INVALID_ARG;
    }
    if (phoneme_str[0] == '\0') {
        return MG2P_OK;
    }

    mg2p_phlist_entry_t plist[MAX_STRESS_PHONEMES];
    size_t plist_len = 0;
    size_t pos = 0;
    size_t str_len = strlen(phoneme_str);
    bool is_first_phoneme = true;
    uint8_t pending_stress = 0;

    while (pos < str_len && plist_len < MAX_STRESS_PHONEMES) {
        char mnemonic[8] = {0};
        size_t mnem_len = 0;
        uint8_t stress_level = pending_stress;

        while (pos < str_len && phoneme_str[pos] == ' ') {
            pos++;
        }
        if (pos >= str_len) {
            break;
        }

        if (phoneme_str[pos] == '\'') {
            if (pos + 1 < str_len && phoneme_str[pos + 1] == '\'') {
                stress_level = STRESS_SECONDARY;
                pos += 2;
            } else {
                stress_level = STRESS_PRIMARY;
                pos++;
            }
        } else if (phoneme_str[pos] == ',') {
            stress_level = STRESS_SECONDARY;
            pos++;
        } else if (phoneme_str[pos] == '%') {
            stress_level = STRESS_UNSTRESSED;
            pos++;
        } else if (phoneme_str[pos] == '=') {
            /* Penultimate stress marker ('='): stress the preceding vowel syllable,
             * and keep the immediately following suffix vowel unstressed. */
            bool has_earlier_primary = false;
            for (size_t k = 0; k < plist_len; k++) {
                if (plist[k].ph->type == MG2P_PHONEME_VOWEL &&
                    plist[k].stresslevel >= STRESS_PRIMARY) {
                    has_earlier_primary = true;
                    break;
                }
            }
            for (int k = (int)plist_len - 1; k >= 0; k--) {
                if (plist[k].ph->type == MG2P_PHONEME_VOWEL &&
                    !(plist[k].ph->flags & MG2P_PHONEME_FLAG_UNSTRESSED) &&
                    strcmp(plist[k].ph->mnemonic, "@") != 0 &&
                    strcmp(plist[k].ph->mnemonic, "@-") != 0 &&
                    strcmp(plist[k].ph->mnemonic, "6") != 0) {
                    if (!has_earlier_primary) {
                        plist[k].stresslevel = STRESS_PRIMARY;
                    } else if (plist[k].stresslevel < STRESS_SECONDARY) {
                        plist[k].stresslevel = STRESS_SECONDARY;
                    }
                    break;
                }
            }
            stress_level = STRESS_UNSTRESSED;
            pos++;
        }
        pending_stress = stress_level;

        while (pos < str_len && phoneme_str[pos] != ' ' && mnem_len < sizeof(mnemonic) - 1) {
            mnemonic[mnem_len++] = phoneme_str[pos++];
        }
        if (mnem_len == 0) {
            continue;
        }

        mnemonic[mnem_len] = '\0';

        const mg2p_phoneme_t* ph = mg2p_phoneme_lookup(phoneme_table, mnemonic);
        bool add_trailing_colon = false;
        if (!ph && mnem_len == 2 && mnemonic[1] == ':') {
            /* Split e.g. stripped "o:" (from "=o:") or "e:" into base vowel + ":" */
            char base_v[2] = {mnemonic[0], '\0'};
            ph = mg2p_phoneme_lookup(phoneme_table, base_v);
            if (ph) {
                add_trailing_colon = true;
            }
        }
        if (!ph) {
            continue;
        }

        /* Handle eSpeak E2 -> unstressed '@' and i2 -> unstressed 'I' */
        if (strcmp(mnemonic, "2") == 0 && plist_len > 0) {
            const char* prev_m = plist[plist_len - 1].ph->mnemonic;
            if (strcmp(prev_m, "E") == 0 && plist[plist_len - 1].stresslevel < STRESS_PRIMARY) {
                const mg2p_phoneme_t* schwa_ph = mg2p_phoneme_lookup(phoneme_table, "@");
                if (schwa_ph) {
                    plist[plist_len - 1].ph = schwa_ph;
                    plist[plist_len - 1].stresslevel = STRESS_UNSTRESSED;
                    continue;
                }
            } else if (strcmp(prev_m, "i") == 0 && plist[plist_len - 1].stresslevel < STRESS_PRIMARY) {
                const mg2p_phoneme_t* short_i = mg2p_phoneme_lookup(phoneme_table, "I");
                if (short_i) {
                    plist[plist_len - 1].ph = short_i;
                    plist[plist_len - 1].stresslevel = STRESS_UNSTRESSED;
                    continue;
                }
            }
        }

        mg2p_phlist_entry_t* entry = &plist[plist_len++];
        entry->ph = ph;
        if (ph->type == MG2P_PHONEME_VOWEL) {
            bool is_schwa = (ph->flags & MG2P_PHONEME_FLAG_UNSTRESSED) ||
                            strcmp(ph->mnemonic, "@") == 0 ||
                            strcmp(ph->mnemonic, "@-") == 0;
            if (is_schwa && (stress_level == STRESS_PRIMARY || stress_level == STRESS_SECONDARY)) {
                /* Never attach lexical stress to German schwa (e.g. ab-ge-baumt);
                 * keep schwa unstressed and carry pending stress to the next full stem vowel. */
                entry->stresslevel = STRESS_UNSTRESSED;
            } else {
                entry->stresslevel = stress_level;
                pending_stress = 0;
            }
        } else {
            /* Carry pending stress across onset consonants/glottal stops onto the syllable nucleus vowel */
            entry->stresslevel = 0;
        }
        entry->synthflags = (ph->type == MG2P_PHONEME_VOWEL) ? SFLAG_SYLLABLE : 0;
        entry->newword = is_first_phoneme ? PHLIST_START_OF_WORD : 0;
        is_first_phoneme = false;

        if (add_trailing_colon && plist_len < MAX_STRESS_PHONEMES) {
            const mg2p_phoneme_t* colon_ph = mg2p_phoneme_lookup(phoneme_table, ":");
            if (colon_ph) {
                mg2p_phlist_entry_t* c_entry = &plist[plist_len++];
                c_entry->ph = colon_ph;
                c_entry->stresslevel = 0;
                c_entry->synthflags = 0;
                c_entry->newword = 0;
            }
        }
    }

    if (plist_len == 0) {
        return MG2P_OK;
    }

    mg2p_assign_word_stress(plist, plist_len);

    /* Format back to phoneme_str */
    size_t out_pos = 0;
    for (size_t i = 0; i < plist_len; i++) {
        const mg2p_phoneme_t* ph = plist[i].ph;
        if (!ph) {
            continue;
        }

        if (plist[i].stresslevel >= STRESS_PRIMARY) {
            if (out_pos < buf_size - 1) {
                phoneme_str[out_pos++] = '\'';
            }
        } else if (plist[i].stresslevel == STRESS_SECONDARY) {
            if (out_pos < buf_size - 2) {
                phoneme_str[out_pos++] = '\'';
                phoneme_str[out_pos++] = '\'';
            }
        }

        size_t mlen = strlen(ph->mnemonic);
        if (out_pos + mlen >= buf_size) {
            phoneme_str[0] = '\0';
            return MG2P_ERR_BUFFER_TOO_SMALL;
        }
        memcpy(phoneme_str + out_pos, ph->mnemonic, mlen);
        out_pos += mlen;

        if (i < plist_len - 1 && out_pos < buf_size - 1) {
            phoneme_str[out_pos++] = ' ';
        }
    }
    phoneme_str[out_pos] = '\0';

    return MG2P_OK;
}
