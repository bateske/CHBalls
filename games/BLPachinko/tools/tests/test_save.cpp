#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <chgame/Save.h>
#include "../../Save.h"
alignas(4) static uint8_t scratch[512];
uint8_t *gfx_chunkScratch() { return scratch; }
struct OldSettings {
    uint8_t mode,rival,level,board,sound,view3d,power,pad;
    uint16_t best[2],wins[6],losses[6];
};
static_assert(sizeof(OldSettings)==36,"v1 layout");
int main() {
    const Settings defaults=savegame::s;
    OldSettings old={1,5,2,1,0,0,117,0,{500,600},{1,2,3,4,5,6},{7,8,9,10,11,12}};
    assert(save::store(save::magic("BLPC"),1,old));
    savegame::load();
    assert(!memcmp(&savegame::s,&old,sizeof old));
    savegame::select(1);
    assert(savegame::s.best[0]==500 && savegame::s.best[1]==600);
    savegame::select(60000);
    assert(!savegame::s.best[0] && !savegame::s.best[1]);
    savegame::s.best[0]=700;
    savegame::select(1);
    assert(savegame::s.best[0]==500 && savegame::s.best[1]==600);
    savegame::select(60000); assert(savegame::s.best[0]==700);
    for(uint16_t i=2;i<32;i++) { savegame::select(i);savegame::s.best[0]=i*10;savegame::s.best[1]=i*20; }
    savegame::store();
    const Settings expected=savegame::s;
    savegame::s=defaults;savegame::load();
    assert(!memcmp(&expected,&savegame::s,sizeof expected));
    // Reordered catalogs use the same stable IDs, never catalog position.
    for(uint16_t i=31;i>1;i--) {savegame::select(i);assert(savegame::s.best[0]==i*10 && savegame::s.best[1]==i*20);}
    savegame::select(60000); assert(savegame::s.best[0]==700);
    savegame::select(1);assert(savegame::s.best[0]==500);
    // A 33rd ID evicts only the least recently used cached record (31).
    savegame::select(55555);assert(!savegame::s.best[0]);
    savegame::select(1);assert(savegame::s.best[0]==500);
    savegame::select(31);assert(!savegame::s.best[0]);
    puts("PASS save: v1 migration, both modes, 32 stable IDs, reorder, reboot, LRU eviction");
}
