/**
 * @file mg2p_normalize.c
 * @brief Stage 1: Text Normalization Engine implementation
 *
 * Language-independent normalization pipeline:
 * - Locale dispatch via mg2p_normalize_get_ops()
 * - Abbreviation expansion
 * - Number-to-words expansion
 * - Currency/symbol expansion
 * - Punctuation isolation and UTF-8 sanitization
 */

#include "mg2p_normalize.h"
#include "mg2p_internal.h"
#include "mg2p_locale.h"
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <stdbool.h>

const mg2p_normalize_ops_t* mg2p_normalize_get_ops(const char *locale) {
    if (!locale) return NULL;
    const mg2p_locale_desc_t* desc = mg2p_locale_find(locale);
    if (desc && desc->normalize_ops) {
        return desc->normalize_ops;
    }
    /* Short-code convenience lookup for direct mg2p_normalize_get_ops callers */
    if (strcmp(locale, "de") == 0) {
        desc = mg2p_locale_find("de-DE");
        return desc ? desc->normalize_ops : NULL;
    }
    if (strcmp(locale, "en") == 0) {
        desc = mg2p_locale_find("en-US");
        return desc ? desc->normalize_ops : NULL;
    }
    if (strcmp(locale, "es") == 0) {
        desc = mg2p_locale_find("es-ES");
        return desc ? desc->normalize_ops : NULL;
    }
    return NULL;
}

static bool is_word_punct(char c) {
    return (c == '.' || c == ',' || c == '!' || c == '?' ||
            c == ':' || c == ';' || c == '"' || c == '\'' ||
            c == '(' || c == ')' || c == '[' || c == ']' ||
            c == '{' || c == '}');
}

