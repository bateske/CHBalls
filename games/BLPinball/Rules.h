// Bounded SD event rules. Tables may retain native rules or use these alone;
// this is not a Visual Pinball/VBScript interpreter.
#pragma once
#include <stdint.h>

namespace pin {
static const uint8_t MAX_RULES = 10, RULE_COUNTERS = 4, RULE_ANY = 255;
enum RuleAction : uint8_t {
    RULE_NONE, RULE_SAVE, RULE_MULTIBALL, RULE_TARGET_RESET,
    RULE_TARGET_CLEAR, RULE_TARGET_SET, // value: target mask; set means dropped
    RULE_ROUTE,                        // value: route0..2;255 restores entry routing
    RULE_KICKBACK,                     // value: armed side mask;0 disarms both
};

// Stored at byte854 of a table record. All words little-endian.
// Zero-filled legacy tails disable rules. Otherwise magic='R', version=1,
// count<=10, flags=0. Unused clauses must be zero.
struct Rule {
    uint8_t event, arg;                  // event type, exact argument or RULE_ANY
    uint8_t requireFlags, forbidFlags;
    uint8_t setFlags, clearFlags;
    uint8_t counter, threshold;          // 0..3 and1..255, or RULE_ANY and0
    uint8_t action, value;               // seconds, ticks, mask or route by action
    uint16_t points;                     // units of100, scaled by scorePercent
};
struct RuleProgram {
    uint8_t magic, version, count, flags;
    Rule clauses[MAX_RULES];
};
struct RuleState { uint8_t flags, counters[RULE_COUNTERS]; };
static_assert(sizeof(Rule)==12 && sizeof(RuleProgram)==124,"SD rules layout");
extern RuleProgram &ruleProgram;
bool validateRules();

struct Game;
// Clauses run once, in file order. Matching counters increment and reset
// after reaching threshold. Flags/actions take effect for later clauses.
// No callbacks, recursion, allocation or card access. Tilt permits only
// counter-free drain flag cleanup. Returns extra presentation score.
uint32_t ruleEvent(Game &g, uint8_t event, uint8_t arg);
}
