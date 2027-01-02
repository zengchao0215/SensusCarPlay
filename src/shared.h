#pragma once
// What the receiver and the app share: the pictures for the middle screen, the finger,
// and how far the receiver is. Both open it by name; it lives while one of them does.
#include "status.h"
#include "queue.h"
namespace shared {
// Sound on its way: one side puts, the other takes. turn goes up with every new stream.
struct Sound { enum : unsigned { Size=1u<<16 }; unsigned turn,on,kind,call,rate,channels,in,out; short data[Size]; };    // kind: 1 music, 2 speech, 3 other
// App -> receiver: the place granted by the radio. Receiver -> app: the phone's confirmed area.
// Hidden in 'confirmed' means the regular, full-only session. Unknown keeps full
// video available, but we cannot yet tell which rectangle would get a touch.
// The open tile is 748 x 576. The radio takes the touches in its upper 179 lines, and that cannot be changed: our title covers them (main.qml),
// and the picture fills the 397 lines below it, where every touch is the phone's.
// The phone has one scale for all its layouts: the smallest needs 240 points of height. With 397 lines it went from 2 down to 1.65, on the whole
// screen too: smaller icons and bar (its own log, logi68). So the picture for the tile is made larger, 912 x 484, and drawn smaller, in the same
// shape. Canvas: the width of the picture that holds both; the whole screen takes the left 748 of it, and is drawn line for line.
enum : unsigned { Hidden=0, Whole=1, Tile=2, Unknown=3, Canvas=912, TileHeight=484, MainWidth=748, MainHeight=856 };
// Keep decoding during a visible resize, but present only the agreed rectangle.
struct MainVideo { bool decode,show; };
static inline MainVideo mainVideo(unsigned place,unsigned confirmed) {
    if(place==Whole) return {true,confirmed!=Tile};
    if(place==Tile) return {confirmed==Whole || confirmed==Tile,confirmed==Tile};
    return {false,false};
}
// One request from the phone to the window. The dock expands the tile, the app icon opens Settings.
enum : unsigned { Expand=1, OpenSettings=2 };
enum : unsigned { Light=1, Dark=2 };
struct Area {
    enum : unsigned { MicSize=1u<<14 };
    unsigned queue[6]; unsigned char ring[projection::Queue::Capacity];      // as queue.h reads it
    unsigned stop,wantMain,fingers,finger[64];           // fingers: how many were put; x | y<<10 | down<<20 | id<<23 (id: which of the two)
    unsigned keys,key[8];                                // the car's buttons for the phone, put like the fingers: 3 play or pause, 4 next, 5 previous
    check::Status status;
    Sound sound[2];                                      // the main one, and directions
    unsigned soundReady,soundError,source,taken,returned,gaps,cuts;      // source: what the car plays, as its own CarPlay is told (quiet.h). taken: how often another source took the car's sound away; returned: how often it came back on its own
    unsigned duck;                                       // since when the phone wants its music softer for a voice, 0: it does not (session.h)
    unsigned duckMs; int duckTo;                         // how fast, and to how many decibels, 1: not said
    unsigned routed,asked;                               // route.h: the radio can be asked for CarPlay as its source; when it was, 0 never
    unsigned window;                                     // the last sign of the app's window: the radio may close it (reopen.h)
    unsigned seen;                                       // it is on the screen
    unsigned wantFull;                                   // goes up when the window shall come on the whole screen (reopen.h)
    unsigned letting;                                    // since when the car's Bluetooth is letting go of the phone, 0: it has, or nobody asked (release.h, wheel.h)
    unsigned serving;                                    // the last sign of the receiver that the radio has started (boot.h)
    unsigned opened,reloaded,regain;                     // when the window was opened anew after a choice, when the radio was told to read its tiles anew (reopen.h), 0 never; how often the source is to be asked back (voice.h)
    unsigned moved;                                      // when the window last came to a place on the screen (main.cpp)
    unsigned calls;                                      // that went to another output (voice.h)
    struct { unsigned stop,step,error,beat,done,hotspot,devices,knocks,tries,way,far; } blue; // CarPlay without a cable (bluetooth.h, hotspot.h)
    // on: the app wants it without a cable. The rest is what the phone is told of the receiver; known: it is there
    struct { unsigned on,known,port; char id[40],mac[18]; unsigned char number[6]; } air;
    unsigned across;                                     // how much of the width of its picture the phone uses, 0: not said (session.h)
    unsigned place,confirmed,viewRequest;
    unsigned micMode;                                     // the microphone is set up for a call (voice.h); to be undone
    unsigned allowed;                                     // CarPlay was asked for on the centre screen, also with "Driver display only" (only.h)
    unsigned borrowed;                                    // for which kind of sound the radio holds its own back (lent.h); to be given back
    unsigned micRate,micIn,micOut; short mic[MicSize];   // micRate: 0, the phone does not listen
    unsigned theme;                                      // app -> receiver: 0 before startup, 1 light, 2 dark
    unsigned chosen;                                     // app -> receiver: another one with each choice for the driver display (cluster.h)
};
static Area *area;
// Use a spare queue word and the unused time field of each picture. Low
// bits identify the layout, higher bits distinguish a quick round trip.
static inline unsigned tag() { return area ? __atomic_load_n(&area->queue[5],__ATOMIC_ACQUIRE) : 0; }
static inline void configuration(unsigned shape) {
    unsigned old=tag();
    if((old&3)!=shape) __atomic_store_n(&area->queue[5],((old&~3u)+4)|shape,__ATOMIC_RELEASE);
}
static inline unsigned theme() { return __atomic_load_n(&area->theme,__ATOMIC_ACQUIRE); }
#ifndef TEST
static bool open() {
    if(area) return true;
    HANDLE lib=LoadLibraryW(L"coredll.dll");
    auto create=lib ? (HANDLE(*)(HANDLE,void*,DWORD,DWORD,DWORD,const wchar_t*))GetProcAddressW(lib,L"CreateFileMappingW") : 0;
    auto map=lib ? (void*(*)(HANDLE,DWORD,DWORD,DWORD,DWORD))GetProcAddressW(lib,L"MapViewOfFile") : 0;
    if(!create || !map) return false;
    HANDLE h=create(INVALID_HANDLE_VALUE,0,4,0,sizeof(Area),L"SensusCarPlayArea33");
    if(h && h!=INVALID_HANDLE_VALUE) area=(Area*)map(h,6,0,0,sizeof(Area));
    if(!area) ihu_log(L"[shared] no memory, error %u",GetLastError());
    return area!=0;
}
#else
static bool open();
#endif
// ---- the receiver's side of the queue
static void clear() {
    __atomic_store_n(&area->queue[0],0u,__ATOMIC_RELEASE);
    unsigned *r=(unsigned*)area->ring;
    for(unsigned i=0;i<sizeof area->ring/4;i++) r[i]=0;    // an old picture would be found again
    for(unsigned i=1;i<6;i++) area->queue[i]=0;
    __atomic_store_n(&area->queue[0],(unsigned)projection::Queue::Magic,__ATOMIC_RELEASE);
}
// The receiver has gone, or begins: nobody else ends the sound and the microphone of the one before
static void hush() {
    for(Sound &s:area->sound) __atomic_store_n(&s.on,0u,__ATOMIC_RELEASE);
    area->micRate=0; area->duck=0;
}
// data: aligned to four bytes, the parts with their lengths in front
static bool put(const void *data,unsigned n) {
    using Word=unsigned __attribute__((may_alias));
    const unsigned most=projection::Queue::Capacity,words=(n+3)/4;
    if(n<5 || n>most/4) return false;
    unsigned at=area->queue[1]%most;
    auto word=[&](unsigned v) { *(Word*)(area->ring+at)=v; at+=4; if(at==most) at=0; };
    word(8); word(tag()); word(0); word(n);
    const Word *from=(const Word*)data;
    for(unsigned i=0;i<words;i++) word(from[i]);
    __atomic_store_n(&area->queue[1],at,__ATOMIC_RELEASE);
    return true;
}
// ---- the app's side of the finger
static void press(unsigned v) {
    const unsigned n=area->keys;
    area->key[n%8]=v;
    __atomic_store_n(&area->keys,n+1,__ATOMIC_RELEASE);
}
// The voice button on the wheel, within the receiver only: 2 held, 3 let go, as the phone counts them (session.h)
static volatile unsigned talks,talk[8];
static void speak(unsigned v) { const unsigned n=talks; talk[n%8]=v; __atomic_store_n(&talks,n+1,__ATOMIC_RELEASE); }
static void touch(unsigned v) {
    const unsigned n=area->fingers;
    area->finger[n%64]=v;
    __atomic_store_n(&area->fingers,n+1,__ATOMIC_RELEASE);
}
}
