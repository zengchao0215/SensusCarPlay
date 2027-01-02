// src/guide.h: what is made of the phone's words, without a phone. The talk itself is tried by phone.py
#include <ihu/ihu.h>
#include "../src/guide.h"
static unsigned clock_=5000; static std::string said;
DWORD GetTickCount() { return clock_; } void Sleep(DWORD) {}
void ihu_log(const wchar_t *f,...) { va_list v; va_start(v,f); wchar_t b[400]; vswprintf(b,400,f,v); va_end(v); for(const wchar_t *c=b;*c;c++) said+=(char)*c; said+='\n'; }
int wsprintfW(wchar_t *o,const wchar_t *f,...) { va_list v; va_start(v,f); const int n=vswprintf(o,100,f,v); va_end(v); return n; }
static void local(WORD *t) { t[4]=23; t[5]=50; }
HANDLE LoadLibraryW(const wchar_t*) { return (HANDLE)1; } void *GetProcAddressW(HANDLE,const wchar_t*) { return (void*)local; } HANDLE CreateThread(void*,DWORD,DWORD(*)(void*),void*,DWORD,DWORD*) { return 0; } BOOL CloseHandle(HANDLE) { return 1; }
using namespace guide;
static std::string part(unsigned id,const std::string &v) { const unsigned n=4+(unsigned)v.size(); return std::string{(char)(n>>8),(char)n,(char)(id>>8),(char)id}+v; }
static std::string num(unsigned v,int n) { std::string s; while(n--) s+=(char)(n<4 ? v>>(8*n) : 0); return s; }
static void lead(const std::string &s) { onRoute(Parts{(const u8*)s.data(),(U)s.size(),0,0,0}); } static void bend(const std::string &s) { onTurn(Parts{(const u8*)s.data(),(U)s.size(),0,0,0}); }
static std::wstring now() { gather(); if(!told_) return L"-"; const auto &w=words[told_&1]; return std::wstring(w.arrival)+L"|"+w.far+L"|"+w.street+L"|"+std::to_wstring(w.arrow); }
int main(int c,char **v) {
    forget(); assert(now()==L"-");
    bend(part(1,num(0,2))+part(3,"\1")+part(4,std::string("First\0",6))); bend(part(1,num(1,2))+part(3,num(30,1))+part(2,"Take the third exit"));
    // No zone: by the car's clock, past midnight; lengths by the metres
    lead(part(1,"\1")+part(5,num(1798800000,8))+part(6,num(900,8))+part(7,num(12400,4))+part(10,num(1250,4))+part(13,num(0,2)+num(1,2))); assert(now()==L"0:05  \x00b7  12 km  \x00b7  15 min|1.2 km|First|1");
    // Only what changes is told. The phone's own words come before the metres; the second turn has only a description
    U seen=told_; assert(now()==now() && told_==seen); lead(part(11,"800")+part(12,"\2")+part(13,num(1,2))); assert(now()==L"0:05  \x00b7  12 km  \x00b7  15 min|800 m|Take the third exit|12" && told_!=seen);
    lead(part(21,num(60,2))+part(6,num(7300,8))+part(8,"7,5 mi")); assert(now().find(L":")!=std::wstring::npos && now().find(L"7,5 mi  \x00b7  2 h 2 min|800 m")!=std::wstring::npos);
    { const unsigned m=(1798800000u/60+60)%1440; wchar_t w[9]; wsprintfW(w,L"%u:%02u",m/60,m%60); assert(!now().find(w)); } lead(part(21,num((unsigned)-600,2))); { const unsigned m=(1798800000u/60-600+1440)%1440; wchar_t w[9]; wsprintfW(w,L"%u:%02u",m/60,m%60); assert(!now().find(w)); }
    // An app that does not tell it, the goal, and the end
    lead(part(20,num(0,1))); assert(now()==L"-"); lead(part(20,"\1")); assert(now()!=L"-"); lead(part(1,"\2")); assert(now()==L"-"); lead(part(1,"\1")); assert(now()!=L"-"); lead(part(1,num(0,1))); assert(now()==L"-"); lead(part(1,"\1")); assert(now()==L"-");
    // The lanes before a turn: three of them, all in one value; only while the phone shows them
    { auto lanes=[](const std::string &s) { onLanes(Parts{(const u8*)s.data(),(U)s.size(),0,0,0}); };
      auto one=[](unsigned n,unsigned good,std::string ways,int lit) { return part(0,num(n,2))+part(1,num(good,1))+ways+(lit<2000 ? part(3,num((unsigned)lit,2)) : ""); };
      lanes(part(1,num(7,2))+part(2,one(0,0,part(2,num((unsigned)-90,2)),1000)+one(1,1,part(2,num(0,2))+part(2,num(90,2)),90)+one(2,2,part(2,num(45,2)+num(90,2)),2000))+part(3,"Keep right"));
      lead(part(1,"\1")+part(20,"\1")+part(6,num(900,8))+part(16,num(7,2))); now(); assert(told_ && !words[told_&1].lanes); lead(part(18,"\1")); const U before=told_; now(); const auto &w=words[told_&1];
      assert(told_!=before && w.lanes==3 && w.lane[0].all==64 && !w.lane[0].lit && w.lane[1].all==5 && w.lane[1].lit==4 && w.lane[2].all==6 && w.lane[2].lit==6);
      lanes(part(1,num(8,2))+part(2,one(0,1,part(2,num(0,2)),0))+part(2,one(1,0,part(2,num(180,2)),1000))); lead(part(16,num(8,2))); now(); { const auto &v=words[told_&1]; assert(v.lanes==2 && v.lane[0].lit==1 && v.lane[1].all==16 && !v.lane[1].lit); }
      // Nine of them, or one that leads nowhere: none is shown
      std::string many; for(unsigned i=0;i<9;i++) many+=one(i,1,part(2,num(0,2)),0); lanes(part(1,num(8,2))+part(2,many)); now(); assert(!words[told_&1].lanes); lanes(part(1,num(8,2))+part(2,one(0,1,"",1000))); now(); assert(!words[told_&1].lanes);
      lead(part(18,num(0,1))); now(); assert(!words[told_&1].lanes); lead(part(1,num(0,1))); assert(now()==L"-");
      for(unsigned a=0;a<65536;a++) lanes::way(a); assert(lanes::way(0)==1 && lanes::way(90)==4 && lanes::way((unsigned)-45)==128 && lanes::way(180)==16 && lanes::way((unsigned)-180)==16 && !lanes::way(1000)); }
    // Turning back: over the left, or over the right where they drive on the left
    { forget(); bend(part(1,num(1,2))+part(3,"\4")+part(4,"A")+part(8,num(1,1))); lead(part(1,"\1")+part(6,num(60,8))+part(13,num(1,2))); now(); assert(words[told_&1].arrow==BackRight && lanes::left); bend(part(1,num(1,2))+part(3,"\4")+part(4,"A")+part(8,num(0,1))); now(); assert(words[told_&1].arrow==Back && !lanes::left); lead(part(1,num(0,1))); now(); }
    // Nonsense
    for(unsigned i=0;i<5000;i++) { std::string s; unsigned x=i*2654435761u; for(unsigned k=0;k<x%60;k++) { x=x*1103515245+12345; s+=(char)(k%5==1 ? x>>29 : k%5==3 ? x>>27 : k%5==0 || k%5==2 ? 0 : x>>16); } lead(s); bend(s); onLanes(Parts{(const u8*)s.data(),(U)s.size(),0,0,0}); now(); }
    for(unsigned k=0;k<300;k++) assert(arrow(k)<=Ring+9); assert(arrow(2)==Right && arrow(27)==Goal && arrow(28)==Ring+1 && arrow(36)==Ring+9 && arrow(37)==Ring && arrow(47)==SharpLeft && arrow(53)==SlightRight);
    for(const char *t:{"First","third","12 km","0:05"}) assert(said.find(t)==said.npos);
    // The picture of them, as files for lanes.py: all kinds, and more kinds than any road has
    if(c>1) for(unsigned k=0;k<5;k++) {
        static const lanes::Lane road[5][8]={{{64,0},{1,0},{5,4},{6,6}},{{1,1}},{{128,0},{32,0},{16,16},{8,8},{2,2},{4,4},{64,64},{1,1}},{{255,1},{255,255},{255,0},{255,2},{255,4},{255,8},{255,16},{255,32}},{{1,1},{1,1},{1,0}}}; static const unsigned many[]={4,1,8,8,3};
        const unsigned char *at; const unsigned n=lanes::picture(road[k],many[k],at); assert(n); FILE *f=fopen((std::string(v[1])+"/lanes-"+std::to_string(k)+".png").c_str(),"wb"); fwrite(at,1,n,f); fclose(f);
    }
    { const unsigned char *at; lanes::Lane none[8]={}; assert(!lanes::picture(none,0,at) && !lanes::picture(none,9,at)); }
    puts("OK");
}
