// src/fourth.h against a pretended HMI.
#include <ihu/ihu.h>
#include "../src/programs.h"
#include "../src/quiet.h"
#include "../src/fourth.h"
static unsigned clock_=1000; DWORD GetTickCount() { return clock_; } void Sleep(DWORD ms) { clock_+=ms; } DWORD GetLastError() { return 87; } static int handles; BOOL CloseHandle(HANDLE) { --handles; return 1; } HANDLE LoadLibraryW(const wchar_t*) { return (HANDLE)1; } void *GetProcAddressW(HANDLE,const wchar_t*) { return 0; }
void ihu_log(const wchar_t*,...) {} int wsprintfW(wchar_t *to,const wchar_t*,...) { wcscpy(to,L"tile"); return 4; }
static std::string kept; static bool have; HANDLE CreateFileW(const wchar_t*,DWORD,DWORD,void*,DWORD how,DWORD,HANDLE) { if(how==CREATE_ALWAYS) { have=true; kept=""; } if(!have) return INVALID_HANDLE_VALUE; ++handles; return (HANDLE)9; }
BOOL ReadFile(HANDLE,void *to,DWORD n,DWORD *g,void*) { *g=(DWORD)kept.copy((char*)to,n); return 1; } BOOL WriteFile(HANDLE,const void *p,DWORD n,DWORD *g,void*) { kept.append((const char*)p,n); *g=n; return 1; }
static std::map<unsigned,unsigned> mem; static bool there=true,may=true; static std::vector<unsigned> wrote;
static BOOL rd(HANDLE h,const void *a,void *to,DWORD n,DWORD *g) { assert(h==(HANDLE)61); if(!there) return 0; for(unsigned i=0;i<n/4;i++) { auto m=mem.find((unsigned)(size_t)a+i*4); if(m==mem.end()) return 0; ((unsigned*)to)[i]=m->second; } *g=n; return 1; }
static BOOL wr(HANDLE h,void *a,const void *p,DWORD n,DWORD *g) { assert(h==(HANDLE)61 && n==4 && ((size_t)a==0x300018 || (size_t)a==0x30001c)); if(!may) return 0; mem[(unsigned)(size_t)a]=*(const unsigned*)p; wrote.push_back((unsigned)(size_t)a); *g=n; return 1; }
int main() {
    using namespace fourth; auto run=[](int n,bool seen) { int told=0; while(n--) { clock_+=600; { const unsigned k=step(seen); told+=(int)k; }; } return told; };
    begin(L"\\x\\"); assert(!mine && !run(5,true));       // the functions are not there yet
    quiet::readOf=rd; quiet::writeOf=wr; quiet::openOf=[](DWORD,BOOL,DWORD id) { assert(id==62); ++handles; return (HANDLE)61; };
    quiet::snapshot=[](DWORD,DWORD) { return (HANDLE)2; }; quiet::done=[](HANDLE) { return 1; };
    static auto name=[](void *v,const wchar_t *n,unsigned id) { auto &p=*(programs::Process*)v; wcscpy(p.exe,n); p.id=id; }; quiet::first=[](HANDLE,void *v) { name(v,L"NK.EXE",1); return 1; }; quiet::next=[](HANDLE,void *v) { static int k; if(k++&1) return 0; name(v,L"hmimanager.exe",62); return 1; };
    unsigned &a=mem[0x300018],&n=mem[0x30001c]; const unsigned first[]={3,0,2,0,4,0}; for(int i=0;i<6;i++) mem[0x300000+i*4]=first[i];
    mem[0x2a34a50]=0x100000; mem[0x100000]=0x200000; mem[0x200000]=0x1f18d98; mem[0x200018]=0x300000;
    // Opened from the list: the number is learnt, not at once and not while hidden. Chosen on the driver display: given back once ours is seen
    a=0x64; n=7; run(9,false); assert(!mine); run(2,true); assert(!mine); run(3,true); assert(mine==7 && have && kept==std::string("\7\0\0\0",4) && wrote.empty());
    a=0x63; n=0; assert(!run(9,false) && a==0x63); assert(run(9,true)==1 && a==0x64 && n==7 && wrote==std::vector<unsigned>({0x30001c,0x300018})); assert(!run(20,true) && wrote.size()==2);
    // Opened by us, while the tile is of another app: that is not our number, and its tile is left to it. Opened from the list later
    a=0x64; n=9; opened(); mine=0; lookAt=0; app=0x64; number=9; run(9,true); assert(!mine); a=0x64; n=8; run(9,true); assert(mine==8);
    a=0; n=0; run(9,true); assert(!a && wrote.size()==2);
    // Kept for the next start
    mine=0; begin(L"\\x\\"); assert(mine==8); mine=0; a=0x63; run(9,true); assert(a==0x63); mine=8;
    // It cannot be written: no quarrel. Again and again: enough is enough
    may=false; run(30,true); assert(a==0x63 && written==Tries); may=true; written=0; for(int i=0;i<40;i++) { a=0x63; run(5,true); } assert(wrote.size()==2+2*Tries && a==0x63);
    // Chosen, and we stay hidden: with our own note the HMI is told once to read all and nothing is written; the radio's is changed; another app's is left alone
    { written=0; const size_t w=wrote.size(); a=0x64; n=8; run(2,false); reload(); assert(run(9,false)==All && wrote.size()==w); a=0x64; n=9; reload(); assert(!run(9,false) && n==9 && wrote.size()==w && mine==8);
      a=0x63; n=0; reload(); assert(run(9,false)==All && a==0x64 && n==8 && wrote.size()==w+2); there=false; reload(); assert(!run(3,false) && !waiting); there=true; run(3,false); a=0x63; n=0; }
    // Another app like ours in the place of ours is noticed, seen or not, until the place is ours or the radio's again
    { a=0x64; n=8; run(2,false); assert(!taken); n=9; run(2,false); assert(taken); n=8; run(2,false); assert(!taken); n=9; run(2,false); a=0x63; n=0; run(2,false); assert(!taken); }
    // Nonsense, a program that has ended, another one
    written=0; mem[0x300008]=0; run(9,true); assert(a==0x63); mem[0x300008]=2; there=false; run(9,true); assert(!hmi); there=true; run(9,true); assert(a==0x64);
    drop(); a=0x63; mem[0x200000]=0x1f18d9c; run(9,true); assert(never && a==0x63); drop(); assert(!handles); puts("OK");
}
