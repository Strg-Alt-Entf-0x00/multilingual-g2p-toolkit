#ifndef MG2P_COMPILED_RULES_H
#define MG2P_COMPILED_RULES_H

#include <stdint.h>
#include <stddef.h>

typedef struct {
    const uint8_t* prog;
    size_t prog_len;
    const char* phonemes;
    const char* match_str;
} mg2p_compiled_rule_t;

typedef struct {
    const mg2p_compiled_rule_t* rules;
    size_t count;
} mg2p_rule_group_t;

typedef struct {
    uint16_t key;
    mg2p_rule_group_t group;
} mg2p_group2_t;

extern const mg2p_rule_group_t DE_GROUPS1[256];
extern const mg2p_group2_t DE_GROUPS2[];
extern const size_t DE_GROUPS2_COUNT;
extern const mg2p_rule_group_t DE_DEFAULT_GROUP;

#endif // MG2P_COMPILED_RULES_H
