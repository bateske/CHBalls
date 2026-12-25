// Physics tests use the same published machine bytes as the firmware.
#include "../../Pachi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void loadTestMachine() {
    char name[1024]; snprintf(name,sizeof name,"%s",__FILE__);
    char *slash=strrchr(name,'/'),*back=strrchr(name,'\\');
    if(back && (!slash || back>slash)) slash=back;
    if(slash) snprintf(slash+1,sizeof name-(slash+1-name),"../../sdcard/PACHINKO.DAT");
    FILE *f=fopen(name,"rb");
    bool ok=f && !fseek(f,512,SEEK_SET) && fread(&pachi::machine,1,sizeof pachi::machine,f)==sizeof pachi::machine &&
        !fseek(f,1024,SEEK_SET) && fread(pachi::pinX,1,400,f)==400 &&
        !fseek(f,1536,SEEK_SET) && fread(pachi::pinY,1,400,f)==400;
    if(f) fclose(f);
    if(!ok || !pachi::validMachine()) { fprintf(stderr,"Missing/invalid PACHINKO.DAT; run tools/build_sd.py\n"); abort(); }
    pachi::buildPins();
}
