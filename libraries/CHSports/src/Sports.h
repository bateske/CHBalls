// Shared, graphics-free rules for CHBalls soccer and baseball.
#pragma once
#include <stdint.h>
#include "../kit/Fix.h"

namespace sports {
enum Kind : uint8_t { SOCCER, BASEBALL };
enum Phase : uint8_t { READY, LIVE, CELEBRATE, FINAL };
enum Event : uint8_t { QUIET, PASS, SHOT, STEAL, SAVE, GOAL, BLOCK,
    STRIKE, OUT, HIT, HOMER, FOUL, WHIFF, CONTACT };
enum Pose : uint8_t { STAND, RUN1, RUN2, WIND, THROW, CATCH, DODGE, HURT, CHEER, SIT };
static const int W = 6000, H = 3600, MAXP = 8;
struct Pad { int8_t dx, dy; bool a, pressA, b; };
struct Player {
    int16_t x, y, homeX, homeY;
    uint16_t walk;
    uint8_t pose, anim, stun;
};
struct Ball {
    int32_t x, y, z;
    int16_t vx, vy, vz;
    fix::M3 rot;
};
struct Game {
    Kind kind;
    uint8_t phase, n, selected, team, skill, power, nerve;
    Player p[MAXP]; Ball ball;
    int8_t owner, last, target;
    uint8_t event, eventTeam, score[2];
    uint16_t ticks, phaseT, clock, possession, cooldown, flight, overtime;
    uint8_t charge;     // soccer: how long A has been held
    bool shot;          // soccer: a shot is on its way
    // Diamond: three innings, three outs, automatic runners, live fielding.
    uint8_t inning, half, outs, strikes, bases, pitchType, contact, advances;
    uint16_t runT;
    int16_t pitchLane;
    bool swung, inPlay, extra, thrown, caughtRunner, cpu;
    uint8_t assist;     // EASY: a wider swing window (set by the arena)
    uint32_t seed;
};
void start(Game &g, Kind kind, uint8_t skill, uint8_t power, uint8_t nerve, uint32_t seed);
void tick(Game &g, const Pad &pad);
const char *eventName(uint8_t event);
int attack(uint8_t team);
uint8_t playerTeam(const Game &g, uint8_t p);
// Used by gameplay and boundary tests, never awards points by itself.
void resetPlay(Game &g);
}
