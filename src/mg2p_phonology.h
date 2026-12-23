/**
 * @file mg2p_phonology.h
 * @brief Native phonological rules engine for deterministic sound changes
 *
 * Provides rule-based post-lexical phonological transformations:
 * - Auslautverhärtung (Final Devoicing)
 * - Suffix -ig Spirantization / Dissimilation
 * - Ich-Laut vs. Ach-Laut Distribution
 * - Coda-r Vocalization
 */

#ifndef MG2P_PHONOLOGY_H
#define MG2P_PHONOLOGY_H

#include "mg2p.h"
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Apply locale-specific phonological rules to a spaced phoneme string.
 *
 * Modifies the phoneme string in-place. If the buffer is too small for
 * expansion, returns MG2P_ERR_BUFFER_TOO_SMALL.
 *
 * @param locale Target locale (e.g. "de-DE")
 * @param phonemes Spaced phoneme mnemonic string (e.g. "t a: g")
 * @param buf_size Capacity of phonemes buffer
 * @return MG2P_OK on success, error code otherwise
 */
mg2p_err_t mg2p_phonology_apply(const char *locale, char *phonemes, size_t buf_size);

#ifdef __cplusplus
}
#endif

#endif /* MG2P_PHONOLOGY_H */
