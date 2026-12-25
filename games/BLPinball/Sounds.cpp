// The existing sound bank is cached once from SD before audio can play.
#include "Sounds.h"
audio::Effect SOUNDS[(int)Sfx::COUNT];
uint8_t soundData[252];
bool loadSounds() {
    for(uint8_t i=0;i<(int)Sfx::COUNT;i++) {
        const uint8_t *d=soundData+i*3;
        if(d[0]<69 || d[0]+d[1]*3>sizeof(soundData) || !d[1] || d[2]>15) return false;
        SOUNDS[i]={ (const audio::Step*)(soundData+d[0]), d[1], d[2] };
    }
    return true;
}