mg2p_err_t mg2p_normalize_text(const char *locale,
                                   const char *input,
                                   char *output,
                                   size_t out_size) {
    if (!input || !output || out_size == 0) return MG2P_ERR_INVALID_ARG;
    output[0] = '\0';

    const mg2p_locale_desc_t *desc = mg2p_locale_find(locale);
    const mg2p_normalize_ops_t *ops = mg2p_normalize_get_ops(locale);
    bool preserve_diacritics = desc ? desc->preserve_diacritics : false;

    if (!ops) {
        strlcpy(output, input, out_size);
        return MG2P_OK;
    }

    const char *p = input;
    size_t out_pos = 0;

    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') {
            p++;
        }
        if (!*p) break;

        /* 1. Check for locale-specific symbol expansions */
        if (ops->expand_symbol) {
            char sym_buf[64];
            size_t consumed = 0;
            if (ops->expand_symbol(p, sym_buf, sizeof(sym_buf), &consumed) == MG2P_OK && consumed > 0) {
                if (out_pos > 0 && output[out_pos - 1] != ' ') {
                    if (out_pos + 1 >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
                    output[out_pos++] = ' ';
                }
                size_t rlen = strlen(sym_buf);
                if (out_pos + rlen >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
                memcpy(output + out_pos, sym_buf, rlen);
                out_pos += rlen;
                p += consumed;
                continue;
            }
        }

        /* 2. Check for multi-word or single-word abbreviations */
        bool matched_abbrev = false;
        if (ops->abbrevs && ops->num_abbrevs > 0) {
            for (size_t a = 0; a < ops->num_abbrevs; a++) {
                size_t alen = strlen(ops->abbrevs[a].abbrev);
                bool match = false;
                if (ops->abbrevs[a].case_sensitive) {
                    match = (strncmp(p, ops->abbrevs[a].abbrev, alen) == 0);
                } else {
                    match = (mg2p_strncasecmp(p, ops->abbrevs[a].abbrev, alen) == 0);
                }

                if (match) {
                    char next = p[alen];
                    if (next == '\0' || next == ' ' || next == '\t' || next == '\n' || next == '\r' || is_word_punct(next)) {
                        if (out_pos > 0 && output[out_pos - 1] != ' ') {
                            if (out_pos + 1 >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
                            output[out_pos++] = ' ';
                        }
                        size_t explen = strlen(ops->abbrevs[a].expansion);
                        if (out_pos + explen >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;
                        memcpy(output + out_pos, ops->abbrevs[a].expansion, explen);
                        out_pos += explen;
                        p += alen;
                        matched_abbrev = true;
                        break;
                    }
                }
            }
        }
        if (matched_abbrev) continue;

        /* 3. Check for integer numbers */
        if (isdigit((unsigned char)*p) && ops->number_to_words) {
            int64_t val = 0;
            bool overflow = false;
            const char *num_start = p;
            while (isdigit((unsigned char)*p)) {
                int digit = *p - '0';
                if (val > (INT64_MAX - digit) / 10) {
                    overflow = true;
                } else {
                    val = val * 10 + digit;
                }
                p++;
            }

            char num_words[128];
            if (!overflow && ops->number_to_words(val, num_words, sizeof(num_words)) == MG2P_OK) {
                if (out_pos > 0 && output[out_pos - 1] != ' ') {
                    if (out_pos + 1 >= out_size) { output[out_pos] = '\0'; return MG2P_ERR_BUFFER_TOO_SMALL; }
                    output[out_pos++] = ' ';
                }
                size_t wlen = strlen(num_words);
                if (out_pos + wlen >= out_size) { output[out_pos] = '\0'; return MG2P_ERR_BUFFER_TOO_SMALL; }
                memcpy(output + out_pos, num_words, wlen);
                out_pos += wlen;
                continue;
            } else {
                p = num_start;
            }
        }

        /* 4. Normal word token - isolate word from surrounding quotes/brackets/inverted punct */
        if (out_pos > 0 && output[out_pos - 1] != ' ') {
            if (out_pos + 1 >= out_size) { output[out_pos] = '\0'; return MG2P_ERR_BUFFER_TOO_SMALL; }
            output[out_pos++] = ' ';
        }

        while (*p && (*p == '"' || *p == '\'' || *p == '(' || *p == '[' || *p == '{' ||
                      (unsigned char)*p == 0xC2 || (unsigned char)*p == 0xE2)) {
            if ((unsigned char)p[0] == 0xC2 && p[1] != '\0' &&
                ((unsigned char)p[1] == 0xAB || (unsigned char)p[1] == 0xBB ||
                 (unsigned char)p[1] == 0xA1 || (unsigned char)p[1] == 0xBF)) {
                p += 2; /* «, », ¡, ¿ */
            } else if ((unsigned char)p[0] == 0xE2 && (unsigned char)p[1] == 0x80 && p[2] != '\0') {
                p += 3; /* „, “, ” */
            } else if (*p == '"' || *p == '\'' || *p == '(' || *p == '[' || *p == '{') {
                p++;
            } else {
                break;
            }
        }

        const char *w_start = p;
        while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r') {
            p++;
        }
        const char *w_end = p;

        while (w_end > w_start) {
            if (is_word_punct(*(w_end - 1))) {
                w_end--;
            } else if (w_end - w_start >= 3 &&
                       (unsigned char)*(w_end - 3) == 0xE2 &&
                       (unsigned char)*(w_end - 2) == 0x80 &&
                       ((unsigned char)*(w_end - 1) >= 0x98 && (unsigned char)*(w_end - 1) <= 0x9F)) {
                w_end -= 3;
            } else if (w_end - w_start >= 2 &&
                       (unsigned char)*(w_end - 2) == 0xC2 &&
                       ((unsigned char)*(w_end - 1) == 0xAB || (unsigned char)*(w_end - 1) == 0xBB)) {
                w_end -= 2;
            } else {
                break;
            }
        }

        /* Copy word token; preserve all phonemic diacritics for Romance/Turkic locales */
        const char *wp = w_start;
        while (wp < w_end) {
            if (out_pos + 4 >= out_size) return MG2P_ERR_BUFFER_TOO_SMALL;

            if (wp + 3 <= w_end && (unsigned char)wp[0] == 0xE2 && (unsigned char)wp[1] == 0x80 &&
                ((unsigned char)wp[2] == 0x98 || (unsigned char)wp[2] == 0x99 ||
                 (unsigned char)wp[2] == 0x9A || (unsigned char)wp[2] == 0x9B)) {
                output[out_pos++] = '\'';
                wp += 3;
            } else if (!preserve_diacritics && wp + 2 <= w_end && (unsigned char)wp[0] == 0xC3) {
                unsigned char c2 = (unsigned char)wp[1];
                if (c2 == 0xA4 || c2 == 0xB6 || c2 == 0xBC || c2 == 0x9F ||
                    c2 == 0x84 || c2 == 0x96 || c2 == 0x9C) {
                    output[out_pos++] = *wp++;
                    output[out_pos++] = *wp++;
                } else if (c2 == 0xA8 || c2 == 0xA9 || c2 == 0xAA || c2 == 0xAB) {
                    output[out_pos++] = 'e';
                    wp += 2;
                } else if (c2 == 0x88 || c2 == 0x89 || c2 == 0x8A || c2 == 0x8B) {
                    output[out_pos++] = 'E';
                    wp += 2;
                } else if (c2 == 0xA0 || c2 == 0xA1 || c2 == 0xA2 || c2 == 0xA3) {
                    output[out_pos++] = 'a';
                    wp += 2;
                } else if (c2 == 0x80 || c2 == 0x81 || c2 == 0x82 || c2 == 0x83) {
                    output[out_pos++] = 'A';
                    wp += 2;
                } else if (c2 == 0xB2 || c2 == 0xB3 || c2 == 0xB4 || c2 == 0xB5) {
                    output[out_pos++] = 'o';
                    wp += 2;
                } else if (c2 == 0x92 || c2 == 0x93 || c2 == 0x94 || c2 == 0x95) {
                    output[out_pos++] = 'O';
                    wp += 2;
                } else if (c2 == 0xB9 || c2 == 0xBA || c2 == 0xBB) {
                    output[out_pos++] = 'u';
                    wp += 2;
                } else if (c2 == 0x99 || c2 == 0x9A || c2 == 0x9B) {
                    output[out_pos++] = 'U';
                    wp += 2;
                } else if (c2 == 0xAC || c2 == 0xAD || c2 == 0xAE || c2 == 0xAF) {
                    output[out_pos++] = 'i';
                    wp += 2;
                } else if (c2 == 0x8C || c2 == 0x8D || c2 == 0x8E || c2 == 0x8F) {
                    output[out_pos++] = 'I';
                    wp += 2;
                } else if (c2 == 0xA7) {
                    output[out_pos++] = 'c';
                    wp += 2;
                } else if (c2 == 0x87) {
                    output[out_pos++] = 'C';
                    wp += 2;
                } else {
                    output[out_pos++] = *wp++;
                    output[out_pos++] = *wp++;
                }
            } else {
                output[out_pos++] = *wp++;
            }
        }
    }

    output[out_pos] = '\0';
    return MG2P_OK;
}
