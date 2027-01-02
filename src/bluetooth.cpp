// SensusCarPlayBluetooth.exe: the way to CarPlay without a cable, as a program of its own, so that neither a
// crash nor what it does to the car's Bluetooth outlives it or touches the receiver. Started by the app.
#include <ihu/ihu.h>
static unsigned begun;
#define ihu_log(text,...) ihu_log(L"%u " text,GetTickCount()-begun,##__VA_ARGS__)
#include "shared.h"
#include "bluetooth.h"
#include "hotspot.h"
#include "source.h"
#include "places.h"
#include "traces.h"
#include "names.h"
#include "live.h"
extern "C" int ihu_main(void) {
    static wchar_t base[260],file[320];
    int n=(int)GetModuleFileNameW(0,base,260);
    for(int level=0;level<2;level++) { if(level) n--; while(n>0 && base[n-1]!=L'\\') n--; }
    base[n]=0;
    SetLastError(0);
    CreateMutexW(0,FALSE,L"SensusCarPlayBluetoothRun");
    if(GetLastError()==183) return 1;
    check::path(file,base,L"bluetooth.txt");
    DeleteFileW(file);
    ihu_log_to_file(file);
    begun=GetTickCount();
    ihu_log(L"[bluetooth] SensusCarPlay 1.0.22-beta");
    static const wchar_t *const reports[]={L"bluetooth.txt"};
    live::begin(base,reports,1,0);
    source::repair(base);                                 // a test cut short last time may have left the car's internet switched
    if(!shared::open()) { live::finish(); return 2; }
    auto &b=shared::area->blue; auto &air=shared::area->air; auto &status=shared::area->status;
    b.beat=1;
    // The receiver first: the phone has to be told its door.
    for(int i=0;i<200 && !__atomic_load_n(&air.known,__ATOMIC_ACQUIRE) && !b.stop && status.step!=check::StepDone;i++) { b.beat=GetTickCount()-begun+1; Sleep(100); }
    blue::Net &net=blue::net;
    net.port=air.port; memcpy(net.id,air.id,sizeof net.id); memcpy(net.mac,air.mac,sizeof net.mac); memcpy(net.number,air.number,6); net.ip=places::ours;
    if(!air.known) { ihu_log(L"[bluetooth] the receiver is not there"); shared::area->stop=1; __atomic_store_n(&b.done,1u,__ATOMIC_RELEASE); live::finish(); return 3; }
    HANDLE side=CreateThread(0,0,hotspot::run,0,0,0);
    unsigned lookAt=0,begunSeen=0,upSeen=0,told=0;
    blue::run([&]{ return b.stop!=0 || status.step==check::StepDone; },[&]{
        b.step=blue::best; b.error=blue::code; b.tries=blue::tries_; b.hotspot=hotspot::state(); b.devices=hotspot::devices; b.beat=GetTickCount()-begun+1;
        if(!told && blue::best>=blue::Trusted) { told=1; traces::tell(L"a phone is there"); }
        if(lookAt && (int)(GetTickCount()-lookAt)<1000) return;
        lookAt=GetTickCount()|1;
        // The inner address when there is no other: a guest did not get there in our tests, but the car needs no phone for its internet.
        places::look(); net.ips=places::way ? places::way : places::count; net.all=places::all; b.way=places::way;
        unsigned half,up;
        places::knocks(net.port,half,up);
        if(half!=begunSeen || up!=upSeen) { begunSeen=half; upSeen=up; ihu_log(L"[places] at our door: %u begun and not finished, %u open",half,up); }
        traces::visitors(net.port);
        if(half) b.knocks|=1;
        if(up) b.knocks|=2;
    },[&]{
        if(!hotspot::ready()) return false;
        if(!net.name[0]) { memcpy(net.name,hotspot::name,sizeof net.name); memcpy(net.key,hotspot::key,sizeof net.key); }
        return true;
    },[&]{ return status.now ? 2 : status.joined ? 1 : 0; });
    traces::tell(L"at the end");
    hotspot::over=1;
    if(side) { WaitForSingleObject(side,3000); CloseHandle(side); }
    shared::area->stop=1;                                 // the receiver has nobody to wait for now
    b.step=blue::best; b.error=blue::code;
    __atomic_store_n(&b.done,1u,__ATOMIC_RELEASE);
    names::run();                                         // last, for the report: see names.h
    live::finish();
    return 0;
}
