// Directed SD10 event sequences. The input pack selects all rules and lamps.
// This test drives rule events directly. test_cycles.cpp plays the real ball.
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include "../../Pin.cpp"
#include "../../UiState.h"

using namespace pin;
static unsigned checks;
static void check(bool ok, int line) {
    if (!ok) {
        fprintf(stderr, "FAIL at rules.cpp:%d, table %d\n", line, machine.id);
        std::exit(1);
    }
    ++checks;
}
#define CHECK(expr) check((expr), __LINE__)

static void complete(Game &g, int bit) {
    const auto *r = screens::multiballQualifier(bit);
    CHECK(r);
    const int count = r->counter == RULE_ANY ? 1 : r->threshold;
    const int start = g.p.rules.flags;
    for (int i = 1; i <= count; i++) {
        if (r->event == E_BANK) {
            CHECK(r->arg < devices.nBanks);
            g.p.targets = devices.bankMask[r->arg];
        }
        ruleEvent(g, r->event, r->arg == RULE_ANY ? 0 : r->arg);
        if (r->event == E_BANK) {
            const int mask = devices.bankMask[r->arg];
            CHECK((g.p.targets & mask) == (machine.id == 127 ? mask : 0));
        }
        CHECK(g.p.rules.flags == (i < count ? start : start | bit));
        if (machine.id == 29 && i == count) CHECK(g.p.routeOverride == 1 - r->arg);
    }
    if (r->counter != RULE_ANY) CHECK(g.p.rules.counters[r->counter] == 0);
}

static void cycle(int first, bool tilt) {
    const auto *r = screens::scoopMultiballGoal();
    CHECK(r && r->requireFlags == 3);
    Game g;
    newGame(g, 1, 33);
    startBall(g);
    tick(g, 0);
    auto &ball = g.balls[0];
    CHECK(ballsInPlay(g) == 1 && !g.serve && !g.ejects);
    capture(g, ball);
    CHECK(!g.multiball);
    eject(g, ball);
    for (int round = 1; round <= 2; round++) {
        complete(g, first);
        complete(g, first); // repeating one shot cannot light the scoop
        CHECK(!screens::scoopMultiballReady(g, *r));
        g.ballSave = 0;
        drain(g, ball);
        CHECK(ballOver(g) && g.p.rules.flags == first);
        endBall(g);
        CHECK(nextBall(g));
        startBall(g);
        tick(g, 0);
        complete(g, first ^ 3);
        CHECK(screens::scoopMultiballReady(g, *r));
        CHECK(insertOn(g, table.features.inserts[0], 0));
        if (machine.id == 127) CHECK((g.p.targets & 7) == 7);
        unsigned banked=0;
        for(int i=0;i<devices.nBanks;i++) banked|=devices.bankMask[i];
        g.p.targets|=((1u<<devices.nTargets)-1)&~banked;
        capture(g, ball);
        CHECK(!(g.p.targets & ~banked));
        CHECK(g.multiball && g.p.rules.flags == 4);
        if (machine.id == 127) {
            CHECK(!(g.p.targets & 7));
            g.p.targets = 7;
            unsigned before = g.p.score;
            ruleEvent(g, E_BANK, 0);
            CHECK(g.p.score == before + 40000 && !(g.p.targets & 7));
        }
        CHECK(!screens::scoopMultiballReady(g, *r));
        CHECK(!insertOn(g, table.features.inserts[0], 0));
        CHECK(ballsInPlay(g) + g.serve + g.ejects == 3);
        ruleEvent(g, E_SCOOP, 0);
        CHECK(ballsInPlay(g) + g.serve + g.ejects == 3);
        for (int n = 0; n < 2; n++) {
            auto *q = screens::multiballQualifier(n + 1);
            for (int j = 0; j < 8; j++)
                ruleEvent(g, q->event, q->arg == RULE_ANY ? 0 : q->arg);
            CHECK(g.p.rules.flags == 4 && !g.p.rules.counters[n]);
        }
        // Stage both pending balls to exercise the firmware's actual drain
        // count and rule dispatch without coupling this check to exit paths.
        g.serve = g.ejects = 0;
        g.balls[1].state = g.balls[2].state = PLAY;
        g.ballSave = 0;
        g.tilted = tilt && round == 2;
        drain(g, g.balls[2]);
        CHECK(g.multiball && g.p.rules.flags == 4);
        drain(g, g.balls[1]);
        CHECK(!g.multiball && !g.p.rules.flags);
    }
}

// The last ball in a stack can rest entirely on another ball and the guide.
// Ball search must leave the player in control until they release the bat.
static void stacked(int side) {
    Game g;
    newGame(g,1,19);
    auto &d=devices.flippers[side];
    g.fl[side].a=d.up;
    g.multiball=true;
    int offsets[3]={31,2,-24}, heights[3]={36,27,41};
    for(int j=0;j<3;j++) {
        auto &b=g.balls[j];
        b.state=PLAY;
        b.x=(d.x+(side?-1:1)*offsets[j])*256;
        b.y=(d.y+heights[j])*256;
    }
    for(int j=0;j<600;j++) {
        tick(g,d.key);
        for(auto n:g.still) CHECK(n<300);
    }
    CHECK(ballsInPlay(g)==3 && !g.drains);
    bool released=false;
    for(int j=0;j<60;j++) {
        tick(g,j<18?0:d.key);
        for(auto &b:g.balls) if(b.state==PLAY && b.y>400*256) released=true;
    }
    CHECK(released);
}

int main() {
    FILE *file = fopen("sdcard/PNSILVER.DAT", "rb");
    CHECK(file);
    CHECK(!fseek(file,10,SEEK_SET));
    const int total=fgetc(file);
    CHECK(total==19);
    for (int i = 0; i < total; i++) {
        CHECK(!fseek(file, (16 + 191 * i) * 512, SEEK_SET));
        CHECK(fread(&table, sizeof table, 1, file) == 1);
        CHECK(validateMachine() && validateDevices() && validateRules() && validateFeatures());
        uint8_t routes[512];
        CHECK(!fseek(file, (16 + 191 * i + 190) * 512, SEEK_SET));
        CHECK(fread(routes, sizeof routes, 1, file) == 1 && loadRefinedRoutes(routes));
        if(machine.id==28) { stacked(0); stacked(1); }
        for (bool tilt : {false, true}) {
            cycle(1, tilt);
            if (machine.id != 29) cycle(2, tilt); // Redline's fork always starts on lap one
        }
        for (int bank = 0; bank < devices.nBanks; bank++) {
            Game g;
            newGame(g, 1, 33);
            int other = devices.nBanks == 1 ? 0 : devices.bankMask[1 - bank];
            int partial = other & -other;
            g.p.targets = partial | devices.bankMask[bank];
            ruleEvent(g, E_BANK, bank);
            const int held = machine.id == 127 && !bank ? devices.bankMask[0] : 0;
            CHECK(g.p.targets == (partial | held) && !g.p.targetResetT);
        }
        printf("PASS %s\n", machine.name);
    }
    fclose(file);
    printf("%u checks\n", checks);
}
