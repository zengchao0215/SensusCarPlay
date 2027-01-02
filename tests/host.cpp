// The session on this computer, for tests/phone.py. A real key plays the chip.
#define HOST
#define TEST
#include <ihu/ihu.h>
#include "../src/session.h"
#include "../src/input.h"
#include <csignal>
#include <cstdlib>
#include <fstream>
#include <iterator>
static std::string dir;
static std::string slurp(const std::string &p) { std::ifstream f(p,std::ios::binary); return std::string(std::istreambuf_iterator<char>(f),{}); }
DWORD GetTickCount() { static const auto zero=std::chrono::steady_clock::now(); return 4294960000u+(DWORD)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-zero).count(); }
void Sleep(DWORD ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
void ihu_log(const wchar_t *f,...) {
    va_list v; va_start(v,f); std::string o;
    for(;*f;f++) { if(*f!='%') { o+=(char)*f; continue; } switch(*++f) { case 's': for(auto s=va_arg(v,const wchar_t*);*s;s++) o+=(char)*s; break; case 'u': o+=std::to_string(va_arg(v,unsigned)); break; case 'd': o+=std::to_string(va_arg(v,int)); break; case 'x': { char b[16]; snprintf(b,16,"%x",va_arg(v,unsigned)); o+=b; break; } default: abort(); } }
    va_end(v); puts(o.c_str()); fflush(stdout);
}
extern "C" int cr_random(void *o,unsigned n) { arc4random_buf(o,n); return 1; }
namespace pairing {
bool load(const char *n,void *to,unsigned k) { const std::string s=slurp(dir+"/"+n); if(s.size()!=k) return false; memcpy(to,s.data(),k); return true; }
void save(const char *n,const void *p,unsigned k) { std::ofstream(dir+"/"+n,std::ios::binary).write((const char*)p,k); }
unsigned certificate(const u8 *&at) { static std::string c; c=slurp(dir+"/cert.p7b"); at=(const u8*)c.data(); return (unsigned)c.size(); }
unsigned sign(const u8 d[20],u8 *to,unsigned room) {
    std::ofstream(dir+"/hash",std::ios::binary).write((const char*)d,20);
    if(system(("openssl pkeyutl -sign -inkey "+dir+"/key.pem -in "+dir+"/hash -out "+dir+"/sig -pkeyopt digest:sha1").c_str())) return 0;
    const std::string s=slurp(dir+"/sig"); if(s.size()>room) return 0; memcpy(to,s.data(),s.size()); return (unsigned)s.size();
}
}
// The settings of the driver display as the app keeps them, for one of the runs: right, no arrival time, 800 x 600, two steps further away
int wsprintfW(wchar_t *o,const wchar_t *f,...) { std::wstring s(f); for(size_t i;(i=s.find(L"%s"))!=s.npos;) s.replace(i,2,L"%ls"); va_list v; va_start(v,f); const int n=vswprintf(o,300,s.c_str(),v); va_end(v); return n; }
HANDLE CreateThread(void*,DWORD,DWORD(*)(void*),void*,DWORD,DWORD*) { return 0; } HANDLE LoadLibraryW(const wchar_t*) { return 0; } void *GetProcAddressW(HANDLE,const wchar_t*) { return 0; }
HANDLE CreateFileW(const wchar_t*,DWORD access,DWORD,void*,DWORD,DWORD,HANDLE) { return access==GENERIC_READ ? (HANDLE)8 : INVALID_HANDLE_VALUE; } BOOL CloseHandle(HANDLE) { return 1; } BOOL FlushFileBuffers(HANDLE) { return 1; }
static const char *kept=getenv("ROUTE") ? "AACAFABCAABB" : "ACACDBAABCA";
// With ROUTE the third look finds nothing chosen yet, the next one all of it: what was chosen between two questions of the phone
BOOL ReadFile(HANDLE,void *p,DWORD n,DWORD *got,void*) { static int looks; const char *is=getenv("ROUTE") && ++looks==3 ? "AABAFAAAAAAA" : kept; *got=(DWORD)strlen(is); if(*got>n) *got=n; memcpy(p,is,*got); return 1; } BOOL WriteFile(HANDLE,const void*,DWORD,DWORD*,void*) { return 0; }
int main(int,char **a) {
    const bool chosen=getenv("CHOSEN")!=0;
    cluster::below=getenv("ROUTE")!=0;                     // the route under the map, which the cable does not have yet
    if(chosen || getenv("ROUTE")) cluster::home=L"";
    static check::Status s; signal(SIGPIPE,SIG_IGN);
    dir=a[1];
    sock::four=getenv("FOUR")!=0;
    if(!pairing::begin() || !session::openDoors()) return 2;
    shared::area=new shared::Area(); shared::clear();
    session::begin(s,getenv("LIVE_TILE")!=0);
    const bool early=getenv("LIVE_TILE") && std::string(getenv("LIVE_TILE"))=="early";
    shared::area->place=shared::Whole;
    shared::area->theme=chosen ? shared::Dark : shared::Light;
    bool moved=false;
    printf("port %u\n",session::port[0]); fflush(stdout);
    const unsigned begun=GetTickCount();
    while(GetTickCount()-begun<(unsigned)atoi(a[2])*1000) {
        session::step(20);
        // In the settings, once the zoom has settled: the map alone with the time and no sign, one step nearer, and a size that has to wait
        if(chosen && cluster::stands==-2 && *kept=='A') { kept="BCBAEBCCAAA"; ++shared::area->chosen; }
        if(chosen && cluster::stands==-1 && *kept=='B') { kept="CCBAEBCCAAA"; ++shared::area->chosen; }      // then the directions alone
        { static unsigned seen; if(guide::told_!=seen) { seen=guide::told_; const auto &o=guide::words[seen&1]; if(seen) { std::string t; for(const wchar_t *k:{o.arrival,o.far,o.street}) { for(;*k;k++) { if(*k<128) t+=(char)*k; else { char u[9]; snprintf(u,9,"<%x>",(unsigned)*k); t+=u; } } t+="|"; } printf("LED %s%u %u\n",t.c_str(),o.arrow,o.lanes); } else puts("LED nowhere"); fflush(stdout); } }
        if(s.map && !moved) {
            if(chosen) shared::area->theme=shared::Dark;  // night falls with both pictures running
            shared::area->place=shared::Tile; moved=true;
        }
        // A live tile expands for either request. Only the app icon asks for Settings.
        const unsigned view=early && shared::area->confirmed!=shared::Whole ? 0 : __atomic_exchange_n(&shared::area->viewRequest,0u,__ATOMIC_ACQ_REL);
        if(view) {
            if(early) {
                assert(session::resize.early==shared::Whole && !session::resize.pending);
                puts("ACK before HMI");
            }
            puts(view==shared::OpenSettings ? "icon asks for settings" : "dock asks for full");
            shared::area->place=shared::Whole;
        }
        if(session::carWanted) { puts("asked for Home"); session::carWanted=0; if(!early) shared::area->place=shared::Tile; }
        if(s.main && !shared::area->fingers) shared::area->theme=chosen ? shared::Light : shared::Dark;
        if(s.main && !shared::area->fingers) { for(unsigned v:{100u|200u<<10|1u<<20,300u|500u<<10|3u<<20,310u|510u<<10|3u<<20,310u|510u<<10,120u|220u<<10|1u<<20,600u|400u<<10|1u<<20|1u<<23}) shared::touch(v); shared::area->wantMain=1; for(unsigned k:{3u,4u,5u}) shared::press(k); shared::speak(2); shared::speak(3); } auto &a=*shared::area; if(a.micRate==44100 && !a.micIn) { for(unsigned i=0;i<1000;i++) a.mic[i]=(short)i; a.micIn=1000; a.taken=1; session::patience=700; }  static unsigned since_; if(a.taken==1 && !a.returned) { if(!since_) since_=GetTickCount(); if(GetTickCount()-since_>300) a.returned=1; } if(a.returned==1 && a.taken==1 && session::sound_==session::Theirs) a.taken=2; if(a.taken==2 && session::sound_==session::Taken) { a.taken=3; shared::press(3); } if(FILE *f=fopen((dir+"/stop").c_str(),"r")) { fclose(f); break; } }
    session::finish();
    if(session::contact[0].down || session::contact[1].down) { puts("a finger stays down"); return 3; }
    std::ofstream(dir+"/sound",std::ios::binary).write((const char*)shared::area->sound[0].data,7680);
    // What the two decoders would be given
    { std::ofstream o(dir+"/map.h264",std::ios::binary); unsigned n; while(const u8 *p=session::flow.peek(n)) { o.write((const char*)p,n); session::flow.pop(); } }
    { std::ofstream o(dir+"/main.h264",std::ios::binary); static u8 work[projection::LiveInput::Room+projection::Queue::Capacity]; static projection::LiveInput in(work); in.attach(shared::area);
      for(unsigned t=0;t<4000;t+=2) if(in.step(t)) { o.write((const char*)in.data,in.size); in.prepared=false; } printf("main input %d x %d, lost %u\n",in.w,in.h,in.queue.lost); }
    printf("status paired %u verified %u chip %x session %u offers %u live %u events %u main %u %ux%u map %u %ux%u broken %u audio %u ended %u clock %u\n",
        s.paired,s.verified,s.chip,s.session,s.offers,s.live,s.events,s.main,s.mainWidth,s.mainHeight,s.map,s.mapWidth,s.mapHeight,s.broken,s.audio,s.ended,session::clock_.set);
}
