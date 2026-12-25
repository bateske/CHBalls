// Host-only adapter: physics tests consume the same finished hole sectors as
// the device, without linking Arduino, graphics or the SD SPI implementation.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../Course.h"

namespace card {
static FILE *pack() {
    FILE *f = fopen("sdcard/GOLF.DAT", "rb");
    if (!f) f = fopen("games/BLGolf/sdcard/GOLF.DAT", "rb");
    if (!f) {
        char name[1024];
        snprintf(name, sizeof name, "%s", __FILE__);
        char *slash = strrchr(name, '/'), *back = strrchr(name, '\\');
        if (back && (!slash || back > slash)) slash = back;
        if (slash) {
            snprintf(slash + 1, sizeof name - (slash + 1 - name), "../../sdcard/GOLF.DAT");
            f = fopen(name, "rb");
        }
    }
    if (!f) { fprintf(stderr, "Missing Golf SD pack: run tools/build_sd.py first.\n"); abort(); }
    return f;
}

bool hole(course::Hole &h, uint8_t id, uint8_t index, uint32_t windSeed) {
    FILE *f = pack();
    unsigned char header[40] = {}, directory[64] = {};
    bool ok = fread(header, 1, sizeof header, f) == sizeof header &&
              !memcmp(header, "BLGOLF4", 8) && header[8] == 4 && header[9] == 0 &&
              id < header[10] && index < course::HOLES;
    uint32_t start = header[28] | (uint32_t)header[29] << 8 |
                     (uint32_t)header[30] << 16 | (uint32_t)header[31] << 24;
    if (ok) ok = !fseek(f, 512 + id * 64, SEEK_SET) &&
                 fread(directory, 1, sizeof directory, f) == sizeof directory;
    if (ok) ok = !fseek(f, (long)(start + (id * 18 + index) * 4) * 512, SEEK_SET) &&
                 fread(&h, 1, sizeof h, f) == sizeof h &&
                 h.index == index && h.par == directory[16 + index] &&
                 h.np >= 2 && h.np <= course::MAX_PATH && h.stepX > 0 && h.stepY > 0 && h.heightStep > 0 &&
                 h.nr <= course::MAX_RINGS && h.nv <= course::MAX_VERTICES && h.nt <= course::MAX_TREES;
    unsigned char stored[4];
    uint32_t hash=2166136261u;
    const uint8_t *bytes=(const uint8_t*)&h;
    if(ok) {
        for(size_t i=0;i<sizeof h;i++) hash=(hash^bytes[i])*16777619u;
        ok=!fseek(f,(long)(start+(id*18+index)*4)*512+2044,SEEK_SET) && fread(stored,1,4,f)==4 &&
           hash==(stored[0]|(uint32_t)stored[1]<<8|(uint32_t)stored[2]<<16|(uint32_t)stored[3]<<24);
    }
    fclose(f);
    if (!ok) { fprintf(stderr, "Invalid Golf course record: course %u hole %u.\n", id, index); abort(); }
    memcpy(course::pars, directory + 16, course::HOLES);
    uint32_t rng = windSeed * 2654435761u + index * 977u + 1;
    rng = rng * 1103515245u + 12345u; h.windMph = (uint8_t)((rng >> 16) % 15);
    rng = rng * 1103515245u + 12345u; h.windDir = (uint16_t)(rng >> 16);
    return true;
}
}  // namespace card
