// src/choice.h against a pretended HMI: its table of sources, and the events of the driver display.
#include <ihu/ihu.h>
namespace shared { static struct { unsigned allowed,window,opened,reloaded,seen,wantFull,letting; } room_, *area=&room_; static unsigned pressed; static void press(unsigned v) { assert(v==1); ++pressed; } }
#include "../src/programs.h"
#include "../src/quiet.h"
#include "../src/fourth.h"
#include "../src/reopen.h"
#include "../src/tiles.h"
#include "../src/choice.h"
#include "../src/field.h"
static unsigned clock_=1000; DWORD GetTickCount() { return clock_; } static void (*finish)(); void Sleep(DWORD ms) { clock_+=ms; if(finish) finish(); } DWORD GetLastError() { return 0; } void SetLastError(DWORD) {} BOOL CloseHandle(HANDLE) { return 1; }
void ihu_log(const wchar_t*,...) {} int wsprintfW(wchar_t *to,const wchar_t*,...) { *to=0; return 0; } static bool file_; HANDLE CreateFileW(const wchar_t*,DWORD,DWORD,void*,DWORD how,DWORD,HANDLE) { if(how==CREATE_ALWAYS) file_=true; return file_ ? (HANDLE)9 : INVALID_HANDLE_VALUE; }
BOOL ReadFile(HANDLE,void*,DWORD,DWORD*,void*) { return 0; } BOOL WriteFile(HANDLE,const void*,DWORD,DWORD*,void*) { return 0; } HANDLE LoadLibraryW(const wchar_t*) { return (HANDLE)1; }
static int opened; static int act(void*,int) { ++opened; return 0; } static void *txt(void *p,const wchar_t*) { return p; }
static LONG (*crashed)(void**); static void *hear(DWORD,LONG(*f)(void**)) { crashed=f; return (void*)1; }
void *GetProcAddressW(HANDLE,const wchar_t *n) { const std::wstring s=n; if(s==L"AddVectoredExceptionHandler") return (void*)hear; if(!s.find(L"?RequestActivate")) return (void*)act; if(!s.find(L"??0NString")) return (void*)txt; return 0; }
// The HMI's memory, in words
static std::map<unsigned,unsigned> mem; static bool may=true; static int writes;
static BOOL rd(HANDLE,const void *a,void *to,DWORD n,DWORD *g) { assert(!(n&3)); for(unsigned i=0;i<n/4;i++) { auto m=mem.find((unsigned)(size_t)a+i*4); if(m==mem.end()) return 0; ((unsigned*)to)[i]=m->second; } *g=n; return 1; }
static BOOL wr(HANDLE,void *a,const void *p,DWORD n,DWORD *g) { const unsigned at=(unsigned)(size_t)a; const unsigned sh=(at&3)*8,m=(n==4 ? ~0u : (1u<<n*8)-1); assert(mem.count(at&~3u)); unsigned &w=mem[at&~3u]; assert((w>>sh&m)==0x63 || (w>>sh&m)==0x61); if(!may) return 0; w=(w&~(m<<sh))|(*(const unsigned*)p&m)<<sh; ++writes; *g=n; return 1; }
static void text(unsigned at,const char *s) { const size_t n=strlen(s)+1; for(size_t i=0;i<n+8;i++) { unsigned &w=mem[(unsigned)(at+i)&~3u]; const unsigned sh=(at+i)%4*8; w=(w&~(255u<<sh))|(unsigned)(unsigned char)(i<n ? s[i] : 0)<<sh; } }
enum : unsigned { Mgr=0x500000, Db=0x510000, Plan=0x520000, Data=0x530000, Names=0x540000 };
// Columns: appname (a text), playing (two of yes or no), appid, qtappid: the numbers stand at 8 and 12
static void build(unsigned unit) {
    mem.clear(); const unsigned note[]={3,0,2,0,4,0,0x64,7}; for(int i=0;i<8;i++) mem[0x300000+i*4]=note[i];
    mem[fourth::Root]=0x100000; mem[0x100000]=0x200000; mem[0x200000]=fourth::Kind; mem[0x200018]=0x300000;
    mem[choice::Manager]=Mgr; mem[Mgr+4]=0x501000; mem[Mgr+0x3c]=1; mem[Mgr+0x40]=Names; mem[Mgr+0x54]=unit;
    for(unsigned i=0;i<3;i++) { const unsigned c=0x501000+i*0x100; mem[c]=0; mem[c+4]=i<2 ? c+0x100 : 0; mem[c+8]=c+0x20; mem[c+0x20]=0x502000+i*0x101; mem[c+0x24]=i==1 ? (unsigned)Db : 0x600000u; text(0x502000+i*0x101,i==1 ? "DIMChart_SourceListDB" : "DIMChart_SourceListDB2"); }
    for(unsigned i=0;i<17;i++) mem[Db+i*4]=0;
    mem[Db]=choice::Kind; mem[Db+0xc]=Data; mem[Db+0x14]=5; mem[Db+0x18]=20; mem[Db+0x34]=16; mem[Db+0x38]=1; mem[Db+0x3c]=Plan;
    mem[Plan+12]=0x21100000; const char *n[]={"appname","a","b","appid","qtappid"}; unsigned id[5];
    for(unsigned i=0;i<5;i++) { id[i]=(i*64+64)/unit; text(Names+id[i]*unit,n[i]); }
    if(unit==1) for(unsigned i=0;i<5;i++) mem[Plan+16+i*4]=id[i]; else for(unsigned i=0;i<6;i+=2) mem[Plan+16+i*2]=id[i]<<16|(i<4 ? id[i+1] : 0);
    for(unsigned i=0;i<80;i++) mem[Data+i*4]=0;
}
static unsigned &app(unsigned line) { return mem[Data+line*16+8]; }
static unsigned events[0x1000],*q=events;
static void drain() { q[1]=q[2]=0; q[3]=0; }
// The driver display tells of a choice, as a text; slow: we look at every word of it. same: the sequence stands still
static unsigned seq=7;
static void tell(unsigned list,unsigned line,unsigned what,bool slow=false,const wchar_t *event=L"NotifyDataUpdate",bool same=false) {
    wchar_t b[60]; swprintf(b,60,L"6,%u,0,%u,55,%u,%u",same ? seq : ++seq,list,line,what);
    static unsigned m[60],n,at; n=tiles::put(m,L"DimManager"); at=4+q[1]/4; n+=tiles::put(m+n,event); m[n++]=0; m[n++]=3; n+=tiles::put(m+n,b);
    // When the one who looks waits, the one who writes gets on
    if(slow) finish=[] { for(unsigned i=0;i<n;i++) q[at+i]=m[i]; };
    for(unsigned i=0;i<n;i++) { q[at+i]=m[i]; if(slow) choice::listen(true); } finish=0; q[1]+=n*4; q[3]=1;
}
int main() {
    using namespace choice; auto run=[](unsigned ms,bool here,int sign) { for(unsigned i=0;i<ms;i+=100) { clock_+=100; if(sign) shared::area->window=clock_; step(here,shared::area->window,sign==1); } };
    quiet::readOf=rd; quiet::writeOf=wr; quiet::openOf=[](DWORD,BOOL,DWORD) { return (HANDLE)61; }; quiet::snapshot=[](DWORD,DWORD) { return (HANDLE)2; }; quiet::done=[](HANDLE) { return 1; };
    quiet::first=[](HANDLE,void *v) { auto &p=*(programs::Process*)v; wcscpy(p.exe,L"HMIManager.exe"); p.id=62; return 1; }; quiet::next=[](HANDLE,void*) { return 0; }; fourth::hmi=(HANDLE)61;
    for(unsigned unit:{2u,4u,1u}) {
        build(unit); heard=true; at=ours=made=lookAt=0; writes=0; app(0)=1; app(1)=0x63; app(2)=9;
        run(4000,true,1); assert(app(1)==0x61 && ours==2 && writes==1 && app(0)==1 && app(2)==9);
        // Made anew by the HMI, at another line; and at the end it is the radio's again, at once
        app(1)=9; app(3)=0x63; run(300,true,1); assert(app(3)==0x61 && ours==8 && app(1)==9); step(false,0,false); assert(app(3)==0x63 && !ours); const int w=writes; app(1)=0x61; run(9000,false,0); assert(writes==w); app(1)=9;
        // The program dies: the radio's at once, and nothing of ours follows. Not for what a library catches itself
        { const bool h=heard,k=noted; begin(L""); heard=h; noted=k; app(3)=0x63; at=made=lookAt=0; run(300,true,1); assert(app(3)==0x61); unsigned code=0xe06d7363; void *p[2]={&code,0}; assert(crashed); crashed(p); assert(app(3)==0x61 && ours); code=0xc0000005; crashed(p); assert(app(3)==0x63 && !ours); run(3000,true,1); assert(app(3)==0x63); dead=false; }
        // Left so by a bad end: put right at the next start
        app(3)=0x61; at=made=lookAt=0; step(false,0,false); assert(app(3)==0x63 && !ours);
    }
    // Not as we know it: left alone. As soon as it is there it is taken
    for(int how=0;how<10;how++) { build(2); at=ours=lookAt=0; writes=0; may=true; app(1)=0x63;
        if(how==0) mem[choice::Manager]=0; if(how==1) mem[Db]=0x42180b0c; if(how==2) mem[Db+0x38]=0; if(how==3) mem[Db+0x18]=0; if(how==4) mem[Plan+12]=0x21120000; if(how==5) text(Names+4*64,"appix"); if(how==6) mem.erase(Data+0x18); if(how==7) may=false; if(how==8) mem[0x501104]=mem[0x501004]=0x501000,mem[0x501120]=0x502000;
        if(how==9) mem[0x200000]=fourth::Kind+4;
        run(7000,true,1); assert(fourth::never==(how==9)); fourth::never=false; assert(!ours && !writes && (how==6 || app(1)==0x63)); }
    // Empty lines may hold anything; the number may be a small one that shares its word; few lines, or wide ones
    fourth::hmi=(HANDLE)61; may=true; build(2); app(1)=0x63; app(5)=~0u; at=lookAt=0; run(300,true,1); assert(ours==2 && app(5)==~0u);
    build(2); mem[Plan+12]=0x21144000; app(1)=0x630064; at=lookAt=0; run(300,true,1); assert(ours==2 && app(1)==0x610064); step(false,0,false); assert(app(1)==0x630064);
    build(2); mem[Plan+12]=0x21155000; app(1)=0x63640000; at=lookAt=0; run(300,true,1); assert(ours==2 && app(1)==0x61640000);
    build(2); mem[Db+0x18]=8; app(1)=0x63; app(9)=0x63; at=lookAt=0; run(300,true,1); assert(ours==2 && app(9)==0x63);
    // The table goes: nothing more is written there, and it is found again
    { const int w=writes; mem[Db+0xc]=0x30000000; run(300,true,1); assert(!ours && writes==w); mem[Db+0xc]=Data; run(4000,true,1); assert(ours==2); }
    // Not before a choice was heard once; that is kept
    file_=false; heard=noted=false; build(2); app(1)=0x63; lookAt=at=0; run(5000,true,1); assert(!ours && app(1)==0x63 && !file_); heard=true; run(300,true,1); assert(ours==2 && file_); heard=noted=false; begin(L""); assert(heard && noted);
    // What stands there at the first look is old. Then a choice of ours, seen at each word, and once only, also when the HMI has taken it
    listen(true); __atomic_store_n(&tiles::queue,q,__ATOMIC_RELEASE); unsigned &p=shared::pressed; const unsigned f=reopen::full; auto look=[] { for(int i=0;i<700;i++) { ++clock_; listen(true); } };
    tell(0x1f,2,1); listen(true); assert(!p); drain(); look(); assert(!p);
    tell(0x1f,2,1,true); listen(true); assert(p==1); look(); drain(); look(); assert(p==1); run(500,true,1); assert(reopen::full==f+1 && !chosen && !opened);
    // The HMI was quicker: only what it has left is seen. The same number again, once it was taken
    tell(0x1f,2,1); drain(); look(); assert(p==2); tell(0x1f,2,1,false,L"NotifyDataUpdate",true); look(); assert(p==3); drain(); look(); assert(p==3);
    // Another line, another list, only marked; behind another event, and an old one behind a short one
    tell(0x1f,1,1,true); look(); drain(); tell(0x1c,2,1,true); look(); drain(); tell(0x1f,2,0,true); look(); drain(); look(); assert(p==3);
    tell(3,3,3,false,L"SomethingElse"); tell(0x1f,2,1); listen(true); assert(p==4); drain(); look(); assert(p==4); q[4]=2; q[1]=8; look(); drain(); look(); assert(p==4); run(300,true,1);
    // Two at once: the later one counts. Without a phone it is passed over, but heard
    tell(0x1f,1,1); tell(0x1f,2,1); look(); assert(p==5); drain(); look(); assert(p==5); heard=false; tell(0x1f,2,1); listen(false); drain(); listen(false); look(); assert(p==5 && heard); run(300,true,1);
    // Other texts
    { unsigned v[7],m[40]; for(const wchar_t *t:{L"6,1,2,31,5,2",L"6,1,2,31,5,2,1,1",L"5,1,2,31,5,2,1",L"6,1,,31,5,22,1",L"6,1,2,31,5,2,",L"6,a,2,31,5,2,1",L"2,31,1"}) { tiles::put(m,t); assert(!numbers(m,v)); } tiles::put(m,L"6,10,2,31,97,12,1"); assert(numbers(m,v) && v[1]==10 && v[3]==31 && v[5]==12 && v[6]==1); }
    // Our app runs off the screen: it plays, and nothing else is touched. No window: opened at once
    { const unsigned was=reopen::full; run(500,true,2); chosen=clock_|1; run(9000,true,2); assert(!opened && reopen::full==was && !reopen::chosen && !chosen); run(300,true,1); assert(reopen::full==was); }
    shared::area->window=0; shared::area->allowed=0; chosen=clock_|1; run(300,true,0); assert(reopen::chosen && reopen::direct && !opened && shared::area->allowed==1);
    // The sizes of the tile (src/field.h): only read, found among the other tables, in both sorts, and asked for again until they are there
    for(unsigned unit:{2u,4u,1u}) for(unsigned kind:{(unsigned)field::Kind,(unsigned)choice::Kind}) {
        build(unit); text(0x502101,field::Name); mem[Db]=kind; mem[Db+0x18]=6; mem[Plan+12]=0x33333000;
        for(unsigned l=0;l<6;l++) for(unsigned c=0;c<5;c++) mem[Data+l*20+c*4]=l*100+c;
        mem[Db+0x34]=20; mem[Data+3*20+16]=(unsigned)-499; mem[Db+0x38]=0;
        const auto was=mem; const int w=writes; field::done=false; field::tries=field::lookAt=0; fourth::hmi=(HANDLE)61; fourth::never=false;
        auto wait=[] { for(int i=0;i<50;i++) { clock_+=100; field::step(); } };
        wait(); assert(!field::done && field::tries); mem[Db+0x38]=1; wait(); assert(field::done && field::lines==6 && field::columns==5);
        assert(field::sizes[2][1]==201 && (int)field::sizes[3][4]==-499 && field::sizes[5][0]==500); mem[Db+0x38]=0; assert(mem==was && writes==w);
        wchar_t s[40]; assert(!wcscmp(field::text(0x502101,s),L"HMICHART_QT_WIDGET_SIZE"));
    }
    // Small numbers share a word; another program, no such table, or an odd one: given up in the end, and nothing is written
    build(2); text(0x502101,field::Name); mem[Db]=field::Kind; mem[Plan+12]=0x44443000; mem[Data]=748u<<16|576; mem[Data+4]=397u<<16|499; field::done=false; field::tries=field::lookAt=0; field::step(); assert(field::done && field::sizes[0][0]==748 && field::sizes[0][1]==576 && field::sizes[0][2]==397 && field::sizes[0][3]==499);
    for(int how=0;how<5;how++) { build(2); if(how) text(0x502101,field::Name); if(how!=2) mem[Db]=field::Kind; else mem[Db]=5; if(how==1) mem[choice::Manager]=0; if(how==3) mem[Db+0x14]=99; if(how==4) mem.erase(Data); const int w=writes; field::done=false; field::tries=field::lookAt=0; fourth::hmi=(HANDLE)61;
        for(int i=0;i<2000;i++) { clock_+=100; field::step(); } assert(field::done && field::tries==field::Tries && writes==w); }
    puts("OK");
}
