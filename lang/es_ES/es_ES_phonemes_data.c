/* Static Flash ROM phoneme inventory for Castilian Spanish (es-ES) */
#include "mg2p_internal.h"

const mg2p_phoneme_t MG2P_PHONEMES_ES_ES[44] = {
    {"\x01", 1,  MG2P_PHONEME_INVALID,    NULL, 0, 0, NULL},
    {"%",    2,  MG2P_PHONEME_STRESS,     NULL, 1, 0, NULL},
    {",",    4,  MG2P_PHONEME_STRESS,     NULL, 5, 0, NULL},
    {"'",    6,  MG2P_PHONEME_STRESS,     NULL, 4, 0, NULL},
    {"=",    8,  MG2P_PHONEME_STRESS,     NULL, 4, 0, NULL},
    {"_",    10, MG2P_PHONEME_PAUSE,      NULL, 0, 0, NULL},
    {":",    12, MG2P_PHONEME_INVALID,    NULL, 0, 0, NULL},
    /* 5 pure Spanish vowels + 2 glides */
    {"a",    20, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"e",    21, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"i",    22, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"o",    23, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"u",    24, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL},
    {"j",    25, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL},
    {"w",    26, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL},
    /* Plosives & voiced approximant allophones [β, ð, ɣ] */
    {"p",    30, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL},
    {"b",    31, MG2P_PHONEME_VSTOP,      NULL, 0, 0, NULL},
    {"B",    32, MG2P_PHONEME_VFRICATIVE, NULL, 0, 0, NULL}, /* β */
    {"t",    33, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL},
    {"d",    34, MG2P_PHONEME_VSTOP,      NULL, 0, 0, NULL},
    {"D",    35, MG2P_PHONEME_VFRICATIVE, NULL, 0, 0, NULL}, /* ð */
    {"k",    36, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL},
    {"g",    37, MG2P_PHONEME_VSTOP,      NULL, 0, 0, NULL},
    {"G",    38, MG2P_PHONEME_VFRICATIVE, NULL, 0, 0, NULL}, /* ɣ */
    /* Affricates */
    {"tS",   39, MG2P_PHONEME_AFFRICATE,  NULL, 0, 0, NULL}, /* tʃ */
    {"dZ",   40, MG2P_PHONEME_AFFRICATE,  NULL, 0, 0, NULL}, /* dʒ (loanwords) */
    /* Fricatives */
    {"f",    41, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL},
    {"T",    42, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL}, /* θ (Castilian c/z) */
    {"s",    43, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL},
    {"z",    44, MG2P_PHONEME_VFRICATIVE, NULL, 0, 0, NULL}, /* z (voiced /s/ before voiced C) */
    {"x",    45, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL}, /* x (j / g+e,i) */
    {"S",    46, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL}, /* ʃ (loanwords) */
    {"jj",   47, MG2P_PHONEME_VFRICATIVE, NULL, 0, 0, NULL}, /* ʝ (y / ll yeísmo) */
    /* Nasals */
    {"m",    50, MG2P_PHONEME_NASAL,      NULL, 0, 0, NULL},
    {"M",    51, MG2P_PHONEME_NASAL,      NULL, 0, 0, NULL}, /* ɱ (before f) */
    {"n",    52, MG2P_PHONEME_NASAL,      NULL, 0, 0, NULL},
    {"J",    53, MG2P_PHONEME_NASAL,      NULL, 0, 0, NULL}, /* ɲ (ñ) */
    {"N",    54, MG2P_PHONEME_NASAL,      NULL, 0, 0, NULL}, /* ŋ (before k,g,x) */
    /* Liquids & Rhotics */
    {"l",    55, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL},
    {"L",    56, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL}, /* ʎ (ll) */
    {"r",    57, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL}, /* ɾ (tap) */
    {"rr",   58, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL}, /* r (trill) */
    /* Auxiliary */
    {"h",    59, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL},
    {"v",    60, MG2P_PHONEME_VFRICATIVE, NULL, 0, 0, NULL},
    {"ks",   61, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL},
};

const size_t MG2P_NUM_PHONEMES_ES_ES = 44;
