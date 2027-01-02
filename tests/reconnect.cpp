#include "../src/reconnect.h"
#include <cassert>
#include <cstdio>
#include <vector>
using reconnect::Wired;

// Asks whenever it may, as finder.h does every 100 ms, and returns when that was, in ms after `from`.
static std::vector<unsigned> asks(Wired &r,unsigned from,unsigned ms,bool accepted) {
    std::vector<unsigned> at;
    for(unsigned t=0;t<ms;t+=100) {
        r.observe(from+t,false,false,true);
        if(r.mayAsk(from+t,true,false,false,false)) { r.attempted(from+t,accepted); at.push_back(t); }
    }
    return at;
}
static Wired ended(unsigned at) {                         // a session that ended then
    Wired r;
    r.observe(at-40000,true,true,true);
    r.observe(at-100,true,true,true);
    return r;
}
int main() {
    {
        Wired r;
        r.observe(0,false,false,true);
        assert(!r.mayAsk(10000,true,false,false,false));  // First connection uses the existing policy.
        r.observe(10000,true,true,true);
        assert(!r.mayAsk(20000,true,true,true,false));
        r.observe(11000,false,false,true);
        assert(!r.mayAsk(13999,true,false,false,false) && r.mayAsk(14000,true,false,false,false));
        assert(!r.mayAsk(14000,true,false,false,true));   // Manual Stop wins.
        assert(!r.mayAsk(14000,false,false,false,false));
    }
    for(unsigned start:{100000u,0xffffc000u,0xfffff000u}) {        // also where the clock begins anew
        // Refused: every 1.5 s for half a minute, then 3, 6, 12, 24 and 30 s apart.
        Wired r=ended(start);
        auto at=asks(r,start,200000,false);
        unsigned i=0;
        assert(at[0]==3000);
        for(;at[i]<33000;i++) assert(at[i+1]-at[i]==1500);
        for(unsigned gap:{3000u,6000u,12000u,24000u,30000u,30000u}) { assert(at[i+1]-at[i]==gap); ++i; }
        // Accepted, but it never joins: 8 s each time, then slower as well.
        r=ended(start);
        at=asks(r,start,200000,true);
        const unsigned expect[]={3000,11000,19000,27000,35000,43000,51000,63000,87000,117000,147000,177000};
        assert(at.size()==sizeof expect/sizeof *expect);
        for(i=0;i<at.size();i++) assert(at[i]==expect[i]);
        // It never gives up, and never asks more often than at the ceiling.
        at=asks(r,start+200000,3000000,true);
        assert(at.size()==100 && r.steps==Wired::BackoffSteps && r.delay==Wired::Ceiling);
        // Unplugged for a moment: asked as soon as it is back, and quickly again.
        unsigned t=start+3200000;
        r.observe(t,false,false,false);
        at=asks(r,t+1000,20000,false);
        assert(at.size()>10 && at[0]==0 && at[1]==1500);
    }
    {
        // A short session or an incomplete transport does not start the quick part anew, a lasting one does.
        Wired r=ended(100000);
        asks(r,100000,200000,false);
        unsigned t=300000;
        const unsigned last=r.lastAsk;
        r.observe(t,false,true,true); r.observe(t+500,true,true,true); r.observe(t+1000,false,false,true);
        assert(r.steps==Wired::BackoffSteps && !r.mayAsk(last+Wired::Ceiling-1,true,false,false,false));
        r.observe(t+40000,true,true,true); r.observe(t+69999,true,true,true); assert(r.steps);
        r.observe(t+70000,true,true,true); assert(!r.steps && !r.asked);
        // Unplugged while the connection is still seen: the phone is back before it has settled.
        asks(r,t+71000,100000,false); assert(r.steps);
        t+=171000;
        r.observe(t,false,true,false); r.observe(t+500,false,true,true); r.observe(t+1000,false,false,true);
        assert(!r.mayAsk(t+3999,true,false,false,false) && r.mayAsk(t+4000,true,false,false,false));
    }
    std::puts("wired reconnect policy: passed");
}
