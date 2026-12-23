#include <string.h>

typedef struct {
    const char* mnemonic;
    const char* ipa;
} es_ipa_mapping_t;

static const es_ipa_mapping_t ES_ES_IPA_MAP[] = {
    {"a", "a"},   {"e", "e"},   {"i", "i"},   {"o", "o"},   {"u", "u"},
    {"j", "j"},   {"w", "w"},
    {"p", "p"},   {"b", "b"},   {"B", "β"},
    {"t", "t"},   {"d", "d"},   {"D", "ð"},
    {"k", "k"},   {"g", "ɡ"},   {"G", "ɣ"},
    {"tS", "tʃ"}, {"dZ", "dʒ"},
    {"f", "f"},   {"T", "θ"},   {"s", "s"},   {"z", "z"},
    {"x", "x"},   {"S", "ʃ"},   {"jj", "ʝ"},
    {"m", "m"},   {"M", "ɱ"},   {"n", "n"},   {"J", "ɲ"},   {"N", "ŋ"},
    {"l", "l"},   {"L", "ʎ"},   {"r", "ɾ"},   {"rr", "r"},
    {"h", "h"},   {"v", "v"},   {"ks", "ks"}, {":", "ː"},
};

const char* mg2p_es_ES_ipa_lookup(const char* mnemonic) {
    if (!mnemonic) return NULL;
    for (size_t i = 0; i < sizeof(ES_ES_IPA_MAP) / sizeof(ES_ES_IPA_MAP[0]); i++) {
        if (strcmp(ES_ES_IPA_MAP[i].mnemonic, mnemonic) == 0) {
            return ES_ES_IPA_MAP[i].ipa;
        }
    }
    return NULL;
}
