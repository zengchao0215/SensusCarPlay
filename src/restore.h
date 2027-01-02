#pragma once
// After a navigation notice, clear attenuation without changing the driver's volume.
// NSubCpuSystem::SendCmd is synchronous. Only one detached job can be active.
// An unanswered call must not hold up the media, microphone or IPI worker.
namespace restore {
using Ctor=void *(*)(void*);
using Dtor=void (*)(void*);
using Send=int (*)(void*,unsigned,unsigned,void*,unsigned);
static Ctor construct;
static Dtor destroy;
static Send sendCommand;
static bool load() {
    HANDLE dll=LoadLibraryW(L"NDeviceLib.dll");
    if(!dll) return false;
    void *c=(void*)GetProcAddressW(dll,L"??0NSubCpuSystem@@QAA@XZ");
    void *d=(void*)GetProcAddressW(dll,L"??1NSubCpuSystem@@UAA@XZ");
    void *s=(void*)GetProcAddressW(dll,L"?SendCmd@NSubCpuSystem@@QAA?AW4NSUBCPU_SEND_RET@@W4NSUB_CPU@@KPAXK@Z");
    if(!c || !d || !s) return false;
#ifndef TEST
    // Only use the object layout known to work on IHU 3.2.
    if((size_t)d-(size_t)c!=0x24 || (size_t)s-(size_t)c!=0x50) return false;
#endif
    memcpy(&construct,&c,sizeof c); memcpy(&destroy,&d,sizeof d); memcpy(&sendCommand,&s,sizeof s);
    return true;
}
struct Prompt {
    unsigned run,session,source,turn,voice,duck;
    bool valid() const {
        const shared::Area &a=*shared::area;
        const shared::Sound &m=a.sound[0];
        const unsigned latest=__atomic_load_n(&a.duck,__ATOMIC_ACQUIRE);
        return a.status.now && !a.stop && a.status.run==run && a.status.session==session &&
            source && a.source==source && m.turn==turn && a.sound[1].turn==voice &&
            !a.micRate && (!m.on || (m.kind==1 && !m.call && (source&255)==0x5d)) &&
            (!latest || latest==duck);
    }
};
static Prompt prompt;
static unsigned serial,started;
enum : unsigned { Ready, Running, Disabled };
static unsigned state;
static bool ready() {
    const unsigned s=__atomic_load_n(&state,__ATOMIC_ACQUIRE);
    if(s!=Disabled) return s==Ready;
    // A failed command disables further attempts only for this connection.
    const auto &status=shared::area->status;
    return prompt.run!=status.run || prompt.session!=status.session;
}
// A single slot is shared by the player, the notice thread and the restore worker.
// Check support before asking the radio to lower anything.
static bool prepare() {
    if(!ready()) return false;
    static const bool supported=load();
    if(!supported) return false;
    __atomic_store_n(&state,Ready,__ATOMIC_RELEASE);
    const shared::Area &a=*shared::area;
    prompt={a.status.run,a.status.session,a.source,a.sound[0].turn,a.sound[1].turn,
            __atomic_load_n(&a.duck,__ATOMIC_ACQUIRE)};
    return prompt.valid();
}
static DWORD work(void*) {
    if(__atomic_load_n(&state,__ATOMIC_ACQUIRE)!=Running) return 0;
    alignas(8) unsigned object[16]={};
    unsigned next=Ready;
    if(construct(object)==object) {
        // The constructor can block. Drop a late request if another sound has taken over.
        if(prompt.valid() && !shared::area->borrowed && GetTickCount()-started<500) {
            // RN_UI_DiPO to RN_OutputManager, RequestCarPlayVolume(500 ms, 0 dB, restore).
            const unsigned id=serial++;
            alignas(4) unsigned char frame[]={0x40,1,0x24,0,0,(unsigned char)id,(unsigned char)(id>>8),
                1,0x30,0,0,0xf4,1,0,0,1};
            if(sendCommand(object,1,0xff01,frame,sizeof frame)) next=Disabled;
        }
        destroy(object);
    } else next=Disabled;
    __atomic_store_n(&state,next,__ATOMIC_RELEASE);
    return 0;
}
static void release() {
    if(!prompt.valid()) return;
    started=GetTickCount();
    __atomic_store_n(&state,Running,__ATOMIC_RELEASE);
    HANDLE h=CreateThread(0,0,work,0,0,0);
    if(h) CloseHandle(h);
    else __atomic_store_n(&state,Disabled,__ATOMIC_RELEASE);
}
}
