#pragma once
#include "restore.h"
// The car's sound for a short while, as the radio's own CarPlay asks for it: for a phone call, the assistant and
// other short sounds. The radio then quiets what is playing and lets it go on afterwards. It needs no media app.
// Found by looking at how that program behaves; the code is our own. The answer comes as a message. It may go to
// the radio's own CarPlay instead of us, so nobody depends on it: it is only waited for a moment and written down.
namespace lent {
enum : unsigned { Phone=0x11, Speech=0x12, Notice=0x13, Other=0x14 };  // the kinds of sound the radio tells apart
enum : unsigned { CarPlay=0x23, Room=0x2000, NoMessage=3 };
static int (*status)(int,unsigned char,unsigned short,unsigned short);
static int (*statusTo)(int,unsigned char,unsigned short,unsigned short,unsigned short,short);     // the same with milliseconds and decibels
static void *(*instance)(),(*make)(void*),*(*queue)(void*);
static int (*open)(void*,const wchar_t*,unsigned,unsigned),(*receive)(void*,unsigned char*,unsigned,unsigned*,unsigned);
alignas(8) static unsigned face[512],box[64];            // objects of the radio's, with more room than they take
static volatile unsigned want,have,done,answers;         // have: what the radio was asked for and has not been told the end of
static volatile int result;
static bool looked,usable,opened;
static bool library() {
    HANDLE i=LoadLibraryW(L"IPILib.dll"),s=LoadLibraryW(L"NStandardLib.dll");
    const struct { HANDLE from; void *to; const wchar_t *name; } all[]={
        {i,&status,L"?GetSoundOutStatus@IPI_HMIManager@@SA?AW4IPI_RESULT@@JEGG@Z"},{i,&instance,L"?GetInstance@IPI_ExternalInterface@@KAPAV1@XZ"},{i,&make,L"??_FIPI_ExternalInterface@@QAAXXZ"},
        {s,&queue,L"??0NProcMsgReceiver@@QAA@XZ"},{s,&open,L"?Create@NProcMsgReceiver@@QAAHPB_WKG@Z"},{s,&receive,L"?ReceiveMsg@NProcMsgReceiver@@QAA?AW4NPROC_MSG_RESULT@@PAEKPAKK@Z"}};
    for(auto &a:all) { void *p=a.from ? (void*)GetProcAddressW(a.from,a.name) : 0; if(!p) { ihu_log(L"[lent] the radio has no %s",a.name); return false; } memcpy(a.to,&p,sizeof p); }
    { void *p=(void*)GetProcAddressW(i,L"?GetSoundOutStatus@IPI_HMIManager@@SA?AW4IPI_RESULT@@JEGGGF@Z"); memcpy(&statusTo,&p,sizeof p); if(!p) ihu_log(L"[lent] the radio cannot be told how much to turn down"); }
    if(!instance()) make(face);
    const unsigned *me=(const unsigned*)instance();       // +4 the number of this process; +0x84 its queue, if it has one
    if(!me) { ihu_log(L"[lent] there is no way to ask"); return false; }
    if(me[0x84/4]) ihu_log(L"[lent] this program has a queue already: the answers go there");
    else {
        static wchar_t name[40];
        wsprintfW(name,L"ipi_server_%X",me[1]);
        queue(box);
        opened=open(box,name,Room,1)!=0;
        if(!opened) ihu_log(L"[lent] no queue for the answers, error %u",GetLastError());
    }
    return true;
}
static void listen() {
    static unsigned char m[Room]; static unsigned told;
    unsigned got=0;
    if(!opened) { Sleep(20); return; }
    const int r=receive(box,m,sizeof m,&got,20);
    if(r) { if(r!=(int)NoMessage) Sleep(100); return; }
    if(told++<30) {
        unsigned w[12]={};
        memcpy(w,m,got<sizeof w ? got : sizeof w);
        ihu_log(L"[lent] a message of %u bytes: %x %x %x %x %x %x %x %x %x %x %x %x",got,w[0],w[1],w[2],w[3],w[4],w[5],w[6],w[7],w[8],w[9],w[10],w[11]);
    }
    __atomic_store_n(&answers,answers+1,__ATOMIC_RELEASE);
}
static volatile unsigned within; static volatile int level;               // for a notice (voice.h)
static void say(unsigned kind,bool on) {
    const unsigned t=GetTickCount();
    // Releasing the notice alone can leave music or FM quiet on IHU 3.2.
    const int e=kind==Notice && statusTo ? statusTo((int)CarPlay,on,0,(unsigned short)kind,(unsigned short)within,(short)(on ? level : 0)) : status((int)CarPlay,on,0,(unsigned short)kind);
    ihu_log(L"[lent] %s, kind %x: %d (0 is good), %u ms",on ? L"asked for the car's sound" : L"given back",kind,e,GetTickCount()-t);
    if(on) {
        shared::area->borrowed=have=e ? 0 : kind; result=e; __atomic_store_n(&done,1u,__ATOMIC_RELEASE);
    } else {
        // A notice left by a previous process has no matching prompt here.
        const bool lowered=have==Notice && level<0;
        shared::area->borrowed=have=0;
        if(lowered) restore::release();
    }
}
// Keep the slot until the worker has finished giving it back. A cancelled request
// can still be inside GetSoundOutStatus when the next stream comes along.
enum : unsigned { Release=~0u };
// On a thread of its own: nobody knows how long the radio takes.
static DWORD work(void*) {
    if(const unsigned left=shared::area->borrowed) say(left,false);        // the radio has ended this program before it could
    for(;;) {
        const unsigned w=__atomic_load_n(&want,__ATOMIC_ACQUIRE);
        if(w==Release) {
            if(have) say(have,false);
            __atomic_store_n(&want,0u,__ATOMIC_RELEASE);
        } else if(w && !done) say(w,true);
        else listen();
    }
}
static void stop() { if(want) __atomic_store_n(&want,Release,__ATOMIC_RELEASE); }
// Is there such a way in this radio?
static bool ready() {
    if(!looked) {
        looked=true; usable=library();
        HANDLE h=usable ? CreateThread(0,0,work,0,0,0) : 0;
        if(h) CloseHandle(h); else usable=false;
    }
    return usable;
}
// Music has to keep playing while the radio answers a notice.
static unsigned heard,asked;
static bool available() { return !__atomic_load_n(&want,__ATOMIC_ACQUIRE); }
static void request(unsigned kind) {
    heard=answers; asked=GetTickCount(); done=0;
    __atomic_store_n(&want,kind,__ATOMIC_RELEASE);
}
enum Reply { Pending, Failed, Granted };
static Reply poll() {
    if(!__atomic_load_n(&done,__ATOMIC_ACQUIRE)) return Pending;
    if(result) return Failed;
    return answers==heard && GetTickCount()-asked<400 ? Pending : Granted;
}
// True: the radio has agreed. Until stop() it holds its own sound back.
static bool start(unsigned kind) {
    if(!ready()) return false;
    const unsigned t=GetTickCount();
    while(!available()) { if(GetTickCount()-t>2000) return false; Sleep(5); }
    request(kind);
    while(poll()==Pending) {
        if(GetTickCount()-asked>3000) { ihu_log(L"[lent] the radio does not answer"); stop(); usable=false; return false; }
        Sleep(5);
    }
    if(result) { stop(); return false; }
    return true;
}
}
