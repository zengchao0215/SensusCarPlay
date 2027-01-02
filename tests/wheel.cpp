// src/wheel.h and src/present.h against a pretended radio, which calls its own CarPlay as the real one does.
#include <ihu/ihu.h>
namespace quiet { static volatile int wanted,named; static volatile unsigned turn,titles,source; static volatile bool silent; }
namespace shared { static struct { unsigned allowed,window,opened,reloaded,seen,wantFull,letting; } room_, *area=&room_; static std::vector<unsigned> pressed; static void press(unsigned v) { pressed.push_back(v); } static std::vector<unsigned> spoken; static void speak(unsigned v) { spoken.push_back(v); } }
#include "../src/wheel.h"
#include "../src/present.h"
static unsigned events[0x40010]; static int locks,rings; static bool free_=true,events_;
static unsigned clock_=1000; static std::string said; static void (*tick)();
DWORD GetTickCount() { return clock_; } void Sleep(DWORD ms) { clock_+=ms; if(tick) tick(); } static DWORD error_; DWORD GetLastError() { return error_; } void SetLastError(DWORD e) { error_=e; }
static bool file_; static std::wstring fileName; HANDLE CreateFileW(const wchar_t *n,DWORD,DWORD,void*,DWORD how,DWORD,HANDLE) { fileName=n; if(how==CREATE_ALWAYS) file_=true; return file_ ? (HANDLE)9 : INVALID_HANDLE_VALUE; } BOOL DeleteFileW(const wchar_t*) { file_=false; return 1; }
HANDLE LoadLibraryW(const wchar_t*) { return (HANDLE)1; } BOOL CloseHandle(HANDLE) { return 1; }
void ihu_log(const wchar_t *f,...) { wchar_t b[300]; std::wstring s(f); for(size_t i;(i=s.find(L"%s"))!=s.npos;) s.replace(i,2,L"%ls"); va_list v; va_start(v,f); vswprintf(b,300,s.c_str(),v); va_end(v); for(wchar_t *p=b;*p;p++) said+=(char)*p; said+='\n'; }
int wsprintfW(wchar_t *to,const wchar_t *f,...) { va_list v; va_start(v,f); const int n=vswprintf(to,48,f,v); va_end(v); return n; }
static unsigned list_[2000],other[200],queue_[200]; static bool there;
static HANDLE c_make(HANDLE,void*,DWORD,DWORD,DWORD,const wchar_t *n) { const std::wstring s=n; if(s==L"UI_FUNCDB_QUEUE_EVENT") { error_=events_?183:0; return (HANDLE)4; } error_=there?183:0; return (HANDLE)(size_t)(s==L"UI_FUNCDB_SHAREDINFO_MEMORY" ? 1 : s==L"UI_FUNCDB_QUEUE_FUNCTION_02" ? 2 : 3); }
static void *c_map(HANDLE h,DWORD how,DWORD,DWORD,DWORD) { if(h==(HANDLE)4) { assert(how==6 && events_); return events; } assert(how==4 && there); return h==(HANDLE)1 ? list_ : h==(HANDLE)2 ? queue_ : other; }
static void *instance_; static bool named; static std::string told; static bool has=true;
static void *i_get() { return instance_; } static void *i_make(void *p) { assert(p==present::face); return instance_=p; } static int opened,closed; static bool appId; static void *i_text(void *p,const wchar_t *s) { if(p!=present::name) { assert(std::wstring(s)==L"0x000000e9" && !appId); appId=true; return p; } assert(p==present::name && std::wstring(s)==L"CarPlay"); named=true; return p; }
static int i_tell(unsigned app,const void *n,int on) { assert(app==12 && n==present::name && named); told+=on?'1':'0'; return 0; }
void *GetProcAddressW(HANDLE,const wchar_t *n) { const std::wstring s=n; if(s==L"CreateFileMappingW") return (void*)c_make; if(s==L"MapViewOfFile") return (void*)c_map; if(s==L"CeSetThreadPriority") return (void*)+[](HANDLE h,int n) { assert(h==(HANDLE)0x41 && n==150); return 1; }; if(!has) return 0;
    if(!s.find(L"?GetInstance@")) return (void*)i_get; if(!s.find(L"??_FIPI")) return (void*)i_make; if(!s.find(L"??0NProc")) return (void*)+[](void *p) { return p; };
    if(!s.find(L"?Create@NProcSync")) return (void*)+[](void*,const wchar_t *n) { assert(std::wstring(n)==L"UI_FUNCDB_QUEUE_SYNC_EVENT"); return 1; }; if(!s.find(L"?Create@NProcWait")) return (void*)+[](void*,const wchar_t *n,int k) { assert(std::wstring(n)==L"UI_FUNCDB_CLIENT_EVENTWAIT_NAME" && !k); return 1; };
    if(!s.find(L"?SynchronizeStart@")) return (void*)+[](const void*,unsigned ms) { assert(ms==500); locks+=free_; return (int)free_; }; if(!s.find(L"?SynchronizeEnd@")) return (void*)+[](const void*) { if(free_) --locks; }; if(!s.find(L"?Notify@NProcWait")) return (void*)+[](const void*) { assert(!locks); ++rings; };
    if(!s.find(L"?RequestActivateQtApplication@")) return (void*)+[](void *id,int n) { assert(appId && !n); appId=false; ++opened; return 0; };
    if(!s.find(L"?RequestDeactivateQtApplication@")) return (void*)+[](void*) { assert(appId); appId=false; ++closed; return 0; };
    if(!s.find(L"??0NString")) return (void*)i_text; assert(!s.find(L"?NotifyApplicationStateEvent@")); return (void*)i_tell; }
