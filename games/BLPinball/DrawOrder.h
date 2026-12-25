// Stable painter order: higher world Y first, then left to right on the table.
#pragma once
#include <stdint.h>
namespace board {
struct PaintItem { int16_t x,y; uint8_t kind,index; };
inline bool paintBefore(const PaintItem &a,const PaintItem &b) {
    if(a.y!=b.y)return a.y>b.y;
    if(a.x!=b.x)return a.x<b.x;
    if(a.kind!=b.kind)return a.kind<b.kind;
    return a.index<b.index;
}
inline void insertPaintItem(PaintItem *items,uint8_t &count,PaintItem item) {
    uint8_t at=count++;
    while(at && paintBefore(item,items[at-1])) {items[at]=items[at-1];at--;}
    items[at]=item;
}
}
