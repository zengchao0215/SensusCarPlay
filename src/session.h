#pragma once
// A CarPlay session as the car's side: the control line (RTSP), the line of events, the
// clock and the two screens. After LIVI (stack.rs and its parts, info.rs, hid.rs, timing.rs,
// livi-screen-stream). The pictures of the main screen go to the app through shared.h, those
// of the map to the decoder of this program. Sound goes to the app the same way, and
// the microphone comes from it.
#include "sock.h"
#include "plist.h"
#include "pairing.h"
#include "shared.h"
#include "copy.h"
#include "flow.h"
#include "icon.h"
#include "cluster.h"
#include "guide.h"
namespace session {
using sock::S; using sock::None; using sock::Address;
using plist::Big; using plist::Ref; using plist::Node;
enum : unsigned { Control=0, Events, Screen, Map, Route, Clock, Alive, Sound, Doors=Sound+6 };
static S door[Doors];
static unsigned port[Doors];
static check::Status *status;
static unsigned heard;                                    // when the phone last said something
static const char MainId[]="4d6f1f5e-5a0c-4c57-9d5b-0c1b7e2a0001",MapId[]="4d6f1f5e-5a0c-4c57-9d5b-0c1b7e2a0002";
// What the phone draws for the driver display is left to the phone: Google Maps brings its own
// picture there, Apple Maps the map with the route (both seen in the car).
static const char ListType[]="application/x-apple-binary-plist";
enum : unsigned { Width=shared::MainWidth, Height=shared::MainHeight };
static bool openDoors() {
    for(unsigned base=52100;base<52200;base+=20) {
        unsigned i=0;
        for(;i<Doors;i++) if((door[i]=sock::door(port[i]=base+i,i>=Clock))==None) break;
        if(i==Doors) return true;
        ihu_log(L"[net] door %u: %d",base+i,sock::fault());
        while(i) { sock::close(door[--i]); door[i]=None; }
    }
    return false;
}
// ---- the clock: seconds since 1900 and a fraction, moved to the phone's
static struct { Big offset,asked; bool set; S out; Address phone; unsigned last; } clock_;
static Big now() {
    static unsigned last; static Big turns;
    const unsigned t=GetTickCount();
    if(t<last) turns+=1;
    last=t;
    // 2^32 ms are 4294967 s and 296 ms
    const unsigned high=(unsigned)turns,ms=t%1000+high*296;
    return ((Big)(t/1000+high*4294967u+ms/1000)<<32|(Big)(ms%1000*4294967u))+clock_.offset;
}
static void putBig(u8 *p,Big v) { for(int i=0;i<8;i++) p[i]=(u8)(v>>(56-8*i)); }
static Big getBig(const u8 *p) { Big v=0; for(int i=0;i<8;i++) v=v<<8|p[i]; return v; }
static void askTime() {
    u8 p[32]={0x80,210,0,7};
    clock_.last=GetTickCount();
    putBig(p+24,clock_.asked=now());
    sock::sendTo(door[Clock],p,32,clock_.phone);
}
static void onTime() {
    static u8 p[512];
    Address from;
    const int n=sock::receiveFrom(door[Clock],p,sizeof p,from);
    if(n<32) return;
    heard=GetTickCount();
    if(p[1]==210) {
        u8 a[32]={0x80,211,0,7};
        memcpy(a+8,p+24,8);
        putBig(a+16,now()); putBig(a+24,now());
        sock::sendTo(door[Clock],a,32,from);
    } else if(p[1]==211 && clock_.asked && getBig(p+8)==clock_.asked) {
        const long long d=(long long)(getBig(p+16)-clock_.asked)/2+(long long)(getBig(p+24)-now())/2;
        clock_.offset+=(Big)(clock_.set ? d/8 : d);
        if(!clock_.set) ihu_log(L"[clock] set by the phone");
        clock_.set=true; clock_.asked=0;
    }
}
// ---- a screen: 128 bytes of head, then a picture or the settings of the decoder
enum : unsigned { MostPicture=1536*1024, MostSettings=512 };
static projection::Flow<(4u<<20)> flow;                   // the map, on its way to the decoder
static unsigned wantMap;                            // the decoder asks for a whole picture
alignas(8) static u8 unit[MostSettings+MostPicture];
// The size of the picture out of a sequence parameter set, which comes without a start code
static bool size(const u8 *s,unsigned n,unsigned &w,unsigned &h) {
    static u8 coded[3+MostSettings]={0,0,1};
    if(n>MostSettings) return false;
    memcpy(coded+3,s,n);
    const auto z=projection::pictureSize(coded,3+n);
    if(!z.w) return false;
    w=(unsigned)z.w; h=(unsigned)z.h;
    return true;
}
static void viewConfig(const u8 *header);
struct Stream {
    u8 set[MostSettings]; unsigned setSize; bool fresh,lost;    // the decoder's settings, parts with their lengths; lost: wait for a whole picture
    S line; bool wanted; u8 key[32]; unsigned long long count; unsigned n; u8 buf[128+MostPicture];
    unsigned *pictures,*w,*h; bool map;
    void end() { sock::close(line); line=None; wanted=false; n=0; }
    void begin(const u8 *shared,const char *id) {
        char salt[64]="DataStream-Salt";
        unsigned k=15;
        for(;*id && k<63;) salt[k++]=*id++;
        salt[k]=0;
        end();
        pairing::derive(key,shared,32,salt,"DataStream-Output-Encryption-Key");
        count=0; wanted=true; setSize=0; fresh=lost=false;
    }
    void settings(const u8 *b,unsigned size_) {
        // avcC, as it is or inside of its box
        for(unsigned at=0;at+4<size_ && at<200;at++) if(!memcmp(b+at,"avcC",4)) { b+=at+4; size_-=at+4; break; }
        if(size_<8 || b[0]!=1) { ihu_log(L"[screen] %s: settings of %u bytes, not H.264",map?L"map":L"main",size_); return; }
        if((b[4]&3)!=3) ihu_log(L"[screen] lengths of %u bytes",(b[4]&3)+1u);
        unsigned at=6;
        setSize=0;
        for(unsigned which=0,sets=b[5]&31;which<2;which++) {
            for(;sets;sets--) {
                if(at+2>size_) return;
                const unsigned k=b[at]<<8|b[at+1];
                at+=2;
                if(at+k>size_) return;
                if(!which && k && size(b+at,k,*w,*h)) ihu_log(L"[screen] %s: H.264 profile %u, %u x %u",map?L"map":L"main",b[1],*w,*h);
                if(k && setSize+4+k<=MostSettings) { set[setSize]=set[setSize+1]=0; set[setSize+2]=(u8)(k>>8); set[setSize+3]=(u8)k; memcpy(set+setSize+4,b+at,k); setSize+=4+k; }
                at+=k;
            }
            if(!which) { if(at>=size_) return; sets=b[at++]; }
        }
        fresh=true;
    }
    void picture(const u8 *p,unsigned k) {
        if(!(*pictures)++) ihu_log(L"[screen] %s: the first picture, %u bytes",map?L"map":L"main",k);
        bool whole=false;
        for(unsigned at=0;at+5<=k;) {
            const unsigned part=(unsigned)p[at]<<24|p[at+1]<<16|p[at+2]<<8|p[at+3];
            if((p[at+4]&31)==5) { whole=true; break; }
            if(part>k-at-4) break;
            at+=4+part;
        }
        if(map && lost && !whole) return;
        // Every whole picture brings the settings, so that the decoder can start at each.
        const unsigned front=whole || fresh ? setSize : 0;
        memcpy(unit,set,front); memcpy(unit+front,p,k);
        if(!map) { if(shared::put(unit,front+k)) fresh=false; else ihu_log(L"[screen] main: a picture of %u bytes is left out",k); return; }
        if(!projection::startCodes(unit,front+k,front+k)) return;
        lost=!flow.put(unit,front+k);
        if(lost) wantMap=1; else fresh=false;
    }
    void read() {
        const int got=sock::receive(line,buf+n,sizeof buf-n);
        if(got<=0) { ihu_log(L"[screen] %s: closed by the phone",map?L"map":L"main"); sock::close(line); line=None; n=0; return; }
        n+=(unsigned)got; heard=GetTickCount();
        unsigned at=0;
        while(n-at>=128) {
            u8 *m=buf+at;
            const unsigned body=m[0]|m[1]<<8|m[2]<<16|(unsigned)m[3]<<24;
            if(body>MostPicture) { ihu_log(L"[screen] %s: a picture of %u bytes",map?L"map":L"main",body); end(); return; }
            if(n-at<128+body) break;
            if(m[4]==1) { if(!map) viewConfig(m); if(body) settings(m+128,body); }
            else if(m[4]==0 && body>=16) {
                u8 nonce[8];
                pairing::counter(nonce,count);
                if(cr_open(key,nonce,m,128,m+128,body-16,m+128+body-16)) { count++; picture(m+128,body-16); }
                else if(!status->broken++) ihu_log(L"[screen] %s: a picture cannot be opened",map?L"map":L"main");
            }
            at+=128+body;
        }
        memmove(buf,buf+at,n-at); n-=at;
    }
};
static Stream screen[2];
// ---- what the car says about itself
static plist::Writer w;
static u8 message[24576];
static Node *resource(unsigned id) {
    Node *r=w.dict();
    w.set(r,"resourceID",id); w.set(r,"transferType",1u); w.set(r,"transferPriority",100u);
    w.set(r,"takeConstraint",100u); w.set(r,"borrowConstraint",100u); w.set(r,"unborrowConstraint",100u);
    return r;
}
static void state(Node *to,unsigned id) { Node *s=w.add(to,w.dict()); w.set(s,"appStateID",id); if(id==1) w.set(s,"speechMode",w.minusOne()); else w.set(s,"state",w.truth(false)); }
static void format(Node *to,unsigned type,const char *name,unsigned out,unsigned in) {
    Node *f=w.add(to,w.dict());
    w.set(f,"type",type); w.set(f,"audioType",name); w.set(f,"audioOutputFormats",out); if(in) w.set(f,"audioInputFormats",in);
}
static void latency(Node *to,unsigned type,const char *name) {
    Node *l=w.add(to,w.dict());
    w.set(l,"type",type); w.set(l,"inputLatencyMicros",0u); w.set(l,"outputLatencyMicros",0u); if(name) w.set(l,"audioType",name);
}
static Node *area(unsigned x,unsigned y,unsigned wide,unsigned high) {
    Node *a=w.dict();
    w.set(a,"widthPixels",wide); w.set(a,"heightPixels",high); w.set(a,"originXPixels",x); w.set(a,"originYPixels",y);
    return a;
}
static bool offerTile;
static void display(Node *to,bool map,unsigned dark) {
    Node *d=w.add(to,w.dict());
    const bool multiple=offerTile && !map;
    const unsigned wide=map?cluster::width():multiple?(unsigned)shared::Canvas:Width,high=map?cluster::of(480):Height;
    w.set(d,"uuid",map?MapId:MainId); w.set(d,"type",map?111u:110u); w.set(d,"maxFPS",map?50u:60u);
    w.set(d,"widthPixels",wide); w.set(d,"heightPixels",high);
    w.set(d,"widthPhysical",map?cluster::millimetres(110):multiple?157u:129u);      // as many to the millimetre as without the tile
    w.set(d,"heightPhysical",map?cluster::millimetres(83):148u);
    w.set(d,"features",10u); w.set(d,"primaryInputDevice",1u);
    w.set(d,"cornerMasks",w.truth(false)); Node *adjacent=w.set(d,"adjacentViewAreas",w.array());
    if(multiple) w.add(adjacent,w.number(1));
    w.set(d,"uiAppearanceMode",dark); w.set(d,"uiAppearanceSetting",0u); w.set(d,"mapAppearanceMode",dark); w.set(d,"mapAppearanceSetting",0u);
    // On the driver display the gauges leave 464 x 380 of the surface free, from line 34 (dim.h). The directions
    // begin 8 lines lower, or they would touch the upper edge of the map.
    Node *areas=w.set(d,"viewAreas",w.array());
    for(unsigned i=0;i<(multiple ? 2u : 1u);i++) {
        const unsigned h=i ? (unsigned)shared::TileHeight : high,across=multiple && !i ? (unsigned)Width : wide;
        Node *v=w.add(areas,area(0,0,across,h));
        Node *safe=w.set(v,"safeArea",map ? area(cluster::of(88),cluster::top(),cluster::of(464),cluster::high()) : area(0,0,across,h));
        // With true the phone rounds the corners no longer, and not on the whole screen afterwards either (its own log, logi68)
        w.set(safe,"drawUIOutsideSafeArea",w.truth(false));
        w.set(v,"viewAreaTransitionControl",w.truth(multiple)); w.set(v,"viewAreaSupportsFocusTransfer",w.truth(false));
    }
    w.set(d,"initialViewArea",0u);
    if(map) w.set(d,"initialURL",cluster::first());
}
#define FINGER(Across) 0x05,0x0d,0x09,0x22,0xa1,0x02,0x09,0x38,0x75,0x08,0x95,0x01,0x81,0x02,0x15,0x00,0x25,0x01,0x09,0x33,0x75,0x01,0x95,0x01,0x81,0x02,0x95,0x07,0x81,0x03, \
    0x05,0x01,0x26,(Across)&255,(Across)>>8,0x09,0x30,0x75,0x10,0x95,0x01,0x81,0x02,0x26,Height&255,Height>>8,0x09,0x31,0x81,0x02,0xc0
static const u8 Touch[]={0x05,0x0d,0x09,0x04,0xa1,0x01,FINGER(Width),FINGER(Width),0xc0};
static const u8 WideTouch[]={0x05,0x0d,0x09,0x04,0xa1,0x01,FINGER(shared::Canvas),FINGER(shared::Canvas),0xc0};
#undef FINGER
static const u8 Media[]={0x05,0x0c,0x09,0x01,0xa1,0x01,0x15,0x00,0x25,0x06,0x05,0x0c,0x0a,0x00,0x00,0x0a,0xb0,0x00,0x0a,0xb1,0x00,0x0a,0xcd,0x00,0x0a,0xb5,0x00,0x0a,0xb6,0x00,0x0a,0x9e,
    0x02,0x75,0x08,0x95,0x01,0x81,0x00,0xc0};
static void device(Node *to,const char *id,const char *name,const u8 *d,unsigned n) {
    Node *h=w.add(to,w.dict());
    w.set(h,"hidProductID",1u); w.set(h,"hidVendorID",2u); w.set(h,"hidCountryCode",0u); w.set(h,"uuid",id); w.set(h,"name",name);
    w.set(h,"displayUUID",MainId); w.set(h,"hidDescriptor",w.data(d,n));
}
static char macText[18];
static void makeMac() { const char *h="0123456789ABCDEF"; for(int i=0;i<6;i++) { macText[3*i]=h[pairing::me.mac[i]>>4]; macText[3*i+1]=h[pairing::me.mac[i]&15]; macText[3*i+2]=i<5?':':0; } }
static const char Name[]="SensusCarPlay",Version[]="950.7.1";
static const Big Features=0x6144540380ull;
static unsigned info() {
    if(!status->now) cluster::read();                      // in the middle of a session: below, cluster::live
    w.clear();
    Node *r=w.dict();
    w.set(r,"sourceVersion",Version); w.set(r,"features",w.number(Features)); w.set(r,"statusFlags",4u);
    w.set(r,"model",Name); w.set(r,"manufacturer",Name); w.set(r,"deviceID",macText);
    w.add(w.set(r,"bluetoothIDs",w.array()),w.text(macText));
    const bool dark=shared::theme()==shared::Dark;
    w.set(r,"name",Name); w.set(r,"nightMode",w.truth(dark)); w.set(r,"rightHandDrive",w.truth(cluster::now[cluster::Wheel]!=0));
    w.set(r,"keepAliveLowPower",w.truth(true)); w.set(r,"keepAliveSendStatsAsBody",w.truth(false));
    Node *m=w.set(r,"modes",w.dict());
    Node *a=w.set(m,"resources",w.array());
    w.add(a,resource(1)); w.add(a,resource(2));
    a=w.set(m,"initialPermanentEntity",w.array());
    Node *e=w.add(a,w.dict());
    w.set(e,"permanentEntity",2u); w.set(e,"resourceID",1u); w.set(e,"takeConstraint",100u); w.set(e,"borrowConstraint",100u);
    e=w.add(a,w.dict());
    w.set(e,"permanentEntity",1u); w.set(e,"resourceID",2u);
    a=w.set(m,"appStates",w.array());
    state(a,2); state(a,1); state(a,3);
    a=w.set(r,"audioLatencies",w.array());
    const char *names[]={0,"default","media","telephony","speechRecognition","alert"};
    for(const char *n:names) latency(a,100,n);
    latency(a,101,0); latency(a,101,"default");
    // Plain samples only: nothing here unpacks AAC or Opus. A call at 8, 16 or 24 kHz, as the radio's own CarPlay offers it: the voices' output takes no other.
    // Music and directions (101) at 44.1 kHz only: of several formats the phone takes the lowest, and directions came at 8 kHz, like a telephone call.
    // The radio's own CarPlay offers nothing below 44.1 kHz for them either.
    a=w.set(r,"audioFormats",w.array());
    const unsigned pcm=0xffc,mono=0x554,best=0x800;
    format(a,100,"compatibility",pcm,mono); format(a,101,"compatibility",best,0); format(a,100,"default",pcm,mono); format(a,100,"alert",pcm,0);
    format(a,100,"media",best,0); format(a,100,"telephony",0x54,0x54); format(a,100,"speechRecognition",mono,mono); format(a,101,"default",best,0);
    a=w.set(r,"extendedFeatures",w.array());
    w.add(a,w.text("vocoderInfo")); w.add(a,w.text("enhancedRequestCarUI"));
    a=w.set(r,"displays",w.array());
    display(a,false,dark); display(a,true,dark);
    a=w.set(r,"hidDevices",w.array());
    device(a,"2a2a2a2a","Touchscreen",offerTile ? WideTouch : Touch,sizeof Touch); device(a,"2a2a2a2c","Media",Media,sizeof Media);
    // The SensusCarPlay icon sends requestUI without a URL.
    w.set(r,"oemIconVisible",w.truth(true)); w.set(r,"oemIconLabel",Name);
    a=w.add(w.set(r,"oemIcons",w.array()),w.dict());
    w.set(a,"imageData",w.data(CarIcon,sizeof CarIcon)); w.set(a,"widthPixels",120u); w.set(a,"heightPixels",120u); w.set(a,"prerendered",w.truth(true));
    return w.finish(r,message,sizeof message);
}
// ---- the lines
static volatile unsigned letGo;                           // the phone has said disableBluetooth
static volatile unsigned carWanted;                       // the dock or a car URL asks for Home
struct Request { const char *method,*path; unsigned methodSize,pathSize,cseq,cseqSize,type; const char *cseqText; const u8 *body; unsigned size; };
static bool begins(const char *s,unsigned n,const char *with) { const unsigned k=plist::length(with); return n>=k && !memcmp(s,with,k); }
static bool ends(const char *s,unsigned n,const char *with) { const unsigned k=plist::length(with); return n>=k && !memcmp(s+n-k,with,k); }
static bool sameWord(const char *s,unsigned n,const char *with) {
    if(n!=plist::length(with)) return false;
    for(unsigned i=0;i<n;i++) if((s[i]>='A' && s[i]<='Z' ? s[i]|32 : s[i])!=with[i]) return false;
    return true;
}
// 1: a whole message, taken bytes long; 0: more is to come; -1: this cannot be
static int parse(const u8 *b,unsigned n,Request &r,unsigned &taken) {
    unsigned end=0;
    while(end+4<=n && memcmp(b+end,"\r\n\r\n",4)) end++;
    if(end+4>n) return n>16384 ? -1 : 0;
    memset(&r,0,sizeof r);
    const char *s=(const char*)b;
    unsigned at=0,size=0;
    r.method=s; while(at<end && s[at]!=' ' && s[at]!='\r') at++;
    r.methodSize=at; while(at<end && s[at]==' ') at++;
    r.path=s+at; while(at<end && s[at]!=' ' && s[at]!='\r') at++;
    r.pathSize=(unsigned)(s+at-r.path);
    while(at<end) {
        while(at<end && s[at]!='\n') at++;
        at++;
        if(at>=end) break;
        const unsigned k=at;
        while(at<end && s[at]!=':' && s[at]!='\r') at++;
        if(at>=end || s[at]!=':') continue;
        const unsigned nameSize=at-k;
        at++; while(at<end && s[at]==' ') at++;
        const unsigned v=at;
        while(at<end && s[at]!='\r') at++;
        if(sameWord(s+k,nameSize,"content-length")) { for(unsigned i=v;i<at && s[i]>='0' && s[i]<='9';i++) { size=size*10+(unsigned)(s[i]-'0'); if(size>1u<<20) return -1; } }
        else if(sameWord(s+k,nameSize,"cseq")) { r.cseqText=s+v; r.cseqSize=at-v<16?at-v:16; }
        else if(sameWord(s+k,nameSize,"x-apple-at")) r.type=1;
    }
    if(n-end-4<size) return 0;
    r.body=b+end+4; r.size=size; taken=end+4+size;
    return 1;
}
struct Text {
    char b[400]; unsigned n;
    void add(const char *s,unsigned k) { for(unsigned i=0;i<k && n<sizeof b;i++) b[n++]=s[i]; }
    void add(const char *s) { add(s,plist::length(s)); }
    void add(unsigned v) { char d[10]; unsigned k=0; do d[k++]=(char)('0'+v%10); while(v/=10); while(k) add(d+--k,1); }
};
static u8 packet[sizeof message+400];
static bool send(S to,pairing::Cipher &c,const Text &head,const u8 *body,unsigned n) {
    memcpy(packet,head.b,head.n); memcpy(packet+head.n,body,n);
    return c.on ? c.send(to,packet,head.n+n) : sock::putAll(to,packet,head.n+n);
}
static bool answer(S to,pairing::Cipher &c,const Request &r,unsigned code,const char *type,const u8 *body,unsigned n) {
    static Text t; t.n=0;
    t.add("RTSP/1.0 "); t.add(code); t.add(code==200?" OK":code==400?" Bad Request":code==470?" Connection Authorization Required":" Internal Server Error"); t.add("\r\n");
    if(type) { t.add("Content-Type: "); t.add(type); t.add("\r\n"); }
    if(r.cseqText) { t.add("CSeq: "); t.add(r.cseqText,r.cseqSize); t.add("\r\n"); }
    t.add("Content-Length: "); t.add(n); t.add("\r\n\r\n");
    return send(to,c,t,body,n);
}
static struct { S line; pairing::Cipher c; u8 box[32768],plain[65536]; unsigned n,pn,cseq,theme; u8 shared[32]; bool wanted,stuck; } events;     // stuck: the phone does not read any more
static void endEvents() { sock::close(events.line); events.line=None; events.n=events.pn=0; events.c.on=false; events.wanted=events.stuck=false; }
// On the events socket an iPhone may omit CSeq. Count every POST, including
// HID and key frames. Keep timed-out slots for late replies. If the queue fills,
// trust only explicit numbers until the next connection.
static struct {
    enum { Capacity=256 };
    unsigned ids[Capacity],n;
    bool lost;
    void clear() { n=0; lost=false; }
    void sent(unsigned id) {
        if(lost) return;
        if(n==Capacity) { lost=true; n=0; ihu_log(L"[view] event queue full, need CSeq"); return; }
        ids[n++]=id;
    }
    unsigned take(bool numbered,unsigned id) {
        if(lost) return numbered ? id : 0;
        unsigned i=0;
        if(numbered) while(i<n && ids[i]!=id) ++i;
        if(i==n) return 0;
        id=ids[i];
        --n; memmove(ids+i,ids+i+1,(n-i)*sizeof *ids);
        return id;
    }
} replies;
// The phone's second way for what it says to accessories (guide.h): packages with a head of 32 bytes on a stream of its own. What we say are commands
static struct { S line; pairing::Cipher c; u8 box[32768],plain[65536]; unsigned n,pn; bool offered,wanted; } route;
static void endRoute() { sock::close(route.line); route.line=None; route.n=route.pn=0; route.c.on=route.wanted=false; }
static void onRoute() {
    const int got=sock::receive(route.line,route.box+route.n,sizeof route.box-route.n);
    if(got<=0) { ihu_log(L"[guide] the stream is closed by the phone"); endRoute(); return; }
    route.n+=(unsigned)got; heard=GetTickCount();
    if(!route.c.open(route.box,route.n,route.plain,route.pn,sizeof route.plain)) { ihu_log(L"[guide] the stream cannot be opened"); endRoute(); return; }
    auto four=[](const u8 *p) { return (unsigned)p[0]<<24|p[1]<<16|p[2]<<8|p[3]; };
    while(route.pn>=32) {
        const u8 *p=route.plain; const unsigned size=four(p);
        if(size<32 || size>sizeof route.plain) { ihu_log(L"[guide] a package of %u bytes",size); endRoute(); return; }
        if(route.pn<size) break;
        if(four(p+4)==0x73796e63) {                       // "sync" wants an answer, "rply", with its number
            u8 a[32]={0,0,0,32,'r','p','l','y'}; memcpy(a+20,p+20,8);
            if(!route.c.send(route.line,a,sizeof a)) { endRoute(); return; }
        }
        if(four(p+16)==0x636f6d6d) guide::feed(p+32,size-32);              // "comm"
        memmove(route.plain,route.plain+size,route.pn-size); route.pn-=size;
    }
}
static bool postEvent(Node *r) {
    if(events.line==None || events.stuck) return false;
    static Text t; t.n=0;
    const unsigned n=w.finish(r,message,sizeof message);
    t.add("POST /command RTSP/1.0\r\nContent-Type: "); t.add(ListType); t.add("\r\nContent-Length: "); t.add(n); t.add("\r\nCSeq: "); t.add(++events.cseq); t.add("\r\n\r\n");
    if(!n) return false;
    if(!send(events.line,events.c,t,message,n)) { events.stuck=sock::slow; return false; }
    if(offerTile) replies.sent(events.cseq);
    return true;
}
static bool command(const char *type,Node *params) {
    Node *r=w.dict();
    w.set(r,"type",type); w.set(r,"params",params);
    return postEvent(r);
}
// LIVI uses setNightMode for the main map. The driver display has separate UI and map commands.
static bool appearance(const char *type,const char *id,bool dark) {
    w.clear();
    Node *p=w.dict();
    w.set(p,"uuid",id); w.set(p,"appearanceMode",dark ? 1u : 0u); w.set(p,"appearanceSetting",0u);
    return command(type,p);
}
static void updateTheme() {
    const unsigned mode=shared::theme();
    if(!mode || mode==events.theme || events.stuck) return;
    events.theme=mode;                                    // one attempt per change on this connection
    const bool dark=mode==shared::Dark;
    w.clear();
    Node *p=w.dict();
    w.set(p,"nightMode",w.truth(dark));
    if(!command("setNightMode",p)) { ihu_log(L"[theme] setNightMode send failed"); return; }
    if(!appearance("uiAppearanceUpdate",MainId,dark)) { ihu_log(L"[theme] centre UI send failed"); return; }
    if(!appearance("uiAppearanceUpdate",MapId,dark)) { ihu_log(L"[theme] driver UI send failed"); return; }
    if(!appearance("mapAppearanceUpdate",MapId,dark)) { ihu_log(L"[theme] driver map send failed"); return; }
    ihu_log(L"[theme] %s on both displays, CSeq %u to %u",dark ? L"dark" : L"light",events.cseq-3,events.cseq);
}
static bool wholePicture(const char *id) { w.clear(); Node *p=w.dict(); w.set(p,"uuid",id); return command("forceKeyFrame",p); }
static bool hid(const char *id,const u8 *report,unsigned size) {
    w.clear();
    Node *r=w.dict();
    w.set(r,"type","hidSendReport"); w.set(r,"uuid",id); w.set(r,"hidReport",w.data(report,size));
    return postEvent(r);
}
// The fingers, as the two devices in info() describe them: six bytes each, index then tip then x and y.
// One event carries one finger (shared.h): x | y<<10 | down<<20 | id<<23. Both are held, so the phone
// always hears the whole screen, which lets it zoom and turn the map with two of them.
static struct { unsigned x,y; bool down; } contact[2];
static bool twoLogged;
static bool finger(unsigned v) {
    const unsigned id=v>>23&1;
    contact[id].x=v&1023; contact[id].y=v>>10&1023; contact[id].down=(v>>20&1)!=0;
    if(contact[1].down && !twoLogged) { twoLogged=true; ihu_log(L"[events] two fingers go to the phone"); }
    const u8 report[12]={0,(u8)(contact[0].down?1:0),(u8)contact[0].x,(u8)(contact[0].x>>8),(u8)contact[0].y,(u8)(contact[0].y>>8),
        1,(u8)(contact[1].down?1:0),(u8)contact[1].x,(u8)(contact[1].x>>8),(u8)contact[1].y,(u8)(contact[1].y>>8)};
    return hid("2a2a2a2a",report,sizeof report);
}
// Whose the sound is, told in the words of the radio's own CarPlay. When another source gets the car's sound, it is
// borrowed at first: given back soon, the phone goes on by itself. After a while it is taken for good, and then only
// the driver starts the phone again. The numbers: how much it matters, and who may take, borrow and end it (0 nobody
// is told, 100 anybody, 500 only the driver).
enum : unsigned { Take=1, Untake=2, Borrow=3, Unborrow=4 };
static bool change(unsigned type) {
    w.clear();
    Node *p=w.dict(),*o=w.add(w.set(p,"resources",w.array()),w.dict());
    w.set(o,"resourceID",2u); w.set(o,"transferType",type);
    if(type==Take) { w.set(o,"transferPriority",500u); w.set(o,"takeConstraint",500u); w.set(o,"borrowConstraint",100u); }
    if(type==Borrow) { w.set(o,"transferPriority",500u); w.set(o,"unborrowConstraint",500u); }
    return command("changeModes",p);
}
static enum { Theirs, Borrowed, Taken } sound_;           // the phone's, or ours for a while, or ours
static unsigned takenSeen,returnedSeen,fingersDone,keysDone,borrowedAt,patience=30000;
static void owner_() {
    const unsigned t=GetTickCount(),taken=__atomic_load_n(&shared::area->taken,__ATOMIC_ACQUIRE),returned=__atomic_load_n(&shared::area->returned,__ATOMIC_ACQUIRE);
    if(taken!=takenSeen) {
        takenSeen=taken;
        if(sound_==Theirs) { borrowedAt=t; ihu_log(L"[events] the sound is borrowed from the phone: %u",change(Borrow)); sound_=Borrowed; }
    }
    if(returned!=returnedSeen) {
        returnedSeen=returned;
        if(sound_==Borrowed) { ihu_log(L"[events] the phone gets its sound back: %u",change(Unborrow)); sound_=Theirs; }
    }
    if(sound_==Borrowed && t-borrowedAt>patience) { ihu_log(L"[events] the sound is taken from the phone: %u",change(Take)); sound_=Taken; }
}
// The phone plays music again: then it has the sound.
static volatile unsigned played;                         // how often music has begun (route.h)
static void music() { ++played; if(sound_!=Theirs) { ihu_log(L"[events] the phone has taken its sound itself"); sound_=Theirs; } }
// A button of the car, as the second device in info() describes it: its number, then none. After another source had
// the car's sound, the phone gets it back first, and then a play that is not a pause.
static void buttons() {
    const unsigned to=__atomic_load_n(&shared::area->keys,__ATOMIC_ACQUIRE);
    if(to-keysDone>8) keysDone=to-8;
    while(keysDone!=to) {
        u8 k=(u8)shared::area->key[keysDone++%8]; const u8 none=0;
        if(sound_!=Theirs) {
            const unsigned type=sound_==Borrowed ? Unborrow : Untake;
            sound_=Theirs;
            ihu_log(L"[events] a button: the phone gets its sound back, way %u: %u",type,change(type));
            if(k==3) k=1;
        }
        const bool down=hid("2a2a2a2c",&k,1),up=hid("2a2a2a2c",&none,1);
        ihu_log(L"[events] button %u for the phone: %u %u",k,down,up);
    }
}
// The voice button, as the radio's own CarPlay sends it: Siri listens from the first to the second
static unsigned talksDone;
static void talks() {
    const unsigned to=__atomic_load_n(&shared::talks,__ATOMIC_ACQUIRE);
    if(to-talksDone>8) talksDone=to-8;
    while(talksDone!=to) {
        const unsigned v=shared::talk[talksDone++%8];
        w.clear(); Node *p=w.dict(); w.set(p,"siriAction",v);
        ihu_log(L"[events] Siri, %s: %u",v==2 ? L"the button is held" : L"let go",(unsigned)command("requestSiri",p));
    }
}
static void fingers() {
    const unsigned to=__atomic_load_n(&shared::area->fingers,__ATOMIC_ACQUIRE);
    if(to-fingersDone>64) fingersDone=to-64;
    while(fingersDone!=to) {
        const unsigned v=shared::area->finger[fingersDone++%64];
        // Of a row of moves of the same finger only the last one counts.
        if(fingersDone!=to && (v>>20&3)==3) { const unsigned next=shared::area->finger[fingersDone%64]; if((next>>20&3)==3 && (next>>23&1)==(v>>23&1)) continue; }
        finger(v);
    }
}
static unsigned mapAsked,mapTries,mapChosen,mapClosed,keyAt[2];
static void askMap() {
    w.clear();
    Node *p=w.dict();
    w.set(p,"uuid",MapId); w.set(p,"url",cluster::url());
    const bool shown=command("showUI",p);
    const bool key=wholePicture(MapId);
    ihu_log(L"[events] asked for the driver display: %u %u",shown,key);
    mapAsked=GetTickCount(); ++mapTries;
}
static void closeMap() {
    w.clear(); Node *p=w.dict(); w.set(p,"uuid",MapId);
    ihu_log(L"[map] the window on the driver display is closed for another: %u",command("stopUI",p));
    mapClosed=GetTickCount()|1;
}
// One step. The phone hands it to the app that draws the map, and does not say what became of it
static bool zoomMap(bool out) { w.clear(); Node *p=w.dict(); w.set(p,"uuid",MapId); w.set(p,"zoomDirection",out ? 1u : 0u); return command("changeMapZoomLevel",p); }
// A dock press gives us the destination before the radio starts moving.
// For a swipe we still wait for the final layout.
static struct {
    unsigned pending,seq,sent,geometry,early,started;
    void reset(unsigned place=shared::Hidden) {
        pending=early=0;
        if(!place) shared::configuration(0);
        __atomic_store_n(&shared::area->viewRequest,0u,__ATOMIC_RELEASE);
        __atomic_store_n(&shared::area->confirmed,place,__ATOMIC_RELEASE);
    }
    void request(const plist::Reader &p,Ref params) {
        Big index;
        auto &a=*shared::area;
        if(!status->now || pending || !a.confirmed || __atomic_load_n(&a.place,__ATOMIC_ACQUIRE)!=a.confirmed ||
           !p.is(p.get(params,"uuid"),MainId) || !p.number(p.get(params,"viewAreaIndex"),index)) return;
        if(index==0 && a.confirmed==shared::Tile) __atomic_store_n(&a.viewRequest,shared::Expand,__ATOMIC_RELEASE);
        else if(index==1 && a.confirmed==shared::Whole) carWanted=1;
        else return;
        if(events.line!=None && screen[0].wanted && screen[0].line!=None && screen[0].count) {
            early=(unsigned)index+1; started=GetTickCount();
        }
    }
    void ask(unsigned place,unsigned now) {
        // A gesture begun on the old surface cannot continue on the new one.
        for(unsigned i=0;i<2;i++) if(contact[i].down) finger((i<<23)|contact[i].x|(contact[i].y<<10));
        w.clear();
        Node *p=w.dict();
        w.set(p,"uuid",MainId); w.set(p,"viewAreaIndex",place-1);
        w.set(p,"animationDurationMillis",10u);
        w.add(w.set(p,"adjacentViewAreas",w.array()),w.number(2-place));
        if(!command("updateViewArea",p)) { ihu_log(L"[view] send failed"); reset(shared::Unknown); return; }
        pending=place; seq=events.cseq; sent=now; geometry=0;
        ihu_log(L"[view] asked for area %u CSeq %u queue %u",place-1,seq,replies.n);
    }
    void accept() {
        // A fast reply must not clear the dock request before the window sees it.
        if(early) {
            __atomic_store_n(&shared::area->confirmed,pending,__ATOMIC_RELEASE);
            pending=0;
            return;
        }
        // A recovery request ends dynamic resizing even when successful.
        reset(shared::area->confirmed==shared::Unknown ? shared::Hidden : pending);
    }
    void step() {
        if(events.line==None || !status->now) return;
        const unsigned now=GetTickCount();
        const unsigned confirmed=shared::area->confirmed;
        const unsigned place=__atomic_load_n(&shared::area->place,__ATOMIC_ACQUIRE);
        if(early && place==early) early=0;
        if(early && now-started>=1500) {
            // The move was cancelled or lost. Return to the actual area.
            ihu_log(L"[view] radio did not reach area %u",early-1);
            early=0;
            // The app icon may have requested Settings in the meantime.
            unsigned request=shared::Expand;
            __atomic_compare_exchange_n(&shared::area->viewRequest,&request,0u,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
        }
        if(pending) {
            if(now-sent<2500) return;
            if(geometry==pending) {
                ihu_log(L"[view] CSeq %u no reply, area %u confirmed by VideoConfig",seq,pending-1);
                accept(); return;
            }
            const bool restore=confirmed!=shared::Unknown;
            ihu_log(L"[view] CSeq %u timeout after %u ms, %s",seq,now-sent,restore?L"requesting area 0":L"full video only, touch paused");
            reset(shared::Unknown);
            if(restore && screen[0].wanted && screen[0].line!=None && screen[0].count) ask(shared::Whole,now);
            return;
        }
        if(!confirmed || confirmed==shared::Unknown) return;
        const unsigned target=early ? early : place;
        if(!target || target>shared::Tile || target==confirmed) return;
        if(!screen[0].wanted || screen[0].line==None || !screen[0].count) return;
        ask(target,now);
    }
    void reply(const Request &r) {
        if(!offerTile) return;
        unsigned id=0;
        for(unsigned i=0;i<r.cseqSize;i++) {
            const unsigned digit=r.cseqText[i]-'0';
            if(digit>9 || id>(0xffffffffu-digit)/10) { id=0; break; }
            id=id*10+digit;
        }
        const unsigned next=replies.n ? replies.ids[0] : 0;
        const unsigned matched=replies.take(r.cseqText!=0,id);
        if(!pending) return;
        unsigned code=0;
        if(r.pathSize==3) for(unsigned i=0;i<3;i++) {
            const unsigned digit=r.path[i]-'0';
            if(digit>9) { code=0; break; }
            code=code*10+digit;
        }
        ihu_log(L"[view] reply status %u CSeq %s value %u expected %u head %u matched %u via %s after %u ms",
                code,!r.cseqText?L"absent":id?L"present":L"invalid",id,seq,next,matched,
                !matched?L"none":r.cseqText?L"CSeq":L"FIFO",GetTickCount()-sent);
        if(matched!=seq) return;
        ihu_log(L"[view] area %u accepted: %u",pending-1,code==200);
        if(code==200) accept();
        // A refusal before the move leaves the usual layout notification
        // in charge. If the radio has already moved, do not send it twice.
        else if(early && __atomic_load_n(&shared::area->place,__ATOMIC_ACQUIRE)!=early) early=pending=0;
        else reset(pending==shared::Tile ? shared::Hidden : shared::Unknown);
    }
} resize;
// VideoConfig contains little-endian pairs of floats. The coded picture can
// stay 912 x 856 even while the active rectangle changes. Never infer it from SPS.
static void viewConfig(const u8 *header) {
    if(!offerTile) return;
    struct Rect { float width,height,x,y,w,h; } r;
    memcpy(&r,header+16,8); memcpy((u8*)&r+8,header+32,16);
    const bool valid=r.width>0 && r.width<=4096 && r.height>0 && r.height<=4096 &&
        r.x>=0 && r.y>=0 && r.w>0 && r.h>0 && r.x+r.w<=r.width && r.y+r.h<=r.height;
    static Rect last;
    if(!valid) {
        if(resize.pending) ihu_log(L"[view] VideoConfig invalid rectangle for CSeq %u",resize.seq);
        resize.geometry=0; shared::configuration(0); return;
    }
    if(!screen[0].count || memcmp(&last,&r,sizeof r) || resize.pending) {
        ihu_log(L"[view] VideoConfig canvas %u x %u origin %u,%u area %u x %u pending CSeq %u",
            (unsigned)r.width,(unsigned)r.height,(unsigned)r.x,(unsigned)r.y,(unsigned)r.w,(unsigned)r.h,resize.pending?resize.seq:0);
        last=r;
    }
    resize.geometry=0;
    shared::area->across=(unsigned)r.w;
    if(r.x==0 && r.y==0 && r.width==shared::Canvas) {
        if(r.w==shared::Canvas && r.h>shared::TileHeight-2.f && r.h<shared::TileHeight+2.f) resize.geometry=shared::Tile;      // a line more or less: the phone made 481 of 480 (logi64)
        if(r.w==shared::MainWidth && r.h==shared::MainHeight) resize.geometry=shared::Whole;
    }
    shared::configuration(resize.geometry);
    if(!resize.pending && shared::area->confirmed==shared::Unknown && resize.geometry==shared::Whole) {
        ihu_log(L"[view] full area restored by VideoConfig");
        resize.reset();
    }
}
static void onEvents() {
    const int got=sock::receive(events.line,events.box+events.n,sizeof events.box-events.n);
    if(got<=0) { ihu_log(L"[events] closed by the phone"); endEvents(); return; }
    events.n+=(unsigned)got; heard=GetTickCount();
    if(!events.c.open(events.box,events.n,events.plain,events.pn,sizeof events.plain)) { ihu_log(L"[events] cannot be opened"); endEvents(); return; }
    Request r; unsigned taken; int e;
    while((e=parse(events.plain,events.pn,r,taken))==1) {
        if(begins(r.method,r.methodSize,"RTSP/") || begins(r.method,r.methodSize,"HTTP/")) { resize.reply(r); if(!begins(r.path,r.pathSize,"200")) ihu_log(L"[events] the phone refuses a command: %u%u%u",r.pathSize>2?r.path[0]-'0':0,r.pathSize>2?r.path[1]-'0':0,r.pathSize>2?r.path[2]-'0':0); }
        else if(!answer(events.line,events.c,r,200,0,0,0)) events.stuck=sock::slow;
        memmove(events.plain,events.plain+taken,events.pn-taken); events.pn-=taken;
    }
    if(e<0) endEvents();
}
static void wide(wchar_t *to,const char *s,unsigned n) { unsigned i=0; for(;i<n && i<39;i++) to[i]=s[i]>32 && s[i]<127 ? (wchar_t)s[i] : L'?'; to[i]=0; }
struct Sounds {
    unsigned type,rate,first,at,seq,micSeq,micStamp,count,lost,peak,last,unsent; bool going; u8 key[32],micKey[32]; unsigned long long micCount; Address mic; Big id;
    shared::Sound *to;
    void end() { if(type) ihu_log(L"[sound] stream %u: %u packets, %u lost, the loudest %u, the last one %u ms ago, %u from the microphone, %u not sent",type,count,lost,peak,count ? GetTickCount()-last : 0,(unsigned)micCount,unsent); if(type && to) __atomic_store_n(&to->on,0u,__ATOMIC_RELEASE); if(this==list && shared::area) shared::area->micRate=0; type=0; }
    static Sounds list[2];
    // RTP: 12 bytes of head, the samples, 16 bytes of proof, 8 of counter
    void packet(u8 *b,unsigned n) {
        if(!type || n<12+24+2) return;
        const unsigned k=n-36;
        if(!cr_open(key,b+n-8,b+4,8,b+12,k,b+12+k)) { if(!status->broken++) ihu_log(L"[sound] a packet cannot be opened"); return; }
        const unsigned now=(unsigned)b[2]<<8|b[3],stamp=(unsigned)b[4]<<24|b[5]<<16|b[6]<<8|b[7],size=k/2;
        if(!going) { going=true; first=stamp; at=GetTickCount(); seq=now; ihu_log(L"[sound] the first packet: %u samples",size); }
        const unsigned gap=(now-seq)&0xffff;
        if(gap>=0x8000) return;                           // late
        seq=now+1;
        ++status->sounded; ++count; lost+=gap; last=GetTickCount();
        unsigned in=to->in;
        const unsigned room=shared::Sound::Size-(in-__atomic_load_n(&to->out,__ATOMIC_ACQUIRE)),lost=gap<16 ? gap*size : 0;
        if(size+lost>room) return;
        for(unsigned i=0;i<lost;i++) to->data[in++%shared::Sound::Size]=0;
        for(unsigned i=0;i<size;i++) { const short v=(short)(b[12+2*i]<<8|b[13+2*i]); const unsigned a=v<0 ? -v : v; if(a>peak) peak=a; to->data[in++%shared::Sound::Size]=v; }
        __atomic_store_n(&to->in,in,__ATOMIC_RELEASE);
    }
    void speak(S from) {
        auto &a=*shared::area;
        if(!type || !a.micRate) return;
        // 20 ms, or 10 when that would not fit one frame of the cable's network: at 44.1 kHz the
        // packets were cut in two, and the phone heard nothing.
        const unsigned size=a.micRate>32000 ? a.micRate/100 : a.micRate/50;
        while(__atomic_load_n(&a.micIn,__ATOMIC_ACQUIRE)-a.micOut>=size) {
            static u8 b[12+1920+24];
            memset(b,0,12);
            b[0]=0x80; b[1]=(u8)type; b[2]=(u8)(micSeq>>8); b[3]=(u8)micSeq; b[4]=(u8)(micStamp>>24); b[5]=(u8)(micStamp>>16); b[6]=(u8)(micStamp>>8); b[7]=(u8)micStamp;
            for(unsigned i=0;i<size;i++) { const short v=a.mic[(a.micOut+i)%shared::Area::MicSize]; b[12+2*i]=(u8)(v>>8); b[13+2*i]=(u8)v; }
            const unsigned k=2*size;
            pairing::counter(b+12+k+16,micCount);
            cr_seal(micKey,b+12+k+16,b+4,8,b+12,k,b+12+k);
            if(sock::sendTo(from,b,12+k+24,mic)!=(int)(12+k+24) && !unsent++) ihu_log(L"[mic] a packet of %u bytes is not sent, error %d",12+k+24,sock::fault());
            ++micSeq; micStamp+=size; ++micCount; a.micOut+=size;
        }
    }
};
Sounds Sounds::list[2];
static Sounds (&sounds)[2]=Sounds::list;
struct Line {
    S line; Address from; pairing::Cipher c; pairing::Setup setup; pairing::Verify verify;
    u8 box[32768],plain[1<<17]; unsigned n,pn,heardAt; bool good;
    void end();
    bool session(const Request &r);
    bool handle(const Request &r);
    void read();
    bool list(const Request &r,Node *root) { const unsigned k=w.finish(root,message,sizeof message); return k ? answer(line,c,r,200,ListType,message,k) : answer(line,c,r,500,0,0,0); }
};
static Line lines[3];
static Line *owner;
static void endSession() {
    if(owner) ihu_log(L"[session] ends: main %u pictures, map %u",status->main,status->map);
    owner=0;
    resize.reset();
    status->now=0;
    screen[0].end(); screen[1].end(); endEvents(); endRoute(); route.offered=false; guide::end();
    for(Sounds &s:sounds) s.end();
    if(shared::area) __atomic_store_n(&shared::area->duck,0u,__ATOMIC_RELEASE);
    status->soundKind=0;
    clock_.phone=Address{}; mapAsked=mapTries=mapClosed=0; cluster::restart();
    contact[0]={}; contact[1]={}; twoLogged=false;        // a finger that was down when the phone went would be down for the next one
}
void Line::end() { if(owner==this) { endSession(); ++status->ended; } sock::close(line); line=None; n=pn=0; c.on=false; good=false; verify.open=setup.open=false; }
static void idText(const plist::Reader &p,Ref r,char out[24]) {
    Big v;
    if(!p.number(r,v)) { if(!p.text(r,out,24)) memcpy(out,"undefined",10); return; }
    // By hand: the radio has no 64-bit division of its own.
    char d[20]; unsigned k=0;
    do { unsigned rest=0; Big q=0; for(int i=63;i>=0;i--) { rest=rest<<1|((unsigned)(v>>i)&1); if(rest>=10) { rest-=10; q|=1ull<<i; } } d[k++]=(char)('0'+rest); v=q; } while(v);
    unsigned o=0;
    while(k) out[o++]=d[--k];
    out[o]=0;
}
bool Line::session(const Request &r) {
    static plist::Reader p;
    if(!p.open(r.body,r.size)) return answer(line,c,r,400,0,0,0);
    const Ref root=p.root(),streams=p.get(root,"streams");
    w.clear();
    Node *out=w.dict();
    if(streams.at) {
        Node *all=w.set(out,"streams",w.array());
        for(unsigned i=0;i<p.items(streams) && i<8;i++) {
            const Ref s=p.item(streams,i),connection=p.get(s,"streamConnectionID");
            const unsigned type=p.small(p.get(s,"type"));
            char id[24];
            idText(p,connection,id);
            ihu_log(L"[session] stream %u",type);
            if(type==110 || type==111) {
                const unsigned map=type-110;
                screen[map].begin(verify.shared,id);
                Node *o=w.add(all,w.dict());
                w.set(o,"type",type); w.set(o,"dataPort",port[Screen+map]);
            } else if(type==100 || type==101) {
                const unsigned f=p.small(p.get(s,"audioFormat")),k=type-100;
                Sounds &o=sounds[k];
                o.end();
                static const unsigned rates[]={8000,16000,24000,32000,44100};
                unsigned bit=0;
                for(unsigned i=0;i<10;i++) if(f>>(i+2)&1) bit=i+1;
                shared::Sound &to=shared::area->sound[k];
                char kind[24]={}; wchar_t wk[40];
                p.text(p.get(s,"audioType"),kind,sizeof kind);
                wide(wk,kind,plist::length(kind));
                const bool music=!memcmp(kind,"media",6),speech=!memcmp(kind,"tele",4) || !memcmp(kind,"spee",4);
                o.type=type; o.rate=bit ? rates[(bit-1)/2] : 44100; o.to=&to; o.going=false; o.id=0; o.count=o.lost=o.peak=o.unsent=0; o.micCount=0;
                p.number(connection,o.id);
                char salt[64]="DataStream-Salt"; unsigned at=15;
                for(const char *c=id;*c && at<63;) salt[at++]=*c++;
                salt[at]=0;
                pairing::derive(o.key,verify.shared,32,salt,"DataStream-Output-Encryption-Key");
                to.rate=o.rate; to.channels=bit && bit&1 ? 1 : 2; to.kind=music ? 1 : speech ? 2 : 3; to.call=!memcmp(kind,"tele",4);
                to.on=1; __atomic_store_n(&to.turn,to.turn+1,__ATOMIC_RELEASE);
                if(!k) status->soundKind=to.kind;
                if(!k && music) session::music();
                const unsigned mic=p.small(p.get(s,"dataPort"));
                ihu_log(L"[sound] stream %u, %s, format %x: %u Hz, %u channels, microphone %u",type,wk,f,o.rate,to.channels,!k && mic && !music);
                if(!k && mic && mic<65536 && !music) {
                    pairing::derive(o.micKey,verify.shared,32,salt,"DataStream-Input-Encryption-Key");
                    o.mic=from; sock::setPort(o.mic,mic); o.micSeq=o.micStamp=0; o.micCount=0;
                    shared::area->micOut=shared::area->micIn; shared::area->micRate=o.rate;
                }
                Node *n=w.add(all,w.dict());
                w.set(n,"type",type); w.set(n,"dataPort",port[Sound+2*k]); w.set(n,"controlPort",port[Sound+2*k+1]);
                w.set(n,"streamConnectionID",w.number(o.id));
            } else if(type==130 && route.offered && p.is(p.get(s,"clientTypeUUID"),"E9459FD0-BCAD-4C45-820F-1E72447EF2F2")) {
                char seed[24],salt[64]="DataStream-Salt"; unsigned at=15;
                idText(p,p.get(s,"seed"),seed);
                for(const char *c=seed;*c && at<63;) salt[at++]=*c++;
                salt[at]=0;
                endRoute(); route.wanted=true;
                route.c.begin(verify.shared,salt,"DataStream-Output-Encryption-Key","DataStream-Input-Encryption-Key");
                Node *o=w.add(all,w.dict());
                w.set(o,"type",type); w.set(o,"streamID",1u); w.set(o,"dataPort",port[Route]);
            } else ihu_log(L"[session] stream %u is not known here",type);
        }
        return list(r,out);
    }
    endSession();
    cluster::read();                                      // on the cable the phone asks what we are only after this, and below it is settled whether it tells its route
    owner=this; ++status->session; heard=GetTickCount();
    const Ref offered=p.get(root,"features");
    bool second=false;
    for(unsigned i=0;i<p.items(offered) && i<40;i++) {
        char t[40]; wchar_t wt[40];
        if(!p.text(p.item(offered,i),t,sizeof t)) continue;
        wide(wt,t,plist::length(t));
        ihu_log(L"[session] the phone offers %s",wt);
        second|=p.is(p.item(offered,i),"altScreen");
        route.offered|=cluster::now[cluster::Eta]==cluster::Below && p.is(p.item(offered,i),"iAPChannel");
        if(offerTile && p.is(p.item(offered,i),"viewAreas")) resize.reset(shared::Whole);
    }
    status->offers=second?1:2;
    const unsigned time=p.small(p.get(root,"timingPort"));
    if(time && time<65536) { clock_.phone=from; sock::setPort(clock_.phone,time); clock_.set=false; askTime(); }
    memcpy(events.shared,verify.shared,32); events.wanted=true;
    w.set(out,"timingPort",port[Clock]); w.set(out,"eventPort",port[Events]);
    const bool alive=p.truth(p.get(root,"keepAliveLowPower"));
    if(alive) w.set(out,"keepAlivePort",port[Alive]);
    Node *f=w.set(out,"enabledFeatures",w.array());
    w.add(f,w.text("viewAreas")); w.add(f,w.text("altScreen"));
    if(route.offered) w.add(f,w.text("iAPChannel"));     // only if it is chosen: without it all is as it was
    ihu_log(L"[session] set up: clock %u, keep-alive %u, second screen %u",time!=0,alive,second);
    return list(r,out);
}
bool Line::handle(const Request &r) {
    static u8 out[4096];
    wchar_t method[40],path[40];
    const char *last=r.path; unsigned lastSize=r.pathSize;
    const bool feedback=ends(r.path,r.pathSize,"/feedback");
    // Only the last part of the way: the first may name an address.
    for(unsigned i=0;i<r.pathSize;i++) if(r.path[i]=='/') { last=r.path+i; lastSize=r.pathSize-i; }
    const bool own=begins(r.method,r.methodSize,"SETUP") || begins(r.method,r.methodSize,"RECORD") || begins(r.method,r.methodSize,"TEARDOWN");
    wide(method,r.method,r.methodSize); wide(path,own?"":last,own?0:lastSize);
    if(!feedback && !begins(r.method,r.methodSize,"OPTIONS")) ihu_log(L"[control] %s %s, %u bytes",method,path,r.size);
    const bool pairSetup=ends(r.path,r.pathSize,"/pair-setup"),pairVerify=ends(r.path,r.pathSize,"/pair-verify"),auth=ends(r.path,r.pathSize,"/auth-setup"),about=ends(r.path,r.pathSize,"/info");
    if(!c.on && !pairSetup && !pairVerify && !auth && !about && !begins(r.method,r.methodSize,"OPTIONS")) { ihu_log(L"[control] refused before pairing"); return answer(line,c,r,470,0,0,0); }
    if(begins(r.method,r.methodSize,"SETUP")) return session(r);
    if(begins(r.method,r.methodSize,"RECORD")) { status->live=status->now=1; return answer(line,c,r,200,0,0,0); }
    if(begins(r.method,r.methodSize,"TEARDOWN")) {
        static plist::Reader p;
        const bool read=p.open(r.body,r.size);
        const Ref streams=read ? p.get(p.root(),"streams") : Ref{0};
        for(unsigned i=0;i<p.items(streams) && i<8;i++) {
            const unsigned type=p.small(p.get(p.item(streams,i),"type"));
            ihu_log(L"[session] the phone ends stream %u",type);
            if(type==110 || type==111) screen[type-110].end();
            else if(type==100 || type==101) {
                sounds[type-100].end();
                if(type==100) status->soundKind=0;
                else __atomic_store_n(&shared::area->duck,0u,__ATOMIC_RELEASE);
            }
        }
        if(!streams.at && owner==this) { endSession(); ++status->ended; }
        return answer(line,c,r,200,0,0,0);
    }
    if(pairSetup) {
        bool done=false;
        const unsigned k=setup.handle(r.body,r.size,out,done);
        if(done) { status->paired=1; ihu_log(L"[pairing] a phone is paired"); }
        else if(k==6 && out[3]==7) { status->paired=2; ihu_log(L"[pairing] refused at step %u",out[2]); }
        return answer(line,c,r,200,"application/pairing+tlv8",out,k);
    }
    if(pairVerify) {
        bool done=false;
        const unsigned k=verify.handle(r.body,r.size,out,done);
        const bool sent=answer(line,c,r,200,"application/pairing+tlv8",out,k);
        if(done) { status->verified=1; ihu_log(L"[pairing] the phone is verified"); if(!c.on) c.begin(verify.shared,"Control-Salt","Control-Write-Encryption-Key","Control-Read-Encryption-Key"); }
        else if(k==6 && out[3]==7) { status->verified=2; ihu_log(L"[pairing] not verified, step %u",out[2]); }
        return sent;
    }
    if(auth) {
        for(unsigned i=0;i<150 && guide::signing==1;i++) Sleep(20);       // one question to the chip at a time
        if(r.type) ihu_log(L"[chip] the phone names a kind of proof");
        const unsigned began=GetTickCount(),k=pairing::prove(r.body,r.size,out,sizeof out);
        ihu_log(L"[chip] proof of %u bytes, %u ms",k,GetTickCount()-began);
        if(k) status->chip=(status->chip&0xffff)+1; else status->chip|=0x10000;
        return k ? answer(line,c,r,200,"application/octet-stream",out,k) : answer(line,c,r,500,0,0,0);
    }
    if(about) { const unsigned k=info(); ihu_log(L"[control] told about the car: %u bytes",k); return k ? answer(line,c,r,200,ListType,message,k) : answer(line,c,r,500,0,0,0); }
    if(feedback) {
        w.clear();
        Node *o=w.dict(),*all=w.set(o,"streams",w.array());
        bool any=false;
        for(const Sounds &s:sounds) if(s.type) {
            any=true;
            Node *e=w.add(all,w.dict());
            w.set(e,"type",s.type); w.set(e,"sampleRate",s.rate);
            if(!s.going) continue;
            // Which sample is heard now: ours are about 150 ms on their way to the loudspeaker.
            const unsigned t=GetTickCount(),went=t-s.at>150 ? t-s.at-150 : 0;
            w.set(e,"streamConnectionID",w.number(s.id)); w.set(e,"timestamp",w.number(session::now())); w.set(e,"timestampRawNs",w.number((Big)t*1000000u));
            w.set(e,"sampleTime",s.first+went/1000*s.rate+went%1000*s.rate/1000);
        }
        return any ? list(r,o) : answer(line,c,r,200,0,0,0);
    }
    if(ends(r.path,r.pathSize,"/command")) {
        static plist::Reader p;
        char t[40]={}; wchar_t wt[40];
        if(p.open(r.body,r.size)) p.text(p.get(p.root(),"type"),t,sizeof t);
        wide(wt,t,plist::length(t));
        ihu_log(L"[control] the phone says %s",wt);
        if(plist::length(t)==9 && !memcmp(t,"suggestUI",9)) {         // does it offer what plays for the driver display? Only counted
            const Ref all=p.get(p.get(p.root(),"params"),"urls"); unsigned maps=0,plays=0;
            for(unsigned i=0;i<p.items(all) && i<16;i++) { char u[12]={}; p.text(p.item(all,i),u,sizeof u); maps+=!memcmp(u,"maps:",5); plays+=!memcmp(u,"nowplaying:",11); }
            ihu_log(L"[control]   %u addresses, %u of maps, %u of what plays",p.items(all),maps,plays);
        }
        if(plist::length(t)==12 && !memcmp(t,"modesChanged",12)) {                  // whose is what now: 1 the phone's, 2 ours
            const Ref all=p.get(p.get(p.root(),"params"),"resources");
            for(unsigned i=0;i<p.items(all) && i<4;i++) { const Ref o=p.item(all,i); ihu_log(L"[control]   of the %s: %u, for good %u",p.small(p.get(o,"resourceID"))==2 ? L"sound" : L"screen",p.small(p.get(o,"entity")),p.small(p.get(o,"permanentEntity"))); }
        }
        // Said at the beginning and at the end of a voice, whose stream stays for two seconds more (voice.h)
        if(plist::length(t)==9 && !memcmp(t,"duckAudio",9)) {
            const Ref o=p.get(p.root(),"params"); const int ms=p.whole(p.get(o,"durationMs"),0),db=p.whole(p.get(o,"volume"),1);
            shared::area->duckMs=ms>0 && ms<10000 ? (unsigned)ms : 0; shared::area->duckTo=db>0 ? 1 : db<-144 ? -144 : db;
            __atomic_store_n(&shared::area->duck,(unsigned)GetTickCount()|1,__ATOMIC_RELEASE);
            ihu_log(L"[control]   by %d dB (1: not said) within %u ms",shared::area->duckTo,shared::area->duckMs);
        }
        if(plist::length(t)==11 && !memcmp(t,"unduckAudio",11))
            __atomic_store_n(&shared::area->duck,0u,__ATOMIC_RELEASE);
        if(owner==this && route.offered && p.is(p.get(p.root(),"type"),"iAPSendMessage")) { unsigned k=0; if(const u8 *b=p.data(p.get(p.get(p.root(),"params"),"data"),k)) guide::feed(b,k); }
        if(owner==this && p.is(p.get(p.root(),"type"),"requestViewArea")) resize.request(p,p.get(p.root(),"params"));
        if(owner==this && status->now && p.is(p.get(p.root(),"type"),"requestUI")) {
            const Ref address=p.get(p.get(p.root(),"params"),"url");
            if(!address.at || p.is(address,"")) {
                ihu_log(L"[control] SensusCarPlay icon: open settings");
                __atomic_store_n(&shared::area->viewRequest,shared::OpenSettings,__ATOMIC_RELEASE);
            } else {
                char url[16]={};
                if(p.text(address,url,sizeof url) && !begins(url,plist::length(url),"videoplayback")) carWanted=1;
            }
        }
        if(plist::length(t)==16 && !memcmp(t,"disableBluetooth",16)) {               // release.h
            letGo=1;
            char id[40]={}; p.text(p.get(p.get(p.root(),"params"),"deviceID"),id,sizeof id);
            ihu_log(L"[control]   for an address of %u characters, %s",plist::length(id),!memcmp(id,macText,sizeof macText) ? L"the one we gave" : L"another than we gave");
        }
    }
    return answer(line,c,r,200,0,0,0);
}
void Line::read() {
    if(sizeof box==n) { end(); return; }
    const int got=sock::receive(line,box+n,sizeof box-n);
    if(got<=0) { ihu_log(L"[control] closed by the phone"); end(); return; }
    n+=(unsigned)got; heard=heardAt=GetTickCount();
    bool ok=true;
    if(c.on) ok=c.open(box,n,plain,pn,sizeof plain);
    else if(pn+n>sizeof plain) ok=false;
    else { memcpy(plain+pn,box,n); pn+=n; n=0; }
    Request r; unsigned taken; int e=0;
    while(ok && (e=parse(plain,pn,r,taken))==1) {
        ok=handle(r);
        if(line==None) return;
        memmove(plain,plain+taken,pn-taken); pn-=taken;
    }
    if(!ok || e<0) { ihu_log(L"[control] line given up: %s",ok?L"not understood":L"cannot be opened or sent"); end(); }
}
static void begin(check::Status &s,bool tile=false) {
    offerTile=tile; shared::area->across=0;
    resize.reset();
    status=&s;
    for(Line &l:lines) l.line=None;
    for(unsigned i=Sound;i<Doors;i++) sock::room(door[i]);
    for(Stream &t:screen) t.line=None;
    events.line=None; route.line=None;
    guide::certificate=pairing::certificate; guide::sign=pairing::sign;
    guide::put=[](const u8 *b,unsigned n) { w.clear(); Node *o=w.dict(); w.set(o,"data",w.data(b,n)); return command("iAPSendMessage",o); };
    screen[0].pictures=&s.main; screen[0].w=&s.mainWidth; screen[0].h=&s.mainHeight;
    screen[1].pictures=&s.map; screen[1].w=&s.mapWidth; screen[1].h=&s.mapHeight; screen[1].map=true;
    makeMac();
}
static void step(unsigned ms) {
    enum { Lines=3, Count=Doors+Lines+4 };
    S list[Count]; u8 ready[Count];
    for(unsigned i=0;i<Doors;i++) list[i]=door[i];
    for(unsigned i=0;i<Lines;i++) list[Doors+i]=lines[i].line;
    list[Doors+3]=events.line; list[Doors+4]=screen[0].line; list[Doors+5]=screen[1].line; list[Doors+6]=route.line;
    const int n=sock::wait(list,Count,ready,ms);
    if(n<0) { ihu_log(L"[net] waiting: %d",sock::fault()); Sleep(200); }
    const unsigned t=GetTickCount();
    if(clock_.phone.b[0] && t-clock_.last>=1000) askTime();
    if(mapClosed && t-mapClosed>=cluster::Closed && (int)(t-mapClosed)>0) { mapClosed=0; mapTries=0; if(events.line!=None && status->now) askMap(); }
    if(!mapClosed && events.line!=None && status->now && screen[0].wanted && !screen[1].count && mapTries<4 && (!mapTries || t-mapAsked>5000)) askMap();
    // Chosen in the settings while the phone is with us: twice a second at most
    const unsigned chosen=__atomic_load_n(&shared::area->chosen,__ATOMIC_ACQUIRE);
    if(!status->now) mapChosen=chosen;
    else if(events.line!=None && !mapClosed && chosen!=mapChosen && t-mapAsked>500) { mapChosen=chosen; const unsigned was=cluster::now[cluster::View]; if(cluster::live()) { ihu_log(L"[map] chosen anew: %u %u %u",cluster::now[0],cluster::now[1],cluster::now[2]); if(cluster::another(was,cluster::now[cluster::View])) closeMap(); else askMap(); } }
    if(events.line!=None && status->now) switch(const unsigned what=cluster::due(screen[1].count,t)) {
        case 0: break;
        case 1: if(cluster::now[cluster::View]==cluster::Music) closeMap(); else if(!mapClosed) askMap(); break;
        default: ihu_log(L"[map] a step %s: %u",what==2 ? L"nearer" : L"further away",zoomMap(what==3));
    }
    if(events.line!=None && status->now) {
        if(resize.pending || resize.early || shared::area->confirmed==shared::Unknown) fingersDone=shared::area->fingers;
        else fingers();
        talks();
        buttons();
        updateTheme();
        owner_();
        if(route.offered) { if(!guide::link.on) guide::begin(pairing::me.mac); guide::step(); }
        sounds[0].speak(door[Sound]);
        unsigned *want[2]={&shared::area->wantMain,&wantMap};
        for(unsigned i=0;i<2;i++) if(screen[i].line!=None && *want[i] && t-keyAt[i]>1000) { *want[i]=0; keyAt[i]=t; wholePicture(i?MapId:MainId); }
    } else { if(resize.pending || resize.early) resize.reset(shared::Unknown); fingersDone=shared::area->fingers; keysDone=shared::area->keys; talksDone=shared::talks; takenSeen=shared::area->taken; returnedSeen=shared::area->returned; sound_=Theirs; }
    // A cable that is pulled out says nothing. The phone answers for the clock every second.
    if(owner && (events.stuck || t-heard>5000)) { ihu_log(L"[session] the phone %s",events.stuck ? L"does not read any more" : L"is silent"); owner->end(); }
    for(Line &l:lines) if(l.line!=None && &l!=owner && t-l.heardAt>30000) { ihu_log(L"[control] an idle line is closed"); l.end(); }
    if(n<=0) { resize.step(); return; }
    // What is open first: a new line may take the place of an old one.
    for(unsigned i=0;i<Lines;i++) if(ready[Doors+i] && lines[i].line==list[Doors+i]) lines[i].read();
    if(ready[Doors+3] && events.line==list[Doors+3]) onEvents();
    for(unsigned i=0;i<2;i++) if(ready[Doors+4+i] && screen[i].line==list[Doors+4+i]) screen[i].read();
    if(ready[Doors+6] && route.line==list[Doors+6]) onRoute();
    resize.step(); // read waiting replies and the first picture before acting
    if(ready[Clock]) onTime();
    static u8 junk[2048];
    for(unsigned i=Alive;i<Doors;i++) for(unsigned k=0;ready[i] && k<16;k++) {
        Address a;
        const int got=sock::receiveFrom(door[i],junk,sizeof junk,a);
        if(got>0 && i>=Sound && i<Sound+4) { if(owner && sock::same(a,owner->from)) { heard=GetTickCount(); ++status->audio; if(!((i-Sound)&1)) sounds[(i-Sound)/2].packet(junk,(unsigned)got); } }
        // What else has come in the meantime, or the radio throws it away
        if(sock::wait(&door[i],1,&ready[i],0)<=0) break;
    }
    for(unsigned i=Control;i<=Route;i++) {
        if(!ready[i]) continue;
        Address from;
        const S s=sock::accept(door[i],from);
        if(s==None) continue;
        sock::direct(s);
        // Events and pictures are for the phone of this session only, as the sound is
        if(i!=Control && (!owner || !sock::same(from,owner->from))) { ihu_log(L"[net] a line from another device is refused"); sock::close(s); continue; }
        if(i==Control) {
            Line *l=0;
            for(Line &k:lines) if(k.line==None) l=&k;
            ++status->joined;
            ihu_log(L"[control] the phone joins, %u",status->joined);
            if(l) { l->line=s; l->from=from; l->heardAt=GetTickCount(); } else sock::close(s);
        } else if(i==Events) {
            if(!events.wanted || events.line!=None) { sock::close(s); continue; }
            events.line=s; events.n=events.pn=events.cseq=events.theme=0; replies.clear();
            events.c.begin(events.shared,"Events-Salt","Events-Read-Encryption-Key","Events-Write-Encryption-Key");
            status->events=1;
            ihu_log(L"[events] open");
        } else if(i==Route) {
            if(!route.wanted || route.line!=None) { sock::close(s); continue; }
            route.line=s; route.n=route.pn=0;
            ihu_log(L"[guide] the stream is open");
        } else {
            Stream &t2=screen[i-Screen];
            if(!t2.wanted || t2.line!=None) { sock::close(s); continue; }
            t2.line=s; t2.n=0;
            ihu_log(L"[screen] %s: open",i==Map?L"map":L"main");
        }
    }
}
static void finish() { for(Line &l:lines) if(l.line!=None) l.end(); endSession(); for(S &s:door) { sock::close(s); s=None; } }
}
