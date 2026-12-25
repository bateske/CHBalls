#pragma GCC optimize("Os")
#include "Pin.h"

namespace pin {

bool validateRules() {
    const RuleProgram &p=ruleProgram;
    if(p.count>MAX_RULES || p.flags) return false;
    if(p.magic!=0x52 || p.version!=1) {
        if(p.magic || p.version || p.count) return false;
    }
    for(uint8_t i=0;i<p.count;i++) {
        const Rule &r=p.clauses[i];
        if(r.event>E_KICKER || (r.requireFlags&r.forbidFlags) ||
           (r.setFlags&r.clearFlags) ||
           (r.counter==RULE_ANY ? r.threshold!=0 : r.counter>=RULE_COUNTERS || !r.threshold) ||
           r.action>RULE_KICKBACK) return false;
        if(r.action<RULE_TARGET_CLEAR) {
            if(r.action==RULE_SAVE ? !r.value || r.value>60 :
               r.action==RULE_TARGET_RESET ? !r.value : r.value!=0) return false;
        } else if(r.action==RULE_ROUTE ? r.value>2 && r.value!=255 :
                  r.action==RULE_KICKBACK && r.value>3) return false;
    }
    // Reject unexplained tail data rather than silently accepting a newer
    // or damaged program as a legacy machine.
    const uint8_t *bytes=(const uint8_t*)(p.clauses+p.count);
    const uint8_t *end=(const uint8_t*)(p.clauses+MAX_RULES);
    while(bytes!=end) if(*bytes++) return false;
    return true;
}

uint32_t ruleEvent(Game &g,uint8_t event,uint8_t arg) {
    if(g.tilted && event!=E_DRAIN) return 0;
    Player &p=g.p;
    RuleState &s=p.rules;
    uint32_t points=0;
    const Rule *next=ruleProgram.clauses;
    for(uint8_t n=ruleProgram.count;n;n--) {
        const Rule &r=*next++;
        if(r.event!=event || (r.arg!=RULE_ANY && r.arg!=arg) ||
           (s.flags&r.requireFlags)!=r.requireFlags || (s.flags&r.forbidFlags)) continue;
        // A tilted ball still ends temporary phases. Only matching
        // counter-free drain cleanup may clear flags; no awards or actions.
        if(g.tilted) {
            if(r.counter==RULE_ANY) s.flags&=~r.clearFlags;
            continue;
        }
        if(r.counter!=RULE_ANY) {
            uint8_t &c=s.counters[r.counter];
            if(c<255) c++;
            if(c<r.threshold) continue;
            c=0;
        }
        s.flags=(s.flags&~r.clearFlags)|r.setFlags;
        points+=(uint32_t)r.points*machine.scorePercent;
        if(r.action==RULE_SAVE) {
            uint16_t ticks=(uint16_t)r.value*60;
            if(g.ballSave<ticks) g.ballSave=ticks;
            g.saveArmed=true;
        } else if(r.action==RULE_MULTIBALL) {
            if(!g.multiball && !g.serve && !g.ejects && ballsInPlay(g)==1) multiball(g);
        } else if(r.action==RULE_TARGET_RESET) p.targetResetT=r.value;
        else if(r.action==RULE_TARGET_CLEAR) p.targets&=~r.value;
        else if(r.action==RULE_TARGET_SET) p.targets|=r.value;
        else if(r.action==RULE_ROUTE) p.routeOverride=r.value;
        else if(r.action==RULE_KICKBACK) p.kickbackMask=r.value;
    }
    // The VM's bounded award must not wrap a long-running game's score.
    if(points>UINT32_MAX-p.score) points=UINT32_MAX-p.score;
    p.score+=points;
    return points;
}
}
