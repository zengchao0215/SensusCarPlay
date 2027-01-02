#pragma once
#include "reconnect.h"
// Bonjour. Tells the phone of our receiver, looks for the phone's CarPlay service and asks
// it over HTTP to connect to us, as the factory receiver does. On a thread of its own.
namespace finder {
using Ref=void*;
static struct {
    int (*announce)(Ref*,DWORD,DWORD,const char*,const char*,const char*,const char*,unsigned short,unsigned short,const void*,void*,void*);
    int (*browse)(Ref*,DWORD,DWORD,const char*,const char*,void*,void*);
    int (*resolve)(Ref*,DWORD,DWORD,const char*,const char*,const char*,void*,void*);
    int (*address)(Ref*,DWORD,DWORD,DWORD,const char*,void*,void*);
    int (*socket)(Ref);
    int (*process)(Ref);
    void (*close)(Ref);
} api;
enum : unsigned { FirstPort=52280, Ports=16 };            // by which we go out to the phone
static check::Status *status;
static volatile unsigned stop;
// Published coherently by the receiver thread; a control socket is not a live session.
enum : unsigned { Transport=1, Live=2 };
static unsigned connection;
static unsigned connectionState() { return __atomic_load_n(&connection,__ATOMIC_ACQUIRE); }
static unsigned door;                                     // of our receiver
enum { Refs=6 };
static Ref ref[Refs];                                     // announced, looking, the phone's port, its address, looking for receivers, one of them
static char name[300],kind[100],domain[300],host[300];
static DWORD card;
static unsigned foundAt;                                  // when the phone appeared
static unsigned farPort,stage;                            // 0 no phone, 1 its name, 2 its port asked, 3 known, 4 address asked, 5 all known
static sock::Address phone,other;                         // other: over IPv4, for a phone that tells no IPv6
static void copy(char *to,const char *s,unsigned room) { unsigned i=0; for(;s && s[i] && i+1<room;i++) to[i]=s[i]; to[i]=0; }
static void drop(int i) { if(ref[i]) api.close(ref[i]); ref[i]=0; }
static void onAnnounce(Ref,DWORD,int e,const char*,const char*,const char*,void*) { status->shown=e ? 0x10000u|(unsigned)(e&0xffff) : 1; ihu_log(L"[bonjour] our receiver: %d",e); }
static void onFound(Ref,DWORD flags,DWORD at,int e,const char *n,const char *k,const char *d,void*) {
    if(e) { ihu_log(L"[bonjour] looking for the phone: %d",e); return; }
    ihu_log(L"[bonjour] the phone %s, card %u",flags&2?L"appears":L"goes",(unsigned)at);
    if(!(flags&2)) { if(at==card) stage=0; return; }
    copy(name,n,sizeof name); copy(kind,k,sizeof kind); copy(domain,d,sizeof domain);
    card=at; stage=1; status->phone=1; foundAt=GetTickCount(); memset(&other,0,sizeof other);
}
static void onPort(Ref,DWORD,DWORD,int e,const char*,const char *h,unsigned short port,unsigned short,const unsigned char*,void*) {
    if(e) { ihu_log(L"[bonjour] the phone's port: %d",e); stage=1; return; }
    copy(host,h,sizeof host);
    farPort=(unsigned)(port&255)<<8|port>>8;
    ihu_log(L"[bonjour] the phone's port is known, after %u ms",GetTickCount()-foundAt);
    if(stage==2) stage=3;
}
// Every answer is told, by its kind only.
static void onAddress(Ref,DWORD flags,DWORD at,int e,const char*,const unsigned char *a,DWORD,void*) {
    static unsigned lines;
    const unsigned family=a ? a[0] : 0;
    const wchar_t *kind=e || !a ? L"none" : family==23 ? a[8]==0xfe ? L"IPv6 of the cable" : (a[8]&0xfe)==0xfc ? L"IPv6, private" : L"IPv6" :
        family==2 ? a[4]==169 && a[5]==254 ? L"IPv4 of the cable" : L"IPv4" : L"unknown";
    if(lines<60) { ++lines; ihu_log(L"[bonjour] the phone's address: %s, family %u, %s, card %u, error %d, after %u ms",kind,family,flags&2?L"comes":L"goes",(unsigned)at,e,GetTickCount()-foundAt); }
    if(e || !a || !(flags&2)) return;
    if(family==2) { memset(&other,0,sizeof other); other.b[0]=2; memcpy(other.b+4,a+4,4); return; }
    if(family!=23) return;
    if(stage>=5 && phone.b[8]==0xfe) return;              // the one on the cable itself is the best
    phone=sock::any();
    memcpy(phone.b+8,a+8,16);
    sock::setPort(phone,farPort);
    // Bonjour adds ten millions to the number of a card that has IPv6 only.
    const unsigned scope=card>=10000000u ? card-10000000u : card;
    if(phone.b[8]==0xfe) memcpy(phone.b+24,&scope,4);
    stage=5;
}
// The receivers the phone can see: ours, and the car's own, which has another number.
enum { Receivers=8 };
static char receivers[Receivers][300];
static unsigned found,asked_,cardOf[Receivers];
static unsigned ourCard[Receivers],ourCards;              // where Bonjour shows our own one
static bool shownOn(unsigned at) { for(unsigned i=0;i<ourCards;i++) if(ourCard[i]==at) return true; return false; }
static volatile unsigned known;                           // the number of the car's own
static u8 factory[6];
static void onReceiver(Ref,DWORD flags,DWORD at,int e,const char *n,const char*,const char*,void*) {
    if(e) { ihu_log(L"[bonjour] looking for receivers: %d",e); return; }
    ihu_log(L"[bonjour] a receiver %s, card %u",flags&2?L"appears":L"goes",(unsigned)at);
    // Ours by its name; Bonjour puts a number behind it if there are two.
    if(n && strlen(n)>=sizeof session::Name-1 && !memcmp(n,session::Name,sizeof session::Name-1)) {
        if(flags&2) { if(!shownOn(at) && ourCards<Receivers) ourCard[ourCards++]=at; }
        else for(unsigned i=0;i<ourCards;i++) if(ourCard[i]==at) { ourCard[i]=ourCard[--ourCards]; break; }
    }
    if((flags&2) && found<Receivers) { copy(receivers[found],n,sizeof receivers[0]); cardOf[found++]=at; }
}
static void onRecord(Ref,DWORD,DWORD at,int e,const char*,const char*,unsigned short port,unsigned short size,const unsigned char *t,void*) {
    if(e) { ihu_log(L"[bonjour] a receiver's record: %d",e); return; }
    static const char *const open[]={"features","flags","model","srcvers","protovers","vv","rhd"};
    static wchar_t line[400];
    unsigned o=0; bool mine=false;
    for(unsigned i=0;i<size && t && i+1+t[i]<=size;i+=1u+t[i]) {
        const char *s=(const char*)t+i+1; const unsigned n=t[i];
        unsigned k=0;
        while(k<n && s[k]!='=') k++;
        bool show=false;
        for(const char *w:open) if(strlen(w)==k && !memcmp(w,s,k)) show=true;
        for(unsigned c=0;c<(show?n:k) && o<390;c++) line[o++]=(wchar_t)(unsigned char)s[c];
        if(o<390) line[o++]=L' ';
        if(k==8 && !memcmp(s,"deviceid",8) && n==26) {
            mine=!memcmp(s+9,session::macText,17);
            if(!mine) {
                for(unsigned b=0;b<6;b++) { unsigned v=0; for(unsigned h=0;h<2;h++) { const char c=s[9+3*b+h]; v=v<<4|(unsigned)(c<='9' ? c-'0' : (c|32)-'a'+10); } factory[b]=(u8)v; }
                known=1;
            }
        }
    }
    line[o]=0;
    ihu_log(L"[bonjour] %s receiver, card %u, port %u: %s",mine?L"our":L"the other",(unsigned)at,(unsigned)((port&255)<<8|port>>8),line);
}
static bool load() {
    HANDLE d=LoadLibraryW(L"dnssd.dll");
    const struct { void **to; const wchar_t *name; } want[]={
        {(void**)&api.announce,L"DNSServiceRegister"},{(void**)&api.browse,L"DNSServiceBrowse"},{(void**)&api.resolve,L"DNSServiceResolve"},
        {(void**)&api.address,L"DNSServiceGetAddrInfo"},{(void**)&api.socket,L"DNSServiceRefSockFD"},{(void**)&api.process,L"DNSServiceProcessResult"},
        {(void**)&api.close,L"DNSServiceRefDeallocate"}};
    for(auto &f:want) if(!d || !(*f.to=GetProcAddressW(d,f.name))) { ihu_log(L"[bonjour] dnssd.dll has no %s",f.name); return false; }
    return true;
}
static unsigned record(unsigned char *to) {
    char pk[65],line[120];
    unsigned at=0;
    pairing::hex(pk,pairing::me.pk,32);
    auto add=[&](const char *key,const char *value) {
        unsigned n=0;
        while(*key) line[n++]=*key++;
        while(*value) line[n++]=*value++;
        to[at++]=(unsigned char)n; memcpy(to+at,line,n); at+=n;
    };
    add("deviceid=",session::macText); add("features=","0x44540380,0x61"); add("flags=","0x4"); add("model=",session::Name);
    add("srcvers=",session::Version); add("protovers=","1.1"); add("pi=",pairing::me.id); add("pk=",pk);
    return at;
}
// "Connect to the receiver with this number." Its answer is a line of HTTP.
static bool ask(const u8 *mac) {
    static unsigned turn;
    static char text[400];
    unsigned at=0;
    auto add=[&](const char *s) { while(*s) text[at++]=*s++; };
    unsigned long long v=0;
    for(unsigned i=0;i<6;i++) v=v<<8|mac[i];
    char d[20]; unsigned k=0;
    do { unsigned rest=0; unsigned long long q=0; for(int i=47;i>=0;i--) { rest=rest<<1|((unsigned)(v>>i)&1); if(rest>=10) { rest-=10; q|=1ull<<i; } } d[k++]=(char)('0'+rest); v=q; } while(v);
    add("GET /ctrl-int/1/connect HTTP/1.1\r\nHost: "); 
    for(const char *h=host;*h && at<300;) text[at++]=*h++;
    add("\r\nUser-Agent: AirPlay/"); add(session::Version); add("\r\nAirPlay-Receiver-Device-ID: ");
    while(k) text[at++]=d[--k];
    add("\r\nConnection: close\r\n\r\n");
    const sock::S s=sock::connect(phone,FirstPort+turn++%Ports,3000);
    if(s==sock::None) return false;
    unsigned code=0;
    if(sock::putAll(s,text,at)) {
        unsigned char ready=0;
        if(sock::wait(&s,1,&ready,3000)>0) {
            const int n=sock::receive(s,text,sizeof text);
            if(n>=12 && !memcmp(text,"HTTP/1.",7)) code=(unsigned)(text[9]-'0')*100+(unsigned)(text[10]-'0')*10+(unsigned)(text[11]-'0');
        }
    }
    sock::close(s);
    const bool good=code>=200 && code<300;
    // A yes stays, whatever comes later.
    if(good || status->asked<200 || status->asked>=300) status->asked=code ? code : 1;
    ihu_log(L"[bonjour] asked the phone to connect: %u%s",code,phone.b[0]==2?L", over IPv4":L"");
    return good;
}
static void announce(DWORD on=0) {                        // on: one card, 0 for all
    static unsigned char txt[600];
    const unsigned n=record(txt);
    const int e=api.announce(&ref[0],0,on,session::Name,"_airplay._tcp",0,0,(unsigned short)(door>>8|(door&255)<<8),(unsigned short)n,txt,(void*)onAnnounce,0);
    if(e) { ref[0]=0; onAnnounce(0,0,e,0,0,0,0); }
}
// The phone says yes and does not come? Then: 1. is asked to go to the car's own receiver, whose
// door is shut: it shows whether the phone tries at all. 2. we answer to the number of that receiver.
enum : unsigned { Second=40000, Third=65000 };
static unsigned part;
static DWORD run(void*) {
    if(!load()) { status->problem=4; return 0; }
    int e;
    // Just after the start of the car Bonjour may not be there yet, so what fails is begun again, for ten minutes.
    unsigned began=0,begins=0;
    auto begin=[&] {
        if((ref[0] && ref[1] && ref[4]) || begins>=120 || (begins && GetTickCount()-began<5000)) return;
        began=GetTickCount(); ++begins;
        if(!ref[0]) announce();
        if(!ref[4] && (e=api.browse(&ref[4],0,0,"_airplay._tcp",0,(void*)onReceiver,0))) { ref[4]=0; ihu_log(L"[bonjour] looking for receivers: %d",e); }
        if(!ref[1]) {
            if((e=api.browse(&ref[1],0,0,"_carplay-ctrl._tcp",0,(void*)onFound,0))) { ref[1]=0; ihu_log(L"[bonjour] looking: %d",e); status->problem=4; }
            else if(status->problem==4) status->problem=0;
        }
    };
    begin();
    unsigned asked=0,tries=0,stopped=0,pause=0,since=0,looked=0;
    reconnect::Wired recovery;
    unsigned step=0,ports=0,places=0,shownAt=0,seenAt=0,again=0,wall4=0; bool one=false;      // step: when the port or the address was asked for
    // The factory receiver may not call the phone to itself while we are at it.
    auto shut=[&](const wall::Guid &way) { wall::rule(way,6,false,farPort,1,false); };
    while(!stop) {
        begin();
        sock::S list[Refs]; unsigned char ready[Refs];
        for(int i=0;i<Refs;i++) list[i]=ref[i] ? (sock::S)api.socket(ref[i]) : sock::None;
        if(sock::wait(list,Refs,ready,100)>0) for(int i=0;i<Refs;i++) if(ready[i] && ref[i] && (e=api.process(ref[i]))) { ihu_log(L"[bonjour] line %d ends: %d",i,e); drop(i); }
        if(stage==0) {
            drop(2); drop(3); tries=0; asked=0; ports=places=again=0; memset(&phone,0,sizeof phone);
            if(one) { one=false; drop(0); announce(); }
        }
        if(stage==1) { drop(2); drop(3); stage=2; step=GetTickCount(); if((e=api.resolve(&ref[2],0,card,name,kind,domain,(void*)onPort,0))) { ref[2]=0; ihu_log(L"[bonjour] port: %d",e); stage=1; Sleep(500); } }
        if(stage==3) {
            stage=4;
            step=GetTickCount();
            if(stopped!=farPort && wall::lets) { stopped=farPort; shut(wall::Out6); }
            // Both kinds, as the factory receiver does; if that is not taken, the other ways to say it: 0 both, 2 IPv6 only.
            static const DWORD kinds[]={3,0,2};
            const DWORD kind=kinds[places++%3];
            if((e=api.address(&ref[3],0,card,kind,host,(void*)onAddress,0))) { ref[3]=0; ihu_log(L"[bonjour] address, kind %u: %d",(unsigned)kind,e); stage=3; Sleep(500); }
        }
        // Only an IPv4 address after a while: then by that. An IPv6 one that comes later takes its place.
        if(stage==4 && other.b[0]==2 && GetTickCount()-step>3000) {
            phone=other; sock::setPort(phone,farPort);
            if(wall4!=farPort && wall::lets) { if(!wall4) wall::rule(wall::Out4,6,true,FirstPort,Ports,true); wall4=farPort; shut(wall::Out4); }
            ihu_log(L"[bonjour] the phone tells an IPv4 address only");
            stage=5;
        }
        // No answer: asked again, every third time from the port on.
        if(stage==2 && GetTickCount()-step>10000 && ports<60) { ++ports; ihu_log(L"[bonjour] no port yet, asked again (%u), our receiver on this card: %u",ports,(unsigned)shownOn(card)); stage=1; }
        if(stage==4 && GetTickCount()-step>8000 && places<60) { ihu_log(L"[bonjour] no address yet, asked again (%u), our receiver on this card: %u",places,(unsigned)shownOn(card)); drop(3); stage=places%3 ? 3 : 1; }
        // Going away, the receivers disappear a moment before the phone does (logi66): it has to be missing for a while.
        if(shownOn(card)) seenAt=GetTickCount();
        // The phone is there, but on its card Bonjour does not show our receiver: announced anew, the second time for that card alone.
        if(stage && !connectionState() && !part && ref[0] && ref[4] && again<3 && !shownOn(card) && GetTickCount()-foundAt>3000 && (!seenAt || GetTickCount()-seenAt>3000) && (!again || GetTickCount()-shownAt>5000)) {
            ++again; shownAt=GetTickCount(); one=again==2;
            ihu_log(L"[bonjour] our receiver is not seen on card %u: announced again (%u)%s",(unsigned)card,again,one?L", there only":L"");
            drop(0); announce(one ? card : 0);
        }
        // Each receiver for two seconds
        if((ref[5] || asked_<found) && GetTickCount()-looked>2000) {
            drop(5); looked=GetTickCount();
            if(asked_<found) { if((e=api.resolve(&ref[5],0,cardOf[asked_],receivers[asked_],"_airplay._tcp","local.",(void*)onRecord,0))) { ref[5]=0; ihu_log(L"[bonjour] record: %d",e); } ++asked_; }
        }
        if(since && !status->joined && known) {
            const unsigned t=GetTickCount()-since;
            if(part==0 && t>Second) { part=1; pause=0; ihu_log(L"[bonjour] part 2: the phone is sent to the car's own receiver"); }
            if(part==1 && t>Third) {
                part=2; pause=0;
                ihu_log(L"[bonjour] part 3: we take the number of the car's own receiver");
                drop(0);
                memcpy(pairing::me.mac,factory,6);        // in memory only
                session::makeMac();
                announce();
                Sleep(1000);
            }
        }
        // Keep initial discovery unchanged. After RECORD, ask as often for half a minute, then
        // space out the requests without giving up, even if the phone accepts but never becomes live.
        const unsigned now=GetTickCount(), state=connectionState();
        const bool joined=(state&Transport)!=0, live=(state&Live)!=0;
        recovery.observe(now,live,joined,stage!=0);
        if(recovery.started) {
            if(recovery.mayAsk(now,stage==5,joined,live,stop || shared::area->stop) &&
               !connectionState() && !stop && !shared::area->stop) {
                const bool yes=ask(part ? factory : pairing::me.mac);
                recovery.attempted(GetTickCount(),yes);
                ihu_log(L"[bonjour] recovery request: %s, next wait at least %u ms",
                    yes ? L"accepted" : L"not accepted",recovery.delay);
            }
        } else {
            if(joined) { tries=1; pause=3000; asked=now; }
            if(stage==5 && !joined && !live && tries<40 && (!tries || now-asked>pause) &&
               !connectionState() && !stop && !shared::area->stop) {
                ++tries;
                const bool yes=ask(part ? factory : pairing::me.mac);
                pause=yes ? 8000 : 1500;
                asked=GetTickCount();
                if(yes && !since) since=asked|1;
            }
        }
    }
    for(int i=0;i<Refs;i++) drop(i);
    return 0;
}
}
