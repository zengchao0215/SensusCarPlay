#pragma once
#include "fault.h"
// While the phone is with us, the radio's own CarPlay waits for it in vain and after 20 seconds
// puts "Apple CarPlay connection error" on the screen. That program, DiPO.exe, has a switch that
// makes it pass over such news, and uses it itself when it begins anew: one byte of its data.
// Here it is on for as long as a phone is with us, and off again afterwards. Only in the very
// program that was looked at: its code is compared first, with the sum of Sensus-CarPlay-Core by
// nis057489, which also shows that its data can be written. In memory only, never in a file.
namespace quiet {
enum : unsigned { Code=0x1e000, Bytes=0x1a000, Sum=0x4971fd1f, Switch=0xd03f9, Audio=0xd03a4, Face=0xd087c };     // it is always loaded at 0x10000
// Addresses are selected only after the running DiPO code has been checked.
struct Addresses { unsigned sw, audio, face, noPhone, begun, titleManager; };
static const Addresses original={Switch,Audio,Face,0xc2ad8,0xd0394,0xd0574};
static const Addresses version0f5d5c05={0xd03e9,0xd0394,0xd086c,0xc2ac8,0xd0384,0xd0564};
static Addresses addresses=original;
static BOOL (*readOf)(HANDLE,const void*,void*,DWORD,DWORD*);
static BOOL (*writeOf)(HANDLE,void*,const void*,DWORD,DWORD*);
static HANDLE (*openOf)(DWORD,BOOL,DWORD);
static HANDLE (*snapshot)(DWORD,DWORD); static BOOL (*done)(HANDLE),(*first)(HANDLE,void*),(*next)(HANDLE,void*);
static HANDLE program;
static volatile int wanted,over,on;                       // on: we have set it, and it is to be cleared
static bool never;                                        // another program, or it cannot be written
static unsigned lookAt,again;
static bool look(unsigned char &v) { DWORD got=0; return program && readOf(program,(const void*)(size_t)addresses.sw,&v,1,&got) && got==1; }
static bool put(unsigned char v) { DWORD n=0; return program && writeOf(program,(void*)(size_t)addresses.sw,&v,1,&n) && n==1; }
// The radio tells that program which source plays. It notes whose it is (1 CarPlay, 2 another) and its number (0x5d is
// CarPlay). Only read here: this is how we hear that the driver has chosen another source. 0: not known.
static volatile unsigned source;
static void listen() {
    DWORD got=0; unsigned at=0,whose=0,number=0;
    if(!program || !readOf(program,(const void*)(size_t)addresses.audio,&at,4,&got) || got!=4 || at<0x10000 || at&3) return;
    if(!readOf(program,(const void*)(size_t)(at+0x44),&whose,4,&got) || got!=4 || !readOf(program,(const void*)(size_t)(at+0x4c),&number,4,&got) || got!=4) return;
    const unsigned now=0x10000|(whose&255)<<8|(number&255);
    if(now==source) return;
    source=now;
    ihu_log(L"[quiet] the car's source: %x, whose %u",number&255,whose);
}
// The driver's list of sources has "Apple CarPlay" only while that program answers the HMI that there is something to
// show of a phone: a number of 3 (a call), 4 (music) or 5 (the phone's name). With the phone at ours it stays 0, no
// phone. Here it is 5 for as long as the phone is with us, and 0 again afterwards. While that program has a session of
// its own (own), or the number is none that we know, it is left alone.
enum : unsigned { Named=5, Label=0x34, Own=0xc, Often=50 };
static volatile int shown,named;                          // shown: the phone is with us; named: the number is ours
static volatile unsigned turn;                            // goes up with each change: tiles.h then has the HMI ask anew
static volatile unsigned titles;                          // goes up with each title for the driver display (title.h)
static volatile bool silent;                              // the driver wants no songs on the driver display (cluster.h, Silent)
static void (*also)();                                    // title.h: it looks into the same program
static DWORD labelAt;
static unsigned renamed;
static bool face(DWORD &at,unsigned &number,unsigned char &own) {
    DWORD got=0; at=0;
    return program && readOf(program,(const void*)(size_t)addresses.face,&at,4,&got) && got==4 && at>=0x10000 && at<0x40000000 && !(at&3) &&
        readOf(program,(const void*)(size_t)(at+Label),&number,4,&got) && got==4 && readOf(program,(const void*)(size_t)(at+Own),&own,1,&got) && got==1;
}
static bool write(DWORD at,unsigned number) { DWORD n=0; return writeOf(program,(void*)(size_t)(at+Label),&number,4,&n) && n==4; }
static void label() {
    DWORD at; unsigned number; unsigned char own;
    if(!face(at,number,own)) { named=0; return; }         // it has ended, and its memory with it
    if(shown && !never) {
        if(own || number>6) { named=0; return; }
        if(number==Named) return;
        if(renamed>=Often) { named=0; return; }           // it does not want to: no quarrel
        labelAt=at; named=1;                              // first: a crash clears it as well
        const bool good=write(at,Named);
        if(!good) named=0;
        if(!renamed || !good) ihu_log(L"[quiet] a phone for the list of sources, it was %u: %u (1 is good)",number,(unsigned)good);
        renamed=good ? renamed+1 : (unsigned)Often;
        if(good) turn=turn+1;
    } else {
        if(named) {
            const bool good=own || number!=Named || write(at,0);
            if(!good) return;
            ihu_log(L"[quiet] no phone for the list of sources any more, set %u times",renamed);
            named=0; turn=turn+1;
        }
        renamed=0;
    }
}
static void drop() { if(program) CloseHandle(program); program=0; }
static bool lookUp() {
    HANDLE core=LoadLibraryW(L"coredll.dll"),tool=LoadLibraryW(L"toolhelp.dll");
    const struct { void *to; HANDLE from; const wchar_t *name; } all[]={{&readOf,core,L"ReadProcessMemory"},{&writeOf,core,L"WriteProcessMemory"},{&openOf,core,L"OpenProcess"},
        {&snapshot,tool,L"CreateToolhelp32Snapshot"},{&done,tool,L"CloseToolhelp32Snapshot"},{&first,tool,L"Process32First"},{&next,tool,L"Process32Next"}};
    for(auto &a:all) { void *p=a.from ? (void*)GetProcAddressW(a.from,a.name) : 0; if(!p) { ihu_log(L"[quiet] missing %s",a.name); return false; } memcpy(a.to,&p,sizeof p); }
    return true;
}
static bool find() {
    static programs::Process p; static unsigned part[1024];
    DWORD id=0,got=0; unsigned sum=0x811c9dc5;
    HANDLE h=snapshot(0x40000002,0);
    if(!h || h==INVALID_HANDLE_VALUE) return false;
    p.size=sizeof p;
    if(first(h,&p)) do { if(programs::same(p.exe,L"DiPO.exe")) id=p.id; p.size=sizeof p; } while(!id && next(h,&p));
    done(h);
    if(!id) return false;
    if(!(program=openOf(0,0,id)) && !(program=openOf(0x1f0fff,0,id))) { ihu_log(L"[quiet] the radio's CarPlay cannot be opened, error %u",GetLastError()); return false; }
    for(unsigned at=Code;at<Code+Bytes;at+=sizeof part) {
        if(!readOf(program,(const void*)(size_t)at,part,sizeof part,&got) || got!=sizeof part) { ihu_log(L"[quiet] the radio's CarPlay cannot be read, error %u",GetLastError()); drop(); return false; }
        for(unsigned v:part) sum=(sum^v)*0x01000193u;
    }
    if(sum==Sum || sum==0x0f5d5c05) {
        addresses=sum==Sum ? original : version0f5d5c05;
        ihu_log(L"[quiet] the radio's CarPlay version %x is supported",sum);
        return true;
    }
    ihu_log(L"[quiet] the radio's CarPlay is another one, %x: it is left alone",sum);
    never=true; drop();
    return false;
}
static bool off() {
    unsigned char v=0;
    if(!on) return true;
    if(look(v) && v==1 && !put(0)) return false;          // unreadable: it has ended, and its memory with it
    on=0;
    ihu_log(L"[quiet] the radio's CarPlay reports errors again, set anew %u times",again);
    return true;
}
static void step() {
    unsigned char v=0;
    if(!wanted || never) { off(); return; }
    if(!program) {
        const unsigned t=GetTickCount();
        if(lookAt && (int)(t-lookAt)<2000) return;
        lookAt=t|1;
        if(!find()) return;
    }
    if(!look(v)) { ihu_log(L"[quiet] the radio's CarPlay has ended"); on=0; drop(); return; }
    if(v>1) { ihu_log(L"[quiet] not the switch as we know it: %u",v); never=true; return; }
    if(v==1) return;                                      // ours, or its own for a moment: seen again soon
    const bool before=on;
    on=1;                                                 // first: a crash clears it as well
    if(!put(1) || !look(v) || v!=1) { ihu_log(L"[quiet] the radio does not let us, error %u",GetLastError()); never=true; off(); return; }
    if(before) ++again; else { again=0; ihu_log(L"[quiet] the radio's CarPlay passes over its errors now"); }
}
// With "Start automatically" off in the car's settings a phone that is plugged in stays an ordinary USB device: the radio
// has it change over to CarPlay only when the driver touches the icon of the car's own CarPlay. That program then asks for it
// with a call that takes nothing, and so do we. It notes whether a phone is plugged in (0, 1: none) and how far its own CarPlay
// is (0: nothing was begun). Both are only read. With the setting on, it has begun by itself long before.
enum : unsigned { NoPhone=0xc2ad8, Begun=0xd0394, Patience=5000, Between=15000, Asks=3 };
static int (*change)();
static volatile unsigned here;                            // the phone can be seen on the cable's network, or is with us
static unsigned idle,asks,plugged=2,begun=~0u;
static void begin() {
    DWORD got=0; unsigned none=1,how=0;
    if(!program || never || !readOf(program,(const void*)(size_t)addresses.noPhone,&none,4,&got) || got!=4 || !readOf(program,(const void*)(size_t)addresses.begun,&how,4,&got) || got!=4) { idle=0; return; }
    if(none>1 || how>4) { idle=0; return; }
    if(none!=plugged || how!=begun) { plugged=none; begun=how; ihu_log(L"[start] a phone is plugged in: %u, the radio's own CarPlay is at %u",!none,how); }
    const unsigned t=GetTickCount();
    if(none) asks=0;
    if(none || how || here) { idle=0; return; }
    if(!idle) { idle=t|1; return; }
    if((int)(t-idle)<(int)(asks ? Between : Patience) || asks>=Asks || !change) return;
    idle=t|1; ++asks;
    ihu_log(L"[start] the radio does not begin by itself: the phone is to change to CarPlay, time %u: %d (0 is good)",asks,change());
}
static LONG onCrash(void **p) { if(!fault::fatal(p)) return 0; over=1; if(on) put(0); if(named && program) write(labelAt,0); return 0; }
// A run that was killed has left it on. The radio's own use of it lasts a moment only.
static void repair() {
    unsigned char v=0,own; DWORD at; unsigned number;
    if(!find()) return;
    // It says 5 by itself only with a session of its own
    if(face(at,number,own) && number==Named && !own) ihu_log(L"[quiet] a phone left by the last run, cleared: %u",(unsigned)write(at,0));
    if(!look(v) || v!=1) return;
    for(int i=0;i<10 && !over;i++) { Sleep(100); if(!look(v) || v!=1) return; }
    if(!over) ihu_log(L"[quiet] left on by the last run, cleared: %u",(unsigned)put(0));
}
static DWORD run(void*) {
    if(!lookUp()) return 1;
    auto handler=(void*(*)(DWORD,LONG(*)(void**)))GetProcAddressW(LoadLibraryW(L"coredll.dll"),L"AddVectoredExceptionHandler");
    if(handler) handler(1,onCrash);
    repair();
    { HANDLE i=LoadLibraryW(L"IPILib.dll"); void *p=i ? (void*)GetProcAddressW(i,L"?RequestStartUpCarPlayEvent@IPI_HMIManager@@SA?AW4IPI_RESULT@@XZ") : 0; memcpy(&change,&p,sizeof p); if(!p) ihu_log(L"[start] the radio has no such call"); }
    while(!over) { step(); label(); if(!never) { listen(); begin(); if(also) also(); } Sleep(200); }
    shown=0; label();
    if(also && !never) also();                            // what title.h has set goes as well
    for(int i=0;i<10 && !off();i++) Sleep(100);
    if(on) ihu_log(L"[quiet] the switch stays on until the phone is connected anew or the radio restarts");
    drop();
    return 0;
}
}
