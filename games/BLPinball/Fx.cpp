// The library's chgame/Sizzle compiled with this game's switches (Fx.h).
#pragma GCC optimize("Os")
#include "Fx.h"
#include <chgame/Sizzle.inl>

// Sizzle's floating labels share this translation unit. Move their anchors,
// leaving screen announcements and the labels' own rising motion alone.
namespace fx {
void scrollTable(int dy) {
    for(auto &f:floats)if(f.t)f.y=(int16_t)(f.y+dy);
}
}
