// src/voice.h against a pretended car: who has the sound, what is played, the microphone.
#include <ihu/ihu.h>
#define TEST
#include "../src/shared.h"
#include "../src/voice.h"
#include <cmath>
#include <functional>
DWORD GetTickCount() { static const auto z=std::chrono::steady_clock::now(); return 1000+(DWORD)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-z).count(); }
int wsprintfW(wchar_t *to,const wchar_t *f,...) { va_list v; va_start(v,f); const int n=vswprintf(to,40,f,v); va_end(v); return n; }
// In short steps: a computer may sleep a third longer than it is told to, and two seconds of sound became 2.7
void Sleep(DWORD ms) { const auto end=std::chrono::steady_clock::now()+std::chrono::milliseconds(ms); while(std::chrono::steady_clock::now()<end) std::this_thread::sleep_for(std::chrono::microseconds(ms>50 ? 2000 : 500)); }
static std::mutex m; static std::wstring said;
void ihu_log(const wchar_t *f,...) { wchar_t b[300]; std::wstring s(f); for(size_t i;(i=s.find(L"%s"))!=s.npos;) s.replace(i,2,L"%ls"); va_list v; va_start(v,f); vswprintf(b,300,s.c_str(),v); va_end(v); std::lock_guard<std::mutex> l(m); said+=b; said+=L'\n'; wprintf(L"%ls\n",b); }
DWORD GetLastError() { return 0; } BOOL CloseHandle(HANDLE) { return 1; }
HANDLE CreateThread(void*,DWORD,DWORD(*f)(void*),void *a,DWORD,DWORD*) { std::thread(f,a).detach(); return (HANDLE)1; }
using namespace voice; static std::atomic<bool> grant{true},grantInfo{true}; static std::atomic<int> asks,stops,infoAsks,opens[8];
static void tell(int n,int a) { ((void(*)(void*,int))((void*const*)listener[0])[n])(0,a); }
static void *it() { return (void*)1; } static unsigned char o_listen(void*,const void *p) { assert(p==listener); return 1; } static int o_prio(void*) { return 0; }
static std::atomic<bool> stuck{false}; static unsigned char o_release(void*) { if(stuck) { stuck=false; grant=true; } return 1; } static unsigned char o_ask(void*) { ++asks; tell(4,grant); return 1; } static unsigned char o_stop(void*) { ++stops; return 1; } static unsigned char o_info(void*) { ++infoAsks; tell(1,grantInfo); return 1; } static unsigned char o_give(void*) { tell(2,0); return 1; }
static std::atomic<int> micAsks,mic2Asks,micLoud{800}; static std::atomic<bool> wake; static unsigned char o_mic2(void*) { ++mic2Asks; if(wake) micLoud=1200; tell(7,1); return 1; } static unsigned char o_micgive2(void*) { tell(8,0); return 1; }
static unsigned char o_mic(void*) { ++micAsks; tell(10,1); return 1; } static unsigned char o_micgive(void*) { tell(11,0); return 1; } static unsigned char o_dev(void*,int t,DWORD *d) { *d=10+t; return 1; } static unsigned char o_mute(void*,int on) { assert(!on); return 1; }
static bool separate;
static std::atomic<bool> holdNotice;
static std::vector<short> guidance;
static std::vector<short> heard; static std::atomic<int> queued; static std::mutex hm;
static bool restartAfterStop;
static std::atomic<int> named_[4],stall{-1},opened_{-1}; static std::atomic<bool> broken{false}; static int p_open(HANDLE *h,unsigned d,const Format *f,DWORD,DWORD,DWORD) { if(broken) return 4; opened_=(int)d; if(d<4) { ++named_[d]; if(d==2 ? f->channels!=1 || f->rate!=24000 : f->rate!=(restartAfterStop ? 44100 : 48000)) return 1; *h=separate && d==3 ? (HANDLE)6 : (HANDLE)5; return 0; } assert(f->channels==2 && f->bytes==f->rate*4); ++opens[d-10]; if(f->rate!=48000) return 1; *h=(HANDLE)3; return 0; }
// The media output of the car takes only buffers at a multiple of four. More is asked for here, or it could be so by chance
static int p_ok(HANDLE,Header *h,unsigned) { return (size_t)h->data&63 ? 11 : 0; } static int p_ok1(HANDLE) { return 0; }
static std::vector<Header*> line,secondLine,held;
static void playQueue(std::vector<Header*> &q,std::vector<short> &audio) {
    for(;;) {
        Header *h=0;
        { std::lock_guard<std::mutex> l(hm); if(!q.empty()) { h=q[0]; q.erase(q.begin()); audio.insert(audio.end(),(short*)h->data,(short*)(h->data+h->length)); } }
        Sleep(h && h->length==960 ? 20 : restartAfterStop ? 11 : 10);
        if(h) __atomic_fetch_or(&h->flags,Done,__ATOMIC_RELEASE);
    }
}
static void player() { playQueue(line,heard); }
static int p_write(HANDLE device,Header *h,unsigned) {
    std::lock_guard<std::mutex> l(hm);
    // Stop when only the interpolation frame is left. The last submitted
    // buffer stays with the driver while the other buffers drain.
    if(restartAfterStop && opened_==0 && waiting(0)==1) {
        area->sound[0].on=0;
        held.push_back(h);
    } else if(stall>=0 && (separate ? (device==(HANDLE)6 ? 3 : 0) : opened_.load())==stall) held.push_back(h);
    else (device==(HANDLE)6 ? secondLine : line).push_back(h);
    return 0;
}
static std::atomic<bool> failMediaCleanup{false},mediaCleanupFailed{false};
static Header *failedHeader;
static std::vector<short> failedSamples;
static int p_prepare(HANDLE h,Header *b,unsigned n) {
    if(failMediaCleanup && opened_!=0) {
        std::lock_guard<std::mutex> l(hm);
        for(auto *heldHeader:held) {
            assert(b!=heldHeader && b->data!=heldHeader->data);
        }
    }
    return p_ok(h,b,n);
}
static int p_unprepare(HANDLE h,Header *b,unsigned n) {
    if(failMediaCleanup && opened_==0) {
        std::lock_guard<std::mutex> l(hm);
        if(std::find(held.begin(),held.end(),b)!=held.end()) {
            failedHeader=b;
            failedSamples.assign((short*)b->data,(short*)(b->data+b->length));
            mediaCleanupFailed=true;
            return 33;                                    // WAVERR_STILLPLAYING
        }
    }
    return p_ok(h,b,n);
}
static std::string orders; static std::atomic<unsigned> micRate_{16000}; static int r_message(HANDLE h,unsigned what,DWORD v,DWORD) { assert(h==(HANDLE)10); char b[20]; snprintf(b,20,"%x:%u ",what,(unsigned)v); std::lock_guard<std::mutex> l(m); orders+=b; return 0; }
static std::vector<Header*> empty_; static int r_open(HANDLE *h,unsigned d,const Format *f,DWORD,DWORD,DWORD) { assert(d==10 && f->rate==(area->sound[0].call ? 24000 : 16000) && f->channels==1); micRate_=f->rate; *h=(HANDLE)4; return 0; } static int r_add(HANDLE,Header *h,unsigned) { std::lock_guard<std::mutex> l(hm); empty_.push_back(h); return 0; } static int r_reset(HANDLE) { std::lock_guard<std::mutex> l(hm); empty_.clear(); return 0; }
static void recorder() { int at=0; for(;;) { Sleep(20); std::lock_guard<std::mutex> l(hm); if(empty_.empty()) continue; auto h=empty_[0]; empty_.erase(empty_.begin()); for(unsigned i=0;i<h->length/2;i++) ((short*)h->data)[i]=(short)(8000*sin(2*M_PI*400*at++/micRate_)*micLoud/8000); h->recorded=h->length; __atomic_fetch_or(&h->flags,Done,__ATOMIC_RELEASE); } }
HANDLE LoadLibraryW(const wchar_t*) { return (HANDLE)1; }
// The radio's way for a call and the assistant: what was asked for, in words. Its answer is a message.
static std::atomic<bool> radio{false}; static std::atomic<int> refuses,messages; static std::string lentTo; static unsigned process[64]={0,0x77};
static int i_status(int who,unsigned char on,unsigned short z,unsigned short kind) { assert(who==0x23 && !z); char b[20]; snprintf(b,20,"%d:%x ",on,kind); std::lock_guard<std::mutex> l(m); lentTo+=b; if(on && !refuses) ++messages; return on ? refuses.load() : 0; }
static std::string levels; static int i_statusTo(int who,unsigned char on,unsigned short z,unsigned short kind,unsigned short ms,short db) { assert(kind==0x13); while(on && holdNotice) Sleep(5); char b[30]; snprintf(b,30,"%d:%d ",ms,db); { std::lock_guard<std::mutex> l(m); levels+=b; } return i_status(who,on,z,kind); }
static void *i_me() { return process; } static void i_make(void*) { assert(0); } static void *i_queue(void *q) { return q; } static int i_create(void*,const wchar_t*,unsigned size,unsigned) { assert(size==0x2000); return 1; }
static int i_receive(void*,unsigned char *to,unsigned,unsigned *got,unsigned ms) { if(messages) { --messages; memset(to,7,60); *got=60; return 0; } Sleep(ms); return 3; }
static unsigned w_count() { return 4; } static int w_about(unsigned i,void *to,unsigned size) { assert(size==84); const wchar_t *n[]={L"Compress Audio Output",L"RG Output",L"Voice Output",L"RG Output2"}; wcscpy((wchar_t*)((char*)to+8),n[i]); return 0; }
static void *ipi(const std::wstring &s) { if(s.find(L"JEGGGF")!=s.npos) return (void*)i_statusTo; const std::pair<const wchar_t*,void*> f[]={{L"GetSoundOutStatus",(void*)i_status},{L"GetInstance@IPI",(void*)i_me},{L"??_FIPI",(void*)i_make},{L"??0NProc",(void*)i_queue},{L"?Create@NProc",(void*)i_create},{L"?ReceiveMsg",(void*)i_receive}}; for(auto &x:f) if(s.find(x.first)!=s.npos) return x.second; return 0; }
static std::atomic<int> restoreCount,restoreDone;
static std::atomic<bool> blockRestore,failRestore;
static void *makeSystem(void *p) { return p; }
static void freeSystem(void*) { ++restoreDone; }
static int sendCommand(void*,unsigned cpu,unsigned id,void *data,unsigned len) {
    const unsigned n=restoreCount++;
    const unsigned char expected[]={0x40,1,0x24,0,0,(unsigned char)n,(unsigned char)(n>>8),1,0x30,0,0,0xf4,1,0,0,1};
    assert(!area->borrowed && cpu==1 && id==0xff01 && len==16 && !memcmp(data,expected,len));
    { std::lock_guard<std::mutex> l(::m); assert(lentTo.size()>=5 && lentTo.substr(lentTo.size()-5)=="0:13 "); }
    while(blockRestore) Sleep(5);
    return failRestore ? 1 : 0;
}
void *GetProcAddressW(HANDLE,const wchar_t *n) { const std::wstring s=n;
    if(s==L"??0NSubCpuSystem@@QAA@XZ") return (void*)makeSystem;
    if(s==L"??1NSubCpuSystem@@UAA@XZ") return (void*)freeSystem;
    if(s==L"?SendCmd@NSubCpuSystem@@QAA?AW4NSUBCPU_SEND_RET@@W4NSUB_CPU@@KPAXK@Z") return (void*)sendCommand;
    if(s==L"waveOutGetNumDevs") return (void*)w_count; if(s==L"waveInMessage") return (void*)r_message; if(s==L"waveOutGetDevCaps") return (void*)w_about; if(s.find(L"IPI")!=s.npos || s.find(L"NProc")!=s.npos) return radio ? ipi(s) : 0; const std::pair<const wchar_t*,void*> f[]={{L"GetInstance",(void*)it},{L"SetOnEvent",(void*)o_listen},{L"RequestAudioOutputE",(void*)o_ask},{L"ReleaseAudioOutputE",(void*)o_release},{L"ReportStopped",(void*)o_stop},{L"RequestAudioOutputI",(void*)o_info},{L"ReleaseAudioOutputI",(void*)o_give},{L"RequestAudioInputI",(void*)o_mic2},{L"ReleaseAudioInputI",(void*)o_micgive2},{L"RequestAudioInputE",(void*)o_mic},{L"ReleaseAudioInputE",(void*)o_micgive},{L"GetWaveDeviceId",(void*)o_dev},{L"RequestSetMute",(void*)o_mute},{L"RequestStartNoise",(void*)o_stop},{L"GetAudioPriority",(void*)o_prio},{L"waveOutOpen",(void*)p_open},{L"waveOutWrite",(void*)p_write},{L"waveOutPrepareHeader",(void*)p_prepare},{L"waveOutUnprepareHeader",(void*)p_unprepare},{L"waveInOpen",(void*)r_open},{L"waveInAddBuffer",(void*)r_add},{L"waveInReset",(void*)r_reset},{L"waveInStart",(void*)p_ok1},{L"Reset",(void*)p_ok1},{L"Close",(void*)p_ok1},{L"repare",(void*)p_ok}}; for(auto &x:f) if(s.find(x.first)!=s.npos) return x.second; return 0; }