static void name(unsigned i,const char *n) { auto *w=(WORD*)(list_+1)+(0x88+128*i)/2; for(;;n++) { *w++=*n; if(!*n) break; } }
static unsigned *q=queue_+1;
// The HMI: reads what was put there, as it does, and empties it
static std::string hear() { std::string o; unsigned *e=events+1; auto text=[&] { const unsigned n=e[4+e[2]/4]; e[2]+=4; std::string s; for(unsigned i=0;i<n;i++) s+=(char)((WORD*)&e[4+e[2]/4])[i]; e[2]+=(n*2+3)/4*4; return s; }; auto word=[&] { const unsigned v=e[4+e[2]/4]; e[2]+=4; return v; };
    assert(!locks && e[0]==0x40000); while(e[2]<e[1]) { const std::string who=text(),s=text(); assert(who==(s=="NotifyUpdateAppPaneAll" ? "FavouriteKey" : s=="UpdateAudioSrcForNextSongEvent" ? "DIMChart" : "DiPO"));  assert(!word()); const unsigned k=word(); assert(k==0 || k==1 || k==3); o+=(s=="notifyDimMediaInfoUpdate" ? "Dim" : s=="UpdateAudioSrcForNextSongEvent" ? "Next" : s[0]=="U"[0] && s[6]=='F' ? "Fun" : s.substr(6,3))+(k==1 ? std::to_string(word()) : k==3 ? "="+text() : "")+" "; } assert(e[2]==e[1]); e[1]=e[2]=e[3]=0; return o; }
