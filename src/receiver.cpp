// SensusCarPlayReceiver.exe. No Qt. An own CarPlay receiver next to the radio's: the
// session with the phone, the map on the driver display, and a report of how far it came. Changes
// no files or settings of the radio; its rules in the firewall end with it.
// Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI), GPL-3.0-or-later.
#include <ihu/ihu.h>
static unsigned begun;
// Every line of the report with its time in ms
#define ihu_log(text,...) ihu_log(L"%u " text,GetTickCount()-begun,##__VA_ARGS__)
#include "session.h"
#include "chip.h"
#include "wall.h"
#include "finder.h"
#include "decoder.h"
#include "dim.h"
#include "export.h"
#include "live.h"
#include "boot.h"
#include "night.h"
#include "service.h"
#include "programs.h"
#include "quiet.h"
#include "title.h"
#include "fourth.h"
#include "route.h"
#include "wheel.h"
#include "present.h"
#include "choice.h"
#include "under.h"
#include "field.h"
#include "places.h"
#include "call.h"
#include "source.h"
#include "only.h"
using namespace check;
static Status status;
static wchar_t base[260];
extern "C" int cr_random(void *out,unsigned n) {
    static BOOL (*make)(DWORD,BYTE*);
    if(!make) { HANDLE core=LoadLibraryW(L"coredll.dll"); if(core) *(void**)&make=GetProcAddressW(core,L"CeGenRandom"); }
    return make && make(n,(BYTE*)out);
}
namespace pairing {
static void name(wchar_t *to,const char *s) { unsigned i=0; for(;s[i] && i<31;i++) to[i]=(wchar_t)s[i]; to[i]=0; }
bool load(const char *file,void *to,unsigned n) { wchar_t w[32]; name(w,file); return check::readFile(base,w,to,n); }
void save(const char *file,const void *from,unsigned n) { wchar_t w[32]; name(w,file); check::writeFile(base,w,from,n); }
unsigned certificate(const u8 *&at) { return chip::certificate(at); }
unsigned sign(const u8 digest[20],u8 *to,unsigned room) { return chip::sign(digest,to,room); }
}
// The radio gives a thread its stack page by page, and only in order.
__attribute__((noinline)) static void touchStack(int pages) {
    char page[3800];
    page[0]=page[3799]=(char)pages;
    __asm__ volatile("" : : "r"(page) : "memory");
    if(pages>1) touchStack(pages-1);
    __asm__ volatile("" : : "r"(page) : "memory");
}
// The same sums as at home? An example of RFC 8032, both ways.
static bool selfTest() {
    static const u8 seed[32]={0x4c,0xcd,0x08,0x9b,0x28,0xff,0x96,0xda,0x9d,0xb6,0xc3,0x46,0xec,0x11,0x4e,0x0f,0x5b,0x8a,0x31,0x9f,0x35,0xab,0xa6,0x24,0xda,0x8c,0xf6,0xed,0x4f,0xb8,0xa6,0xfb},
        pk[32]={0x3d,0x40,0x17,0xc3,0xe8,0x43,0x89,0x5a,0x92,0xb7,0x0a,0xa7,0x4d,0x1b,0x7e,0xbc,0x9c,0x98,0x2c,0xcf,0x2e,0xc4,0x96,0x8c,0xc0,0xcd,0x55,0xf1,0x2a,0xf4,0x66,0x0c},
        first[4]={0x92,0xa0,0x09,0xa9},text=0x72;
    static cr_srp srp;
    u8 own[32],sig[64];
    const unsigned t=GetTickCount();
    const cr_part m={&text,1};
    cr_ed_public(own,seed); cr_ed_sign(sig,&m,1,seed,own);
    const unsigned signedAt=GetTickCount();
    const bool good=!memcmp(own,pk,32) && !memcmp(sig,first,4) && cr_ed_verify(sig,&m,1,pk);
    const bool started=cr_srp_start(&srp,"Pair-Setup","3939");
    ihu_log(L"[receiver] sums %u, signature %u ms, pairing key %u, all %u ms",good,signedAt-t,started,GetTickCount()-t);
    return good && started;
}
// ---- the map's way into the decoder
static volatile unsigned over;
static bool mapOver() { return over; }
static bool mapPaused() { return false; }
static const u8 *mapPeek(unsigned &n,unsigned &w,unsigned &h,bool) {
    const u8 *p=session::flow.peek(n);
    if(!p) return 0;
    if(projection::inspect(p,n).mask&projection::NalSps) { const auto s=projection::pictureSize(p,n); w=(unsigned)s.w; h=(unsigned)s.h; }
    return p;
}
static void mapPop() { session::flow.pop(); }
static void mapWant() { session::wantMap=1; }
static bool leave;                                        // an update of this app waits
static unsigned openWall() {
    unsigned e=wall::open();
    if(e) return e;
    auto add=[&](const wall::Guid &layer,unsigned protocol,bool local,unsigned first,unsigned count,bool allow) { const unsigned now=wall::rule(layer,protocol,local,first,count,allow); if(!e) e=now; };
    const unsigned first=session::port[0];
    const wall::Guid &in=sock::four ? wall::In4 : wall::In6,&out=sock::four ? wall::Out4 : wall::Out6;
    add(in,6,true,first,session::Clock,true);
    add(in,17,true,first+session::Clock,session::Doors-session::Clock,true);
    add(out,17,true,first+session::Clock,session::Doors-session::Clock,true);
    add(out,6,true,finder::FirstPort,finder::Ports,true);
    if(sock::four) { add(in,17,true,call::Port,1,true); add(out,17,true,call::Port,1,true); add(out,1,true,8,1,true); }        // the last: echoes
    wall::lets=!e;
    if(!wall::lets) return e;                             // or we would only shut ourselves out
    add(wall::In6,6,true,7000,1,false);
    add(wall::In4,6,true,7000,1,false);
    return e;
}
static bool early() { return GetTickCount()<180000; }
// One receiver at a time. mend() is done after a moment. 0: another one works
static HANDLE alone() {
    for(int i=0;;i++) {
        SetLastError(0);
        HANDLE only=CreateMutexW(0,FALSE,L"SensusCarPlayReceiverRun");
        if(GetLastError()!=183) return only ? only : INVALID_HANDLE_VALUE;
        if(only) CloseHandle(only);
        if(i==30) return 0;
        Sleep(100);
    }
}
// The app has seen that a receiver is gone without a word (main.cpp). What that one has changed in the memory of the radio's programs is
// put back at once, not only by the next one. What is said stands behind its report.
static int mend() {
    static wchar_t file[320];
    HANDLE only=alone();
    if(!only) return 1;                                   // it only hangs
    path(file,base,L"odbiornik.txt");
    ihu_log_to_file(file);
    begun=GetTickCount();
    ihu_log(L"[receiver] the last one is gone without its end: what it has left is put back");
    plane::begin(base);
    if(quiet::lookUp()) { quiet::repair(); quiet::drop(); choice::begin(base); choice::keep(false); under::repair(); }
    source::repair(base);
    ihu_log_end();
    CloseHandle(only);
    return 0;
}
static int work(bool byRadio) {
    static wchar_t file[320];
    touchStack(10);
    HANDLE only=alone();
    if(!only) return 1;
    ihu_log_end();
    path(file,base,L"odbiornik.txt");
    // The reports of the last three runs stay, or the next start would wipe out what went wrong.
    { static const wchar_t *const names[]={L"odbiornik.txt",L"odbiornik-1.txt",L"odbiornik-2.txt",L"odbiornik-3.txt"}; static wchar_t from[320],to[320];
      auto move=(BOOL(*)(const wchar_t*,const wchar_t*))GetProcAddressW(LoadLibraryW(L"coredll.dll"),L"MoveFileW");
      path(to,base,names[3]); DeleteFileW(to);
      for(int i=2;i>=0;i--) { path(from,base,names[i]); path(to,base,names[i+1]); if(move) move(from,to); }
      DeleteFileW(file); }
    ihu_log_to_file(file);
    begun=GetTickCount();
    ihu_log(L"[receiver] SensusCarPlay 1.0.22-beta%s, %u s after the radio",byRadio ? L", started by the radio" : L"",begun/1000);
    static const wchar_t *const reports[]={L"odbiornik.txt",L"odbiornik-1.txt",L"odbiornik-2.txt",L"odbiornik-3.txt"};
    live::begin(base,reports,4,0);
    source::repair(base);                                 // a wireless test cut short may have left the car's internet switched; put it back
    if(byRadio) ihu_log(L"[service] %u words, %s; its window was seen to open before: %u",(unsigned)service::argc,service::state==1 ? L"reported to the radio" : service::state ? L"NOT reported" : L"the radio's Qt does not come back",(unsigned)boot::proof);
    const bool old=boot::update();
    unsigned looked=begun; only::Away away; only::Coming coming;
    status.magic=Magic; status.run=begun; status.step=StepStart;
    if(!shared::open()) status.problem=5;
    else { shared::clear(); shared::hush(); shared::area->stop=shared::area->wantMain=shared::area->calls=shared::area->source=shared::area->routed=shared::area->asked=shared::area->opened=shared::area->reloaded=shared::area->allowed=0; shared::area->status=status; sock::four=shared::area->air.on!=0; }
    if(sock::four) ihu_log(L"[receiver] without a cable");
    if(status.problem) ;
    else if(!sock::start()) status.problem=1;
    else if(!pairing::begin() || !selfTest()) status.problem=2;
    else {
        // The radio has only just started: what it does not give yet is asked for again.
        bool open=session::openDoors();
        for(int i=0;i<20 && !open && early() && !shared::area->stop;i++) { Sleep(3000); open=session::openDoors(); }
        if(!open) status.problem=3;
    }
    plane::begin(base);
    release::begin(base);
    fourth::begin(base); reopen::opens=fourth::opened; reopen::reload=fourth::reload; reopen::taken=&fourth::taken; present::fourthTile=fourth::step; present::mediaTile=&fourth::media; present::ourNumber=&fourth::mine; present::list=[](bool here,unsigned window,bool seen) { field::step(); choice::step(here,window,seen); }; wheel::also=choice::listen; choice::begin(base); title::begin(base); quiet::also=title::step;
    HANDLE thread[4]={};
    if(!status.problem) {
        const u8 *at=0;
        pairing::certificate(at);
        unsigned e=openWall();
        for(int i=0;i<20 && e && !wall::engine && early() && !shared::area->stop;i++) { ihu_log(L"[receiver] the firewall is not there yet: %x",e); Sleep(3000); e=openWall(); }
        status.wall=e ? e : 1;
        night::prime(base);
        cluster::home=base; quiet::silent=cluster::one(cluster::Song)==cluster::Silent;
        session::begin(status,boot::there(boot::in(base,L"tile-video")));
        hw::source={mapOver,mapPaused,mapPeek,mapPop,mapWant};
        finder::status=&status; finder::door=session::port[session::Control];
        DWORD (*const work[4])(void*)={finder::run,hw::run,dim::run,quiet::run};
        if(sock::four) {
            // The phone hears of us over Bluetooth, from the other program.
            auto &a=shared::area->air;
            a.port=session::port[session::Control];
            memcpy(a.id,pairing::me.id,sizeof a.id); memcpy(a.mac,session::macText,sizeof a.mac); memcpy(a.number,pairing::me.mac,6);
            __atomic_store_n(&a.known,1u,__ATOMIC_RELEASE);
        }
        // On the cable the phone is looked for in Bonjour, without it among the guests of the hotspot.
        for(int i=0;i<4;i++) if(!(thread[i]=CreateThread(0,0,!i && sock::four ? call::run : work[i],0,0,0))) ihu_log(L"[receiver] no thread %d, error %u",i,GetLastError());
        HANDLE way=CreateThread(0,0,route::run,0,0,0),listen=CreateThread(0,0,wheel::run,0,0,0),told=CreateThread(0,0,present::run,0,0,0),below=CreateThread(0,0,under::run,0,0,0);
        while(!shared::area->stop) {
            if(GetTickCount()-looked>1000) {
                looked=GetTickCount();
                // Never while CarPlay is on: Homebrew may bring an update while somebody drives.
                if(!old && !status.now && boot::update()) { ihu_log(L"[receiver] an update of this app waits: we make room"); leave=true; break; }
            }
            // A finger must not wait.
            session::step(status.now ? 10 : 100);
            const unsigned t=GetTickCount();
            const bool joined=session::lines[0].line!=sock::None || session::lines[1].line!=sock::None || session::lines[2].line!=sock::None;
            const unsigned connection=(joined ? (unsigned)finder::Transport : 0u) | (status.now ? (unsigned)finder::Live : 0u);
            __atomic_store_n(&finder::connection,connection,__ATOMIC_RELEASE);
            if(sock::four) { const unsigned far=shared::area->blue.step; status.shown=far>=2; status.phone=far>=3; status.asked=status.joined ? 200 : 0; }
            quiet::wanted=joined || status.now; quiet::shown=status.now; quiet::here=finder::stage || joined || status.now;
            present::wanted=status.now; present::source=(quiet::source&255)==route::CarPlay; present::music=shared::area->sound[0].on && shared::area->sound[0].kind==1;
            // The phone has come, and not only after a short break: with "Start with the car" the app is opened, if it is not.
            if(coming.look(status.now,t) && boot::wanted(base)) reopen::arrived=1;
            if(away.look(status.now,t)) shared::area->allowed=0;
            if(session::letGo) { session::letGo=0; release::asked=1; }
            if(session::carWanted) { session::carWanted=0; home::asked=1; }
            shared::area->source=quiet::source;
            // The decoder has given up: the phone is still heard, but its last map would stay in front of the driver
            if(session::screen[1].line!=sock::None && !hw::ended.get()) dim::lastAt.put(session::heard);
            status.step=status.now ? StepLive : status.joined ? StepJoined : status.phone ? StepPhone : StepWait;
            status.ms=t-begun;
            status.decoded=hw::motion.decoded.get(); status.decoder=hw::ended.get(); status.drawn=dim::drawn; status.display=dim::code;
            shared::area->status=status;
        }
        if(!leave) ihu_log(L"[receiver] stopped by the app");
        finder::stop=call::stop=over=1; route::over=1; quiet::shown=0; wheel::over=present::over=1;
        session::finish();
        if(!dim::finished) dim::finished=1;
        // The radio gets its source back while quiet.h still tells which one plays.
        if(way) { for(unsigned t=GetTickCount();GetTickCount()-t<4000 && WaitForSingleObject(way,50);) shared::area->source=quiet::source; CloseHandle(way); }
        if(listen) { WaitForSingleObject(listen,1000); CloseHandle(listen); }
        if(told) { if(WaitForSingleObject(told,3000)) ihu_log(L"[present] the radio does not answer"); CloseHandle(told); }
        // While quiet.h still has the radio's functions open
        under::over=1;
        if(below) { if(WaitForSingleObject(below,5000)) ihu_log(L"[under] it does not end"); CloseHandle(below); }
        quiet::over=1;
        // The display first: it is wiped before anything else goes.
        for(int i=3;i>=0;i--) if(thread[i]) { if(WaitForSingleObject(thread[i],8000)) ihu_log(L"[receiver] thread %d does not end",i); CloseHandle(thread[i]); }
        wall::close();
    }
    ihu_log(L"[receiver] end: problem %u, wall %x, shown %x, phone %u, asked %u, joined %u, paired %u, verified %u, chip %x",
            status.problem,status.wall,status.shown,status.phone,status.asked,status.joined,status.paired,status.verified,status.chip);
    ihu_log(L"[receiver] sessions %u, second screen %u, live %u, events %u, main %u (%u x %u), map %u (%u x %u), broken %u, sound %u",
            status.session,status.offers,status.live,status.events,status.main,status.mainWidth,status.mainHeight,status.map,status.mapWidth,status.mapHeight,status.broken,status.audio);
    ihu_log(L"[receiver] map: decoded %u, decoder %x, drawn %u, display %u, dropped %u",status.decoded,status.decoder,status.drawn,status.display,session::flow.dropped);
    live::finish();                                       // the whole report follows
    status.exported=stick::run(base);
    status.step=StepDone;
    if(shared::area) shared::area->status=status;
    CloseHandle(only);                                    // the app can start another one
    return 0;
}
// ---- started by the radio (boot.h, service.h): the radio's Qt has the first thread, the receiver the second, and the third looks after both
static wchar_t app[260];
static bool may; static volatile unsigned worked;
static DWORD serve(void*) {
    for(int i=0;i<100 && !service::state;i++) Sleep(100);
    if(may) work(true);
    ihu_log_end();                                        // the next receiver puts the report aside
    worked=1;
    return 0;
}
static DWORD keep(void*) {
    const bool old=boot::update(); bool off=false;
    for(;;) {
        Sleep(1000);
        if(worked && may) shared::open();
        if(may && shared::area) { shared::area->serving=GetTickCount()|1; if(!off) boot::watch(base,app,shared::area->window,reopen::missing); reopen::missing=0; }
        if(!off && (worked || !status.now) && boot::stick()) {
            off=true;
            ihu_log(L"[boot] a USB stick turns the start with the car off");
            boot::set(base,app,false);
            stick::run(base);
        }
        // The radio may take the end of a service for a crash: we stay until an update comes.
        if(worked && (leave || (!old && boot::update()))) TerminateProcess((HANDLE)(size_t)66,0);      // 66: this program
    }
}
// The app starts us with a word, the radio does not.
static bool told(const wchar_t *word) {
    for(const wchar_t *c=ihu_cmdline;c && *c;c++) { unsigned i=0; while(word[i] && c[i]==word[i]) ++i; if(!word[i]) return true; }
    return false;
}
extern "C" int ihu_main(void) {
    static wchar_t log[320];
    int n=(int)GetModuleFileNameW(0,base,260);
    service::arguments(base,ihu_cmdline);
    for(int level=0;level<2;level++) { if(level) n--; while(n>0 && base[n-1]!=L'\\') n--; if(!level) { for(int i=0;i<n;i++) app[i]=base[i]; app[n]=0; } }
    base[n]=0;
    if(told(L"by-app")) return told(L"mend") ? mend() : work(false);
    path(log,base,L"odbiornik.txt");
    ihu_log_to_file(log);                                 // what is said until work() begins stands behind the last report
    ihu_log(L"[service] started by the radio: %s",ihu_cmdline);
    may=boot::begin(base,app);                            // before anything else
    DWORD (*const both[2])(void*)={serve,keep};
    for(auto f:both) { HANDLE h=CreateThread(0,0,f,0,0,0); if(h) CloseHandle(h); else ihu_log(L"[service] no thread, error %u",GetLastError()); }
    if(service::byRadio()) service::run(); else { ihu_log(L"[service] not the words that were expected: nothing is reported"); service::state=2; }
    for(;;) Sleep(60000);
}
