/**
 * @file mg2p_normalize.h
 * @brief Stage 1: Text Normalization Engine for Multilingual G2P
 *
 * Language-independent normalization framework. Language-specific abbreviation
 * tables, number-to-words converters, and currency/unit expansions are owned
 * by each locale directory under lang/<locale>/.
 */

#ifndef MG2P_NORMALIZE_H
#define MG2P_NORMALIZE_H

#include "mg2p.h"
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Abbreviation entry mapping short text to expansion.
 */
typedef struct {
    const char *abbrev;
    const char *expansion;
    bool case_sensitive;
} mg2p_abbrev_entry_t;

/**
 * @brief Locale-specific normalization operations interface.
 */
typedef struct {
    const char *locale;
    const mg2p_abbrev_entry_t *abbrevs;
    size_t num_abbrevs;
    mg2p_err_t (*number_to_words)(int64_t number, char *output, size_t out_size);
    mg2p_err_t (*expand_symbol)(const char *sym, char *output, size_t out_size, size_t *bytes_consumed);
} mg2p_normalize_ops_t;

/**
 * @brief Get normalization operations for a given BCP 47 locale.
 *
 * @param locale Exact BCP 47 locale (e.g. "de-DE", "en-US")
 * @return Operations pointer or NULL if locale does not have custom normalization
 */
const mg2p_normalize_ops_t* mg2p_normalize_get_ops(const char *locale);

/**
 * @brief Normalize text for speech synthesis (Stage 1).
 *
 * @param locale Target locale (e.g. "de-DE", "en-US")
 * @param input Raw UTF-8 input text
 * @param output Destination buffer for normalized text
 * @param out_size Size of destination buffer
 * @return MG2P_OK on success, error code otherwise
 */
mg2p_err_t mg2p_normalize_text(const char *locale,
                                   const char *input,
                                   char *output,
                                   size_t out_size);

/**
 * @brief Convert cardinal integer (0 to 999,999) to German words.
 */
mg2p_err_t mg2p_number_to_german_words(int64_t number,
                                           char *output,
                                           size_t out_size);

/**
 * @brief Convert cardinal integer (0 to 999,999) to English words.
 */
mg2p_err_t mg2p_number_to_english_words(int64_t number,
                                            char *output,
                                            size_t out_size);

#ifdef __cplusplus
}
#endif

#endif /* MG2P_NORMALIZE_H */
