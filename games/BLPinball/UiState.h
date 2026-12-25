// Read-only UI interpretation of the simplest supported multiball objective.
#pragma once
#include "Pin.h"

namespace screens {
inline const pin::Rule *scoopMultiballGoal() {
    if(!pin::devices.rulesMode) return nullptr;
    for(uint8_t i=0;i<pin::ruleProgram.count;i++) {
        const pin::Rule &r=pin::ruleProgram.clauses[i];
        if(r.event!=pin::E_SCOOP) continue;
        if(r.action==pin::RULE_MULTIBALL && r.arg==pin::RULE_ANY &&
           r.counter==pin::RULE_ANY && r.requireFlags) return &r;
        // Earlier clauses could change the predicate or consume this award.
        if(r.setFlags || r.clearFlags || r.action==pin::RULE_MULTIBALL) return nullptr;
    }
    return nullptr;
}

inline bool scoopMultiballReady(const pin::Game &g,const pin::Rule &r) {
    return !g.tilted && !g.multiball && !g.serve && !g.ejects &&
        pin::ballsInPlay(g)==1 && (g.p.rules.flags&r.requireFlags)==r.requireFlags &&
        !(g.p.rules.flags&r.forbidFlags);
}

// A single, plainly counted clause can explain one required objective flag.
// Ambiguous/multiple writers keep the existing generic progress display.
inline const pin::Rule *multiballQualifier(uint8_t bit) {
    const pin::Rule *found=nullptr;
    for(uint8_t i=0;i<pin::ruleProgram.count;i++) {
        const pin::Rule &r=pin::ruleProgram.clauses[i];
        if(!(r.setFlags&bit)) continue;
        if(found || r.setFlags!=bit || r.requireFlags || r.clearFlags) return nullptr;
        found=&r;
    }
    return found;
}
}
