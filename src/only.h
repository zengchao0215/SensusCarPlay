#pragma once
// "Driver display only": the phone's map goes to the driver display, and the centre screen stays with whatever is on it. The phone still
// sends the picture for the centre, as it gives no map without it, but it is neither decoded nor shown, and the car is not asked for the
// whole screen. Our window stays open: it plays the sound. CarPlay comes to the centre when it is asked for, by the button in the app or
// by "Apple CarPlay" on the driver display, and stays allowed until the phone has gone. That it is allowed stands in shared.h: the radio
// may end our window with that very choice and open it anew (reopen.h).
namespace only {
enum : unsigned { Break=10000 };                          // ms: a shorter break in the connection changes nothing
static inline bool held(bool on,unsigned allowed) { return on && !allowed; }
// The receiver's side. True while the phone has been away for so long that CarPlay has to be asked for again
struct Away {
    unsigned at=0;
    bool look(bool with,unsigned now) {
        if(with) at=0; else if(!at) at=now|1;
        return at && (int)(now-at)>=(int)Break;
    }
};
// True once when the phone has come, and not only after a short break. Two looks may fall into the same millisecond, and at|1 lies one
// ahead of it: counted without a sign that was "long ago", and a phone that had been there all the time came anew, again and again.
struct Coming {
    unsigned at=0;
    bool look(bool with,unsigned now) {
        if(!with) return false;
        const bool fresh=!at || (int)(now-at)>(int)Break;
        at=now|1;
        return fresh;
    }
};
}
