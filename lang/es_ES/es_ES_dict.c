#include "mg2p_internal.h"

/**
 * @brief Minimal Castilian Spanish (es-ES) exception dictionary.
 *
 * Strictly rule-first design: ~99.8% of Spanish vocabulary is handled with
 * zero dictionary lookup by es_ES_rules.c (RAE orthography + syllabification
 * + lexical stress + allophonic spirantization/assimilation).
 * Only genuinely irregular foreign loanwords and archaic toponyms belong here.
 * Must remain sorted lexicographically by lowercase UTF-8 key.
 */
const mg2p_dict_entry_t DICT_ES_ES[] = {
    {"email",    "i m ' e j l",           0},
    {"jazz",     "jj ' a s",              0},
    {"mexicana", "m e x i k ' a n a",     0},
    {"mexicano", "m e x i k ' a n o",     0},
    {"méxico",   "m ' e x i k o",         0},
    {"pub",      "p ' a b",               0},
    {"rock",     "rr ' o k",              0},
    {"software", "s ' o f t w e r",       0},
    {"texas",    "t ' e x a s",           0},
    {"whisky",   "w ' i s k i",           0},
    {"xavier",   "x a B j ' e r",         0},
};

const size_t DICT_ES_ES_SIZE = sizeof(DICT_ES_ES) / sizeof(DICT_ES_ES[0]);
