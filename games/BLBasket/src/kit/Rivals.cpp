// GENERATED from libraries/CHBalls/src by tools/kit.py: edit the library, then `python tools/kit.py sync`.
// CHBalls kit: the rivals (Rivals.h).
#pragma GCC optimize("Os")
#include "Rivals.h"
#include "Neon.h"

namespace rivals {

const Rival ROSTER[COUNT] = {
    {"VEX",    VIOLET, AQUA,   CUE,    150, 70},
    {"BLAZE",  ORANGE, HOT,    LANES,  240, 200},
    {"CHIP",   AQUA,   GOLD,   GOLF,   120, 90},
    {"LIAM",   HOT,    VIOLET, ARCADE, 200, 230},
    {"NANA",   PEACH,  CHROME, LAWN,   90,  40},
    {"CHAZ",   GOLD,   ORANGE, GYM,    255, 160},
};

// Base skill by how far a field is from home: home, near, far.
static const uint8_t BASE[3][3] = {
    {150, 110, 80},     // EASY
    {205, 165, 130},    // CLUB
    {245, 215, 185},    // PRO
};

// Which fields are "near" each other (cue <-> arcade, lanes <-> lawn, golf <-> lawn, gym <-> lanes).
static uint8_t distance(uint8_t home, uint8_t f) {
    if (home == f) return 0;
    static const uint8_t NEAR[FIELDS] = {ARCADE, LAWN, LAWN, CUE, GOLF, LANES};
    return NEAR[home] == f || NEAR[f] == home ? 1 : 2;
}

uint8_t skill(uint8_t id, uint8_t field, uint8_t level) {
    if (id >= COUNT) return 128;
    if (level > 2) level = 2;
    return BASE[level][distance(ROSTER[id].home, field)];
}

static const char *const BARKS[COUNT][MOMENTS][2] = {
    {{"RACK 'EM.", "YOUR BREAK."}, {"CLEAN.", "TEXTBOOK."}, {"HM.", "SLOPPY."}, {"PAY UP.", "TOO EASY."},
     {"LUCKY ROLL.", "WELL PLAYED."}},
    {{"LET'S BURN!", "FEEL THE HEAT"}, {"SMOKIN'!", "BOOM!"}, {"ARGH!", "NO WAY!"}, {"ON FIRE!", "UNSTOPPABLE"},
     {"REMATCH!", "FLUKE!"}},
    {{"FORE!", "NICE DAY."}, {"PURE.", "IN THE CUP."}, {"OFF LINE.", "BAD LIE."}, {"UNDER PAR.", "BIRDIE!"},
     {"GOOD GAME.", "WELL DONE."}},
    {{"GAME ON!", "PRESS START!"}, {"COMBO!", "1-UP!"}, {"LAG!", "UGH!"}, {"HIGH SCORE!", "GG EZ"},
     {"CONTINUE?", "NO FAIR!"}},
    {{"HELLO DEAR.", "TEA FIRST?"}, {"LOVELY.", "THERE WE GO"}, {"OH DEAR.", "MY HIP!"}, {"COOKIES?", "SWEETIE."},
     {"GOOD FOR YOU", "OH WELL."}},
    {{"YOU READY?", "BRING IT!"}, {"YEAH!", "BEAST MODE"}, {"WHAT?!", "RIGGED!"}, {"CHAMP!", "WHO'S NEXT?"},
     {"RAAAH!", "BEST OF 3!"}},
};

const char *bark(uint8_t id, uint8_t moment, uint8_t variant) {
    if (id >= COUNT || moment >= MOMENTS) return "";
    return BARKS[id][moment][variant & 1];
}

}  // namespace rivals

#include "RivalArt.h"

namespace rivals {

void portrait(uint8_t id, int x, int y, uint8_t face, int scale) {
    if (id >= COUNT) return;
    sprite4(PORTRAIT[id], x, y, nullptr, scale);
    static const uint8_t MOUTH[3] = {1, 2, 3};
    sprite4(MOUTHS[MOUTH[face % 3]], x + (10 * scale >> 8), y + (13 * scale >> 8), nullptr, scale);
}

}  // namespace rivals