static void look(int n=3) { while(n--) wheel::step(); }
// A question with its values, then what is left of it. answer: -1 none
static void ask(unsigned f,std::vector<unsigned> v,int answer=-1,bool seen=true) {
    q[1]=q[2]=0; if(seen) wheel::step(); q[4]=f|7<<16; q[1]=4; for(unsigned x:v) { if(seen) wheel::step(); q[4+q[1]/4]=x; q[1]+=4; } q[3]=1; if(seen) look();
    q[2]=q[1]; if(seen) look(1); q[1]=q[2]=0; if(answer>=0) { q[4]=(unsigned)answer; q[1]=4; } q[3]=4; look(); if(answer>=0) { q[2]=4; look(); } q[3]=0; look();
}
int main() {
    using V=std::vector<unsigned>; V &p=shared::pressed;
    wheel::create=c_make; wheel::map=c_map;
    wheel::find(); assert(!wheel::queue); wheel::step(); there=true; wheel::find(); assert(!wheel::queue);      // not yet; and not looked for all the time
    list_[1+0x80/4]=3; name(0,"HMI"); name(1,"DIPOX"); name(2,"DIPO"); q[0]=0x10400; q[4]=2|7<<16; q[5]=0; q[6]=2;                   // an old button is there
    clock_+=4000; wheel::find(); assert(wheel::queue==q); look(); assert(p.empty());
    ask(2,{0,0}); ask(2,{0,2}); assert(p==V({4})); ask(2,{1,0}); ask(2,{1,1}); ask(2,{1,2}); assert(p==V({4,5})); ask(2,{2,0}); ask(2,{2,2}); assert(p==V({4,5,3}));
    // The car's Bluetooth has let go: only the question counts, not an answer that looks like it
    shared::area->letting=clock_|1; ask(6,{},10); assert(shared::area->letting); ask(10,{}); assert(!shared::area->letting && p==V({4,5,3}));
    // Quickly one after the other; other questions in between, whose answer looks like a button's number
    p.clear(); for(int i=0;i<3;i++) { ask(2,{0,0},-1,i&1); ask(2,{0,2},-1,i&1); } assert(p==V({4,4,4}));
    ask(6,{},2); ask(6,{},2,false); ask(0,{3}); ask(22,{1,2,3,4},17); ask(6,{},17); assert(p.size()==3);
    // As in the car (logi33): an end was missed, and seconds later the beginning of the next press. Neither may be lost
    p.clear(); ask(2,{0,0}); clock_+=5000; ask(6,{},2); ask(2,{0,2}); assert(p==V({4,4})); clock_+=5000; ask(2,{0,2}); assert(p.size()==3);
    // One press with both its ends, the finger off after 300 ms; a long one, of which the radio tells; two beginnings
    p.clear(); ask(2,{1,0}); clock_+=300; ask(2,{1,2}); assert(p==V({5})); ask(2,{1,0}); for(int i=0;i<8;i++) { clock_+=400; ask(2,{1,1}); } clock_+=400; ask(2,{1,2}); assert(p.size()==2); ask(2,{1,0}); ask(6,{},2); clock_+=900; ask(2,{1,0}); assert(p.size()==4); ask(2,{1,2}); assert(p.size()==4);
    // Seen in one look only: while it is asked, or just afterwards, before the next question
    p.clear(); clock_+=5000; q[3]=1; q[2]=0; q[4]=2|7<<16; q[5]=0; q[6]=0; q[1]=12; look(1); assert(p==V({4})); q[4]=0x8004|7<<16; q[5]=9; q[1]=8; look(1); q[1]=0; look(1); clock_+=5000; q[4]=2|7<<16; q[5]=1; q[6]=0; look(1); assert(p==V({4,5})); q[6]=2; look(1); p.clear(); p.resize(3);
    // The beginning was missed; the assistant and anything unknown are not for us
    ask(2,{1,2}); assert(p.back()==5 && p.size()==4); ask(2,{5,0}); ask(2,{5,2}); ask(2,{9,0}); ask(2,{0,7}); assert(p.size()==4);
    // The assistant: short is the car's own, held is Siri's, until it is let go; also when "held", or its end, was missed
    { V &s=shared::spoken; assert(s.empty()); ask(2,{5,0}); clock_+=800; ask(2,{5,1}); assert(s==V({2})); clock_+=900; ask(2,{5,1}); assert(s==V({2})); ask(2,{5,2}); assert(s==V({2,3})); ask(2,{5,2}); assert(s.size()==2);
      s.clear(); ask(2,{5,0}); clock_+=2000; ask(2,{5,2}); assert(s==V({2,3})); s.clear(); ask(2,{5,1}); ask(6,{},2); ask(2,{5,0}); assert(s==V({2,3})); clock_+=300; ask(2,{5,2}); clock_+=5000; ask(2,{5,2}); assert(s==V({2,3}) && p.size()==4); }
    // Chosen in the driver's list: play. Two times, with something in between
    ask(17,{}); assert(p.back()==1 && p.size()==5 && reopen::chosen); reopen::chosen=0; look(9); assert(p.size()==5); ask(6,{},2); ask(17,{}); assert(p.size()==6); ask(13,{}); assert(p.size()==6); assert(reopen::chosen && reopen::door); reopen::chosen=0;
    ask(0,{6}); assert(!reopen::door); ask(0,{3}); assert(reopen::door && p.size()==6); ask(0,{5}); assert(!reopen::door); ask(0,{3}); ask(6,{},2); assert(reopen::door); reopen::door=0;
    // It begins anew, with another number; what is not a queue is left alone
    list_[1+0x80/4]=4; name(3,"DIPO"); clock_+=4000; wheel::find(); assert(wheel::queue==q); assert(said.find("button 0, down")!=said.npos);
    // The whole thread: a button without a phone is passed over
    p.clear(); quiet::wanted=0; tick=[] { static int n; ++n; if(n==3) { q[1]=0; q[4]=2|7<<16; q[5]=0; q[6]=0; } if(n==6) quiet::wanted=1; if(n==20) { q[4]=2|7<<16; q[5]=2; q[6]=0; } if(n==40) wheel::over=1; }; wheel::run(0); assert(p==V({3}));
    // The radio is told once, a short break is no news, and at the end it is taken back
    static unsigned from; from=clock_; tick=[] { const unsigned t=clock_-from; present::wanted=(t>500 && t<3000) || (t>4000 && t<9000) || (t>20000); if(t>30000) present::over=1; if(t==3900) assert(told=="1"); if(t==13000) assert(told=="10"); };
    assert(!present::run(0) && told=="1010");
    told=""; present::over=0; from=clock_; tick=[] { present::over=clock_-from>2000; }; present::wanted=0; present::run(0); assert(told=="");
    // The tiles. Without the events, or with others than we know, nothing is written
    assert(tiles::looked && !tiles::usable); tiles::looked=false; tiles::active=tiles::Unknown; events_=true; events[1]=0x1000; tiles::step(true,true,true); assert(!tiles::usable && !events[2]);
    events[1]=0x40000; tiles::looked=false; tiles::active=tiles::Unknown; tiles::step(false,true,true); assert(!tiles::looked);
    tiles::step(true,false,false); assert(tiles::usable && events[4]==1 && rings==3 && hear()=="Fun=IPodOut Sta Act0 " || (puts(said.c_str()),0));
    tiles::step(true,true,true); { const std::string s=hear(); assert(s=="Next65 Sou1 Med1 Dim " && events[1]==0x40000); } tiles::step(true,true,true); assert(hear()=="");
    said="";    clock_+=100; tiles::step(true,true,false); clock_+=1000; tiles::step(true,true,false); tiles::step(true,true,true); { const std::string s=hear(); if(s!="") { puts(s.c_str()); puts(said.c_str()); } assert(s==""); } tiles::step(true,true,false); clock_+=1600; tiles::step(true,true,false); assert(hear()=="Sou2 Med2 Dim ");
    tiles::step(true,false,false); assert(hear()=="Sou0 Med0 "); tiles::step(true,true,true); tiles::step(false,false,false); assert(hear()=="Next65 Sou1 Med1 Dim Sou0 Med4 Act1 "); tiles::step(false,false,false); assert(hear()=="");
    // DiPO.exe answers for a phone, and then no longer: each time the list of sources is made anew, once
    tiles::step(true,false,false); hear(); quiet::turn=quiet::turn+1; tiles::step(true,false,false); assert(hear()=="Sta Upd "); tiles::step(true,false,false); assert(hear()=="");
    quiet::titles=quiet::titles+1; tiles::step(true,false,false); assert(hear()=="Dim "); tiles::step(true,false,false); assert(hear()=="");     // a new title
    // The notice of a new song: CarPlay's number goes with each title, but only while CarPlay is the source, and not with the songs turned off
    { auto next=[](bool source) { quiet::titles=quiet::titles+1; tiles::step(true,source,source); return hear(); }; quiet::silent=true; tiles::step(true,true,true); assert(hear()=="Sou1 Med1 "); quiet::silent=false; tiles::step(true,true,true); assert(hear()=="Next65 "); tiles::step(true,true,true); assert(hear()=="");
      assert(next(true)=="Next65 Dim " && next(true)=="Next65 Dim " && next(false)=="Dim Sou0 Med0 " || (puts(said.c_str()),0)); }
    quiet::turn=quiet::turn+1; tiles::step(false,false,false); assert(hear()=="Sta Upd Sou0 Med4 Act1 "); tiles::step(false,false,false); assert(hear()=="");
    // CarPlay chosen in the driver's list. The window stays: nothing is opened, the tiles are told once more
    { using namespace reopen; auto run=[&](unsigned ms,int sign) { int n=0; for(unsigned i=0;i<ms;i+=100) { clock_+=100; if(sign) shared::area->window=clock_; n+=step(shared::area->window,sign==1); } return n; };
      assert(!run(5000,0) && !opened); shared::area->allowed=0; chosen=clock_|1; assert(run(10000,1)==1 && !opened && !began && !chosen && shared::area->allowed==1); shared::area->allowed=0;
      // It is closed and comes back
      chosen=clock_|1; run(400,1); assert(!run(1500,0) && !opened); run(1500,0); assert(opened==1); assert(run(3000,1)==1 && !began); run(20000,0); assert(opened==1);
      // It does not come back: two times, no more. Chosen anew while it waits
      opened=0; chosen=clock_|1; run(40000,0); assert(opened==2 && !began); chosen=clock_|1; run(3000,0); assert(opened==3); clock_+=1; chosen=clock_|1; run(1000,0); assert(opened==3); run(1500,0); assert(opened==4); run(9000,1);
      // The door: ours is seen, or on its way already: nothing. It runs unseen: ended, and opened when it is gone
      opened=0; door=clock_|1; run(5000,1); assert(!door && !opened && !closed); door=clock_|1; run(600,2); assert(!closed); shared::area->allowed=0; run(400,2); assert(closed==1 && !opened); run(2500,0); assert(opened==1 && closed==1 && !shared::area->allowed); assert(run(3000,1)==1 && !began && !door && !closing);
      // It is gone already; it does not end; the driver goes on to something else at once
      run(1500,0); door=clock_|1; run(2500,0); assert(opened==2 && closed==1); run(5000,1); door=clock_|1; run(9000,2); assert(closed==2 && opened==2 && !door && !closing); door=clock_|1; run(300,2); door=0; run(5000,2); assert(closed==2 && opened==2);
      door=chosen=clock_|1; run(1500,0); run(1500,0); assert(opened==3 && closed==2); run(9000,1); assert(!door && !began);
      // Chosen, and our window is hidden but goes on: the HMI is to read its tiles anew, once, and nothing is ended: it plays the sound (logi38)
      static int told_,read_; opens=[] { ++told_; }; reload=[] { ++read_; }; opened=closed=0; full=0; run(2000,1); chosen=clock_|1; run(2600,2); assert(full==1 && !closed && read_==1 && !told_); shared::area->opened=0; assert(run(9000,1)==1); assert(!began && !chosen && !closed && !opened && shared::area->opened);
      chosen=clock_|1; run(60000,2); assert(full==2 && read_==2 && !closed && !opened && !began && !chosen && !door);
      // The window is gone: the HMI opens it with its tiles, or, if it does not, we do. The window that is seen all the time is left alone
      run(9000,1); chosen=clock_|1; run(3000,0); assert(read_==3 && !opened); shared::area->opened=0; run(3000,1); assert(!opened && !began && shared::area->opened); chosen=clock_|1; run(5500,0); assert(read_==4 && !opened); run(1500,0); assert(opened==1 && told_==1); run(3000,1); assert(!began && opened==1);
      chosen=clock_|1; run(9000,1); assert(read_==4 && opened==1 && !began); run(2000,0); door=clock_|1; run(2500,0); assert(read_==4 && opened==2); run(5000,1); opened=0;
      // "Start with the car", and the phone comes: without a window ours is opened, one that is there is left alone. It does not come: that is told
      opens=0; missing=0; run(9000,1); arrived=1; run(5000,1); assert(!arrived && !opened && full==2); run(3000,0); shared::area->allowed=0; arrived=1; run(500,0); assert(opened==1 && !shared::area->allowed); run(3000,1); assert(!began && !chosen && !missing); run(3000,0); arrived=1; opened=0; run(30000,0); assert(opened==2 && missing && !began && read_==4); missing=0; opened=0; run(3000,1);
      // Another app was opened in place of ours: a phone that comes does not bring ours over it; what is chosen by hand still does
      { static bool other; taken=&other; other=true; run(3000,0); arrived=1; run(30000,0); assert(!arrived && !opened && !began && !missing); const int was=read_; chosen=clock_|1; run(9000,0); assert(opened>=1); run(3000,1); assert(!began); read_=was;
        other=false; opened=0; run(3000,0); arrived=1; run(500,0); assert(opened==1); run(3000,1); assert(!began); opened=0; missing=0; }
      // The driver had left it, and it sleeps: the tiles are read anew all the same, and it is known that ours runs. Ended meanwhile: it does not
      { const int was=read_; run(5000,1); run(4000,2); chosen=clock_|1; run(9000,2); assert(read_==was+1 && full==3 && sleeps && !opened && !closed && !began && !chosen); chosen=clock_|1; run(3000,0); assert(read_==was+2 && !sleeps); run(3000,1); assert(!began); read_=was; full=2; opened=0; }
      // It was seen for long enough: the driver may leave it
      full=2; chosen=clock_|1; run(4000,1); run(9000,2); assert(full==2 && !closed && !opened); opens=0; }

    // The HMI has read all its tiles: the one for media is loaded afterwards, once, and hears again what plays. Not when it is of an app like ours
    { using namespace present; static unsigned app_; hear(); fourthTile=[](bool) { static int n; return ++n==1 || n==60 ? 2u : 0u; }; mediaTile=&app_; app_=1; tick=0; over=0; wanted=1; source=music=1; from=clock_; said="";
      tick=[] { const unsigned t=clock_-from; if(t>=5500) app_=0x64; if(t>12000) over=1; }; run(0); const std::string s=said; size_t n=0,at=0; for(size_t i=0;(i=s.find("WidgetOne 1",i))!=s.npos;i++) { ++n; at=i; } size_t all=0; for(size_t i=0;(i=s.find("WidgetAll",i))!=s.npos;i++) ++all;
      if(n!=1 || all!=2) puts(s.c_str()); assert(n==1 && all==2 && s.find("WidgetAll")<at && s.find("notifyMediaStatus 1",at)!=s.npos); events[2]=events[3]=0; fourthTile=0; mediaTile=0; mendAt=retellAt=0; wanted=0; tick=0; tiles::active=tiles::media=tiles::Unknown; tiles::looked=false; tiles::step(true,true,true); hear(); }
    // Read anew while our app runs off the screen: the HMI is told two times that it was opened. Not when the HMI opens it, or it is gone
    for(int how=0;how<3;how++) { using namespace present; static unsigned number_=125; static int how_; how_=how; events[2]=events[3]=0; static int n; n=0; fourthTile=[](bool) { return ++n==1 ? 2u : 0u; }; ourNumber=&number_; reopen::sleeps=how!=1; over=0; wanted=1; source=music=1; from=clock_; said="";
      tick=[] { shared::area->window=how_==2 ? 0 : clock_|1; if(clock_-from>8000) over=1; }; run(0); size_t k=0; for(size_t i=0;(i=said.find("NotifyLaunchQtApp",i))!=said.npos;i++) ++k; if(k!=(how?0:2)) puts(said.c_str()); assert(k==(how?0:2));
      events[2]=events[3]=0; fourthTile=0; ourNumber=0; mendAt=retellAt=nameAt=0; wanted=0; tick=0; shared::area->window=0; reopen::sleeps=false; tiles::active=tiles::media=tiles::Unknown; tiles::looked=false; tiles::step(true,true,true); hear(); }
    // The car's Bluetooth: let go once when the phone asks, given back at the end, and after a bad end at the next start
    { using namespace release; begin(L"\\x\\"); assert(!gone && fileName==L"\\x\\bluetooth-off"); step(true); back(); assert(hear()==""); asked=1; step(false); assert(hear()==""); step(true); step(true); assert(file_ && gone && shared::area->letting); { const std::string s=hear(); if(s.empty()) puts(said.c_str()); assert(s=="tBT " || (puts(s.c_str()),0)); }
      gone=false; begin(L"\\x\\"); assert(gone); back(); assert(!gone && !file_ && !asked && !shared::area->letting); assert(hear()=="tBT "); back(); assert(hear()=="");
      assert(said.find("requestBTDeactive")<said.find("requestBTActive")); }
    // The lock is not to be had, or it is full: left alone
    free_=false; rings=0; tiles::step(true,true,true); assert(!rings && !events[2]); free_=true; events[2]=0x40000-8; tiles::play(tiles::Pauses); assert(!rings && events[2]==0x40000-8); events[2]=0;
    has=false; present::over=0; present::wanted=1; tick=0; assert(present::run(0)==1); puts(said.c_str()); puts("OK");
}