static void open(int i,unsigned kind,unsigned rate,unsigned channels) { auto &s=area->sound[i]; s.rate=rate; s.channels=channels; s.kind=kind; s.on=1; __atomic_add_fetch(&s.turn,1,__ATOMIC_RELEASE); }
static void feed(int i,unsigned ms,double hz,int loud) { auto &s=area->sound[i]; const unsigned part=s.rate/100; for(unsigned t=0;t<ms;t+=10) { unsigned in=s.in; for(unsigned k=0;k<part;k++) for(unsigned c=0;c<s.channels;c++) { s.data[in%shared::Sound::Size]=(short)((c?-1:1)*loud*sin(2*M_PI*hz*((t/10)*part+k)/s.rate)); in++; } __atomic_store_n(&s.in,in,__ATOMIC_RELEASE); Sleep(10); } }
static std::vector<short> since(size_t from) { std::lock_guard<std::mutex> l(hm); return std::vector<short>(heard.begin()+from,heard.end()); } static size_t mark() { std::lock_guard<std::mutex> l(hm); return heard.size(); }
static double power(const std::vector<short> &v,double hz,int c) { double a=0,b=0; size_t n=v.size()/2; for(size_t i=0;i<n;i++) { a+=v[2*i+c]*cos(2*M_PI*hz*i/48000); b+=v[2*i+c]*sin(2*M_PI*hz*i/48000); } return n?2*sqrt(a*a+b*b)/n:0; }
// The cleanup calls may fail even when no samples were submitted.
static std::string cleanupCalls;
static int prepareFail,unprepareFail,resetFail,closeFail,prepareCount,unprepareCount;
static int cleanupPrepare(HANDLE,Header *h,unsigned) {
    assert((size_t)h->data%64==0);
    cleanupCalls+='P'; return ++prepareCount==prepareFail ? 1 : 0;
}
static int cleanupUnprepare(HANDLE,Header*,unsigned) {
    cleanupCalls+='U'; return ++unprepareCount==unprepareFail ? 33 : 0;
}
static int cleanupReset(HANDLE) { cleanupCalls+='R'; return resetFail; }
static int cleanupClose(HANDLE) { cleanupCalls+='C'; return closeFail; }
static void cleanupTest() {
    wPrepare=cleanupPrepare; wUnprepare=cleanupUnprepare; wReset=cleanupReset; wClose=cleanupClose;
    auto test=[&](DWORD device,int pf,int uf,int rf,int cf,bool attempted,const char *expect,bool ok) {
        prepareFail=pf; unprepareFail=uf; resetFail=rf; closeFail=cf;
        cleanupCalls.clear(); prepareCount=unprepareCount=0;
        OutputBuffers *b=outputFor(device);
        assert(b);
        HANDLE out=(HANDLE)1;
        const unsigned n=prepareOutput(out,*b,Frames*4);
        assert(n==(pf ? (unsigned)(pf-1) : Buffers));
        assert(closeOutput(out,*b,n,attempted)==ok);
        assert(cleanupCalls==expect && b->quarantined==!ok);
        if(ok) assert(outputFor(device)==b);
        else {
            assert(!outputFor(device));                 // any playback path must skip this device
            auto *other=outputFor(device+100);
            assert(other && other!=b && other->header!=b->header && other->samples!=b->samples);
        }
    };
    test(1,0,0,0,0,true, "PPPPPPRUUUUUUC",true);
    test(2,1,0,0,0,false,"PC",true);
    test(3,3,0,0,0,false,"PPPUUC",true);
    test(4,0,0,1,0,true, "PPPPPPR",false);
    test(5,0,2,0,0,true, "PPPPPPRUU",false);
    test(6,0,0,0,33,true,"PPPPPPRUUUUUUC",false);
    test(7,3,1,0,0,false,"PPPU",false);
    // Exhausting the bounded quarantine refuses new output rather than recycling unsafe storage.
    for(auto &b:outputs) b.quarantined=true;
    assert(!outputFor(900));
    fwprintf(stdout,L"Audio output cleanup: OK\n");
}
static void checkStereo(unsigned rate);
static void mediaCleanupTest() {
    radio=true; lent::looked=false; area->routed=1; area->source=0x1015d;
    failMediaCleanup=true; stall=0;
    open(0,1,44100,2);
    feed(0,2300,400,10000);
    const size_t from=mark();
    feed(0,500,400,10000);
    assert(mediaCleanupFailed && opened_==1 && mediaBad && area->soundReady);
    assert(power(since(from),400,0)>7000);               // fallback still plays
    { std::lock_guard<std::mutex> l(hm);
      assert(failedHeader && std::equal(failedSamples.begin(),failedSamples.end(),(short*)failedHeader->data)); }
    area->sound[0].on=0; Sleep(1300);
    const int previous=named_[0];
    open(0,1,44100,2); feed(0,900,400,10000);
    assert(named_[0]==previous && opened_==1);           // failed device is never reopened
    area->sound[0].on=0; Sleep(1300);

    checkStereo(48000);
    assert(named_[0]==previous && opened_==1);
    fwprintf(stdout,L"Media cleanup fallback: OK\n"); fflush(stdout); _Exit(0);
}
// A new stream should play on the other output even if the previous one
// ended before cleanup failed. Do not start the other output during the pause.
static void mediaRestartTest() {
    radio=true; lent::looked=false; area->routed=1; area->source=0x1015d;
    failMediaCleanup=true;
    open(0,1,44100,2);
    auto &s=area->sound[0];
    unsigned in=s.in;
    for(unsigned i=0;i<2*(10*Frames+1);++i) s.data[in++%Sound::Size]=(short)(i+1);
    __atomic_store_n(&s.in,in,__ATOMIC_RELEASE);
    for(int i=0;i<100 && !mediaCleanupFailed;i++) Sleep(20);
    assert(mediaCleanupFailed && !s.on);
    const size_t paused=mark();
    Sleep(900);
    assert(paused>0 && mark()==paused);
    assert(named_[0]==1 && !named_[1] && !asks && !area->borrowed);
    checkStereo(44100);
    assert(named_[0]==1 && named_[1]==1 && opened_==1);
    { std::lock_guard<std::mutex> l(hm);
      assert(held.size()==1 && failedHeader==held.front());
      assert(std::equal(failedSamples.begin(),failedSamples.end(),(short*)failedHeader->data)); }
    fwprintf(stdout,L"Media restart after stop: OK\n"); fflush(stdout); _Exit(0);
}
// Different left and right samples at the mock's native rate. The 400 Hz
// power check alone would also pass with a silent right channel.
static void checkStereo(unsigned rate) {
    const size_t start=mark();
    open(0,1,rate,2);
    auto &s=area->sound[0];
    std::vector<short> stereo;
    for(int i=0;i<4800;i++) {
        stereo.push_back((short)(i*11%30001-15000));
        stereo.push_back((short)(12000-i*17%24001));
    }
    unsigned in=s.in;
    for(short sample:stereo) s.data[in++%Sound::Size]=sample;
    // The mixer leaves a frame for interpolation.
    for(int i=0;i<2;i++) s.data[in++%Sound::Size]=0;
    __atomic_store_n(&s.in,in,__ATOMIC_RELEASE);
    bool matched=false;
    for(int i=0;i<100 && !matched;i++) {
        Sleep(20);
        const auto audio=since(start);
        const auto at=std::search(audio.begin(),audio.end(),stereo.begin(),stereo.end());
        matched=at!=audio.end() && (at-audio.begin())%2==0;
    }
    assert(matched);
}
static void separateTest(); static void lentTest(); static void mediaTest(); static void noticeTest(); static void endTest();
int main(int n,char **v_) {
    if(n>1 && !strcmp(v_[1],"cleanup")) { cleanupTest(); return 0; }
    separate=n>1 && !strcmp(v_[1],"separate");
    restartAfterStop=n>1 && !strcmp(v_[1],"media-restart");
    area=new shared::Area(); if(n>1 && !strcmp(v_[1],"end")) { radio=true; area->borrowed=lent::Phone; area->soundError=2; } std::thread(player).detach(); std::thread(recorder).detach(); begin(); while(!area->soundReady) Sleep(10);
    if(separate) separateTest();
    if(restartAfterStop) mediaRestartTest();
    if(n>1 && !strcmp(v_[1],"media")) mediaTest();
    if(n>1 && !strcmp(v_[1],"media-cleanup")) mediaCleanupTest();
    if(n>1 && !strcmp(v_[1],"notice")) noticeTest();
    if(n>1 && !strcmp(v_[1],"end")) endTest();
    if(n>1) lentTest();
    // Music at the phone's rate comes out at the car's, unbroken.
    open(0,1,44100,2); feed(0,900,400,10000); size_t a=mark(); feed(0,500,400,10000); auto v=since(a); int jump=0; for(size_t i=2;i<v.size();i++) jump=std::max(jump,abs(v[i]-v[i-2])); wprintf(L"music %.0f, jump %d, gaps %u cuts %u\n",power(v,400,0),jump,area->gaps,area->cuts); assert(ours && opens[4]==2-1 && power(v,400,0)>7000 && jump<1100);
    // Directions over it: the music gets softer.
    open(1,3,16000,1); std::thread d([]{ feed(1,900,1000,9000); }); feed(0,300,400,10000); a=mark(); feed(0,600,400,10000); d.join(); v=since(a); wprintf(L"music %.0f, voice %.0f\n",power(v,400,0),power(v,1000,0)); assert(power(v,1000,0)>4500 && power(v,400,0)<6000); area->sound[1].on=0;
    // The stream of directions is there, but nobody speaks: full music. The phone asks for quiet: softer before the voice, and full again when it is over.
    { auto both=[&](unsigned ms) { std::thread q([=]{ feed(1,ms,1000,20); }); feed(0,ms,400,10000); q.join(); }; auto now_=[&] { both(700); const size_t from=mark(); both(400); return power(since(from),400,0); };
      open(1,3,44100,2); const double plain=now_(); area->duck=GetTickCount()|1; const double low=now_(); area->duck=0; const double after=now_(); area->duck=(GetTickCount()-DuckMost-1)|1; const double lost=now_();
      wprintf(L"nobody speaks %.0f, quiet is asked for %.0f, over %.0f, the end was lost %.0f\n",plain,low,after,lost); assert(plain>7000 && low<4500 && low>2500 && after>7000 && lost>7000); area->duck=0; area->sound[1].on=0; feed(0,200,400,10000); }
    // The radio takes the sound: we stop, the phone is told, and nobody takes it back.
    const int before=asks; grant=false; tell(6,0); Sleep(200); assert(area->taken==1 && stops==1); const int now=asks; feed(0,400,400,10000); assert(asks==now); (void)before;
    // Directions over the radio: the second output, given back afterwards.
    area->sound[1].on=1; feed(1,600,1000,9000); assert(infoAsks==1 && opens[3]==1 && !ours); area->sound[1].on=0; Sleep(2200); assert(!infoOurs && said.find(L"output closed")!=said.npos);
    // The phone plays again: asked again.
    grant=true; area->sound[0].on=0; Sleep(100); open(0,1,44100,2); feed(0,300,400,8000); assert(ours && asks>now); area->sound[0].on=0; Sleep(150);
    // Refused although the phone plays: the third way gets it. And a button asks anew after the radio had it.
    grant=false; tell(6,0); Sleep(200); area->sound[0].on=0; Sleep(100); stuck=true; const int refused=asks; open(0,1,44100,2); feed(0,6500,400,8000); assert(ours && !stuck && asks>=refused+3 && said.find(L"given back first: 1, it is ours")!=said.npos);
    grant=false; tell(6,0); Sleep(200); const int rest=asks; feed(0,300,400,8000); assert(asks==rest && !ours); grant=true; again=1; feed(0,400,400,8000); assert(ours); area->sound[0].on=0; Sleep(150);
    auto level=[&](unsigned k) { double s=0,c=0; for(unsigned i=0;i<k;i++) { const double x=area->mic[(area->micIn-k+i)%shared::Area::MicSize]; s+=x*sin(2*M_PI*400*i/24000); c+=x*cos(2*M_PI*400*i/24000); } return 2*sqrt(s*s+c*c)/k; };
    // A conversation: the car is never asked for its microphone, a quiet voice is raised, and lowered while the phone speaks.
    auto talk=[&](int call,int loud) {
        micLoud=loud; open(0,2,24000,1); area->sound[0].call=call; __atomic_add_fetch(&area->sound[0].turn,1,__ATOMIC_RELEASE); __atomic_store_n(&area->micRate,24000u,__ATOMIC_RELEASE);
        const unsigned from=area->micIn; feed(0,1500,500,20); const unsigned got=area->micIn-from; const double ear=level(4800);
        a=mark(); feed(0,900,500,8000); const double quiet=level(4800); auto w=since(a); w.erase(w.begin(),w.begin()+w.size()/2);
        feed(0,1200,500,20); const double again=level(4800);
        wprintf(L"call %d, voice %d: microphone %u samples, %.0f, %.0f while the phone speaks, then %.0f; the answer %.0f\n",call,loud,got,ear,quiet,again,power(w,500,0));
        assert(got>28000 && got<40000 && ear>5500 && ear<11500 && quiet<loud*.6 && again>5500 && power(w,500,0)>6000);
        area->micRate=0; area->sound[0].on=0; area->sound[0].call=0; Sleep(300); assert(!micAsks && !mic2Asks && !infoOurs);
    };
    const int outs=opens[4]; int info=infoAsks; talk(0,800); assert(opens[4]==outs && infoAsks==info); talk(0,8000);
    // A call, and the car is free: the main output. The car in a call of its own: another output each time.
    assert(orders.empty()); talk(1,1200); assert(orders=="6b:2 75:1 64:0 65:0 75:0 6b:0 " && !area->micMode); assert(infoAsks==info+1 && opens[4]==outs && !area->calls);
    grantInfo=false; const int third=opens[3],first=opens[1]; talk(1,1200); assert(opens[3]==third+1 && area->calls==1); talk(1,1200); assert(opens[1]==first+1 && area->calls==2);
    // The microphone is dead in a call until the second one is asked for; the assistant never asks.
    grantInfo=true; mic2Asks=0; micAsks=0; wake=true; micLoud=5; open(0,2,24000,1); area->sound[0].call=1; __atomic_add_fetch(&area->sound[0].turn,1,__ATOMIC_RELEASE); __atomic_store_n(&area->micRate,24000u,__ATOMIC_RELEASE); feed(0,3200,500,20); assert(mic2Asks==1 && !micAsks && level(4800)>5500);
    area->micRate=0; area->sound[0].on=0; area->sound[0].call=0; Sleep(300); assert(!micInfoOurs); wake=false; micLoud=5; open(0,2,24000,1); __atomic_store_n(&area->micRate,24000u,__ATOMIC_RELEASE); feed(0,2500,500,20); assert(mic2Asks==1 && !micAsks); area->micRate=0; area->sound[0].on=0; Sleep(200);
    // And music again on the main one
    open(0,1,44100,2); feed(0,900,400,10000); a=mark(); feed(0,500,400,10000); v=since(a); assert(power(v,400,0)>7000 && !area->sound[0].call);
    area->micRate=0; Sleep(150); fwprintf(stdout,L"OK\n"); fflush(stdout); _Exit(0);
}
// The second half, a run of its own (voice lent): the car's sound comes back, and the radio's own way.
static void lentTest() {
    size_t a; std::vector<short> v; open(0,1,44100,2); feed(0,500,400,8000); assert(ours); area->sound[0].on=0; Sleep(150);
    // The car's sound comes back on its own: the phone hears of it once.
    const unsigned back0=area->returned; grant=false; tell(6,0); Sleep(200); assert(area->returned==back0); tell(6,1); Sleep(200); assert(area->returned==back0+1 && ours);
    // The radio's own way. Over our music the assistant needs nothing; without the car's sound it borrows it, and the radio goes on afterwards.
    radio=true; lent::looked=false; auto said_=[&] { std::lock_guard<std::mutex> l(::m); return lentTo; }; auto end=[&] { area->sound[0].on=0; area->sound[0].call=0; Sleep(700); };
    open(0,2,24000,1); feed(0,600,500,8000); assert(said_().empty()); end(); tell(6,0); Sleep(200); const int asked=asks; const unsigned took=area->taken;
    open(0,2,24000,1); feed(0,900,500,8000); a=mark(); feed(0,500,500,8000); v=since(a); wprintf(L"assistant over the radio %.0f, %d, asked %d\n",power(v,500,0),named_[1].load(),asks-asked); assert(said_()=="1:12 " && power(v,500,0)>6000 && named_[1]==2 && asks==asked && !ours); end(); assert(said_()=="1:12 0:12 " && area->taken==took);
    // A call takes this way always, on the output for voices, and our music comes back to the main one.
    grant=true; open(0,1,44100,2); feed(0,500,400,8000); assert(ours); area->sound[0].on=0; Sleep(150); const int infos=infoAsks; open(0,2,24000,1); area->sound[0].call=1; orders.clear(); __atomic_store_n(&area->micRate,24000u,__ATOMIC_RELEASE); __atomic_add_fetch(&area->sound[0].turn,1,__ATOMIC_RELEASE); feed(0,900,500,8000); a=mark(); feed(0,500,500,8000); v=since(a); assert(orders=="6b:2 75:1 64:0 " && lent::have==lent::Phone && area->micMode); area->micRate=0; Sleep(100); assert(orders=="6b:2 75:1 64:0 65:0 75:0 6b:0 ");
    wprintf(L"call %.0f, %d\n",power(v,2000,0),named_[2].load()); assert(said_()=="1:12 0:12 1:11 " && power(v,2000,0)>6000 && named_[2]==1 && infoAsks==infos); end(); assert(said_()=="1:12 0:12 1:11 0:11 ");
    open(0,1,44100,2); feed(0,900,400,10000); a=mark(); feed(0,500,400,10000); v=since(a); assert(power(v,400,0)>7000); area->sound[0].on=0; Sleep(150);
    // The driver has chosen the radio, and then plays on the phone: refused by the car, our music goes the radio's own way.
    { std::lock_guard<std::mutex> l(::m); lentTo.clear(); } grant=false; tell(6,0); Sleep(200); area->source=0x10203; open(0,1,44100,2); feed(0,1500,400,10000); a=mark(); feed(0,500,400,10000); v=since(a); wprintf(L"music over the radio %.0f, on %d\n",power(v,400,0),named_[1].load()); assert(said_()=="1:14 " && power(v,400,0)>7000 && !ours);
    // The radio is chosen again: we stop and the phone is told. Played once more it is there at once, without asking.
    const unsigned told=area->taken; area->source=0x10204; feed(0,300,400,10000); assert(area->taken==told+1 && said_()=="1:14 0:14 "); area->sound[0].on=0; Sleep(300); const int before2=asks; open(0,1,44100,2); feed(0,900,400,10000); a=mark(); feed(0,400,400,10000); v=since(a); assert(asks==before2 && power(v,400,0)>7000 && said_()=="1:14 0:14 1:14 "); end(); assert(said_()=="1:14 0:14 1:14 0:14 ");
    // The radio can be asked for CarPlay as its source: music goes this way at once, though the car's sound could be had. Another source before CarPlay is no news, after it it is.
    { old=true; grant=true; refused=false; area->routed=1; { std::lock_guard<std::mutex> l(::m); lentTo.clear(); } const int before3=asks; const unsigned told3=area->taken; area->source=0x10211; open(0,1,44100,2); area->asked=GetTickCount()|1; feed(0,1500,400,10000); area->source=0x10201; feed(0,300,400,10000); assert(area->taken==told3 && said_()=="1:14 ");
      area->source=0x1015d; feed(0,300,400,10000); a=mark(); feed(0,400,400,10000); v=since(a); assert(area->taken==told3 && asks==before3 && power(v,400,0)>7000); area->source=0x10211; feed(0,300,400,10000); assert(area->taken==told3+1 && said_()=="1:14 0:14 "); end();
      // Our window was opened anew, comes to its place, and the radio gives it the sound: asked back, the music goes on. Without a change of place it was the driver, a second later. The radio itself is chosen at once
      area->source=0x1015d; area->opened=GetTickCount()|1; open(0,1,44100,2); feed(0,600,400,10000); const unsigned told4=area->taken,back4=area->regain; area->moved=(GetTickCount()-300)|1; area->source=0x10292; feed(0,300,400,10000); assert(area->regain==back4+1 && area->taken==told4); area->source=0x1015d; feed(0,1500,400,10000); assert(area->regain==back4+1 && area->taken==told4);
      area->moved=1; area->source=0x10292; feed(0,700,400,10000); assert(area->taken==told4); feed(0,900,400,10000); assert(area->taken==told4+1 && area->regain==back4+1); end();
      area->source=0x1015d; open(0,1,44100,2); feed(0,400,400,10000); area->source=0x10211; feed(0,300,400,10000); assert(area->taken==told4+2 && area->regain==back4+1); end();
      // The radio reads its tiles anew and starts itself: asked back, and it does not listen: then it is left the sound
      area->source=0x1015d; area->opened=area->reloaded=GetTickCount()|1; open(0,1,44100,2); feed(0,400,400,10000); area->source=0x10211; feed(0,300,400,10000); assert(area->taken==told4+2 && area->regain==back4+2); feed(0,5000,400,10000); assert(area->taken==told4+3 && area->regain==back4+2); end(); area->opened=area->reloaded=area->moved=0; said_();
      area->routed=0; area->asked=0; grant=false; refused=true; area->source=0x10204; }
    // An output that takes nothing: the other one
    stall=1; const int zero=named_[0]; open(0,1,44100,2); feed(0,2300,400,10000); a=mark(); feed(0,400,400,10000); v=since(a); assert(named_[0]>zero && power(v,400,0)>7000); end(); stall=-1; { std::lock_guard<std::mutex> l(::m); lentTo="1:12 0:12 1:11 0:11 "; }
    // Refused: the way we had before. And one that never ends is given back.
    grant=false; tell(6,0); Sleep(200); refuses=1; const int old=asks; open(0,2,24000,1); feed(0,700,500,8000); assert(asks>old && said_()=="1:12 0:12 1:11 0:11 1:12 "); end(); refuses=0; silent=1000;
    open(0,3,24000,1); feed(0,500,500,8000); Sleep(1700); assert(said_()=="1:12 0:12 1:11 0:11 1:12 1:14 0:14 " && said.find(L"nothing comes from the phone")!=said.npos); area->sound[0].on=0;
    // A call while the car's Bluetooth still has the phone: it waits for the answer, but not for ever
    { silent=20000; auto clear_=[&] { std::lock_guard<std::mutex> l(::m); lentTo.clear(); }; auto call_=[&] { open(0,2,24000,1); area->sound[0].call=1; __atomic_add_fetch(&area->sound[0].turn,1,__ATOMIC_RELEASE); };
      Sleep(300); clear_(); area->letting=GetTickCount()|1; call_(); feed(0,800,500,8000); assert(said_().find("1:11")==std::string::npos); area->letting=0; feed(0,500,500,8000); assert(said_().find("1:11 ")!=std::string::npos); end();
      clear_(); area->letting=GetTickCount()|1; call_(); feed(0,2000,500,8000); assert(said_().find("1:11")==std::string::npos); feed(0,1200,500,8000); assert(said_().find("1:11 ")!=std::string::npos); end(); area->letting=0; }
    area->micRate=0; Sleep(150); fwprintf(stdout,L"OK\n"); fflush(stdout); _Exit(0);
}
// The third part, a run of its own (voice media): music on the output for media.
static void mediaTest() {
    radio=true; lent::looked=false; area->routed=1; auto said_=[&] { std::lock_guard<std::mutex> l(::m); return lentTo; };
    // Since 1.0.7 music goes to the output for media once CarPlay is the source; the radio is asked for nothing else
    auto clear_=[&] { std::lock_guard<std::mutex> l(::m); lentTo.clear(); }; auto pause_=[&] { area->sound[0].on=0; Sleep(1300); }; auto loud_=[&] { feed(0,500,400,10000); const size_t from=mark(); feed(0,400,400,10000); return power(since(from),400,0)>7000; };
    old=false; clear_(); area->source=0x10211; int out0=named_[0],out1=named_[1]; const int before7=asks; const unsigned told7=area->taken; open(0,1,44100,2); feed(0,400,400,10000); assert(named_[0]==out0 && named_[1]==out1);
    area->source=0x1015d; assert(loud_() && opened_==0 && said_().empty() && asks==before7 && area->taken==told7);
    // The output stands still while our window is opened anew, longer than a second: it is asked back, and the music goes on there
    { { std::lock_guard<std::mutex> l(hm); held.clear(); } const unsigned back7=area->regain; area->opened=GetTickCount()|1; area->moved=GetTickCount()|1; stall=0; area->source=0x10292; feed(0,600,400,10000); assert(area->regain==back7+1 && area->taken==told7); stall=-1; { std::lock_guard<std::mutex> l(hm); line.insert(line.end(),held.begin(),held.end()); held.clear(); } area->source=0x1015d; assert(loud_() && opened_==0 && !mediaBad); area->opened=area->moved=0; }
    // The driver chooses the radio, and the output stops at once: the phone is told, and the output is not thought bad
    stall=0; area->source=0x10211; feed(0,300,400,10000); assert(area->taken==told7+1 && !mediaBad && said_().empty()); stall=-1; pause_();
    // CarPlay does not become the source: the old way
    out0=named_[0]; open(0,1,44100,2); feed(0,2300,400,10000); assert(loud_() && opened_==1 && named_[0]==out0 && said_()=="1:14 " && !mediaBad); pause_(); clear_();
    // It is the source, but the output takes nothing: the old way, also for the next one
    area->source=0x1015d; stall=0; open(0,1,44100,2); feed(0,1800,400,10000); assert(loud_() && opened_==1 && mediaBad && said_()=="1:14 "); pause_(); assert(said_()=="1:14 0:14 "); stall=-1; out0=named_[0]; open(0,1,44100,2); assert(loud_() && named_[0]==out0); pause_(); mediaBad=false;
    fwprintf(stdout,L"OK\n"); fflush(stdout); _Exit(0);
}
// Two independent wave outputs. A slow reply must not stop music or mix in the prompt.
static void separateTest() {
    area->status.run=100; area->status.session=1; area->status.now=1;
    radio=true; area->routed=1; area->source=0x1015d;
    std::thread([]{ playQueue(secondLine,guidance); }).detach();
    auto both=[](unsigned ms,int loud) {
        std::thread q([=]{ feed(1,ms,1000,loud); });
        feed(0,ms,400,10000); q.join();
    };
    auto prompt=[] { area->duckMs=250; area->duckTo=-14; area->duck=GetTickCount()|1; };
    auto quiet=[&] { area->duck=0; both(1200,0); assert(!area->borrowed); };
    auto mixed=[&] {
        const size_t a=mark(); both(300,9000); auto v=since(a);
        assert(power(v,400,0)<5000 && power(v,1000,0)>5000);
    };
    open(0,1,44100,2); open(1,3,44100,2); both(700,0);
    assert(named_[0] && !named_[3]);
    const int music=named_[0];
    holdNotice=true;
    const size_t before=mark(); prompt(); both(200,9000);
    assert(mark()-before>12000 && !named_[3]);
    holdNotice=false; both(500,9000);
    const size_t a=mark();
    size_t b; { std::lock_guard<std::mutex> l(hm); b=guidance.size(); }
    both(300,9000);
    auto v=since(a); std::vector<short> g;
    { std::lock_guard<std::mutex> l(hm); g.assign(guidance.begin()+b,guidance.end()); }
    wprintf(L"media %.0f + %.0f, directions %.0f + %.0f\n",power(v,400,0),power(v,1000,0),power(g,400,0),power(g,1000,0));
    assert(power(v,400,0)>7500 && power(v,1000,0)<300);
    assert(power(g,400,0)<300 && power(g,1000,0)>6500 && area->borrowed==0x13);
    blockRestore=true; quiet();
    assert(restoreCount==1 && !restoreDone && lent::available());
    const size_t stillPlaying=mark(); both(300,0); assert(power(since(stillPlaying),400,0)>7500);
    blockRestore=false;
    for(int i=0;i<100 && !restore::ready();++i) Sleep(5);
    assert(restore::ready() && restoreDone==1);
    { std::lock_guard<std::mutex> l(::m); assert(lentTo=="1:13 0:13 " && levels=="250:-14 250:0 "); }
    // With no unduckAudio, silence on an open stream must still release the notice.
    prompt(); both(500,9000); assert(area->borrowed==0x13);
    both(3100,0);
    assert(area->duck && area->sound[1].on && !area->borrowed && restoreCount==2);
    area->duck=0;
    // One refusal counts once, even through silence. A completed prompt clears it.
    refuses=1; prompt(); both(500,9000); mixed(); quiet();
    assert(noticeFails==1 && restoreCount==2);
    refuses=0; prompt(); both(500,9000); assert(area->borrowed==0x13); quiet();
    assert(!noticeFails && restoreCount==3);
    // A stalled output and a late reply are two consecutive failures.
    stall=3; prompt(); both(700,9000); mixed(); quiet(); stall=-1;
    assert(noticeFails==1);
    holdNotice=true; prompt(); both(800,9000); mixed(); holdNotice=false; quiet();
    assert(noticeFails==2 && lent::available());
    // Even a fresh directions stream must mix immediately, without requesting another notice.
    open(1,3,44100,2);
    std::string requests; { std::lock_guard<std::mutex> l(::m); requests=lentTo; }
    holdNotice=true; prompt(); both(180,9000); mixed(); holdNotice=false; quiet();
    { std::lock_guard<std::mutex> l(::m); assert(lentTo==requests); }
    // A new CarPlay session on the same receiver can use the separate output again.
    const int beforeSwitch=restoreCount;
    ++area->status.session;
    prompt(); both(500,9000); assert(area->borrowed==0x13 && named_[0]==music);
    area->source=0x10211; area->duck=0; area->sound[1].on=0; Sleep(1100);
    assert(area->taken==1 && !area->borrowed && lent::available() && beforeSwitch==restoreCount);
    fwprintf(stdout,L"OK\n"); fflush(stdout); _Exit(0);
}
// The fourth part, a run of its own (voice notice): directions while the car plays something else.
static void noticeTest() {
    area->status.run=100; area->status.session=1; area->status.now=1; area->source=0x10211;
    radio=true; lent::looked=false; size_t a; std::vector<short> v; auto said_=[&] { std::lock_guard<std::mutex> l(::m); return lentTo; };
    // Directions over the radio: its own way for a notice, only while somebody speaks, and again for the next one on the same stream
    { auto clear_=[&] { std::lock_guard<std::mutex> l(::m); lentTo.clear(); }; grant=false; tell(6,0); Sleep(300); clear_(); const int infos2=infoAsks,third=named_[3];
      open(1,3,44100,2); feed(1,600,1000,20); assert(said_().empty()); feed(1,700,1000,9000); a=mark(); feed(1,300,1000,9000); v=since(a); wprintf(L"directions over the radio %.0f, output %d\n",power(v,1000,0),opened_.load()); assert(said_()=="1:13 " && opened_==3 && power(v,1000,0)>4000);
      feed(1,1300,1000,20); assert(said_()=="1:13 0:13 "); feed(1,500,1000,9000); assert(said_()=="1:13 0:13 1:13 "); area->sound[1].on=0; Sleep(1300); assert(said_()=="1:13 0:13 1:13 0:13 " && infoAsks==infos2 && named_[3]>third && !ours);
      // The phone says when it begins and ends: held through a pause
      clear_(); { std::lock_guard<std::mutex> l(::m); assert(levels=="300:-10 300:0 300:-10 300:0 "); levels.clear(); } open(1,3,44100,2); area->duckMs=250; area->duckTo=-14; area->duck=GetTickCount()|1; feed(1,300,1000,9000); feed(1,1200,1000,20); assert(said_()=="1:13 "); area->duck=0; feed(1,1200,1000,20); assert(said_()=="1:13 0:13 "); { std::lock_guard<std::mutex> l(::m); assert(levels=="250:-14 250:0 "); } area->sound[1].on=0; Sleep(200);
      assert(restoreCount==3);
      // The radio refuses, twice: the second output as before, and it is not asked again
      clear_(); refuses=1; grantInfo=true; open(1,3,44100,2); feed(1,900,1000,9000); assert(infoAsks>infos2); area->sound[1].on=0; Sleep(2300); open(1,3,44100,2); feed(1,700,1000,9000); area->sound[1].on=0; Sleep(2300); refuses=0; clear_(); open(1,3,44100,2); feed(1,700,1000,9000); assert(said_().empty() && noticeFails>1); area->sound[1].on=0; Sleep(2300); }
    // A restarted receiver can reuse the same session number.
    ++area->status.run;
    open(1,3,44100,2); feed(1,700,1000,9000); assert(said_()=="1:13 " && !noticeFails);
    failRestore=true;
    area->sound[1].on=0; Sleep(1100);
    assert(!area->borrowed && !restore::ready());
    ++area->status.session;
    assert(restore::ready());
    fwprintf(stdout,L"OK\n"); fflush(stdout); _Exit(0);
}
// The fifth part, a run of its own (voice end): what others have left behind, and an output that fails for a while.
static void endTest() {
    auto said_=[&] { std::lock_guard<std::mutex> l(::m); return lentTo; }; auto stereo=[](unsigned ms) { auto &s=area->sound[0]; static int at; for(unsigned t=0;t<ms;t+=10) { unsigned in=s.in; for(int k=0;k<441;k++,at++) { s.data[in++%shared::Sound::Size]=(short)(8000*sin(2*M_PI*400*at/44100)); s.data[in++%shared::Sound::Size]=0; } __atomic_store_n(&s.in,in,__ATOMIC_RELEASE); Sleep(10); } };
    // The radio has ended the app before while it held its sound back for a call: given back at once
    Sleep(200); assert(said_()=="0:11 " && !area->borrowed && !area->soundError); { std::lock_guard<std::mutex> l(::m); lentTo.clear(); }
    // Music in stereo, speech in mono, music again: left stays left
    size_t a; std::vector<short> v; auto sides=[&] { stereo(900); a=mark(); stereo(400); v=since(a); wprintf(L"left %.0f, right %.0f\n",power(v,400,0),power(v,400,1)); return power(v,400,0)>6000 && power(v,400,1)<600; };
    open(0,1,44100,2); assert(sides()); area->sound[0].on=0; Sleep(300); open(0,2,24000,1); feed(0,800,500,8000); area->sound[0].on=0; Sleep(400); open(0,1,44100,2); assert(sides());
    // The receiver dies in the middle: the microphone is closed, and the car is not asked for its sound any more
    __atomic_store_n(&area->micRate,16000u,__ATOMIC_RELEASE); stereo(600); assert(area->micIn); { std::lock_guard<std::mutex> l(hm); assert(!empty_.empty()); }
    silent=1000; shared::hush(); Sleep(400); { std::lock_guard<std::mutex> l(hm); assert(empty_.empty()); } Sleep(1500); const int before=asks; Sleep(3000); assert(asks==before && !wanted && !area->duck);
    // The output fails longer than six tries take: told, and it plays again with the next stream
    broken=true; open(0,1,44100,2); stereo(4500); assert(area->soundError==2); broken=false; area->sound[0].on=0; Sleep(300); open(0,1,44100,2); assert(sides() && !area->soundError);
    // The same within one stream: after a while
    broken=true; tell(6,0); again=1; stereo(4500); assert(area->soundError==2); broken=false; stereo(FailedRest); assert(sides() && !area->soundError);
    // A button does not wait
    broken=true; tell(6,0); again=1; stereo(4500); assert(area->soundError==2); broken=false; again=1; assert(sides() && !area->soundError);
    fwprintf(stdout,L"OK\n"); fflush(stdout); _Exit(0);
}
