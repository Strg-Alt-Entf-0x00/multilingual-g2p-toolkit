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

static int count_stem_vowels_pre(const unsigned char* word, size_t word_len, int pre_ptr) {
    if (pre_ptr < 0) return 0;
    if ((size_t)pre_ptr >= word_len) pre_ptr = (int)word_len - 1;
    int stem_start = pre_ptr;
    while (stem_start >= 0 && word[stem_start] != ' ' && word[stem_start] != '-') {
        stem_start--;
    }
    stem_start++;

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
                        if (strstr(rule->phonemes, "_^_") != NULL && text_len != strlen(rule->match_str)) {
                            continue;
                        }
                        size_t mlen = strlen(rule->match_str);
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
            if (strstr(rule->phonemes, "_^_") != NULL && text_len != strlen(rule->match_str)) {
                continue;
            }
            size_t mlen = strlen(rule->match_str);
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
            if (strstr(best_rule->phonemes, "_^_") != NULL) {
                ESP_LOGE("RULES", "Language-switch rule is unsupported in this build");
                phonemes_out[0] = '\0';
                return MG2P_ERR_NOT_SUPPORTED;
            }
            size_t ph_len = strlen(best_rule->phonemes);
            if (ph_len >= out_size - out_idx) {
                ESP_LOGE("RULES", "Output buffer too small while applying rule '%s'",
                         best_rule->match_str);
                phonemes_out[0] = '\0';
                return MG2P_ERR_BUFFER_TOO_SMALL;
            }
            memcpy(phonemes_out + out_idx, best_rule->phonemes, ph_len + 1);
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
