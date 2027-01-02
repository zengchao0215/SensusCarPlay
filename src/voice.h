#pragma once
#include "lent.h"
// The car's loudspeakers and microphone for the phone. After sound.c and mic.c of
// SensusAndroidAutoPlus by aaayd (GPL-3.0): how a program asks the car for its sound, which
// device it gets, and how the streams are mixed. Runs in the app, because the car gives its
// sound to an app only. The samples come from and go to the receiver through shared.h.
namespace voice {
using shared::area; using shared::Sound;
struct Format { WORD tag,channels; DWORD rate,bytes; WORD block,bits,extra; };
// The driver of the output for media refuses a buffer that does not begin at a multiple of four (error 11): then there is no music at all.
// The compiler promises only two for samples, and any change elsewhere moves them. So each buffer says it itself.
struct Header { char *data; DWORD length,recorded,user,flags,loops; Header *next; DWORD reserved; };
enum : unsigned { Done=1, Frames=480, Buffers=6, MicSamples=480, MicBuffers=6 };
static HANDLE core;
template<class F> static bool take(F &f,HANDLE dll,const wchar_t *name) { *(void**)&f=dll ? (void*)GetProcAddressW(dll,name) : 0; if(!f) ihu_log(L"[sound] missing %s",name); return f!=0; }
// ---- whose the sound is
using Member=unsigned char (*)(void*);                    // a bool member function: only the low byte counts
static void *resources,*media;
static Member give,ask,stopped,askInfo,giveInfo,askMic,giveMic,askMicInfo,giveMicInfo;
static unsigned char (*deviceId)(void*,int,DWORD*),(*mute)(void*,int);
static volatile int ours,infoOurs,micOurs,micInfoOurs,back;       // back: the car gave us its sound again on its own
// AbstractQVICIFResourceStatCallBack: a destructor and 13 calls, each with one answer
#define CALL(n,does) static void call##n(void*,int a) { a&=255; does; }
CALL(0,(void)a) CALL(1,infoOurs=a) CALL(2,infoOurs=0) CALL(3,infoOurs=a) CALL(4,ours=a) CALL(5,ours=0)
CALL(6,if(a!=ours) ihu_log(L"[sound] the car: its sound is %s",a ? L"ours" : L"another's"); if(a && !ours) back=1; ours=a)
CALL(7,micInfoOurs=a) CALL(8,micInfoOurs=0) CALL(9,micInfoOurs=a) CALL(10,micOurs=a) CALL(11,micOurs=0) CALL(12,micOurs=a) CALL(13,(void)a)
#undef CALL
static void *const calls[14]={(void*)call0,(void*)call1,(void*)call2,(void*)call3,(void*)call4,(void*)call5,(void*)call6,(void*)call7,(void*)call8,(void*)call9,(void*)call10,(void*)call11,(void*)call12,(void*)call13};
static const void *const listener[1]={calls};
static unsigned char (*hearAgain)(void*,const void*);
static bool findOwner() {
    HANDLE q=LoadLibraryW(L"QtVictoriaIF.dll");
    void *(*stat)(),*(*med)(); unsigned char (*listen)(void*,const void*); int (*priority)(void*);
    bool ok=take(stat,q,L"?GetInstance@QVICIFResourceStat@@SAPAV1@XZ")&take(med,q,L"?GetInstance@QVICIFMedia@@SAPAV1@XZ")
        &take(listen,q,L"?SetOnEventCallback@QVICIFResourceStat@@QAA_NPAVAbstractQVICIFResourceStatCallBack@@@Z")
        &take(ask,q,L"?RequestAudioOutputEntertainment@QVICIFResourceStat@@QBA_NXZ")&take(stopped,q,L"?ReportStoppedOutEntertainment@QVICIFResourceStat@@QBA_NXZ")
        &take(deviceId,q,L"?GetWaveDeviceId@QVICIFMedia@@QBA_NW4QVICIF_SOUND_WAVE_DEVICE_TYPE@1@PAK@Z")&take(mute,q,L"?RequestSetMuteStatus@QVICIFMedia@@QAA_N_N@Z");
    take(give,q,L"?ReleaseAudioOutputEntertainment@QVICIFResourceStat@@QBA_NXZ");
    take(askInfo,q,L"?RequestAudioOutputInfotainment@QVICIFResourceStat@@QBA_NXZ"); take(giveInfo,q,L"?ReleaseAudioOutputInfotainment@QVICIFResourceStat@@QBA_NXZ");
    take(askMic,q,L"?RequestAudioInputEntertainment@QVICIFResourceStat@@QBA_NXZ"); take(giveMic,q,L"?ReleaseAudioInputEntertainment@QVICIFResourceStat@@QBA_NXZ");
    take(askMicInfo,q,L"?RequestAudioInputInfotainment@QVICIFResourceStat@@QBA_NXZ"); take(giveMicInfo,q,L"?ReleaseAudioInputInfotainment@QVICIFResourceStat@@QBA_NXZ");
    take(priority,q,L"?GetAudioPriority@QVICIFResourceStat@@QBA?AW4QVICIF_AUDIO_PRIORITY@QtVictoriaIF_Common@@XZ");
    if(!ok || !(resources=stat()) || !(media=med())) return false;
    hearAgain=listen;
    const int heard=listen(resources,listener)&255;
    ihu_log(L"[sound] audio priority %d (0 is media), the car's answers are heard: %d",priority ? priority(resources) : -1,heard);
    return heard!=0;
}
static DWORD device(int type) { DWORD d=~0u; const int ok=deviceId(media,type,&d)&255; ihu_log(L"[sound] device of type %d: %d %d",type,ok,(int)d); return ok ? d : ~0u; }
static bool wait(volatile int &what,unsigned ms) { for(unsigned i=0;i<ms/25 && !what;i++) Sleep(25); return what!=0; }
// ---- conversations. What the car taught us (0.4.1, 0.5.0): asked for its microphone, it silences
// the music output, and nobody hears the assistant. Opened without asking, both work. In a phone
// call the car gives neither the microphone nor the second output: it holds the same call over
// Bluetooth and, it seems, silences us. Then another of its outputs is tried, each call the next.
static volatile unsigned loudAt;                          // when the phone last said something that can be heard
static unsigned scanned,loudest,turnSeen;
static bool callNew,lendNew,refused,busy,apartFailed;                     // busy: the car is in a call of its own
static bool speaking(int ms) { return loudAt && (int)(GetTickCount()-loudAt)<ms; }
static bool apart() { const Sound &s=area->sound[0]; return busy && s.call && s.on && !apartFailed; }
static bool wanted;                                       // the phone plays, and the car's sound was not taken away
// Is this one for lent.h? A call always, everything else that is not music only when the car's sound is not ours:
// the assistant over our music works without.
// Music too when the radio can be asked for CarPlay as its source (route.h), or once the car has refused us its sound:
// after the driver has chosen the radio it does so until it starts anew.
static bool lendable() { const Sound &s=area->sound[0]; return lendNew && s.on && (s.kind!=1 || ((refused || area->routed) && wanted)) && (s.call || !ours) && lent::ready(); }
// When something was last heard of the directions: their stream begins before the voice and stays after it.
static unsigned voiceAt,voiceScanned,voiceTurn,voiceEnd; // voiceEnd: one past the last audible sample
enum : int { VoiceEnd=400, DuckSilence=2000, DuckMost=20000 };
static bool voiceHeard() { return voiceAt && (int)(GetTickCount()-voiceAt)<VoiceEnd; }
// The phone wants quiet for a voice. Not for ever: its word that it is over may be lost.
static bool ducked() {
    const unsigned d=__atomic_load_n(&area->duck,__ATOMIC_ACQUIRE),now=GetTickCount();
    // Allow time for the first word and pauses, but never keep quiet for a silent stream indefinitely.
    const int age=(int)(now-d);
    return d && age<DuckMost && (age<DuckSilence || (voiceAt && (int)(now-voiceAt)<DuckSilence));
}
static bool voiceNow() { return voiceHeard() || (ducked() && area->sound[1].on); }
static void scanVoice() {
    Sound &s=area->sound[1];
    const unsigned in=__atomic_load_n(&s.in,__ATOMIC_ACQUIRE);
    if(voiceTurn!=s.turn) { voiceTurn=s.turn; voiceScanned=voiceEnd=s.out; }
    if(in-voiceScanned>Sound::Size) voiceScanned=in-Sound::Size;
    for(;voiceScanned!=in;voiceScanned++) {
        const int v=s.data[voiceScanned%Sound::Size];
        if(v>400 || v<-400) { voiceAt=GetTickCount()|1; voiceEnd=voiceScanned+1; }
    }
}
// Looks at what has come, before it is played
static void scan() {
    Sound &s=area->sound[0];
    const unsigned in=__atomic_load_n(&s.in,__ATOMIC_ACQUIRE);
    if(s.kind!=2) { scanned=in; return; }
    if(in-scanned>Sound::Size) scanned=in-Sound::Size;
    for(;scanned!=in;scanned+=s.channels ? s.channels : 1) {
        if((int)(in-scanned)<=0) { scanned=in; break; }
        const int v=s.data[scanned%Sound::Size],a=v<0 ? -v : v;
        if((unsigned)a>loudest) loudest=a;
        if(a>400) { const unsigned t=GetTickCount(); loudAt=t ? t : 1; }
    }
}
// ---- mixing
struct Play { unsigned turn,pos,in,came; bool on,trimmed; };
static Play plays[2];
static int level=256;
static unsigned waiting(int i) { Sound &s=area->sound[i]; return (__atomic_load_n(&s.in,__ATOMIC_ACQUIRE)-s.out)/(s.channels ? s.channels : 1); }
static void drop(int i) { Sound &s=area->sound[i]; __atomic_store_n(&s.out,__atomic_load_n(&s.in,__ATOMIC_ACQUIRE),__ATOMIC_RELEASE); plays[i].on=false; }
static unsigned part=Frames;                              // of the output's samples, written at a time
// Adds a stream to the mix, brought to the output's rate. It starts with 80 ms in hand, and again after a gap.
static bool add(int i,int *mix,unsigned rate,int loud) {
    Sound &s=area->sound[i]; Play &p=plays[i];
    // One sample is always left over (below). After mono that is half of a pair: left and right would be changed over
    if(p.turn!=s.turn) { p.turn=s.turn; p.on=p.trimmed=false; p.pos=0; if(s.channels==2 && ((__atomic_load_n(&s.in,__ATOMIC_ACQUIRE)-s.out)&1)) __atomic_store_n(&s.out,s.out+1,__ATOMIC_RELEASE); }
    const unsigned c=s.channels,from=s.rate;
    unsigned have=waiting(i);
    if(p.in!=s.in) { p.in=s.in; p.came=GetTickCount(); }
    // The last sample waits for a next one; it is not something to play.
    if(!c || c>2 || from<8000 || from>48000 || have<2) { p.on=false; return false; }
    if(!p.on) { if(have<from*8/100 && s.on && GetTickCount()-p.came<100) return false; p.on=true; p.pos=0; }
    // What has piled up in a call while the outputs were asked for would delay all of it.
    if(s.call && !p.pos && !p.trimmed) { p.trimmed=true; if(have>from/5) { const unsigned cut=have-from/10; s.out+=cut*c; have-=cut; } }
    // The phone's clock runs faster, or something held us up. Speech is never cut.
    if(s.kind==1 && have>from/2) { const unsigned cut=have-from*15/100; s.out+=cut*c; have-=cut; ++area->cuts; }
    const unsigned step=(from<<16)/rate;
    for(unsigned k=0;k<part;k++) {
        if(have<2) { p.on=false; if(s.on) ++area->gaps; break; }
        const unsigned at=s.out; const int f=(int)(p.pos>>8);
        const int a=s.data[at%Sound::Size],b=s.data[(at+c)%Sound::Size],left=a+((b-a)*f>>8);
        int right=left;
        if(c==2) { const int x=s.data[(at+1)%Sound::Size],y=s.data[(at+3)%Sound::Size]; right=x+((y-x)*f>>8); }
        mix[2*k]+=left*loud>>8; mix[2*k+1]+=right*loud>>8;
        p.pos+=step;
        unsigned whole=p.pos>>16;
        p.pos&=0xffff;
        if(whole>have) whole=have;
        __atomic_store_n(&s.out,at+whole*c,__ATOMIC_RELEASE); have-=whole;
    }
    return true;
}
enum Streams { Both, MainOnly, DirectionsOnly };
static void fill(short *out,unsigned rate,Streams streams) {
    static int mix[Frames*2];
    memset(mix,0,sizeof mix);
    if(streams!=MainOnly) add(1,mix,rate,256);
    if(streams!=DirectionsOnly) {
        const int low=area->sound[0].kind==1 ? 90 : 256;
        // On separate outputs the car turns the music down itself.
        if(streams==Both && voiceNow()) level=level>low+16 ? level-16 : low;
        else level=level<252 ? level+4 : 256;
        add(0,mix,rate,level);
    }
    for(unsigned i=0;i<part*2;i++) out[i]=(short)(mix[i]>32767 ? 32767 : mix[i]<-32768 ? -32768 : mix[i]);
}
// ---- playing
static int (*wOpen)(HANDLE*,unsigned,const Format*,DWORD,DWORD,DWORD),(*wPrepare)(HANDLE,Header*,unsigned),(*wUnprepare)(HANDLE,Header*,unsigned),(*wWrite)(HANDLE,Header*,unsigned),(*wReset)(HANDLE),(*wClose)(HANDLE);
// Only the playback thread uses these. Keep a failed device's storage intact for
// the rest of the process; a driver may still own its headers and samples.
// A healthy output can reuse a clean slot, including when falling back from media.
struct OutputBuffers {
    alignas(64) short samples[Buffers][Frames*2];
    Header header[Buffers];
    DWORD device;
    bool quarantined;
};
static OutputBuffers outputs[16];                         // named() examines at most 16 devices
static OutputBuffers *outputFor(DWORD d) {
    OutputBuffers *free=0;
    for(auto &b:outputs) {
        if(b.quarantined && b.device==d) return 0;
        if(!b.quarantined && !free) free=&b;
    }
    if(free) free->device=d;
    return free;
}
static unsigned prepareOutput(HANDLE out,OutputBuffers &b,unsigned length) {
    unsigned n=0;
    for(;n<Buffers;n++) {
        Header &h=b.header[n];
        h=Header{}; h.data=(char*)b.samples[n]; h.length=length;
        const int e=wPrepare(out,&h,sizeof(Header));
        if(e) { ihu_log(L"[sound] buffer: %d",e); break; }
        h.flags|=Done;
    }
    return n;
}
static bool outputError(OutputBuffers &b,const wchar_t *operation,int error) {
    b.quarantined=true;
    ihu_log(L"[sound] %s failed: %d; device %u and its buffers left alone until restart",operation,error,b.device);
    return false;
}
static bool closeOutput(HANDLE out,OutputBuffers &b,unsigned prepared,bool attempted) {
    int e;
    if(attempted && (e=wReset(out))) return outputError(b,L"waveOutReset",e);
    for(unsigned i=0;i<prepared;i++)
        if((e=wUnprepare(out,&b.header[i],sizeof(Header)))) return outputError(b,L"waveOutUnprepareHeader",e);
    if((e=wClose(out))) return outputError(b,L"waveOutClose",e);
    return true;
}
static void look() {
    Sound &s=area->sound[0];
    if(s.turn!=turnSeen) {
        loudAt=0; loudest=0; scanned=s.in; busy=apartFailed=false; callNew=s.call!=0; lendNew=true;
        __atomic_store_n(&turnSeen,s.turn,__ATOMIC_RELEASE); wanted=true; ihu_log(L"[sound] the phone plays: kind %u, %u Hz, %u channels",s.kind,s.rate,s.channels); }
    scan(); scanVoice();
    if(!s.on && wanted) { wanted=false; if(s.kind==2) ihu_log(L"[talk] over; the loudest from the phone %u",loudest); ihu_log(L"[sound] the phone stops; gaps %u, cuts %u",area->gaps,area->cuts); }
}
// Is the car in a call of its own? Then it keeps its second output.
static void check() {
    if(!callNew || lendable()) return;
    callNew=false;
    if(!askInfo) return;
    const int r=askInfo(resources)&255; const bool got=wait(infoOurs,300);
    if(got && giveInfo) giveInfo(resources);
    infoOurs=0; busy=!got;
    ihu_log(L"[talk] a call; asked for the second output: %d, %s",r,got ? L"it would be ours" : L"refused, the car is busy with a call");
}
// The outputs that are not the main one, each number once
static int another() {
    static const int types[]={3,1,2,5};
    int found[4],n=0; DWORD ids[5]={device(4)};
    for(int t:types) { const DWORD d=device(t); bool is=d!=~0u; for(int i=0;i<=n;i++) is&=ids[i]!=d; if(is) { found[n++]=t; ids[n]=d; } }
    if(!n) return 0;
    const int t=found[area->calls++%n];
    ihu_log(L"[talk] the call goes to output type %d, one of %d",t,n);
    return t;
}
// The outputs by the names the radio's own CarPlay looks for: the voice of a call has one of its own.
static unsigned named(const wchar_t *what) {
    struct Caps { WORD maker,product; DWORD version; wchar_t name[32]; DWORD formats; WORD channels,reserved; DWORD support; };
    static unsigned (*count)(); static int (*about)(unsigned,Caps*,unsigned); static bool told;
    static Caps c;
    if(!count && (!take(count,core,L"waveOutGetNumDevs") || !take(about,core,L"waveOutGetDevCaps"))) { count=0; return ~0u; }
    unsigned found=~0u; const unsigned n=count();
    for(unsigned i=0;i<n && i<16;i++) {
        c=Caps{};
        if(about(i,&c,84)) continue;
        c.name[31]=0;
        if(!told) ihu_log(L"[sound] output %u: %s, formats %x, channels %u",i,c.name,c.formats,c.channels);
        unsigned k=0; while(what[k] && c.name[k]==what[k]) k++;
        if(what[k]==c.name[k]) found=i;
    }
    told=true;
    return found;
}
// The stream can send silence for minutes. Keep a little before the first word.
static void keepLead() {
    Sound &s=area->sound[1]; const unsigned c=s.channels ? s.channels : 1,have=waiting(1),keep=s.on ? s.rate/10 : 0;
    if(have>keep) __atomic_store_n(&s.out,s.out+(have-keep)*c,__ATOMIC_RELEASE);
}
static unsigned noticeFails;
// The radio's CarPlay speaks on RG Output2 and asks for a notice. Feed it from the
// sound thread, with its own buffers and clock. Neither its reply nor a slow output
// may hold up the media output. Only one of this and the mixer consumes stream 101.
static struct Notice {
    OutputBuffers own;                                    // plays next to the media output, so never one of outputs[]
    HANDLE out;
    unsigned device,rate,prepared,written,idle,last;
    bool active,mixPrompt;
    // The phone can restart either audio stream many times in one session.
    // A restarted receiver can reuse the same session number.
    unsigned run,session;
    bool allowed() {
        const unsigned r=area->status.run,s=area->status.session;
        if(run!=r || session!=s) {
            close(); run=r; session=s;
            noticeFails=0; mixPrompt=false;
        }
        return noticeFails<2 && !own.quarantined;
    }
    void close() {
        if(out) {
            own.device=device;
            closeOutput(out,own,prepared,true); out=0;    // if it fails, allowed() keeps off this output
        }
        if(active) {
            lent::stop(); active=false;
            ihu_log(L"[voice] over after %u parts",written);
        }
    }
    bool open() {
        static const DWORD tries[]={44100,48000};
        for(auto hz:tries) {
            const Format f={1,2,hz,hz*4,4,16,0};
            HANDLE h=0;
            const int e=wOpen(&h,device,&f,0,0,0);
            ihu_log(L"[voice] directions on output %u at %u Hz: %d (0 is good)",device,hz,e);
            if(!e) { out=h; rate=hz; break; }
        }
        if(!out) return false;
        prepared=prepareOutput(out,own,Frames*4);
        if(prepared!=Buffers) return false;
        last=GetTickCount();
        return true;
    }
    bool fail() { close(); ++noticeFails; return false; }
    bool play(unsigned mainDevice) {
        const unsigned now=GetTickCount();
        if(!active) {
            if(!voiceNow()) { keepLead(); return true; }
            if(!lent::ready() || !lent::available()) return fail();
            device=named(L"RG Output2");
            if(device==~0u || device==mainDevice) return fail();
            const bool told=ducked() && area->duckTo<=0;
            lent::level=told ? area->duckTo : -10; lent::within=told && area->duckMs ? area->duckMs : 300;
            if(!lent::statusTo || !restore::prepare()) return fail();
            lent::request(lent::Notice);
            idle=now; written=0; active=true;
        }
        if(voiceNow()) idle=now;
        if(!out) {
            const lent::Reply reply=lent::poll();
            if(reply==lent::Pending && GetTickCount()-lent::asked<500) return true;
            if(reply!=lent::Granted || !open()) return fail();
        }
        // Only a completed prompt clears a failure. A pending request or silence cannot.
        if(now-idle>300) { if(written) noticeFails=0; close(); return true; }
        for(unsigned n=0;n<Buffers;n++) {
            const unsigned i=written%Buffers;
            Header &h=own.header[i];
            volatile DWORD *flags=&h.flags;
            if(!(*flags&Done)) {
                if(GetTickCount()-last>250) { ihu_log(L"[voice] the output has stopped taking anything"); return fail(); }
                break;
            }
            fill(own.samples[i],rate,DirectionsOnly);
            *flags&=~(DWORD)Done;
            const int e=wWrite(out,&h,sizeof(Header));
            if(e) { ihu_log(L"[voice] writing: %d",e); return fail(); }
            ++written; last=GetTickCount();
        }
        return true;
    }
} notice;
// Mix the rest of a failed prompt. After two in a row, skip the wait until the phone reconnects.
static Streams streamsFor(bool music,unsigned device) {
    if(!music) { notice.close(); notice.mixPrompt=false; return Both; }
    const bool allowed=notice.allowed();
    if(notice.mixPrompt && !voiceNow()) {
        // A timeout can leave half a second queued. Play through the last word
        // before discarding the extra silence, even when no more notices are tried.
        const Sound &s=area->sound[1];
        const unsigned left=voiceEnd-s.out;
        if(left>s.channels && left<=Sound::Size) return Both; // add() keeps one frame for interpolation
        keepLead();
        notice.mixPrompt=false;
    }
    if(!allowed) return Both;
    if(!notice.mixPrompt) {
        if(notice.play(device)) return MainOnly;
        notice.mixPrompt=true;
    }
    return Both;
}
static unsigned silent=20000;                             // ms without anything from the phone: the receiver may have gone
// On the car's main output, or on the one for spoken directions over the radio. False: it does not work.
static bool playOn(int type) {
    static const DWORD tries[]={48000,44100};
    HANDLE out=0; int e=0; unsigned k=0,written=0,asked=GetTickCount(),idle=asked; bool good=true;
    const bool main=type==4,call=apart();
    const DWORD d=device(type);
    OutputBuffers *b=outputFor(d);
    if(!b) return false;
    auto &samples=b->samples; auto &header=b->header;
    for(;k<2;k++) { const Format f={1,2,tries[k],tries[k]*4,4,16,0}; e=wOpen(&out,d,&f,0,0,0); ihu_log(L"[sound] output %d at %u Hz: %d (0 is good)",(int)d,tries[k],e); if(!e) break; }
    if(e) return false;
    const unsigned prepared=prepareOutput(out,*b,Frames*4);
    if(prepared!=Buffers) { closeOutput(out,*b,prepared,false); return false; }
    bool attempted=false;
    if(main) mute(media,0);
    for(unsigned i=0;;i=(i+1)%Buffers) {
        volatile DWORD *flags=&header[i].flags;
        const unsigned t=GetTickCount();
        while(!(*flags&Done) && (call ? apart() : main ? ours : infoOurs)) { if(GetTickCount()-t>3000) { ihu_log(L"[sound] the output has stopped taking anything"); good=false; goto done; } Sleep(3); }
        look(); check();
        if(call) { if(!apart()) break; }
        else if(main) {
            if(apart() || lendable()) break;
            // Its stream has ended long ago. Asking on every second would keep the radio quiet
            if(area->sound[0].on || voiceNow()) idle=GetTickCount();
            if(GetTickCount()-idle>silent) break;
            if(!ours) break;                              // asking now would take it back from whoever has just got it
            if(GetTickCount()-asked>1000) { ask(resources); asked=GetTickCount(); if(!ours) break; }
        } else {
            if(ours || !infoOurs || wanted) break;
            if(waiting(1)>1) idle=GetTickCount();
            if(GetTickCount()-idle>1500) break;
        }
        fill(samples[i],tries[k],streamsFor(main && !call && area->sound[0].kind==1 && d!=~0u,d));
        *flags&=~(DWORD)Done;
        attempted=true;
        if((e=wWrite(out,&header[i],sizeof(Header)))) { ihu_log(L"[sound] writing: %d",e); good=false; break; }
        ++written;
    }
done:
    notice.close();
    if(!closeOutput(out,*b,prepared,attempted)) return false;
    ihu_log(L"[sound] output closed after %u ms",written*10);
    return good;
}
// A call, the assistant or a short sound, while the radio holds its own back (lent.h)
// Until the car's Bluetooth has let go of the phone it may keep the output for voices. The answer can be missed: then it is not waited for longer
enum : unsigned { LetGoMost=2500 };
static bool letGo() { const unsigned l=area->letting; return !l || (int)(GetTickCount()-l)>=(int)LetGoMost; }
// The radio gives the sound to an app of the kind that it opens (92), and to the radio when it reads its tiles anew. After a choice of CarPlay
// that is our own window, and nobody has chosen another source (logi39: the music stopped 3 to 9 seconds after the window had come back).
// 1: it is asked back, -1: not known yet, 0: the driver has chosen. at: when the source changed
enum : int { AppSource=0x92, Reopened=30000, Reloaded=3000, Near=1200, Most=3 };
// Signed: a time that is never 0 may lie a millisecond ahead
static int since(unsigned now,unsigned then) { return (int)(now-then); }
static int notChosen(unsigned now,unsigned at) {
    static unsigned of; static int count;
    const unsigned o=area->opened,r=area->reloaded,m=area->moved;
    if(!o || since(now,o)>Reopened) return 0;
    if(o!=of) { of=o; count=0; }
    if(count>=Most) return 0;
    bool ours_=r && since(at,r)>-100 && since(at,r)<Reloaded;
    if(!ours_ && (area->source&255)!=AppSource) return 0;
    if(!ours_ && m) { const int d=since(m,at); ours_=d<Near && d>-Near; }
    if(!ours_) return since(now,at)<Near ? -1 : 0;
    ++count;
    return 1;
}
static void askBack() { ihu_log(L"[lent] the radio has given the sound to source %x by itself: it is asked back",area->source&255); __atomic_store_n(&area->regain,area->regain+1,__ATOMIC_RELEASE); }
// Music on the output for media, as the radio's own CarPlay plays it: DiPOAdapter.dll takes "Compress Audio Output" for music and "RG Output",
// the one for directions, for short sounds only. The radio is asked for nothing but CarPlay as its source (route.h).
// old: the driver wants the way before 1.0.7. mediaBad: the output took nothing although CarPlay was the source
enum : unsigned { SourceMost=2000 };
static volatile bool old;
static bool mediaBad;
static bool carPlays() { return (area->source&255)==0x5d; }
static bool mediaReady(unsigned turn) {
    if(old || mediaBad || !area->routed) return false;
    for(const unsigned t=GetTickCount();!carPlays();Sleep(20)) { look(); if(since(GetTickCount(),t)>(int)SourceMost || turnSeen!=turn || !area->sound[0].on || !area->routed) return false; }
    return true;
}
static bool playLent() {
    alignas(64) static short mixed[Frames*2];
    Sound &s=area->sound[0];
    const unsigned turn=turnSeen,kind=s.call ? lent::Phone : s.kind==2 ? lent::Speech : lent::Other;
    lendNew=false;
    while(s.call && s.on && turnSeen==turn && !letGo()) { Sleep(20); look(); }
    if(s.kind==1) {
        const unsigned now=GetTickCount(),from=area->source&255;
        if(from && from!=0x5d && area->opened && since(now,area->opened)<Reopened && (from==AppSource || (area->reloaded && since(now,area->reloaded)<2*Reloaded))) askBack();
    }
    const unsigned output=named(L"Compress Audio Output");
    bool media=s.kind==1 && output!=~0u && mediaReady(turn);        // false: the radio has to be asked for its sound
    if(turnSeen!=turn || (s.kind==1 && !s.on)) return true;      // it is over, or the next one has come, while we waited
    if(!media && !lent::start(kind)) return false;
    const unsigned second=media || s.call ? named(L"RG Output") : output,began=GetTickCount();
    unsigned d=media ? output : named(s.call ? L"Voice Output" : L"RG Output"),heard=lent::answers,source=area->source;
    if(d==~0u) d=device(4);
    if(s.kind==1) ihu_log(L"[lent] music goes to the output for %s",media ? L"media" : L"short sounds");
    bool stuck=false,arrived=(source&255)==0x5d;          // the radio's source is CarPlay
    unsigned changed=0,backAt=0;                          // when it went to another one; when it was asked back
    const Format tries[]={{1,(WORD)s.channels,s.rate,s.rate*s.channels*2,(WORD)(s.channels*2),16,0},{1,2,48000,192000,4,16,0},{1,2,44100,176400,4,16,0}};
    HANDLE out=0; unsigned k=0,written=0; int e=1; bool good=true; unsigned c,rate,in,came,ended;
    OutputBuffers *b;
next:
    b=outputFor(d);
    e=1;
    for(;b && k<3;k++) {
        e=wOpen(&out,d,&tries[k],0,0,0);
        for(int n=0;e==4 && (s.call || media) && n<10 && turnSeen==turn && s.on;n++) { Sleep(100); e=wOpen(&out,d,&tries[k],0,0,0); look(); }      // 4: another still has it; the radio's own CarPlay waits for it, too
        ihu_log(L"[lent] output %d at %u Hz, %u channels: %d (0 is good)",(int)d,tries[k].rate,tries[k].channels,e); if(!e) break;
    }
    if(e) { if(second!=~0u && d!=second) { if(media) { media=false; mediaBad=true; if(!lent::start(kind)) return false; } d=second; k=0; goto next; } lent::stop(); return false; }
    c=tries[k].channels; rate=tries[k].rate;
    part=s.call ? rate/100 : (unsigned)Frames;            // short ones for a call: nobody likes to be answered late
    good=true; stuck=false; written=0;
    auto &samples=b->samples; auto &header=b->header;
    const unsigned prepared=prepareOutput(out,*b,part*c*2);
    bool attempted=false;
    good=prepared==Buffers;
    callNew=false;                                        // the radio has been asked already
    in=s.in; came=GetTickCount(); ended=0;
    bool lost=false;
    for(unsigned i=0;good;i=(i+1)%Buffers) {
        volatile DWORD *flags=&header[i].flags;
        const unsigned t=GetTickCount();
        // The output for media may stand still while the radio has another source: that is no fault of it, and decided below
        while(!(*flags&Done) && good && !(media && !carPlays())) { if(GetTickCount()-t>1000) { ihu_log(L"[lent] the output has stopped taking anything"); good=false; stuck=true; } else Sleep(3); }
        if(!good) break;
        look();
        if(turnSeen!=turn) break;                         // the next one asks for itself
        const unsigned now=GetTickCount();
        if(in!=s.in) { in=s.in; came=now; }
        if(!s.on) { if(!ended) ended=now|1; if(waiting(0)<2 || (int)(now-ended)>1000) break; }
        // The driver has chosen something else, the radio for example. The first second may still be our own doing.
        if(s.kind==1 && area->source!=source) {
            const unsigned asked=__atomic_load_n(&area->asked,__ATOMIC_ACQUIRE);
            if((area->source&255)==0x5d) { source=area->source; arrived=true; changed=backAt=0; ihu_log(L"[lent] the car's source is CarPlay now"); }
            else if(!source || (!arrived && (now-began<1000 || (asked && now-asked<4500)))) source=area->source;
            else if(!changed) changed=now|1;
            if(changed && area->source!=source) { const int n=notChosen(now,changed); if(n>0) { askBack(); source=area->source; backAt=now|1; changed=0; } else if(!n) lost=true; }
        } else changed=0;
        if(backAt && since(now,backAt)>4500 && (area->source&255)!=0x5d) lost=true;
        if(lost) { ihu_log(L"[lent] the car plays another source now"); wanted=false; __atomic_store_n(&area->taken,area->taken+1,__ATOMIC_RELEASE); break; }
        if(heard!=lent::answers) { heard=lent::answers; ihu_log(L"[lent] the radio has something to say"); }
        // The phone sends all the time. Without this the radio would stay quiet when the receiver has gone.
        if(now-came>silent) { ihu_log(L"[lent] nothing comes from the phone"); wanted=false; break; }
        if(!(*flags&Done)) { Sleep(3); i=(i+Buffers-1)%Buffers; continue; }
        fill(mixed,rate,streamsFor(media,d));
        for(unsigned n=0;n<part;n++) if(c==2) { samples[i][2*n]=mixed[2*n]; samples[i][2*n+1]=mixed[2*n+1]; } else samples[i][n]=(short)((mixed[2*n]+mixed[2*n+1])/2);
        *flags&=~(DWORD)Done;
        attempted=true;
        if((e=wWrite(out,&header[i],sizeof(Header)))) { ihu_log(L"[lent] writing: %d",e); good=false; break; }
        ++written;
    }
    notice.close();
    // What is still in the buffers is the end of a word.
    if(good && !(media && !carPlays())) for(auto &h:header) { const unsigned t=GetTickCount(); while(!(*(volatile DWORD*)&h.flags&Done) && GetTickCount()-t<200) Sleep(3); }
    const bool closed=closeOutput(out,*b,prepared,attempted);
    if(!closed) good=false;
    part=Frames;
    // This output takes nothing: the other one, while the radio still holds back.
    if((stuck || (!closed && !lost && wanted)) && second!=~0u && d!=second && turnSeen==turn && s.on) {
        if(media) { media=false; mediaBad=true; if(!lent::start(kind)) return false; }
        d=second; k=0; out=0; ihu_log(L"[lent] the other output is tried"); goto next;
    }
    lent::stop();
    ihu_log(L"[lent] over after %u parts, the car's sound is %s",written,ours ? L"ours" : L"another's");
    return good;
}
// Directions over the radio. Keep feeding the same notice until the phone starts its main stream.
static bool directions() {
    if(!notice.allowed() || !lent::ready()) return false;
    if(!voiceNow()) { keepLead(); return true; }
    for(;;) {
        if(!notice.play(~0u)) return false;
        if(!notice.active) break;
        Sleep(3); look();
        if(ours || wanted || lendable()) { notice.close(); break; }
    }
    return true;
}
enum : unsigned { FailedRest=10000 };
static volatile int again;                                // the driver has pressed a button for the phone: ask anew
// Asks for the main sound. In the car it was given once and then refused for good, after another source had had it or
// from the start (0.8.1, 0.10.0). So a refused one is asked for in other ways: after telling that we have stopped,
// after giving back what we may still be noted for, and after listening anew.
static bool request(unsigned n) {
    static const wchar_t *const ways[]={L"plainly",L"after a stop",L"given back first",L"listened anew"};
    const unsigned way=(n-1)&3;
    if(way==1) stopped(resources);
    if(way==2 && give) { const int r=give(resources)&255; ihu_log(L"[sound] given back: %d",r); Sleep(200); }
    if(way==3 && hearAgain) { const int r=hearAgain(resources,listener)&255; ihu_log(L"[sound] listening anew: %d",r); }
    ours=0; back=0;
    const int r=ask(resources)&255; const bool got=wait(ours,500);
    ihu_log(L"[sound] asked the car for its sound, time %u, %s: %d, it is %s",n,ways[way],r,got ? L"ours" : L"another's");
    refused=!got;
    return got;
}
static DWORD run(void*) {
    Sleep(1200);
    core=LoadLibraryW(L"coredll.dll");
    const bool can=(take(wOpen,core,L"waveOutOpen")&take(wClose,core,L"waveOutClose")&take(wPrepare,core,L"waveOutPrepareHeader")&take(wUnprepare,core,L"waveOutUnprepareHeader")&take(wWrite,core,L"waveOutWrite")&take(wReset,core,L"waveOutReset")) && findOwner();
    if(!can) { ihu_log(L"[sound] no way to the car's sound"); area->soundError=1; return 0; }
    area->soundError=0;
    if(area->borrowed) lent::ready();                     // it is given back there
    unsigned failed=0,failedAt=0,streams=0,asks=0,askedAt=0,pressed=area->keys;
    __atomic_store_n(&area->soundReady,1u,__ATOMIC_RELEASE);
    for(;;) {
        Sleep(20);
        const unsigned before=turnSeen;
        look();
        if(before!=turnSeen) asks=0;
        // Taken or given back on its own while something short was played is no news for the phone.
        if(lendable() && playLent()) continue;
        check();
        if(back) { back=0; if(ours) { __atomic_store_n(&area->returned,area->returned+1,__ATOMIC_RELEASE); ihu_log(L"[sound] the car's sound is back"); } }
        if(pressed!=area->keys) { pressed=area->keys; again=1; }     // of the app or of the receiver (wheel.h)
        if(again) { again=0; asks=0; failed=0; area->soundError=0; if(!wanted && area->sound[0].on) wanted=true; }
        // The output may only have been busy: once more for a new stream, a button, or after a while
        if(failed>5) {
            if(area->soundError!=2) { area->soundError=2; failedAt=GetTickCount(); streams=turnSeen+area->sound[1].turn; ihu_log(L"[sound] the output does not work, it is left for a while"); }
            if(streams==turnSeen+area->sound[1].turn && GetTickCount()-failedAt<FailedRest) { drop(0); drop(1); Sleep(500); continue; }
            failed=0; area->soundError=0;
        }
        // Every second until each way was tried, then every 2 and every 5, for a minute: the phone plays, and nobody hears it.
        if(wanted && !ours && asks<16 && (!asks || GetTickCount()-askedAt>(asks<4 ? 1000u : asks<8 ? 2000u : 5000u))) { request(++asks); askedAt=GetTickCount(); }
        if(apart()) {
            const int t=another();
            if(!t || !playOn(t)) apartFailed=true;
        } else if(ours && (wanted || waiting(1)>1)) {
            failed=playOn(4) ? 0 : failed+1;
            if(!ours) { stopped(resources); if(wanted) { wanted=false; __atomic_store_n(&area->taken,area->taken+1,__ATOMIC_RELEASE); ihu_log(L"[sound] another source has the car's sound"); } }
        } else if(!ours && waiting(1)>1 && (wanted || !directions()) && askInfo) {
            const int r=askInfo(resources)&255; const bool got=wait(infoOurs,300);
            ihu_log(L"[sound] asked for the second output: %d, it is %s",r,got ? L"ours" : L"not ours");
            if(got) { failed=playOn(3) ? 0 : failed+1; if(infoOurs && giveInfo) giveInfo(resources); infoOurs=0; } else { Sleep(200); drop(1); }
        }
        if(!ours) { if(!wanted) drop(0); }
        if(failed) Sleep(500);
    }
}
// ---- the microphone, for as long as the phone wants it: 16 kHz, in a call at the phone's own rate
// What the radio's own CarPlay (dipoadapter.dll) tells the microphone's driver before a call, and takes back after it: 6b the
// way it is used, 2 a conversation; 75 the band, 1 wide; 64 and 65 begin and end taking the loudspeakers' sound out of it.
static int (*message)(HANDLE,unsigned,DWORD,DWORD);
static void order(unsigned d,unsigned what,unsigned value) {
    volatile DWORD answer=6;
    const int e=message((HANDLE)(size_t)d,what,value,(DWORD)(size_t)&answer);
    ihu_log(L"[mic] the driver is told %x, %u: %d, it says %u",what,value,e,(unsigned)answer);
}
static void converse(unsigned d,bool on,unsigned rate) {
    if(!message || (!on && !area->micMode)) return;
    if(on) { area->micMode=1; order(d,0x6b,2); order(d,0x75,rate>8000); order(d,0x64,0); }
    else { order(d,0x65,0); order(d,0x75,0); order(d,0x6b,0); area->micMode=0; }
}
static unsigned heardAt=16000;                            // its rate
static void put(const short *p,unsigned n) {
    static unsigned pos; static int before;
    const unsigned rate=area->micRate; unsigned in=area->micIn;
    if(rate<8000 || rate>48000) return;
    const unsigned step=(heardAt<<16)/rate;
    for(unsigned i=0;i<n;i++) { for(;pos<65536;pos+=step) area->mic[in++%shared::Area::MicSize]=(short)(before+((p[i]-before)*(int)(pos>>8)>>8)); pos-=65536; before=p[i]; }
    __atomic_store_n(&area->micIn,in,__ATOMIC_RELEASE);
}
static void silence(unsigned ms) {
    static const short none[320]={};
    if(ms>200) ms=200;
    for(unsigned n=ms*heardAt/1000;n;) { const unsigned k=n<320 ? n : 320; put(none,k); n-=k; }
}
// The car's microphone is quiet: a voice reaches 700 to 1200 of 32767, and an assistant takes that
// for silence. Raised up to ten times. While the phone speaks it is lowered instead: nothing here
// takes the loudspeakers' sound out of it.
static int top,gain;
static void raise(short *p,unsigned n) {
    int peak=0;
    for(unsigned i=0;i<n;i++) { const int v=p[i]<0 ? -p[i] : p[i]; if(v>peak) peak=v; }
    if(!speaking(300)) { top=peak>top ? peak : top-top/64; if(top<1000) top=1000; }
    const int want=speaking(300) ? 128 : 10000*256/top<256 ? 256 : 10000*256/top;
    for(unsigned i=0;i<n;i++) {
        if(!(i&15)) gain+=(want-gain)/16+(want>gain ? 1 : want<gain ? -1 : 0);
        const int v=p[i]*gain/256;
        p[i]=(short)(v>32767 ? 32767 : v<-32768 ? -32768 : v);
    }
}
static struct {
    int (*open)(HANDLE*,unsigned,const Format*,DWORD,DWORD,DWORD),(*prepare)(HANDLE,Header*,unsigned),(*unprepare)(HANDLE,Header*,unsigned),(*add)(HANDLE,Header*,unsigned),(*start)(HANDLE),(*reset)(HANDLE),(*close)(HANDLE);
} mic;
// Until the phone has heard enough. False: the microphone does not work. In a phone call it is all
// but dead when nobody asks for it (0.6.0), and once it was alive after the second one had been
// asked for (0.5.0). So a dead one is asked for, first as the second, then as the first.
enum { Unasked, Second, First, Again };
static volatile int how;
static bool hear() {
    alignas(64) static short samples[MicBuffers][MicSamples]; static Header header[MicBuffers];
    const bool call=area->sound[0].call!=0; const unsigned turn=turnSeen,want24=area->micRate;
    heardAt=call && (want24==8000 || want24==24000) ? want24 : 16000;
    const Format f={1,1,heardAt,heardAt*2,2,16,0}; const unsigned size=heardAt/50;
    // In a call the radio is asked first (lent.h); until then the phone gets silence.
    while(call && !letGo() && area->micRate && turnSeen==turn) { Sleep(20); silence(20); }
    for(unsigned n=0;call && n<50 && lent::have!=lent::Phone && !(lent::looked && !lent::usable) && area->micRate && turnSeen==turn;n++) { Sleep(20); silence(20); }
    const Member want=how==First ? askMic : how!=Unasked ? askMicInfo : 0,give=how==First ? giveMic : how!=Unasked ? giveMicInfo : 0;
    if(want) { volatile int &mine=how==First ? micOurs : micInfoOurs; const int r=want(resources)&255; const bool got=wait(mine,300); ihu_log(L"[mic] nothing is heard; asked for the %s: %d, it is %s",how==First ? L"first" : L"second",r,got ? L"ours" : L"not ours"); }
    const unsigned d=device(0);
    if(call) converse(d,true,heardAt);
    HANDLE in=0; int e=mic.open(&in,d,&f,0,0,0);
    if(e) e=mic.open(&in,~0u,&f,0,0,0);
    ihu_log(L"[mic] opened: %d (0 is good)",e);
    if(e) { converse(d,false,0); if(want && give) give(resources); return false; }
    const unsigned began=GetTickCount(); bool dead=false;
    unsigned sent=0,last=GetTickCount(); int peak=0,out=0; bool good=true;
    top=1000; gain=2560;
    for(unsigned i=0;i<MicBuffers;i++) { header[i]=Header{}; header[i].data=(char*)samples[i]; header[i].length=size*2; mic.prepare(in,&header[i],sizeof(Header)); mic.add(in,&header[i],sizeof(Header)); }
    mic.start(in);
    for(unsigned i=0;area->micRate;) {
        if(!(*(volatile DWORD*)&header[i].flags&Done)) { if(GetTickCount()-last>3000) { ihu_log(L"[mic] nothing comes"); good=false; break; } Sleep(4); continue; }
        last=GetTickCount();
        unsigned n=header[i].recorded/2; if(n>size) n=size;
        for(unsigned k=0;k<n;k+=7) { const int v=samples[i][k]<0 ? -samples[i][k] : samples[i][k]; if(v>peak) peak=v; }
        if(area->sound[0].call && how<Again && peak<60 && GetTickCount()-began>1500) { dead=true; break; }
        raise(samples[i],n);
        for(unsigned k=0;k<n;k+=7) { const int v=samples[i][k]<0 ? -samples[i][k] : samples[i][k]; if(v>out) out=v; }
        put(samples[i],n); sent+=n;
        *(volatile DWORD*)&header[i].flags&=~(DWORD)Done; header[i].recorded=0;
        if(mic.add(in,&header[i],sizeof(Header))) { good=false; break; }
        i=(i+1)%MicBuffers;
    }
    mic.reset(in); for(auto &h:header) mic.unprepare(in,&h,sizeof(Header)); mic.close(in);
    converse(d,false,0);
    ihu_log(L"[mic] closed after %u samples, the loudest %d, raised %d%s",sent,peak,out,dead ? L", dead" : L"");
    if(want && give) { give(resources); if(how==First) micOurs=0; else micInfoOurs=0; }
    if(dead) { how=how+1; mute(media,0); }
    return good;
}
static DWORD listen(void*) {
    while(!core) Sleep(200);
    const bool can=take(mic.open,core,L"waveInOpen")&take(mic.close,core,L"waveInClose")&take(mic.prepare,core,L"waveInPrepareHeader")&take(mic.unprepare,core,L"waveInUnprepareHeader")&take(mic.add,core,L"waveInAddBuffer")&take(mic.start,core,L"waveInStart")&take(mic.reset,core,L"waveInReset");
    *(void**)&message=(void*)GetProcAddressW(core,L"waveInMessage");
    if(!message) ihu_log(L"[mic] the driver cannot be told of a call");
    bool left=area->micMode!=0;                           // the radio ended this program in the middle of a call
    unsigned fed=GetTickCount(),bad=0;
    for(;;) {
        Sleep(20);
        if(left && resources) { left=false; converse(device(0),false,0); }
        const unsigned t=GetTickCount(),turn=__atomic_load_n(&turnSeen,__ATOMIC_ACQUIRE);
        if(!area->micRate) { fed=t; continue; }
        // The phone wants something without a break: silence when the microphone is closed.
        silence(t-fed); fed=t;
        if(!can || !area->soundReady || turn!=area->sound[0].turn || turn==bad) continue;
        static unsigned heardTurn; if(heardTurn!=turn) { heardTurn=turn; how=Unasked; }
        if(!hear()) bad=turn;
        fed=GetTickCount();
    }
}
static void begin() {
    DWORD (*const work[])(void*)={run,listen};
    for(auto f:work) {
        HANDLE h=CreateThread(0,0,f,0,0,0);
        auto set=(BOOL(*)(HANDLE,int))GetProcAddressW(LoadLibraryW(L"coredll.dll"),L"CeSetThreadPriority");
        if(h && set) set(h,235);
        if(h) CloseHandle(h); else ihu_log(L"[sound] no thread, error %u",GetLastError());
    }
}
}
