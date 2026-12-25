// BLPinball's settings and high scores (Save.h).
#pragma GCC optimize("Os")
#include "Save.h"
#include <chgame/Save.h>
#include "config.h"
#include <string.h>
#include <stddef.h>

namespace savegame {

static const uint32_t MAGIC=save::magic("PNSV");
static const uint8_t VERSION=1;
Settings s;
static HiScore active[NHI];
static_assert(sizeof(Settings)==156,"score journal");
HiScore *scores() { return active; }
static int slot(uint8_t id) {
    if(id==125 || id==126) return id-125;
    if(id==3) return 2;
    if(id==127) return 3;
    return id>=25 && id<=39 ? id-21 : -1;
}
uint32_t best(uint8_t id) {
    int index=slot(id);
    return index<0 ? 0 : s.records[index].score;
}
void select(uint8_t id) {
    if(slot(id)<0)id=125;
    s.machine=id;
    memset(active,0,sizeof active);
    for(auto &line:active) memcpy(line.name,"---",4);
    if(best(id)) active[0]=s.records[slot(id)];
}
void load() {
    memset(&s,0,sizeof s);
    s.sound=1;s.level=1;
#if !BLPB_LEAN
    if(const void *data=save::read(MAGIC,VERSION,sizeof s))memcpy(&s,data,sizeof s);
#endif
    if(s.level>2)s.level=1;
    if(s.table>1)s.table=0;
    if(s.sound>1)s.sound=1;
    for(auto &line:s.records)line.name[3]=0;
    select(s.machine);
}

void store() {
#if !BLPB_LEAN
    save::store(MAGIC, VERSION, s);
#endif
}

uint8_t rank(uint32_t score) {
    uint8_t i = 0;
    while (i < NHI && scores()[i].score >= score) i++;
    return i;
}

void insert(uint8_t at, const char *name, uint32_t score) {
    if (at >= NHI) return;
    HiScore *hi=scores();
    for (uint8_t i = NHI - 1; i > at; i--) hi[i] = hi[i - 1];
    for (uint8_t k = 0; k < 4; k++) hi[at].name[k] = k < 3 ? name[k] : 0;
    hi[at].score = score;
    if(!at && slot(s.machine)>=0)s.records[slot(s.machine)]=active[0];
}

}  // namespace savegame
