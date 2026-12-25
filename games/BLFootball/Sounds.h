// BLFootball's sound effects: the hut, the hits, the whistle, the crowd.
#pragma once
#include <CHGame.h>

enum class Sfx : uint8_t {
    CURSOR, SELECT, DENY, PAGE,
    HUT,        // the snap count
    THROW,      // a pass or a lateral leaving his hand: a spiral whirring up
    CATCH,
    BREAK, TACKLE, BIGHIT, CRUSH, PERFECT,  // the hit: the tier table's rows, in this order (BREAK: you broke it)
    SACK, SACKED,                           // you sacked them; you were sacked
    PILE,       // a body lands on the pile (raised 3 semitones a layer)
    DIVE,       // the "hup" of a dive
    LOCK,       // a diver's aim locks on your carrier: press B now
    ANKLES,     // the perfect juke: two zips and a chime
    LAND,       // a belly flop, a tumble's landing
    JUKE,       // a plain juke: one zip up and back
    WHISTLE, KICK, FIRST, TD, TURNOVER,
    WIN, LOSE, COIN,
    BOOST,      // a B tap: a low, short kick
    CHARGE,     // the drift is charged (the dust turns rainbow): a two-note ting
    ZOOM2, ZOOM3,   // a B tap at speed: BOOST under 900, ZOOM2 to 1,400, ZOOM3 above (the zoom rises)
    SCREECH,    // drifting: the shoes on the turf, every 8 ticks
    BLAMMO,     // the scorer into the wall past the end zone: a crackle, three booms, a whoosh, a fanfare
    // (new ones go last: the scripts read the ids off the H line)
    BOUNCED,    // a break off your hitter: a bonk and a boing sagging down
    LATE,       // a late hit on you: a thud and the buzzer
    WHIFF,      // your dive missed: a slide whistle down and a plop
    SWAT,       // a pass swatted down: a thwack and a tink
    KICKP,      // the perfect kick (the meter's top notch): a thoomp, a zing, three rising dings
    LAUNCH,     // your charged drift fired: a revving whoosh
    COUNT
};

extern const audio::Effect SOUNDS[(int)Sfx::COUNT];
