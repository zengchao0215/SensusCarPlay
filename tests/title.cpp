// src/title.h against a pretended DiPO.exe and a pretended library of the radio.
#include <ihu/ihu.h>
#include "../src/programs.h"
#include "../src/boot.h"
#include "../src/quiet.h"
#include "../src/title.h"
#include <set>
static unsigned clock_=1000; DWORD GetTickCount() { return clock_; } void Sleep(DWORD ms) { clock_+=ms; } DWORD GetLastError() { return 87; }
static std::string said; void ihu_log(const wchar_t *f,...) { wchar_t b[300]; std::wstring s(f); for(size_t i;(i=s.find(L"%s"))!=s.npos;) s.replace(i,2,L"%ls"); va_list v; va_start(v,f); vswprintf(b,300,s.c_str(),v); va_end(v); for(wchar_t *p=b;*p;p++) said+=(char)*p; said+='\n'; }
int wsprintfW(wchar_t *to,const wchar_t *f,...) { std::wstring s(f); for(size_t i;(i=s.find(L"%s"))!=s.npos;) s.replace(i,2,L"%ls"); va_list v; va_start(v,f); const int n=vswprintf(to,340,s.c_str(),v); va_end(v); return n; }
// Files: only whether they are there
static std::set<std::wstring> files; static std::wstring open_;
HANDLE CreateFileW(const wchar_t *n,DWORD,DWORD,void*,DWORD how,DWORD,HANDLE) { if(how==OPEN_EXISTING && !files.count(n)) return INVALID_HANDLE_VALUE; files.insert(n); return (HANDLE)9; }
BOOL WriteFile(HANDLE,const void*,DWORD n,DWORD *g,void*) { *g=n; return 1; } BOOL ReadFile(HANDLE,void*,DWORD,DWORD*,void*) { return 0; } BOOL FlushFileBuffers(HANDLE) { return 1; } DWORD GetFileSize(HANDLE,DWORD*) { return 1; } BOOL CloseHandle(HANDLE) { return 1; }
BOOL DeleteFileW(const wchar_t *n) { return files.erase(n)>0; }
static int threads; HANDLE CreateThread(void*,DWORD,DWORD(*f)(void*),void *a,DWORD,DWORD*) { ++threads; f(a); return (HANDLE)3; }
static bool marked_(); static bool has=true; static int calls,made; HANDLE LoadLibraryW(const wchar_t *n) { assert(std::wstring(n)==L"NDeviceLib.dll"); return (HANDLE)1; }
static void *f_make(void *b) { ++made; assert(b==title::box); title::box[0]=1; return b; } static int f_start(void *b) { assert(marked_()); assert(b==title::box && files.size()==1); ++calls; return 0; }     // while it works the mark is there
void *GetProcAddressW(HANDLE,const wchar_t *n) { if(!has) return 0; const std::wstring s=n; if(!s.find(L"??0NIPodSystemApdh@@")) return (void*)f_make; assert(!s.find(L"?StartNowPlaying@NIPodSystemApdh@@")); return (void*)f_start; }
static std::vector<unsigned char> mem(0x110000); static int puts_,marks;
static BOOL rd(HANDLE,const void *a,void *to,DWORD n,DWORD *g) { if((size_t)a+n>mem.size()) return 0; memcpy(to,&mem[(size_t)a],n); *g=n; return 1; }
static BOOL wr(HANDLE,void *a,const void *from,DWORD n,DWORD *g) { const size_t at=(size_t)a; assert((at==0xe103c && n==4) || (at==0xe2008 && n==4) || (at==0xe2020 && n==4 && !*(const int*)from) || ((at==0xe201d || at==0xe202d) && n==1 && !*(const char*)from)); memcpy(&mem[at],from,n); *g=n; if(at==0xe103c) ++puts_; else ++marks; return 1; }
static bool marked_() { return mem[0xe2008]==1; }
static void set(size_t a,unsigned v) { memcpy(&mem[a],&v,4); } static unsigned is(size_t a) { unsigned v; memcpy(&v,&mem[a],4); return v; }
static void go(int ms) { for(;ms>0;ms-=200) { title::step(); clock_+=200; } }
// As DiPO.exe does it: the number, then what the place holds
static void song() { const unsigned n=is(0xe200c)>=4 ? 0 : is(0xe200c)+1; set(0xe200c,n); set(0xe3000+0x2c+n*0x30+4,1); }
int main(int argc, char**) {
    if(argc>1) quiet::addresses=quiet::version0f5d5c05;
    quiet::readOf=rd; quiet::writeOf=wr; quiet::program=(HANDLE)61;
    title::begin(L"\\x\\"); assert(!title::off);
    set(quiet::addresses.titleManager,0xe2000); set(quiet::addresses.face,0xe1000); set(0xe2000,0xe3000); set(0xe2004,0xe1000);
    // No phone: nothing. A phone: asked once, after a moment; without a title nothing is written
    go(5000); assert(!calls); quiet::shown=1; go(800); assert(!calls); go(1000); assert(calls==1 && made==1 && files.empty()); go(3000); assert(!puts_ && !quiet::titles);
    // Titles: the number follows, all the way round, and the HMI is to ask each time
    for(unsigned i=1;i<=12;i++) { song(); go(1000); assert(quiet::titles==i && is(0xe103c)==is(0xe200c) && is(0xe103c)==i%5); } go(60000); assert(quiet::titles==12 && calls==1 && puts_==12);
    // Gone and here again: asked anew, and the title that is there is told once
    quiet::shown=0; go(1000); quiet::shown=1; go(3000); assert(calls==2 && made==1 && quiet::titles==13 && puts_==12);
    // The mark: there while the phone is, and the two values for muting stay at 0
    assert(is(0xe2008)==1); mem[0xe202d]=1; mem[0xe202c]=7; mem[0xe202f]=9; set(0xe2020,1); go(400); assert(!mem[0xe202d] && !is(0xe2020) && mem[0xe202c]==7 && mem[0xe202f]==9); set(0xe2008,0); mem[0xe201d]=5; mem[0xe201c]=1; go(400); assert(is(0xe2008)==1 && !mem[0xe201d] && mem[0xe201c]==1); mem[0xe201c]=0; go(3000);
    { const unsigned n=quiet::titles; song(); go(400); set(0xe2018,1); go(2000); assert(quiet::titles==n); set(0xe2018,2); go(400); assert(quiet::titles==n+1); go(20000); assert(quiet::titles==n+1);      // held back until the picture is there
      song(); go(400); set(0xe2018,1); go(3000); assert(quiet::titles==n+1); go(1400); assert(quiet::titles==n+2 && title::bare); go(9000); set(0xe2018,2); go(400); assert(quiet::titles==n+3 ); set(0xe2018,0); go(2000); assert(quiet::titles==n+3 && !title::bare); }
    quiet::shown=0; go(400); assert(!is(0xe2008)); set(0xe2008,1); go(400); assert(is(0xe2008)==1); quiet::shown=1; go(400); quiet::shown=0; go(400); assert(!is(0xe2008));      // of a killed run: known as ours with the next phone
    calls=2; puts_=12; quiet::titles=13;
    // Nothing comes: asked again only while CarPlay is the source, three times at most
    quiet::shown=0; go(400); set(0xe3000+0x2c+is(0xe200c)*0x30+4,0); quiet::shown=1; go(40000); assert(calls==3); quiet::source=0x1015d; go(120000); assert(calls==5 && quiet::titles==13);
    // A session of its own, or something that is not as we know it: hands off
    { const int c=calls; quiet::shown=0; go(400); const int w=puts_,k=marks; quiet::shown=1; mem[0xe100c]=1; set(0xe2008,1); set(0xe2020,1); mem[0xe202d]=1; song(); go(30000); quiet::shown=0; go(400); assert(marks==k && is(0xe2008)==1 && is(0xe2020)==1); quiet::shown=1; go(400); assert(puts_==w && calls==c); mem[0xe100c]=0; set(0xe2008,0);
      set(0xe2004,0xe1004); go(30000); set(0xe2004,0xe1000); set(0xe103c,77); go(30000); set(0xe103c,0); set(0xe200c,5); go(30000); set(0xe200c,0); set(quiet::addresses.titleManager,0x7fffffff); go(5000); set(quiet::addresses.titleManager,2); go(5000); set(quiet::addresses.titleManager,0);
      go(30000); assert(puts_==w && calls==c && said.find("not as we know it")!=said.npos); set(quiet::addresses.titleManager,0xe2000); quiet::program=0; go(5000); assert(calls==c); quiet::program=(HANDLE)61; }
    // No songs wanted: nothing is told and the mark goes; wanted again, the one that plays is told
    { quiet::shown=0; go(400); quiet::shown=1; go(3000); const unsigned n=quiet::titles; quiet::silent=true; song(); go(5000); assert(quiet::titles==n && !is(0xe2008)); quiet::silent=false; go(1000); assert(quiet::titles==n+1 && is(0xe2008)==1); calls=5; }
    // The radio has no such call; and the library did not come back the last time
    quiet::shown=0; go(400); has=false; quiet::shown=1; go(60000); assert(title::off && calls==5 && files.empty()); has=true;
    boot::put(title::mark,1); title::begin(L"\\x\\"); quiet::shown=0; go(400); quiet::shown=1; go(60000); assert(title::off && calls==5);
    puts(said.c_str()); puts("OK");
}
