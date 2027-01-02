// The request for the whole screen, with a car that loses some
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include "../src/full.h"
#include "../src/only.h"
int main() {
    for(unsigned start:{1000u,0xfffffe00u}) for(unsigned lost=0;lost<8;lost++) {     // also where the clock begins anew
        FullScreen f; f.opened(start);
        unsigned asks=0,t=0; bool full=false;
        for(;t<30000 && !full;t+=20) if(f.ask(start+t) && asks++==lost) { full=true; f.there(); }
        assert(full && asks==lost+1 && t<=500+2000*lost+40);
        for(;t<60000;t+=20) assert(!f.ask(start+t));     // and then it is left alone: Home works
    }
    FullScreen f; f.opened(0); unsigned n=0; for(unsigned t=0;t<60000;t+=20) n+=f.ask(t); assert(n==8);      // it never does: an end
    f.touched(60000); assert(f.ask(60000) && !f.ask(60020) && f.ask(62000));
    f.begins(62010); assert(!f.ask(65000) && !f.stuck(65000) && f.stuck(68100) && f.ask(68100)); f.begins(68200); f.ends(); assert(!f.stuck(90000) && f.ask(90000));
    f.there(); assert(!f.ask(99000));
    // A touch while the car has not said that a move is over
    f.begins(100000); f.touched(100100); assert(f.ask(100100)); f.there();
    // A phone comes: once the app is in its tile it is asked for, soon after; long afterwards it is left alone
    f.came(200000); assert(!f.ask(203000) && f.ask(203500)); f.there(); assert(!f.ask(204000) && !f.ask(206000)); f.came(300000); assert(!f.ask(308100) && !f.ask(309000));
    // The driver display only: held until CarPlay is asked for, and again once the phone has really gone
    assert(!only::held(false,0) && !only::held(false,1) && only::held(true,0) && !only::held(true,1));
    for(unsigned at:{1000u,0xfffffe00u}) {
        only::Away a; assert(!a.look(true,at) && !a.look(false,at+100) && !a.look(false,at+9000) && !a.look(true,at+9500));
        assert(!a.look(false,at+10000) && !a.look(false,at+19000) && a.look(false,at+20100) && a.look(false,at+30000) && !a.look(true,at+31000));
    }
    // A phone that stays is new once, however often it is looked at: twice in the same millisecond, too, and where the clock begins anew
    for(unsigned at:{1000u,1001u,0xfffffe00u}) {
        only::Coming c; unsigned n=0; for(unsigned t=0;t<60000;t++) { n+=c.look(true,at+t); n+=c.look(true,at+t); }
        assert(n==1 && !c.look(false,at+60100) && !c.look(true,at+69000) && !c.look(false,at+70000) && c.look(true,at+80000) && !c.look(true,at+80000));
    }
    puts("OK");
}
