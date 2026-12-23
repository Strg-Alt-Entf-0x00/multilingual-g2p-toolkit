#include <string.h>

typedef struct {
    const char* mnemonic;
    const char* ipa;
} en_ipa_mapping_t;

static const en_ipa_mapping_t EN_US_IPA_MAP[] = {
    {"@",  "ə"},   {"@-", "ə"},   {"3r", "ɚ"},   {"i",  "i"},
    {"i:", "iː"},  {"I",  "ɪ"},   {"eI", "eɪ"},
    {"E",  "ɛ"},   {"a",  "æ"},   {"aa", "ɑː"},
    {"O:", "ɔː"},  {"oU", "oʊ"},  {"@U", "oʊ"},
    {"U",  "ʊ"},   {"u:", "uː"},  {"V",  "ʌ"},
    {"3:", "ɜː"},  {"aI", "aɪ"},  {"aU", "aʊ"},
    {"OI", "ɔɪ"},
    {"p",  "p"},   {"b",  "b"},   {"t",  "t"},   {"d",  "d"},
    {"k",  "k"},   {"g",  "ɡ"},   {"tS", "tʃ"},  {"dZ", "dʒ"},
    {"f",  "f"},   {"v",  "v"},   {"T",  "θ"},   {"D",  "ð"},
    {"s",  "s"},   {"z",  "z"},   {"S",  "ʃ"},   {"Z",  "ʒ"},
    {"h",  "h"},   {"m",  "m"},   {"n",  "n"},   {"N",  "ŋ"},
    {"l",  "l"},   {"r",  "ɹ"},   {"j",  "j"},   {"w",  "w"},
    {":",  "ː"},
};

const char* mg2p_en_US_ipa_lookup(const char* mnemonic) {
    if (!mnemonic) return NULL;
    for (size_t i = 0; i < sizeof(EN_US_IPA_MAP) / sizeof(EN_US_IPA_MAP[0]); i++) {
        if (strcmp(EN_US_IPA_MAP[i].mnemonic, mnemonic) == 0) {
            return EN_US_IPA_MAP[i].ipa;
        }
    }
    return NULL;
}
