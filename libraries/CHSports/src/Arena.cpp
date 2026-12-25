// BLSoccer's and BLBaseball's presentation: the ground, the screens and the
// feedback. The rules are in Sports.cpp; this file only reads them.
#pragma GCC optimize("Os")
#include "Arena.h"
#include <CHGame.h>
#include "Art.h"
#include "Fx.h"
#include "Sounds.h"
#include "../kit/Neon.h"
#include "../kit/View.h"
#include "../kit/Hud.h"
#include "../kit/Rivals.h"
#include "../kit/RivalArt.h"
#include "../kit/Pop.h"
#include "../kit/Stroke.h"
#include "../../Logo.h"           // each game's own (tools/logos.py)

namespace arena {
using namespace sports;
enum Screen : uint8_t { TITLE, MENU, PLAY, PAUSE, RESULT, VERSUS };
static Game g;
static Kind kind;
static Screen screen;
static view::Cam cam;
static uint8_t cursor, stop, over;
static uint16_t screenT;
static uint32_t saveMagic, seed = 12345;
static bool saveDue, autoplay;
static bool queuedA, queuedB;
static uint8_t streak, chargeWas;
static int32_t cameraX = 3000, cameraY = 1700, cameraScale = 3000;
static bool cameraReady;
struct Impact { int16_t x,y,z; uint8_t age,life,colour,event; };
static Impact impact;
// Tips: each prompt shows until the player has done the thing once (saved).
enum Tip : uint8_t { TIP_ACT = 1, TIP_PASS = 2, TIP_DEF = 4, TIP_SCORE = 8, TIP_PITCH = 16 };
struct Settings { uint8_t rival, level, iso, sound, tips; uint16_t wins, losses; };
static const uint16_t SAVE_VERSION = 2;            // 2: tips; a fresh save starts EASY against NANA
static Settings settings = {4, 0, 1, 1, 0, 0, 0};
static uint8_t teamCol(int team) {
    uint8_t c = rivals::ROSTER[settings.rival].colour;
    if(c==PEACH)c=ORANGE;                 // skin and jersey must be separate masses
    if(c==ORANGE && kind==BASEBALL)c=GOLD;      // that slot is the clay
    return team ? c : c == AQUA ? HOT : AQUA;
}
// The title always shows the action view.
static bool iso() { return settings.iso || screen == TITLE; }
static void centre(const char *s, int y, uint8_t c) { text35(64 - text35Width(s) / 2, y, s, c); }
static void number(int x, int y, int n, uint8_t c) { char b[12]; fmtInt(b, n); text35(x, y, b, c); }
static void sound(Sfx s) { audio::sfx(s); }
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static fix::V3 visualBall() {
    fix::V3 b={g.ball.x,g.ball.y,g.ball.z};
    // The rules attach it on the tick after READY changes to LIVE. Show
    // possession through that transition too, without a one-frame camera kick.
    if(g.owner>=0 && (g.phase==sports::READY || (g.phase==LIVE && !g.phaseT))) {
        b.x=g.p[g.owner].x+attack(g.owner/g.n)*130; b.y=g.p[g.owner].y;
        b.z=kind==SOCCER ? 100 : 650;
    }
    return b;
}
static void startMatch() {
    const rivals::Rival &r = rivals::ROSTER[settings.rival];
    // The wait on the menu picks the match: a fresh boot is not always the same one.
    start(g, kind, rivals::skill(settings.rival, rivals::GYM, settings.level), r.power, r.nerve, seed += chgame.frameCount);
    g.cpu = autoplay; g.assist = settings.level == 0; stop = over = streak = 0; queuedA = queuedB = false;
    screen = VERSUS; screenT = 0; cameraReady = false; impact.life=0; fx::clear(); pop::clear(); neon::setCycle(neon::SWEEP);
}
// Frame both the playable person and the ball. Long passes open the lens;
// ordinary possession fills it. Camera motion belongs to logic, not redraws.
static void followCamera(bool snap = false) {
    const Player &p = g.p[g.selected];
    fix::V3 b=visualBall();
    int bx = clampi(b.x,0,W), by = clampi(b.y,0,H);
    // At the 45-degree pitch, ball height and field depth have equal screen
    // weight. Track flight height, but don't bob with every held-ball dribble.
    int ballY = by + (g.owner < 0 ? clampi(b.z,0,4500) : 0);
    int x = (bx + p.x) / 2, y = (ballY + p.y) / 2;
    int scale = 3000;
    if (kind == BASEBALL && !g.inPlay) { x = 3000; y = 1250; }
    else {
        int dx = fix::iabs(bx-p.x), dy = fix::iabs(ballY-p.y);
        scale = clampi(96 * 65536 / (dx + 500),1150,scale);
        scale = clampi(60 * 65536 / (dy * 181 / 256 + 500),1150,scale);
    }
    // The homer ball has left the park. Finish on the runner instead of
    // preserving the wide chase view of an empty patch of outfield.
    if(kind==BASEBALL && g.phase==CELEBRATE && g.inPlay) {
        x=g.p[g.eventTeam*g.n].x; y=g.p[g.eventTeam*g.n].y; scale=3000;
    }
    if(kind!=BASEBALL && g.owner>=0 && fix::iabs(bx-p.x)<1700)x+=attack(g.owner/g.n)*350;
    // A scored play gets its own short courtside push; controls are already
    // stopped by the rules.
    if(g.phase==CELEBRATE && impact.life && impact.age<40) {
        if(kind!=BASEBALL) { x=(x+impact.x*2)/3; y=(y+impact.y*2)/3; }
        scale=3250;
    }
    scale = clampi(scale,1150,3250);
    // Let both sidelines leave the frame: following a run across the field
    // now moves the camera vertically instead of parking it over midfield.
    x = clampi(x,650,W-650); y = clampi(y,500,H+500);
    if (!cameraReady || snap) { cameraX=x; cameraY=y; cameraScale=scale; cameraReady=true; }
    else {
        cameraX += (x-cameraX)/4; cameraY += (y-cameraY)/4;
        cameraScale += (scale-cameraScale)/(scale < cameraScale ? 2 : 8);
    }
}
static int viewL, viewR;         // the world x at the screen's edges, with room for a person
static void setupCam() {
    cam.cx = 64; cam.cy = settings.iso ? 78 : 80;
    fix::V3 target = {3000, 1700, 0};
    if (screen == TITLE) {
        // The far line sits right under the lettering, the whole depth of the ground below it.
        cam.cy = kind == SOCCER ? 48 : 42; target.x = cameraX; target.y = H;
        cam.top(target,2050); cam.pitch = 8192; cam.rot = fix::yawPitch(16384,8192);
    } else if (settings.iso) {
        if (!cameraReady) followCamera(true);
        target.x = cameraX; target.y = cameraY;
        cam.top(target,cameraScale); cam.pitch = 8192; cam.rot = fix::yawPitch(16384,8192);
    } else cam.top(target, 1180);
    int half = 70 * 65536 / cam.focal; viewL = target.x - half; viewR = target.x + half;
}
static void line(int x, int y, int xx, int yy, uint8_t c, int z = 0) {
    fix::V3 a = {x, y, z}, b = {xx, yy, z}; view::line(cam, a, b, c);
}
static void marking(int x,int y,int xx,int yy,uint8_t c) {
    stroke::mark(cam,fix::V3{x,y,0},fix::V3{xx,yy,0},c);
}
// Both cameras keep the world's axes square to the screen, so a floor panel or
// a wall's face is an upright rectangle: the pixels view::poly would fill, at a
// fraction of its cost. dither >= 0 is the checkerboard's phase.
static void box(const fix::V3 &a, const fix::V3 &b, uint8_t c, int dith = -1) {
    int32_t x0, y0, x1, y1, d;
    cam.project(a,x0,y1,d); cam.project(b,x1,y0,d);
    x0 = (x0+7)>>4; y0 = (y0+7)>>4;
    int w = (int)(((x1+8)>>4)-x0), h = (int)(((y1+7)>>4)-y0);
    if (dith < 0) gfx_fillRect((int)x0,(int)y0,w,h,c);
    else if (w > 0 && h > 0) dither((int)x0,(int)y0,w,h,c,(uint8_t)dith);
}
static void rect(int x, int y, int xx, int yy, uint8_t c, int dith = -1) { box(fix::V3{x,y,0},fix::V3{xx,yy,0},c,dith); }
static void wall(int x,int y,int xx,int z,int zz,uint8_t c) { box(fix::V3{x,y,z},fix::V3{xx,y,zz},c); }
static void ring(int x, int y, int radius, uint8_t c, int z = 0, bool painted = false) {
    int px = x + radius, py = y;
    for (int k = 1; k <= 16; k++) {
        int xx = x + fix::cos16(k * 4096) * radius / 16384;
        int yy = y + fix::sin16(k * 4096) * radius / 16384;
        if (px >= 0 && px <= W && xx >= 0 && xx <= W && py >= 0 && py <= H && yy >= 0 && yy <= H) {
            if(painted)marking(px,py,xx,yy,c); else line(px,py,xx,yy,c,z);
        }
        px = xx; py = yy;
    }
}
static bool xy(int x, int y, int z, int &sx, int &sy) {
    int32_t a, b, d; fix::V3 p = {x,y,iso() ? z : 0};
    if (!cam.project(p, a, b, d)) return false;
    sx = a / 16; sy = b / 16 - (iso() ? 0 : z / 110); return true;
}
static sphere::Look look() {
    sphere::Look b = {kind == SOCCER ? sphere::SOCCER : sphere::SEAM,
        (uint8_t)(kind == SOCCER ? VIOLET : WHITE), (uint8_t)(kind == SOCCER ? INK : HOT), 0}; return b;
}
// Architecture and people have separate value ranges: the crowd is clustered
// in shaded terraces, with only the lower rail catching the arena lights.
static void stands(uint32_t frame) {
    gfx_clear(NIGHT);
    int foot, edge; xy(0,H+100,0,edge,foot);
    if(foot<(screen==TITLE ? 0 : 25))return;       // the play is down the ground: the stands are out of the picture
    // A roof, upper concourse and lit stair aisles give the people somewhere
    // to sit. Every tier shares one pitch; no dots floating on a flat void.
    wall(-1300,H+620,7300,100,500,INK);
    line(-1300,H+620,7300,H+620,PLUM,500);
    for(int x=-1200;x<7400;x+=1800) {
        fix::V3 a={x,H+600,0},b={x,H+600,530}; view::line(cam,a,b,PLUM);
        line(x,H+600,x+950,H+600,CHROME,500);
        line(x+70,H+600,x+880,H+600,WHITE,540);
    }
    for (int row = 3; row >= 0; --row) {
        int wy = H + 250 + row * 180, z = 100 + row * 80;
        wall(-1200,wy,7200,z-70,z,PLUM);
        line(-1200,wy,7200,wy,NIGHT,z);
        uint32_t seed=731u+row*971u;
        for(int wx=-1000;wx<7300;) {
            seed=seed*1664525u+1013904223u;
            wx+=190+(seed>>24);
            if(wx<viewL)continue;
            if(wx>viewR)break;
            int x,y; xy(wx,wy+(int)((seed>>8)&127)-64,z,x,y);
            // Irregular groups, pockets of empty seats and uneven silhouettes.
            if((seed&7)<2) { gfx_hline(x-1,y,3,PLUM); continue; }
            int wave=impact.life && ((seed+frame/7)&15)==0;
            uint8_t c=(seed&3)==0 ? teamCol(row&1) : (seed&1) ? VIOLET : PLUM;
            int h=2+((seed>>16)&1);
            gfx_hline(x-2,y+1,5,INK);
            gfx_fillRect(x-1,y-h,3,h+1,c);
            gfx_hline(x-1,y-h-1-wave,2,(seed&16) ? PEACH : CHROME);
            if(wave) { gfx_vline(x-3,y-h-1,3,c); gfx_pixel(x+3,y-h-2,c); }
        }
    }
    wall(-600,H+100,W+600,0,300,INK);
    line(-600,H+100,W+600,H+100,CHROME,300);
    for(int wx=-400;wx<W+500;wx+=1600) {
        wall(wx,H+90,wx+1450,20,260,PLUM);
        line(wx,H+90,wx+1450,H+90,impact.life ? impact.colour : FX_A,20);
        if(cam.focal<1900)continue;     // too far off to read
        int x,y;xy(wx+725,H+90,140,x,y);
        const char *ad=(wx+400)%3200 ? "BALLS" : kind==SOCCER ? "NEON FC" : "THE SHOW";
        text35(x-text35Width(ad)/2,y-2,ad,CHROME);
    }
}
// Surface coordinates anchor the material when the camera pans. The checker
// seam has a lighting purpose; broad quiet patches leave players readable.
static void material() {
    // Mowing direction with a narrow checker seam, anchored to the surface.
    for(int x=0;x<W;x+=1000) {
        if(x+550<viewL || x>viewR)continue;
        rect(x,0,x+450,H,SURF_DK); rect(x+450,0,x+550,H,SURF_DK,0);
        for(int y=450;y<H;y+=1050)line(x+150,y,x+230,y,SURF);
    }
}
static void field(uint32_t frame) {
    stands(frame);
    dbg::prof(0);
    fix::V3 face[4]={{-200,-220,0},{W+200,-220,0},{W+200,-220,-180},{-200,-220,-180}};
    view::poly(cam,face,4,INK);
    rect(-200, -220, W + 200, H + 130, PLUM);        // as far as the boards, not over their lettering
    rect(-160,-160,W+160,H+130,NIGHT);
    rect(0, 0, W, H, SURF);
    material();
    // The far boards cast one broad, quiet shadow onto the playing surface.
    rect(0,H-150,W,H,SURF_DK);
    line(0,0,W,0,CHROME); line(W,0,W,H,CHROME); line(W,H,0,H,WHITE); line(0,H,0,0,WHITE);
    line(-200,-220,W+200,-220,FX_A);
    dbg::prof(1);
    if (kind == BASEBALL) {
        fix::V3 dirt[4] = {{3000,300,0},{4400,1500,0},{3000,2750,0},{1600,1500,0}};
        view::poly(cam, dirt, 4, ORANGE);
        fix::V3 infield[4] = {{3000,640,0},{4050,1500,0},{3000,2410,0},{1950,1500,0}};
        view::poly(cam,infield,4,SURF);
        view::disc(cam,3000,2000,0,270,ORANGE);
        line(2880,2000,3120,2000,WHITE);
        marking(3000,300,4400,1500,WHITE); marking(4400,1500,3000,2750,WHITE);
        marking(3000,2750,1600,1500,WHITE); marking(1600,1500,3000,300,WHITE);
        marking(3000,300,5700,3500,WHITE); marking(3000,300,300,3500,WHITE);
        static const int bx[] = {4400,3000,1600,3000}, by[] = {1500,2750,1500,300};
        for (int i = 0; i < 4; i++) rect(bx[i]-95,by[i]-95,bx[i]+95,by[i]+95,WHITE);
        for (int i = 0; i < 3; i++) if (g.bases & (1 << i)) view::disc(cam,bx[i],by[i],0,180,teamCol(g.half));
        ring(3000, 2000, 150, WHITE,0,true);
        if (!g.inPlay && g.phase == LIVE) {         // the contact ring, where the pitch will cross
            int to = (int)g.ball.y - 410;
            ring(g.ball.x - g.ball.vx * to / g.ball.vy, 410, 220, fix::iabs(to) < 240 ? GOLD : CHROME);
        }
    } else {
        marking(3000,0,3000,H,WHITE); ring(3000,1800,480,SURF_LT,0,true);
        for (int t = 0; t < 2; t++) {
            int x = t ? 6000 : 0, sign = t ? -1 : 1;
            marking(x,900,x+sign*1100,900,WHITE); marking(x+sign*1100,900,x+sign*1100,2700,WHITE); marking(x+sign*1100,2700,x,2700,WHITE);
            // A recessed, shaded mesh volume, with a single bright frame.
            int sway=impact.life && impact.event==GOAL && (impact.x>W/2)==(t!=0) ? fix::sin16(impact.age*3000)*impact.life*2/16384 : 0;
            fix::V3 net[4]={{x-sign*(330+sway),1160,0},{x-sign*(330+sway),2440,0},{x,2440,1000},{x,1160,1000}};
            view::poly(cam,net,4,NIGHT);
            view::poly(cam,net,4,CHROME,4);
            line(x,1160,x,2440,WHITE,1000);
            for (int y = 1160; y <= 2440; y += 320) {
                fix::V3 a = {x,y,0}, b = {x,y,1000}; view::line(cam,a,b,CHROME);
            }
            line(x,1160,x,2440,CHROME,500);
        }
    }
}
static void player(int i, uint32_t frame) {
    const Player &p = g.p[i]; int x,y;
    if (kind == BASEBALL && i / g.n == g.half && i % g.n) return;
    xy(p.x,p.y,0,x,y);
    uint8_t remap[16]; for (int j = 0; j < 16; j++) remap[j] = j;
    uint8_t col = teamCol(i/g.n); remap[HOT] = col; remap[PLUM] = neon::ramp(col).dk;
    remap[VIOLET]=i/g.n ? NIGHT : PLUM;
    static const uint8_t hair[] = {VIOLET,HOT,GOLD,VIOLET,CHROME,NIGHT};
    remap[NIGHT] = i / g.n ? hair[settings.rival] : (i & 1) ? ORANGE : NIGHT;
    int lift = p.pose == CHEER ? (frame / 7 + i) % 2 * 3 : 0;
    int tall = iso() ? 21 : 17, half = iso() ? 8 : 6;
    sphere::shadow(x+2,y+1,7,3,SURF_DK,0);
    gfx_fillEllipse(x,y,4,1,INK);
    sprite4(art::POSE[p.pose], x-half, y-tall-lift, remap, iso() ? 320 : 256, i/g.n ? SPR_FLIP_H : 0);
    if(p.pose!=HURT && p.pose!=SIT) {
        gfx_hline(x-2,y-tall+8-lift,4,neon::ramp(col).lt);
        gfx_vline(x,y-tall+11-lift,3,WHITE);     // jersey number / light catching its stitched edge
    }
    if (kind == SOCCER && p.pose == THROW && p.anim > 16) {
        int foot = i/g.n ? -8 : 8;
        gfx_line(x,y-4,x+foot,y-6,PEACH); gfx_hline(x+foot-2,y-6,4,WHITE);
    }
    if (kind == BASEBALL) gfx_hline(x-4,y-tall+2-lift,9,col);
    if (kind == BASEBALL && i == g.half*g.n && !g.inPlay) {
        gfx_line(x+4,y-10,x+(p.pose == THROW ? 13 : 1),y-(p.pose == THROW ? 9 : 24),GOLD);
    }
    if (i == g.selected && screen == PLAY) {        // you: a bobbing arrow
        int ay = y - tall - 10 - lift + (int)(frame / 8 % 2);
        gfx_hline(x-3,ay,7,AQUA); gfx_hline(x-2,ay+1,5,AQUA); gfx_hline(x-1,ay+2,3,WHITE); gfx_pixel(x,ay+3,WHITE);
    }
    if (i == g.n) gfx_pixel(x,y-tall+2-lift,rivals::ROSTER[settings.rival].accent);
}
static void nearSide() {
    if(!iso())return;
    wall(-200,-260,W+200,-260,-30,INK);
    line(-200,-260,W+200,-260,PLUM,-30);
    for(int wx=500;wx<W;wx+=1300) {
        int x,y;xy(wx,-400,0,x,y);
        // The dark scorer's bench and a few foreground silhouettes anchor the
        // camera outside the court. They never enter the playable rectangle.
        gfx_fillRect(x-10,y-3,20,5,INK); gfx_hline(x-9,y-4,18,PLUM);
        for(int n=-1;n<=1;n+=2) {
            gfx_fillEllipse(x+n*6,y-6,2,2,INK);
            gfx_hline(x+n*6-1,y-4,3,CHROME);
        }
        gfx_hline(x-3,y-5,6,teamCol((wx/1300)&1));
    }
}
static void impactFloor() {
    if(!impact.life)return;
    int age=impact.age;
    ring(impact.x,impact.y,120+age*35,age<12 ? WHITE : impact.colour);
    if(age>6 && age<28)ring(impact.x,impact.y,80+(age-6)*25,CHROME);
    if(age<12)for(int k=0;k<8;k++) {
        int dx=fix::cos16(k*8192),dy=fix::sin16(k*8192),r=160+age*50;
        line(impact.x+dx*r/16384,impact.y+dy*r/16384,
            impact.x+dx*(r+210)/16384,impact.y+dy*(r+210)/16384,impact.colour);
    }
}
static void flightTrail() {
    if(g.owner>=0 || g.phase!=LIVE || (!g.flight && !g.inPlay && !g.shot))return;
    fix::V3 b={g.ball.x,g.ball.y,g.ball.z}; int px,py;xy(b.x,b.y,b.z,px,py);
    for(int k=1;k<=5;k++) {
        int t=k*2,x,y,z=clampi(b.z-g.ball.vz*t-t*(t+1)*3/2,0,6000);
        xy(b.x-g.ball.vx*t,b.y-g.ball.vy*t,z,x,y);
        // A continuous tapered ribbon makes the direction and height legible.
        // Keep its brightest segment beside the ball; the tail falls to plum.
        if(k<3)gfx_line(px,py+1,x,y+1,INK);
        gfx_line(px,py,x,y,k==1 ? WHITE : k<4 ? GOLD : PLUM);
        px=x;py=y;
    }
}
static void impactFlare() {
    if(!impact.life || impact.age>12)return;
    int x,y;xy(impact.x,impact.y,impact.z,x,y);
    int r=4+impact.age,inner=r/2;
    for(int k=0;k<8;k++) {
        int dx=fix::cos16(k*8192),dy=fix::sin16(k*8192);
        gfx_line(x+dx*inner/16384,y+dy*inner/16384,x+dx*r/16384,y+dy*r/16384,impact.age<5 ? WHITE : impact.colour);
    }
    if(impact.age<4) { gfx_hline(x-3,y,7,WHITE);gfx_vline(x,y-3,7,WHITE); }
}
static const char *hint() {
    if (g.phase == CELEBRATE) return g.phaseT > 45 ? "A NEXT" : "";
    if (g.phase == FINAL) return "";
    if (kind == SOCCER) return g.owner >= 0 && g.owner < g.n ? "HOLD A SHOOT  B PASS" : "A TACKLE  MOVE TO BALL";
    if (g.half == 0) return g.inPlay ? "B RISK SECOND BASE" : "<> AIM  A SWING  B BUNT";
    return g.phase == sports::READY ? "<> MOVE  A PITCH  B TYPE" : g.inPlay ? "A DIVE  B THROW" : "GET READY TO FIELD";
}
static void drawTip(uint32_t frame);
// The ground and everyone on it, through the camera set up: play and the title.
static void scene(uint32_t frame, int &bx, int &by) {
    dbg::profStart();
    setupCam(); field(frame);
    impactFloor();
    dbg::prof(2);
    // Sort by projected feet so a runner can cross in front of another.
    uint8_t order[MAXP]; int rows[MAXP];
    for (int i = 0; i < g.n*2; i++) { int x; order[i] = i; xy(g.p[i].x,g.p[i].y,0,x,rows[i]); }
    for (int i = 1; i < g.n*2; i++) for (int j = i; j > 0 && rows[order[j]] < rows[order[j-1]]; j--) { uint8_t k = order[j]; order[j] = order[j-1]; order[j-1] = k; }
    for (int i = 0; i < g.n*2; i++) player(order[i],frame);
    dbg::prof(3);
    fix::V3 b=visualBall();
    xy(b.x,b.y,b.z,bx,by);
    int gx,gy; xy(b.x,b.y,0,gx,gy);
    sphere::shadow(gx+2,gy+1,iso()?4:3,2,INK,0);
    flightTrail();
    sphere::draw(bx*16+8,by*16+8,kind == BASEBALL ? 35 : iso() ? 63 : 47,cam.ballMatrix(g.ball.rot),look(),g.shot ? FX_A : 0);
    impactFlare();
    nearSide();
    dbg::prof(4);
}
static void playRender(uint32_t frame) {
    int bx,by; scene(frame,bx,by);
    if (settings.iso && (bx<5 || bx>122 || by<34 || by>111)) {
        int x=clampi(bx,6,121), y=clampi(by,37,109);
        gfx_fillEllipse(x,y,3,3,INK); gfx_fillEllipse(x,y,2,2,GOLD);
        gfx_pixel(x-1,y-1,WHITE);
    }
    gfx_fillRect(0,0,128,25,INK);
    gfx_hline(0,23,128,PLUM); gfx_hline(0,24,impact.life ? 128 : 41,impact.life ? impact.colour : teamCol(0));
    gfx_hline(87,24,41,teamCol(1));
    text35(3,3,"YOU",teamCol(0)); number(23,3,g.score[0],WHITE);
    text35(88,3,rivals::ROSTER[settings.rival].name,teamCol(1)); number(72,3,g.score[1],WHITE);
    if (kind == BASEBALL) {
        text35(3,13,g.half ? "FIELD" : "BAT",AQUA); number(27,13,g.inning,WHITE);
        text35(38,13,"OUT",CHROME); number(52,13,g.outs,GOLD); text35(64,13,"STR",CHROME); number(78,13,g.strikes,HOT);
        for (int i = 0; i < 3; i++) gfx_fillRect(99+i*8,13,5,5,g.bases & (1 << i) ? GOLD : PLUM);
    } else {
        number(47,3,g.clock/60, g.clock < 600 ? HOT : GOLD);
        bool sudden = !g.clock && g.score[0] == g.score[1];
        centre(sudden ? "NEXT GOAL WINS" : "NEON CUP - 4 ON 4",14,sudden ? GOLD : CHROME);
    }
    gfx_fillRect(0,116,128,12,INK); gfx_hline(0,116,128,PLUM); centre(hint(),120,CHROME);
    if (g.charge) {             // how hard: the longer, the faster the shot
        gfx_fillRect(33,106,62,6,INK); gfx_fillRect(34,107,g.charge,4,g.charge < 40 ? GOLD : HOT); gfx_vline(34+g.charge,105,8,WHITE);
    }
    if (g.phase == sports::READY && kind != BASEBALL) centre("GET READY!",100,GOLD);
    if (kind == BASEBALL && g.phase == sports::READY && g.half == 1) {
        static const char *const pitch[] = {"FASTBALL","CURVE","CHANGEUP"}; text35(4,107,pitch[g.pitchType],GOLD);     // clear of the plate
    }
    drawTip(frame);
    pop::draw(); fx::drawFloats(); fx::drawBanner(); fx::applyShake(25,115);
}
static void ballOnScreen(int &x, int &y) {
    setupCam(); xy(g.ball.x, g.ball.y, g.ball.z, x, y);
    x = clampi(x, 6, 122); y = clampi(y, 32, 110);
}
static void learn(uint8_t tip) { if (!(settings.tips & tip)) { settings.tips |= tip; saveDue = true; } }
// The prompt over the player's head: what A or B does right now, until done once.
static const char *tipText(int &who) {
    uint8_t t = settings.tips; who = g.selected;
    if (g.phase == CELEBRATE || g.phase == FINAL) return nullptr;
    if (kind == BASEBALL) {
        if (g.half == 0 && g.phase == LIVE && !g.inPlay && !g.swung) {
            if (g.assist && fix::iabs((int)g.ball.y - 410) < 300) return "NOW!";
            return t & TIP_ACT ? nullptr : "A SWING";
        }
        if (g.half == 1 && g.phase == sports::READY && !(t & TIP_PITCH)) { who = 1; return "A PITCH"; }
        return nullptr;
    }
    if (g.phase != LIVE) return nullptr;
    if (g.owner >= 0 && g.owner < g.n) {
        who = g.owner;
        return t & TIP_ACT ? nullptr : "A SHOOT";
    }
    if (g.owner >= g.n && !(t & TIP_DEF)) {
        const Player &a = g.p[who], &b = g.p[g.owner];
        return fix::iabs(a.x - b.x) + fix::iabs(a.y - b.y) > 900 ? "CHASE!" : "A TACKLE";
    }
    return nullptr;
}
static void drawTip(uint32_t frame) {
    int who; const char *s = tipText(who);
    if (!s) return;
    bool now = s[strlen(s) - 1] == '!';
    if (!now && frame / 8 % 4 == 0) return;            // a calm blink; a cue stays and flickers
    int x, y; xy(g.p[who].x, g.p[who].y, 0, x, y);
    int w = text35Width(s) + 4;
    x = clampi(x - w / 2, 1, 127 - w); y = clampi(y - 40, 27, 104);
    uint8_t c = now ? (frame / 3 % 2 ? HOT : WHITE) : GOLD;
    gfx_fillRect(x, y, w, 9, NIGHT); gfx_hline(x, y + 9, w, c);
    text35(x + 2, y + 2, s, c);
}
static void mark(uint8_t e, bool big) {         // a ring on the ground and rays at the ball
    impact.x=clampi(g.ball.x,0,W); impact.y=clampi(g.ball.y,0,H); impact.z=clampi(g.ball.z,0,3000);
    impact.age=0;impact.life=big ? 56 : 20;impact.colour=big ? teamCol(g.eventTeam) : GOLD;impact.event=e;
}
static void showEvent() {
    if (!g.event) return;
    uint8_t e = g.event; bool mine = g.eventTeam == 0;
    int bx, by; ballOnScreen(bx, by);
    int fxX = clampi(bx, 16, 112), fxY = clampi(by, 52, 110) - 14;       // the words stay on the pitch
    bool big = e == GOAL || e == HOMER;
    if(big || e==CONTACT || e==STEAL || e==SAVE || e==BLOCK)mark(e,big);
    if (mine) {
        if (e == PASS) learn(TIP_PASS);
        if (e == STEAL) learn(TIP_DEF);
        if (e == SHOT) learn(kind == BASEBALL ? TIP_PITCH : TIP_ACT);
        if (e == CONTACT) learn(TIP_ACT);
    }
    // Small things: a sound and a few dots, no banner.
    if (e == PASS) { sound(Sfx::THROW); pop::burst(bx, by, 3, 14, WHITE); return; }
    if (e == SHOT) {
        if (kind == BASEBALL) { sound(Sfx::THROW); pop::burst(bx, by, 3, 14, WHITE); return; }
        audio::sfx(Sfx::POWER, (uint8_t)(chargeWas > 48 ? 12 : chargeWas / 4));     // the harder, the higher
        pop::burst(bx, by, (uint8_t)(4 + chargeWas / 8), 26, ORANGE);
        if (chargeWas >= 16) fx::shake(5, 1);
        return;
    }
    if (e == CONTACT) {
        sound(Sfx::HIT); pop::burst(bx, by, 10, 40, GOLD); stop = 3; fx::shake(8, 2);
        fx::floatText("CRACK!", fxX, fxY, GOLD); return;
    }
    if (e == WHIFF) {
        if (mine) { sound(Sfx::DENY); fx::floatText("WHIFF", fxX, fxY, CHROME); pop::burst(bx, by, 4, 16, CHROME); }
        else { sound(Sfx::DODGE); fx::floatText("JUKED!", fxX, fxY, GOLD); pop::burst(bx, by, 6, 24, GOLD); }
        return;
    }
    // A shot of yours that the rival stops is a near miss: weaker than a score.
    bool close = e == SAVE && !mine;
    const char *message = close ? "SO CLOSE!" : eventName(e);
    uint8_t life = big ? 100 : close ? 36 : 42;
    fx::BannerStyle style = mine ? fx::B_GOLD : fx::B_RED;
    if (big && mine) {
        // The best moment: a rainbow at the ball, a beat of hitstop, more for a streak.
        if (!(settings.tips & TIP_SCORE)) {
            message = kind == SOCCER ? "FIRST GOAL!" : "FIRST HOMER!"; pop::fountain(64, 100, 16); audio::led(audio::LED_PARTY);
        } else audio::led(audio::LED_TRIPLE);
        learn(TIP_SCORE);
        if (++streak >= 2) {
            char b[10]; char *q = fmtStr(b, "x"); q = fmtInt(q, streak); fmtStr(q, " STREAK");
            fx::floatText(b, 64, 58, GOLD);
        }
        pop::rainbow(bx, by, (uint8_t)(14 + (streak > 4 ? 4 : streak) * 3));
        style = fx::B_RAINBOW; stop = 8; fx::shake(18, 4); pal::flash(NIGHT, 0x625, 4);
        audio::sfx(Sfx::ROUND, (uint8_t)(streak > 5 ? 10 : (streak - 1) * 2));
    } else if (big) {
        streak = 0; pop::rainbow(bx, by, 8);
        stop = 4; fx::shake(10, 2); sound(Sfx::HIT);
    } else if (close) {
        style = fx::B_CYAN; pop::burst(bx, by, 8, 30, WHITE); fx::shake(6, 2); sound(Sfx::CATCH);
    } else if (e == STEAL || e == BLOCK || e == OUT) {
        stop = 3; fx::shake(8, 2); sound(Sfx::HIT);
        pop::burst(bx, by, 9, 32, mine ? AQUA : HOT);
    } else {
        sound(Sfx::CATCH);
        pop::burst(bx, by, 7, 26, e == STRIKE || e == FOUL ? CHROME : e == SAVE ? WHITE : GOLD);
    }
    fx::banner(message, style, 36, life);
}
// The title is the game itself: the computer plays both sides, in silence, on
// its own seed. A match starts from start() again, so nothing of this carries over.
static uint32_t titleSeed;
static void titleStart() {
    start(g, kind, kind == SOCCER ? 165 : 230, 160, 120, titleSeed); g.cpu = true; g.phaseT = 70;
    cameraX = 3000; impact.life = 0; fx::clear(); pop::clear(); neon::setCycle(neon::SWEEP);
    screen = TITLE;
}
static void titleUpdate() {
    if (g.phase == FINAL) titleStart();
    tick(g, Pad{0,0,false,g.phase == CELEBRATE && g.phaseT > 80,false});
    if (g.phase == sports::READY && g.phaseT < 50) g.phaseT = 50;       // no long waits between plays
    cameraX += ((kind == BASEBALL ? 2000 + g.ball.x / 3 : clampi(g.ball.x, 1650, W - 1650)) - cameraX) / 12;
    uint8_t e = g.event;
    if (e == GOAL || e == HOMER || e == CONTACT) {
        int bx, by; ballOnScreen(bx, by); mark(e, e != CONTACT);
        if (e == CONTACT) pop::burst(bx, by, 10, 40, GOLD); else pop::rainbow(bx, by, 20);
    }
}
void begin(Kind k, uint32_t magic) {
    kind = k; saveMagic = magic; Settings s;
    titleSeed = k == SOCCER ? 41 : 2;           // both open well: a goal, a home run
    if (save::load(saveMagic,SAVE_VERSION,s)) settings = s;
    if (settings.rival > 5) settings.rival = 5;
    if (settings.level > 2) settings.level = 1;
    settings.iso = !!settings.iso; settings.sound = !!settings.sound;
    audio::begin(SOUNDS,(uint8_t)Sfx::COUNT,settings.sound);
    neon::begin(neon::GRASS);
    // Material ramps: cut turf, and the diamond's cooler grass. Stadium and
    // jersey neon keeps the collection's identity above these calm planes.
    static const uint16_t surface[2][3]={{0x163,0x285,0x5B7},{0x263,0x485,0x8B6}};
    for(int i=0;i<3;i++)pal::setFx(SURF_DK+i,surface[kind][i]);
    if(kind==BASEBALL)pal::setFx(ORANGE,0xA53);   // quiet infield clay; the white ball remains the focal point
    titleStart();
}
static void toMenu() { screen = MENU; cursor = 4; neon::setCycle(neon::SWEEP); }
static void result() {
    screen = RESULT; screenT = 0; saveDue = true;
    if (g.score[0] > g.score[1]) {
        ++settings.wins; sound(Sfx::WIN);
        pop::fountain(64, 92, 30); neon::setCycle(neon::STROBE); audio::led(audio::LED_PARTY);
    }
    else if (g.score[0] < g.score[1]) { ++settings.losses; sound(Sfx::LOSE); }
}
void update() {
    neon::tick(); fx::update(); pop::update(); ++screenT;
    if(impact.life) { --impact.life; ++impact.age; }
    bool a = chgame.justPressed(A_BUTTON), b = chgame.justPressed(B_BUTTON), go = chgame.justPressed(START_BUTTON);
    if (screen == TITLE) { titleUpdate(); if (a || go) { toMenu(); sound(Sfx::SELECT); } return; }
    if (screen == MENU) {
        if (chgame.repeat(UP_BUTTON)) cursor = (cursor+4)%5;
        if (chgame.repeat(DOWN_BUTTON)) cursor = (cursor+1)%5;
        int d = chgame.justPressed(RIGHT_BUTTON) ? 1 : chgame.justPressed(LEFT_BUTTON) ? -1 : 0;
        if (d && cursor < 4) {
            if (!cursor) settings.rival = (settings.rival+6+d)%6;
            if (cursor == 1) settings.level = (settings.level+3+d)%3;
            if (cursor == 2) settings.iso = !settings.iso;
            if (cursor == 3) { settings.sound = !settings.sound; audio::begin(SOUNDS,(uint8_t)Sfx::COUNT,settings.sound); }
            saveDue = true; sound(Sfx::CURSOR);
        }
        if (a) { if (cursor == 4) startMatch(); else cursor = 4; }
        if (b) titleStart();
        return;
    }
    if (screen == VERSUS) { if (screenT > 150 || (screenT > 8 && a)) { screen = PLAY; screenT = 0; sound(Sfx::WHISTLE); } return; }
    if (screen == PAUSE) {
        if (chgame.repeat(UP_BUTTON)) cursor = (cursor+3)%4;
        if (chgame.repeat(DOWN_BUTTON)) cursor = (cursor+1)%4;
        if (b || go) screen = PLAY;
        if (a) {
            if (!cursor) screen = PLAY;
            else if (cursor == 1) { settings.iso = !settings.iso; saveDue = true; }
            else if (cursor == 2) startMatch();
            else toMenu();
        }
        return;
    }
    if (screen == RESULT) { if (screenT > 30) { if (a) startMatch(); else if (b) toMenu(); } return; }
    if (go) { screen = PAUSE; cursor = 0; return; }
    if (chgame.justPressed(SELECT_BUTTON)) { settings.iso = !settings.iso; saveDue = true; }
    queuedA |= a; queuedB |= b;
    if (stop) { --stop; return; }
    Pad pad = {(int8_t)((int)chgame.pressed(RIGHT_BUTTON)-(int)chgame.pressed(LEFT_BUTTON)),
        (int8_t)((int)chgame.pressed(UP_BUTTON)-(int)chgame.pressed(DOWN_BUTTON)),chgame.pressed(A_BUTTON),queuedA,queuedB};
    // An early A at the kick-off is kept until the play can start, not lost.
    if (!(g.phase == sports::READY && kind != BASEBALL && g.phaseT <= 15)) queuedA = false;
    queuedB = false;
    uint8_t was = g.phase; chargeWas = g.charge;
    tick(g,pad);
    followCamera();
    if (was != g.phase) queuedA = false;
    showEvent();
    // A ball in flight on a shot or a hit leaves sparks.
    if (g.phase == LIVE && g.owner < 0 && (g.shot || g.inPlay) && (g.ticks & 1)) {
        int bx, by; ballOnScreen(bx, by); pop::trail(bx, by, kind == BASEBALL ? GOLD : ORANGE);
    }
    if (g.phase == FINAL) {
        // Time ran out in open play: a whistle and a beat before the result.
        // (A deciding goal or out has had its celebration.)
        if (was == LIVE) { over = 75; sound(Sfx::WHISTLE); fx::banner("FULL TIME!",fx::B_GOLD,36,75); }
        else if (!over || !--over) result();
    }
}
void render(uint32_t frame) {
    if (saveDue) { save::store(saveMagic,SAVE_VERSION,settings); saveDue = false; }
    if (screen == TITLE) {
        int bx, by; scene(frame, bx, by); pop::draw();
        hud::logo(LOGO, 7); hud::pressA(118, frame); return;
    }
    if (screen == PLAY) { playRender(frame); return; }
    if (screen == PAUSE) {
        playRender(frame); panel(16,38,96,65,3,NIGHT,AQUA);
        static const char *const items[] = {"RESUME","CHANGE VIEW","RESTART","QUIT"};
        for (int i = 0; i < 4; i++) centre(items[i],46+i*13,i == cursor ? GOLD : WHITE);
        return;
    }
    gfx_clear(NIGHT);
    for (int y = 48; y < 128; y += 12) gfx_hline(0,y,128,PLUM);
    for (int x = -128; x < 256; x += 24) gfx_line(64,43,x,128,PLUM);
    if (screen == MENU) {
        hud::logo(LOGO, 4);
        rivals::portrait(settings.rival,52,37,rivals::CALM);
        // the record, either side of the rival
        text35(18,44,"WON",CHROME); number(20,52,settings.wins,GOLD);
        text35(94,44,"LOST",CHROME); number(96,52,settings.losses,GOLD);
        static const char *const levels[] = {"EASY","CLUB","PRO"};
        static const char *const labels[] = {"RIVAL","LEVEL","VIEW","SOUND"};
        const char *values[] = {rivals::ROSTER[settings.rival].name,levels[settings.level],settings.iso ? "ACTION" : "FULL FIELD",settings.sound ? "ON" : "OFF"};
        for (int i = 0; i < 5; i++) {
            int y = 66+i*12; bool on = i == cursor;
            if (on) panel(12,y-3,104,11,1,PLUM,FX_A);
            if (i == 4) { centre("PLAY!",y,on ? GOLD : AQUA); break; }
            int x = 106-text35Width(values[i]);
            text35(18,y,labels[i],on ? WHITE : CHROME); text35(x,y,values[i],on ? GOLD : WHITE);
            if (on) { text35(x-6,y,"<",AQUA); text35(109,y,">",AQUA); }
        }
        return;
    }
    if (screen == VERSUS) {
        hud::neonTitle("YOU VS",64,8,3);
        rivals::portrait(settings.rival,40,34,rivals::CALM,512);
        centre(rivals::ROSTER[settings.rival].name,87,teamCol(1));
        centre(rivals::bark(settings.rival,rivals::HELLO,0),98,WHITE);
        centre(kind == BASEBALL ? "3 INNINGS - AUTO RUNNERS" : "MOVE - PASS - SCORE!",114,GOLD); return;
    }
    bool won = g.score[0] > g.score[1], tie = g.score[0] == g.score[1];
    hud::neonTitle(tie ? "DRAW" : won ? "YOU WIN!" : g.score[1] - g.score[0] == 1 ? "SO CLOSE!" : "REMATCH?",64,10,3);
    rivals::portrait(settings.rival,40,35,tie ? rivals::CALM : won ? rivals::CROSS : rivals::HAPPY,512);
    number(35,89,g.score[0],teamCol(0)); centre("-",89,CHROME); number(82,89,g.score[1],teamCol(1));
    centre(tie ? "NOTHING IN IT." : rivals::bark(settings.rival,won ? rivals::LOSE : rivals::WIN,0),102,GOLD);
    centre("A AGAIN  B MENU",117,WHITE);
    pop::draw();
}
bool debugCommand(char cmd, const char *args) {
#if CHGAME_DEBUG
    if (cmd == 'I') {          // camera telemetry for simulator framing checks
        char buf[80], *p = fmtStr(buf,"CAM ");
        int v[] = {cameraX,cameraY,cameraScale};
        for (int i = 0; i < 3; i++) { p = fmtInt(p,v[i]); *p++ = ' '; }
        fmtStr(p,"\n"); dbg::print(buf); return true;
    }
    if (cmd == 'H') {
        char buf[100], *p = fmtStr(buf,"STATE ");
        int v[] = {screen,g.phase,g.score[0],g.score[1],g.clock,g.inning,g.half,g.owner,g.event,g.possession,g.p[0].x,g.p[2].x,g.p[3].x};
        for (int i = 0; i < 13; i++) { p = fmtInt(p,v[i]); *p++ = ' '; }
        fmtStr(p,"\n"); dbg::print(buf); return true;
    }
    if (cmd == 'C') { autoplay = args[0] != '0'; g.cpu = autoplay; return true; }
    if (cmd == 'E') {           // E <event> [team]: show an event's feedback (scripts)
        int e = 0; const char *q = args; while (*q >= '0' && *q <= '9') e = e * 10 + *q++ - '0';
        g.event = (uint8_t)e; g.eventTeam = q[0] == ' ' && q[1] == '1'; showEvent(); return true;
    }
    if (cmd == 'J') {
        if (args[0] == 'P') {   // JP[seed]: a match, a chosen one if a seed is given
            uint32_t n = 0; for (const char *q = args + 1; *q >= '0' && *q <= '9'; q++) n = n * 10 + *q - '0';
            if (n) seed = n - chgame.frameCount;
            startMatch();
        }
        if (args[0] == 'G') screen = PLAY;
        if (args[0] == 'M') toMenu();
        if (args[0] == 'T') { if (args[1]) { titleSeed = 0; for (const char *q = args+1; *q >= '0' && *q <= '9'; q++) titleSeed = titleSeed*10+*q-'0'; } titleStart(); }
        if (args[0] == 'V') settings.iso = !settings.iso;
        if (args[0] == 'L') { g.clock = 60; g.phase = LIVE; g.score[0] = 1; g.score[1] = 0; } // the last second, 1-0 up
        if (args[0] == 'R') { g.score[0] = args[1]-'0'; g.score[1] = args[2]-'0'; result(); } // the result of a 2-3, say
        if (args[0] == 'O') { g.outs = 2; g.strikes = 2; g.inning = 3; } // two out, two strikes in the third
        return true;
    }
#else
    (void)cmd; (void)args;
#endif
    return false;
}
}
