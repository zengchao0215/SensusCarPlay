#pragma once
// Wired recovery policy, independent of sockets and the IHU. For half a minute it asks as often as at the
// first connection, then ever more slowly, and at the ceiling for as long as the phone is plugged in.
// Tick arithmetic is wrap-safe and the backoff counter saturates.
namespace reconnect {
struct Wired {
    enum : unsigned { Settle=3000, Stable=30000, Fast=30000, Accepted=8000, Refused=1500, BackoffSteps=5, Ceiling=30000 };
    bool started=false, wasLive=false, wasBusy=false, asked=false;
    unsigned liveAt=0, quietAt=0, firstAsk=0, lastAsk=0, delay=0, steps=0;      // steps: of the slow part

    void reset() { asked=false; delay=0; steps=0; }

    void observe(unsigned now,bool live,bool joined,bool discovered) {
        const bool busy=live || joined;
        if(live) {
            if(!wasLive) liveAt=now;
            started=true;
            if(now-liveAt>=Stable) reset();
        }
        if(busy || wasBusy) quietAt=now;
        if(!discovered) reset();                          // unplugged: when it is back it is asked at once
        wasLive=live; wasBusy=busy;
    }

    bool mayAsk(unsigned now,bool ready,bool joined,bool live,bool stopping) const {
        return started && ready && !joined && !live && !stopping &&
            now-quietAt>=Settle && (!asked || now-lastAsk>=delay);
    }

    void attempted(unsigned now,bool accepted) {
        if(!asked) { asked=true; firstAsk=now; }
        lastAsk=now;
        // An HTTP acknowledgement is not a completed session. Give the phone time to join.
        const unsigned usual=accepted ? Accepted : Refused;
        if(!steps && now-firstAsk<Fast) { delay=usual; return; }
        if(steps<BackoffSteps) ++steps;
        unsigned next=Settle<<(steps-1);
        if(next>Ceiling) next=Ceiling;
        if(next<usual) next=usual;
        if(next>delay) delay=next;
    }
};
}
