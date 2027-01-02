// src/cluster.h: what is kept, what the phone is told, and when the steps of the zoom go out
#include <ihu/ihu.h>
#include "../src/cluster.h"
static std::map<std::wstring,std::string> disk; static std::wstring at; static bool full;
int wsprintfW(wchar_t *o,const wchar_t *f,...) { std::wstring s(f); for(size_t i;(i=s.find(L"%s"))!=s.npos;) s.replace(i,2,L"%ls"); va_list v; va_start(v,f); int n=vswprintf(o,300,s.c_str(),v); va_end(v); return n; }
HANDLE CreateFileW(const wchar_t *n,DWORD,DWORD,void*,DWORD how,DWORD,HANDLE) { if(how==CREATE_ALWAYS) { if(full) return INVALID_HANDLE_VALUE; disk[n]=""; } else if(!disk.count(n)) return INVALID_HANDLE_VALUE; at=n; return (HANDLE)8; }
BOOL ReadFile(HANDLE,void *p,DWORD n,DWORD *g,void*) { auto &d=disk[at]; *g=n<d.size()?n:(DWORD)d.size(); memcpy(p,d.data(),*g); return 1; } BOOL WriteFile(HANDLE,const void *p,DWORD n,DWORD *g,void*) { disk[at].append((const char*)p,n); *g=n; return 1; }
BOOL CloseHandle(HANDLE) { return 1; } BOOL FlushFileBuffers(HANDLE) { return 1; }
using namespace cluster;
static std::string sent(unsigned from,unsigned ms) { std::string s; for(unsigned i=0;i<ms;i+=20) if(const unsigned w=due(1,from+i)) s+=std::to_string(w)+"@"+std::to_string(i)+" "; return s; }
int main() {
    const std::string first="maps:/car/instrumentcluster?showCompass=no&showETA=yes&showSpeedLimit=user";
    assert(!set(Zoom,1)); home=L"\\a\\"; read();
    // Nothing chosen: all as before there was a choice
    assert(usual() && url()==first && width()==640 && of(480)==480 && of(88)==88 && of(110)==110 && of(83)==83);
    restart(); assert(sent(100,20000)=="");
    assert(set(Side,3) && url()==first+"&maneuverLayout=topAligned" && set(Eta,0) && set(View,1) && std::string(url())=="maps:/car/instrumentcluster/map?showCompass=no&showETA=no&showSpeedLimit=user");
    assert(set(View,2) && std::string(url()).find("cluster/instructioncard?")!=std::string::npos);
    assert(!set(View,4) && !set(Zoom,11) && !set(Count,0) && !set(Song,4) && !set(Song,2) && !set(Song,1) && now[View]==2);
    assert(set(Size,2) && width()==800 && of(480)==600 && of(110)==138 && of(83)==104 && of(88)+of(464)<=800 && of(42)+of(370)<=600 && set(Size,1) && width()==720 && of(480)==540);
    // Kept; what cannot be written is not taken; a spoilt file counts as none
    now[View]=0; read(); assert(now[View]==2 && now[Side]==3 && now[Size]==1 && !usual());
    full=true; assert(!set(View,0) && now[View]==2); full=false;
    for(const char *bad:{"","A","ZZZZZ","\1\2\3\4\5"}) { disk[L"\\a\\data\\map-view"]=bad; read(); assert(usual()); }
    // The song under the map: a file from before it counts, it is read from the file by itself, and the phone need not be told of it
    disk[L"\\a\\data\\map-view"]="CDABF"; read(); assert(now[View]==2 && now[Side]==3 && now[Eta]==0 && now[Size]==1 && !now[Song] && !one(Song) && !usual());
    disk.clear(); read(); assert(set(Song,3) && one(Song)==Silent && usual() && url()==first); now[Song]=0; assert(one(Song)==Silent); read(); assert(now[Song]==Silent && set(Song,0) && !one(Song));
    // Up to 1.0.21 it could stand there all the time: now only when it changes
    for(const char *old:{"AABAFB","AABAFC"}) { disk[L"\\a\\data\\map-view"]=old; read(); assert(!now[Song] && !one(Song) && usual()); }
    // The sign with the speed limit and the compass are not chosen any more: what an older version kept of them counts for nothing
    disk.clear(); read(); for(unsigned k:{6u,7u}) assert(!set(k,1) && !set(k,0)); disk[L"\\a\\data\\map-view"]="AABAFABCAAA"; read(); assert(usual() && url()==first);
    disk[L"\\a\\data\\map-view"]="AABAFD"; read(); assert(now[Song]==Silent && usual());
    // Under the map is not to be had over the cable: not chosen, and one kept by an older version is the usual again
    disk.clear(); read(); assert(!below && !set(Eta,Below) && !set(Lanes,1) && set(Lanes,0)); disk[L"\\a\\data\\map-view"]="AACAFAAAAAB"; read(); assert(now[Eta]==1 && one(Eta)==1 && !now[Lanes] && usual()); below=true;
    // The arrival time under the map: then the phone draws none
    disk.clear(); read(); assert(set(Song,3) && set(Eta,Below) && one(Song)==Silent && one(Eta)==Below && !set(Eta,4) && std::string(url()).find("showETA=no")!=std::string::npos && !usual()); disk.clear(); read();
    // Chosen with a phone: the address only if it is another one, never the size, and under the map only if it was so from the start
    disk.clear(); read(); assert(!live()); disk[L"\\a\\data\\map-view"]="BAACHDB"; assert(live() && !now[Size] && now[Zoom]==7 && std::string(url())=="maps:/car/instrumentcluster/map?showCompass=no&showETA=no&showSpeedLimit=user" && !live());
    disk[L"\\a\\data\\map-view"]="BACAFAB"; assert(!live() && !now[Eta] && now[Zoom]==5); now[Eta]=Below; assert(!live() && now[Eta]==Below); disk[L"\\a\\data\\map-view"]="BABAFAB"; assert(live() && now[Eta]==1);
    // The time as the phone has it
    disk.clear(); read(); assert(set(Eta,3) && std::string(url())=="maps:/car/instrumentcluster?showCompass=no&showETA=user&showSpeedLimit=user" && !usual());
    // Another window in the phone, or the address alone
    for(unsigned a=0;a<4;a++) for(unsigned b=0;b<4;b++) assert(another(a,b)==(a!=b && (a>1 || b>1)));
    // What plays: its own address, a map to begin with, and no zoom; back on the map the steps follow
    disk.clear(); read(); assert(cluster::first()==std::string(url())); assert(set(View,Music) && url()==std::string("nowplaying://") && cluster::first()==std::string("maps:/car/instrumentcluster/map") && set(Zoom,6)); restart(); assert(sent(100,20000)=="1@0 "); assert(set(View,0) && sent(30000,5000)=="2@0 ");
    // The free part and the millimetres: within the picture, settled when the phone connects
    disk.clear(); read(); assert(top()==42 && high()==370 && millimetres(110)==110 && millimetres(83)==83);
    for(unsigned s=0;s<3;s++) for(unsigned p=0;p<3;p++) { assert(set(Size,s) && set(Place,p) && top()+high()<=of(412)+1 && top()>=of(42)); }
    assert(set(Size,0) && top()==86 && high()==326 && set(Place,1) && top()==42 && high()==326 && set(Text,1) && millimetres(110)==138 && set(Text,2) && millimetres(110)==83 && !set(Text,3) && !set(Place,3) && !set(Lanes,2) && set(Lanes,1) && one(Lanes)==1);
    disk.clear(); read(); disk[L"\\a\\data\\map-view"]="AABAFAAACBB"; assert(!live() && !now[Place] && !now[Text] && now[Lanes]==1); disk[L"\\a\\data\\map-view"]="DABAFAAAAAA"; assert(live() && now[View]==Music);
    // The side of the steering wheel: no matter for the address, and settled when the phone connects
    disk.clear(); read(); assert(!now[Wheel] && set(Wheel,1) && usual() && url()==first && !set(Wheel,2)); now[Wheel]=0; assert(!live() && !now[Wheel]); read(); assert(now[Wheel]==1);
    // Steps back and forth from where it stands
    disk.clear(); read(); restart(); now[Zoom]=7; assert(sent(100,20000)=="1@0 2@6020 2@6620 "); now[Zoom]=6; assert(sent(30000,5000)=="3@0 "); now[Zoom]=3; assert(sent(40000,5000)=="3@0 3@600 3@1200 "); now[Zoom]=5; assert(sent(50000,5000)=="2@0 2@600 "); disk.clear(); read();
    // The zoom: nothing before the first picture, then slowly, again in the next session, also when the clock of the radio starts over
    assert(set(Zoom,3)); restart(); assert(!due(0,5) && sent(100,20000)=="1@0 3@6020 3@6620 "); assert(sent(30000,5000)=="");
    assert(set(Zoom,7)); restart(); assert(sent(0xfffff000u,20000)=="1@0 2@6020 2@6620 ");
    puts("OK");
}
