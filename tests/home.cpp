// src/home.h against a pretended windows\initDB.dat, in both of its formats.
#include <ihu/ihu.h>
namespace shared { static struct { unsigned allowed,window,opened,reloaded,seen,wantFull,letting; } room_, *area=&room_; }
#include "../src/home.h"
static std::vector<unsigned char> file; static size_t at_; static bool there=true; static std::vector<int> pressed; static unsigned clock_=1000;
DWORD GetTickCount() { return clock_; } void Sleep(DWORD ms) { clock_+=ms; } DWORD GetLastError() { return 0; } void ihu_log(const wchar_t*,...) {}
HANDLE CreateFileW(const wchar_t *n,DWORD access,DWORD,void*,DWORD how,DWORD,HANDLE) { assert(!wcscmp(n,L"\\windows\\initDB.dat") && access==GENERIC_READ && how==OPEN_EXISTING); return there ? (HANDLE)5 : INVALID_HANDLE_VALUE; }
BOOL CloseHandle(HANDLE) { return 1; } HANDLE LoadLibraryW(const wchar_t*) { return (HANDLE)1; }
BOOL ReadFile(HANDLE,void *to,DWORD n,DWORD *got,void*) { *got=at_<file.size() ? (DWORD)std::min<size_t>(n,file.size()-at_) : 0; if(*got) memcpy(to,&file[at_],*got); return 1; }
static DWORD go(HANDLE,LONG to,LONG*,DWORD) { at_=(size_t)to; return (DWORD)to; } static int press(int v) { pressed.push_back(v); return 0; }
void *GetProcAddressW(HANDLE,const wchar_t *n) { const std::wstring s=n; return s==L"SetFilePointer" ? (void*)go : s.find(L"?NotifyRmtCtlEvent")==0 ? (void*)press : 0; }
static void put(size_t a,unsigned v,unsigned n=4) { if(file.size()<a+n) file.resize(a+n); for(unsigned i=0;i<n;i++) file[a+i]=(unsigned char)(v>>8*i); }
struct Key { const char *code,*name; };
static void build(unsigned unit,std::vector<Key> keys,unsigned columns=1) {
    file.clear(); const unsigned from=12+home::KeyTable*4,names=from+0x2000,texts=from+0x4000,n=(unsigned)keys.size(),kind=unit==1 ? 2 : 6;
    put(0,(unit==1 ? 0xe001u : unit==2 ? 1u : 0x4001u)<<16|0x4245); put(4,names); put(8,texts);
    put(from,0x30000|(unit==1 ? 1 : 4)); put(from+4,n<<16|columns); put(from+8,kind<<28);
    const unsigned nw=unit==1 ? n : (n+1)/2,cw=unit==1 ? columns : (columns+1)/2,rows=from+12+4*(nw+cw);
    for(unsigned i=0;i<n;i++) {
        const unsigned id=i*8/unit*1,t=i*8; put(names+id*unit+7,0,1); put(texts+t*4+31,0,1);
        for(unsigned k=0;keys[i].code[k];k++) put(names+id*unit+k,keys[i].code[k],1);
        for(unsigned k=0;keys[i].name[k];k++) put(texts+t*4+k*2,keys[i].name[k],2);
        if(unit==1) { put(from+12+i*4,id); put(rows+i*4,t); } else { put(from+12+i/2*4+(i&1 ? 0 : 2),id,2); put(rows+i*4,t<<16); }
    }
    put(texts+0x3000,0);
}
int main() {
    auto touch=[](bool seen) { pressed.clear(); home::looked=false; home::code=0; home::asked=1; home::step(seen); assert(!home::asked); return pressed; };
    const std::vector<int> none; const std::vector<Key> good={{"48","power"},{"272","p_fwd"},{"19","cancel"},{"274","cancelled"},{"7","talk"}};
    for(unsigned unit:{1u,2u,4u}) {
        build(unit,good); assert((touch(true)==std::vector<int>{19,0})); assert(touch(false)==none);
        build(unit,good,3); assert((touch(true)==std::vector<int>{19,0}));
        build(unit,{{"5","p_cancel"},{"6","x"}}); assert((touch(true)==std::vector<int>{5,0}));
        build(unit,{{"5","cancel"},{"6","cancel"}}); assert(touch(true)==none);              // two of them
        build(unit,{{"5x","cancel"}}); assert(touch(true)==none);                            // no number
        build(unit,{{"0","cancel"}}); assert(touch(true)==none);
        build(unit,{{"5","home"}}); assert(touch(true)==none);
        build(unit,good); put(12+home::KeyTable*4,0x10001); assert(touch(true)==none);       // another table there
        build(unit,good); file.resize(12+home::KeyTable*4+40); assert(touch(true)==none);    // cut off
        for(unsigned seed=1;seed<400;seed++) { build(unit,good); srand(seed); for(int i=0;i<6;i++) put(12+home::KeyTable*4+rand()%40,(unsigned)rand(),1); touch(true); }
    }
    file.clear(); assert(touch(true)==none); there=false; assert(touch(true)==none);
    // Nobody asked: nothing. The file is read only once
    pressed.clear(); home::step(true); assert(pressed==none); there=true; build(1,good); touch(true); file.clear(); home::asked=1; home::step(true); assert(pressed.size()==4);
    puts("OK");
}
