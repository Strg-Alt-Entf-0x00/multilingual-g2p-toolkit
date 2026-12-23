/* Static Flash ROM phoneme inventory for General American English (en-US) */
#include "mg2p_internal.h"

const mg2p_phoneme_t MG2P_PHONEMES_EN_US[59] = {
    {"\x01", 1,  MG2P_PHONEME_INVALID,    NULL, 0, 0, NULL},
    {"%",    2,  MG2P_PHONEME_STRESS,     NULL, 1, 0, NULL},
    {",",    4,  MG2P_PHONEME_STRESS,     NULL, 5, 0, NULL},
    {"'",    6,  MG2P_PHONEME_STRESS,     NULL, 4, 0, NULL},
    {"=",    8,  MG2P_PHONEME_STRESS,     NULL, 4, 0, NULL},
    {"_",    10, MG2P_PHONEME_PAUSE,      NULL, 0, 0, NULL},
    {":",    12, MG2P_PHONEME_INVALID,    NULL, 0, 0, NULL},
    /* Unstressed / Schwa vowels */
    {"@",    13, MG2P_PHONEME_VOWEL,      NULL, 0, MG2P_PHONEME_FLAG_UNSTRESSED, NULL}, /* ə */
    {"@-",   14, MG2P_PHONEME_VOWEL,      NULL, 0, MG2P_PHONEME_FLAG_UNSTRESSED, NULL}, /* ə */
    {"3r",   15, MG2P_PHONEME_VOWEL,      NULL, 0, MG2P_PHONEME_FLAG_UNSTRESSED, NULL}, /* ɚ */
    {"i",    19, MG2P_PHONEME_VOWEL,      NULL, 0, MG2P_PHONEME_FLAG_UNSTRESSED, NULL}, /* i (happy) */
    /* General American monophthongs & diphthongs */
    {"i:",   20, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* iː (fleece) */
    {"I",    21, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ɪ  (kit) */
    {"eI",   22, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* eɪ (face) */
    {"E",    23, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ɛ  (dress) */
    {"a",    24, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* æ  (trap) */
    {"aa",   25, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ɑː (palm/lot) */
    {"O:",   26, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ɔː (thought) */
    {"oU",   27, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* oʊ (goat) */
    {"@U",   28, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* oʊ (alias) */
    {"U",    29, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ʊ  (foot) */
    {"u:",   30, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* uː (goose) */
    {"V",    31, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ʌ  (strut) */
    {"3:",   32, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ɜː (nurse) */
    {"aI",   33, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* aɪ (price) */
    {"aU",   34, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* aʊ (mouth) */
    {"OI",   35, MG2P_PHONEME_VOWEL,      NULL, 0, 0, NULL}, /* ɔɪ (choice) */
    /* Plosives */
    {"p",    40, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL},
    {"b",    41, MG2P_PHONEME_VSTOP,      NULL, 0, 0, NULL},
    {"t",    42, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL},
    {"d",    43, MG2P_PHONEME_VSTOP,      NULL, 0, 0, NULL},
    {"k",    44, MG2P_PHONEME_STOP,       NULL, 0, 0, NULL},
    {"g",    45, MG2P_PHONEME_VSTOP,      NULL, 0, 0, NULL},
    /* Affricates */
    {"tS",   46, MG2P_PHONEME_AFFRICATE,  NULL, 0, 0, NULL}, /* tʃ */
    {"dZ",   47, MG2P_PHONEME_AFFRICATE,  NULL, 0, 0, NULL}, /* dʒ */
    /* Fricatives */
    {"f",    48, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL},
    {"v",    49, MG2P_PHONEME_VFRICATIVE, NULL, 0, 0, NULL},
    {"T",    50, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL}, /* θ */
    {"D",    51, MG2P_PHONEME_VFRICATIVE, NULL, 0, 0, NULL}, /* ð */
    {"s",    52, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL},
    {"z",    53, MG2P_PHONEME_VFRICATIVE, NULL, 0, 0, NULL},
    {"S",    54, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL}, /* ʃ */
    {"Z",    55, MG2P_PHONEME_VFRICATIVE, NULL, 0, 0, NULL}, /* ʒ */
    {"h",    56, MG2P_PHONEME_FRICATIVE,  NULL, 0, 0, NULL},
    /* Nasals */
    {"m",    57, MG2P_PHONEME_NASAL,      NULL, 0, 0, NULL},
    {"n",    58, MG2P_PHONEME_NASAL,      NULL, 0, 0, NULL},
    {"N",    59, MG2P_PHONEME_NASAL,      NULL, 0, 0, NULL}, /* ŋ */
    /* Liquids & Glides */
    {"l",    60, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL},
    {"r",    61, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL}, /* ɹ */
    {"j",    62, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL},
    {"w",    63, MG2P_PHONEME_LIQUID,     NULL, 0, 0, NULL},
    /* Control symbols */
    {"_^_",  64, MG2P_PHONEME_INVALID,    NULL, 0, 0, NULL},
    {"_|",   65, MG2P_PHONEME_INVALID,    NULL, 0, 0, NULL},
    {"_!",   66, MG2P_PHONEME_INVALID,    NULL, 0, 0, NULL},
    {"?",    67, MG2P_PHONEME_INVALID,    NULL, 0, 0, NULL},
    {"-",    68, MG2P_PHONEME_INVALID,    NULL, 0, 0, NULL},
    {"#",    69, MG2P_PHONEME_INVALID,    NULL, 0, 0, NULL},
    {"!",    70, MG2P_PHONEME_INVALID,    NULL, 0, 0, NULL},
    {"0",    71, MG2P_PHONEME_INVALID,    NULL, 0, 0, NULL},
};

const size_t MG2P_NUM_PHONEMES_EN_US = 59;
