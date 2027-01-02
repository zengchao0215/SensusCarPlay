// src/quiet.h against a pretended DiPO.exe.
#include <ihu/ihu.h>
#include "../src/programs.h"
#include "../src/quiet.h"
static unsigned clock_=1000; DWORD GetTickCount() { return clock_; } void Sleep(DWORD ms) { clock_+=ms; } DWORD GetLastError() { return 87; } BOOL CloseHandle(HANDLE) { return 1; } HANDLE LoadLibraryW(const wchar_t*) { return (HANDLE)1; }
static std::string said; void ihu_log(const wchar_t *f,...) { wchar_t b[300]; std::wstring s(f); for(size_t i;(i=s.find(L"%s"))!=s.npos;) s.replace(i,2,L"%ls"); va_list v; va_start(v,f); vswprintf(b,300,s.c_str(),v); va_end(v); for(wchar_t *p=b;*p;p++) said+=(char)*p; said+='\n'; }
static std::vector<unsigned char> mem(0x110000); static bool there=true,may=true; static int at_,puts_;
static HANDLE snap(DWORD,DWORD) { at_=0; return (HANDLE)2; } static BOOL shut(HANDLE) { return 1; } static BOOL proc(HANDLE,void *v) { auto &p=*(programs::Process*)v; assert(p.size==sizeof p); if(at_>1 || (at_==1 && !there)) return 0; wcscpy(p.exe,at_?L"dipo.exe":L"NK.EXE"); p.id=60+at_++; return 1; }
static HANDLE opened(DWORD,BOOL,DWORD id) { assert(id==61); return (HANDLE)61; } static BOOL rd(HANDLE h,const void *a,void *to,DWORD n,DWORD *g) { assert(h==(HANDLE)61); if(!there) return 0; memcpy(to,&mem[(size_t)a],n); *g=n; return 1; }
static BOOL wr(HANDLE h,void *a,const void *from,DWORD n,DWORD *g) { assert(h==(HANDLE)61 && (((size_t)a==0xd03f9 || (size_t)a==0xd03e9) && n==1 || (size_t)a==0xe1034 && n==4)); if(!may || !there) return 0; memcpy(&mem[(size_t)a],from,n); *g=n; ++puts_; return 1; }
static LONG (*handler)(void**); static void *add(DWORD,LONG(*f)(void**)) { handler=f; return (void*)f; }
void *GetProcAddressW(HANDLE,const wchar_t *n) { const std::pair<std::wstring,void*> f[]={{L"ReadProcessMemory",(void*)rd},{L"?RequestStartUpCarPlayEvent@IPI_HMIManager@@SA?AW4IPI_RESULT@@XZ",(void*)+[] { return 0; }},{L"WriteProcessMemory",(void*)wr},{L"OpenProcess",(void*)opened},{L"CreateToolhelp32Snapshot",(void*)snap},{L"CloseToolhelp32Snapshot",(void*)shut},{L"Process32First",(void*)proc},{L"Process32Next",(void*)proc},{L"AddVectoredExceptionHandler",(void*)add}}; for(auto &x:f) if(x.first==n) return x.second; assert(!"a name"); return 0; }
int main() {
    unsigned char &s=mem[0xd03f9]; using namespace quiet;
    // Another program: read, never written
    assert(lookUp()); wanted=1; step(); assert(never && !puts_ && !s && said.find("another one")!=said.npos); never=false; lookAt=0;
    // Its last word makes the sum right: each step of the sum can be undone.
    auto codeSum=[&](unsigned sum) { unsigned h=0x811c9dc5; for(unsigned a=Code;a<Code+Bytes-4;a+=4) { unsigned v; memcpy(&v,&mem[a],4); h=(h^v)*0x01000193u; } unsigned inv=1; for(int i=0;i<6;i++) inv*=2-0x01000193u*inv; const unsigned v=(sum*inv)^h; memcpy(&mem[Code+Bytes-4],&v,4); };
    codeSum(Sum);
    wanted=0; step(); assert(!puts_); wanted=1; step(); assert(s==1 && on && puts_==1); step(); assert(puts_==1); s=0; step(); assert(s==1 && again==1);     // the radio has begun anew
    wanted=0; step(); assert(!s && !on); step(); assert(puts_==3); wanted=1; step(); assert(s==1 && again==0);
    // It ends and comes back; a value that is not known; a crash; a refusal
    there=false; s=0; step(); assert(!on && !program); clock_+=3000; step(); assert(!on); there=true; step(); assert(!on); clock_+=3000; step(); assert(s==1);
    { unsigned code=0xe06d7363; void *p[2]={&code,0}; onCrash(p); assert(s==1 && !over); }
    onCrash(0); assert(!s && over); over=0; on=0; s=7; step(); assert(never && s==7 && !on); never=false; s=0; may=false; step(); assert(never && !s && !on); may=true; never=false; drop(); lookAt=0;
    // Which source plays: read from the same program, nothing is written
    { auto set=[&](size_t a,unsigned v) { memcpy(&mem[a],&v,4); }; assert(program || find()); const int w=puts_; set(0xd03a4,0); listen(); assert(!source); set(0xd03a4,0xe0000); set(0xe0044,1); set(0xe004c,0x5d); listen(); assert(source==0x1015d); set(0xe0044,2); set(0xe004c,3); listen(); listen(); assert(source==0x10203 && puts_==w && said.find("source: 3, whose 2")!=said.npos); there=false; listen(); assert(source==0x10203); there=true; }
    // A phone for the list of sources: only without a session of its own, only a number we know, taken back at the end
    { auto set=[&](size_t a,unsigned v) { memcpy(&mem[a],&v,4); }; auto is=[&] { unsigned v; memcpy(&v,&mem[0xe1034],4); return v; }; const int w=puts_;
      shown=1; set(0xd087c,0); label(); set(0xd087c,0xe1002); label(); assert(puts_==w && !named); set(0xd087c,0xe1000);
      mem[0xe100c]=1; set(0xe1034,4); label(); assert(is()==4 && !named); mem[0xe100c]=0; set(0xe1034,77); label(); assert(is()==77 && !named && puts_==w);
      set(0xe1034,0); label(); assert(is()==5 && named && turn==1); label(); assert(puts_==w+1); set(0xe1034,2); label(); assert(is()==5 && turn==2);
      shown=0; label(); assert(!is() && !named && turn==3); label(); assert(turn==3 && puts_==w+3);
      shown=1; label(); mem[0xe100c]=1; set(0xe1034,3); label(); shown=0; label(); assert(is()==3); mem[0xe100c]=0;          // it has its own phone now: not ours to clear
      set(0xe1034,0); shown=1; for(int i=0;i<200;i++) { set(0xe1034,0); label(); } assert(!is() && !named); shown=0; label();   // it does not want to
      may=false; shown=1; label(); assert(!named && !is()); may=true; shown=0; label(); shown=1; label(); assert(is()==5); onCrash(0); assert(!is()); over=0; named=0; shown=0; renamed=0;
      set(0xe1034,5); s=0; drop(); repair(); assert(!is()); drop(); set(0xe1034,5); mem[0xe100c]=1; repair(); assert(is()==5); mem[0xe100c]=0; set(0xe1034,0); drop(); }
    // "Start automatically" is off: the phone is plugged in and nothing begins
    { auto set=[&](size_t a,unsigned v) { memcpy(&mem[a],&v,4); }; static int calls; assert(program || find()); change=[] { ++calls; return 0; }; const int w=puts_;
      auto go=[&](int s) { for(int i=0;i<s*5;i++) { begin(); clock_+=200; } };
      set(NoPhone,1); set(Begun,0); go(30); assert(!calls); set(NoPhone,0); go(4); assert(!calls); go(3); assert(calls==1); go(12); assert(calls==1); go(60); assert(calls==3);
      set(NoPhone,1); go(1); set(NoPhone,0); go(3); set(Begun,1); go(30); assert(calls==3); set(Begun,3); go(30); assert(calls==3);      // the radio begins by itself
      set(Begun,0); here=1; go(30); assert(calls==3); here=0; go(4); assert(calls==3); go(3); assert(calls==4); here=1; go(30); assert(calls==4); here=0;
      set(NoPhone,9); go(30); set(NoPhone,0); set(Begun,77); go(30); assert(calls==4); never=true; set(Begun,0); go(30); assert(calls==4 && puts_==w); never=false; drop(); go(30); assert(calls==4); }
    // The other verified DiPO has its own five addresses, including cleanup and startup state.
    { codeSum(0x0f5d5c05); wanted=1; lookAt=0; never=false; step();
      assert(program && mem[0xd03e9]==1 && !s && addresses.sw==0xd03e9);
      auto set=[&](size_t a,unsigned v) { memcpy(&mem[a],&v,4); };
      set(0xd0394,0xe0000); set(0xe0044,1); set(0xe004c,0x5d); source=0; listen(); assert(source==0x1015d);
      set(0xd086c,0xe1000); set(0xe1034,0); mem[0xe100c]=0; shown=1; label(); assert(named && mem[0xe1034]==5); shown=0; label(); assert(!named && !mem[0xe1034]);
      set(0xc2ac8,1); set(0xd0384,0); idle=99; begin(); assert(!idle && plugged==1);
      wanted=0; step(); assert(!mem[0xd03e9] && !on); drop();
      codeSum(Sum); }
    // Left on by a run that was killed; the radio's own use for a moment is not touched
    s=1; repair(); assert(!s); drop(); wanted=0; over=1; run(0); assert(handler && !s); puts(said.c_str()); puts("OK");
}
