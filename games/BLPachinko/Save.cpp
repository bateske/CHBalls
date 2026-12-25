// BLPachinko's settings and records (Save.h).
#pragma GCC optimize("Os")
#include "Save.h"
#include <chgame/Save.h>
#include <string.h>
#include <stddef.h>
#include "config.h"

namespace savegame {

static const uint32_t MAGIC = save::magic("BLPC");
static const uint8_t VERSION = 2;

Settings s = {0, 3, 0, 0, 1, 1, 60, 0, {0, 0}, {0}, {0}, 1, {}};

void load() {
#if !BLPC_LEAN
    if(!save::load(MAGIC, VERSION, s)) {
        const void *old=save::read(MAGIC,1,36);
        if(old) memcpy(&s,old,36);
        s.machineId=1;
        s.records[0]={1,{s.best[0],s.best[1]}};
    }
#endif
    if (s.mode > 1) s.mode = 0;
    if (s.board > 1) s.board = 0;
}

static_assert(offsetof(Settings,machineId)==36 && sizeof(Settings)<=save::MAX_DATA,"save layout / two-page budget");

void select(uint16_t id) {
    for(uint8_t i=0;i<32;i++) if(s.records[i].id==s.machineId) {
        memcpy(s.records[i].best,s.best,sizeof s.best); break;
    }
    uint8_t at=31;
    for(uint8_t i=0;i<32;i++) if(s.records[i].id==id || !s.records[i].id) { at=i; break; }
    Settings::Record r=s.records[at];
    if(r.id!=id) r={id,{0,0}};
    memmove(s.records+1,s.records,at*sizeof r);
    s.records[0]=r; s.machineId=id;
    memcpy(s.best,r.best,sizeof s.best);
}

void store() {
    select(s.machineId);
#if !BLPC_LEAN
    save::store(MAGIC, VERSION, s);
#endif
}

}  // namespace savegame
