#pragma once
// Where the phone leads to, for the place under the map (under.h): the next turn, how far it is, the street, and when one arrives. Only if
// chosen (cluster.h, Eta). Over the cable the radio's own program speaks with the phone about such things, and it does not know these messages. But
// the phone offers a second way, inside of the CarPlay session itself ("iAPChannel"): what it says comes on a stream of its own, what we say
// goes as commands (session.h). There we are one more accessory: who we are, the proof of the car's chip, and then the question for the route.
// After LIVI (route_guidance.rs, ident.rs, iap_tunnel.rs) and luka-dev/mib2q-carplay-rgi (rgd_tlv.h). Apple Maps and Google Maps tell it, Waze does not.
// The report gets kinds and sizes of messages and which values they have. No street, no goal and no time.
#include "lanes.h"
namespace guide {
using U=unsigned; using u8=unsigned char;
static bool (*put)(const u8*,U);                          // to the phone
static U (*certificate)(const u8*&); static U (*sign)(const u8*,u8*,U);
enum : U { Streets=24, Letters=64, Starts=20, Step=1000 };
enum Arrow : U { Ahead, Left, Right, SlightLeft, SlightRight, SharpLeft, SharpRight, Back, Goal, Ring, BackRight=Ring+10 };      // Ring+n: the exit n, up to 9
// What is to be written. told_ is another one with each change, its lowest bit says which of the two holds it; 0: the phone leads nowhere
struct Words { wchar_t arrival[Letters],far[24],street[Letters]; U arrow,lanes; lanes::Lane lane[lanes::Most]; };   // lanes: how many, 0 none to show
static Words words[2];
static volatile U told_; static U count;
// ---- the line: packets of iAP2
static struct { bool on,marked,up,synced,quick,known,trusted,dead,asked; U markAt,marks,synAt,syns,variant,most; u8 sent,seen; } link;
static u8 raw[16384],text[16384]; static U rawSize,textSize;
static volatile U signing; static u8 question[20],proof[512]; static volatile U proved;        // on a thread of its own: the chip takes half a second. signing 1 at work, 2 done
static u8 sum(const u8 *p,U n) { u8 s=0; while(n--) s=(u8)(s-*p++); return s; }
static void packet(U control,U session,const u8 *p,U n) {
    static u8 b[2300];
    if(n+10>sizeof b) return;
    const U size=n ? n+10 : 9;
    b[0]=0xff; b[1]=0x5a; b[2]=(u8)(size>>8); b[3]=(u8)size; b[4]=(u8)control; b[5]=link.sent; b[6]=link.seen; b[7]=(u8)session; b[8]=sum(b,8);
    if(n) { memcpy(b+9,p,n); b[9+n]=sum(p,n); }
    if(!put(b,size)) { if(!link.dead) ihu_log(L"[guide] the phone does not take it"); link.dead=true; }
}
static const u8 Marker[]={0xff,0x55,2,0,0xee,0x10};
static void syn() {
    // At most 4 packets under way, up to 8192 bytes each. This way loses nothing, so nothing is sent again and there are no receipts: 0
    static const u8 wish[]={1,4,8192>>8,0,0,0,0,0,0,0, 10,0,2, 11,2,1, 12,1,2};
    link.synAt=GetTickCount(); ++link.syns;
    packet(0x80,0,wish,sizeof wish);
}
struct Message {
    u8 b[2200]; U n;
    void start(U id) { b[0]=b[1]=0x40; b[4]=(u8)(id>>8); b[5]=(u8)id; n=6; }
    U open(U id) { const U at=n; b[n+2]=(u8)(id>>8); b[n+3]=(u8)id; n+=4; return at; }
    void shut(U at) { b[at]=(u8)((n-at)>>8); b[at+1]=(u8)(n-at); }
    void bytes(U id,const void *p,U k) { if(n+4+k>sizeof b) return; const U at=open(id); if(k) memcpy(b+n,p,k); n+=k; shut(at); }
    void flag(U id) { bytes(id,0,0); }
    void one(U id,U v) { const u8 x=(u8)v; bytes(id,&x,1); }
    void two(U id,U v) { const u8 x[2]={(u8)(v>>8),(u8)v}; bytes(id,x,2); }
    void word(U id,const char *s) { U k=0; while(s[k]) k++; bytes(id,s,k+1); }
    void send() {
        b[2]=(u8)(n>>8); b[3]=(u8)n;
        const U most=link.most<2000 ? link.most : 2000;
        for(U at=0;at<n && !link.dead;) { const U k=n-at<most ? n-at : most; ++link.sent; packet(0x40,10,b+at,k); at+=k; }
    }
};
static Message m;
static u8 mac[6];
static void identify() {
    // First as one that only wants the route, then, if the phone refuses, with the parts for CarPlay without a cable as well, as LIVI has it
    static const u8 sends[]={0x52,0x00,0x52,0x03,0x57,0x03,0x43,0x01},receives[]={0x52,0x01,0x52,0x02,0x52,0x04,0x4e,0x0d,0x4e,0x0e,0x57,0x02,0x43,0x00};
    static const char Name[]="SensusCarPlay";
    const bool air=link.variant;
    m.start(0x1d01);
    m.word(0,Name); m.word(1,Name); m.word(2,Name); m.word(3,"0123456"); m.word(4,"1.0.0"); m.word(5,"1.0");
    m.bytes(6,sends,air ? 8 : 4); m.bytes(7,receives,air ? 14 : 6);
    m.one(8,0); m.two(9,0); m.word(12,"en"); m.word(13,"en");
    U at=m.open(17); m.two(0,0); m.word(1,"blue"); m.flag(2); m.bytes(3,mac,6); m.shut(at);
    if(air) { at=m.open(24); m.two(0,1); m.word(1,Name); m.flag(2); m.flag(4); m.shut(at); }
    // The place for directions: how long its texts may be, and how many turns it keeps
    at=m.open(30); m.two(0,2); m.word(1,Name); for(U i=2;i<6;i++) m.two(i,128); m.two(6,Streets); m.two(7,128); m.two(8,Streets); m.shut(at);
    ihu_log(L"[guide] tells who we are, way %u",link.variant);
    m.send();
}
struct Parts {
    const u8 *p; U n,id,size; const u8 *at;
    bool next() {
        if(n<4) return false;
        const U k=p[0]<<8|p[1];
        if(k<4 || k>n) return false;
        id=p[2]<<8|p[3]; at=p+4; size=k-4; p+=k; n-=k;
        return true;
    }
    U number() const { U v=0; for(U i=size>4 ? size-4 : 0;i<size;i++) v=v<<8|at[i]; return v; }        // of a longer one its end: seconds since 1970 have room there
};
// ---- the route. The phone only tells what is another than before
static struct { U state,arrives,left,far,turn,turns,unit[2],lane,showing; int zone; bool zoned,timed,supports,toGo,toTurn; wchar_t word[2][24]; } route;
struct Turn { U index,kind; bool there,left; wchar_t street[Letters],words[Letters]; };
static Turn turns[Streets]; static U turnAt;
struct Set { U index,many; bool there; lanes::Lane lane[lanes::Most]; };
static Set sets[Streets]; static U setAt;
static bool fresh;                                        // something has changed since it was last put together
static U wroteAt;
static void letters(const Parts &p,wchar_t *to,U room) {
    U n=0;
    for(U i=0;i<p.size && p.at[i] && n+1<room;) {
        const U c=p.at[i++]; U more=c<0x80 ? 0 : c<0xe0 ? 1 : c<0xf0 ? 2 : 3,v=more ? c&(0x3f>>more) : c;
        while(more-- && i<p.size && (p.at[i]&0xc0)==0x80) v=v<<6|(p.at[i++]&0x3f);
        to[n++]=v<32 ? L' ' : v>0xffff ? L'?' : (wchar_t)v;
    }
    to[n]=0;
}
static void forget() { memset(&route,0,sizeof route); route.supports=true; route.turn=~0u; memset(turns,0,sizeof turns); turnAt=0; memset(sets,0,sizeof sets); setAt=0; route.lane=~0u; fresh=true; }
static void onRoute(Parts p) {
    U had=0; static U said,last;
    while(p.next()) {
        if(p.id<32) had|=1u<<p.id;
        switch(p.id) {
            case 1: route.state=p.number(); break;
            case 5: route.arrives=p.number(); break;
            case 6: route.left=p.number(); route.timed=true; break;
            case 7: route.far=p.number(); route.toGo=true; break;
            case 8: letters(p,route.word[0],24); break;
            case 9: route.unit[0]=p.number(); break;
            case 10: route.turns=p.number(); route.toTurn=true; break;
            case 11: letters(p,route.word[1],24); break;
            case 12: route.unit[1]=p.number(); break;
            case 13: route.turn=p.size>1 ? (U)(p.at[0]<<8|p.at[1]) : ~0u; break;
            case 16: route.lane=p.number(); break;
            case 18: route.showing=p.number(); break;
            case 20: route.supports=p.number(); break;
            case 21: route.zone=(short)p.number(); route.zoned=true; break;
        }
    }
    if(!route.state) { const bool supports=route.supports; forget(); route.supports=supports; }
    fresh=true;
    const U now=route.state|(U)route.supports<<8;
    if((now!=last || had&~said) && said!=~0u) { static U lines; if(lines<60) { ++lines; ihu_log(L"[guide] the route: state %u, told of by the app %u, values %x, units %u %u, time zone %u",route.state,(U)route.supports,had,route.unit[0],route.unit[1],(U)route.zoned); } last=now; said|=had; }
}
static void onTurn(Parts p) {
    static Turn t; memset(&t,0,sizeof t); t.there=true; U had=0;
    while(p.next()) {
        if(p.id<32) had|=1u<<p.id;
        if(p.id==1) t.index=p.number(); else if(p.id==2) letters(p,t.words,Letters); else if(p.id==3) t.kind=p.number(); else if(p.id==4) letters(p,t.street,Letters); else if(p.id==8) lanes::left=t.left=p.number()==1;
    }
    if(!(had&2)) return;
    Turn *to=0;
    for(Turn &k:turns) if(k.there && k.index==t.index) to=&k;
    if(!to) to=&turns[turnAt++%Streets];
    *to=t; fresh=true;
    static U lines; if(lines<30) { ++lines; ihu_log(L"[guide] a turn of kind %u, values %x",t.kind,had); }
}
// The lanes before a turn: for each one where it leads, and, if it is a good one, the way to take. Angles as on a clock, 90 is right; 1000: none
static void onLanes(Parts p) {
    static Set t; memset(&t,0,sizeof t); t.there=true; bool good=true,known=false; U had=0;
    while(p.next()) {
        if(p.id<32) had|=1u<<p.id;
        if(p.id==1) { t.index=p.number(); known=true; }
        if(p.id!=2) continue;
        Parts q={p.at,p.size,0,0,0}; lanes::Lane *l=0; U state[lanes::Most]={};
        const U from=t.many;
        while(good && q.next()) {
            if(!q.id || !l) { if(t.many>=lanes::Most) { good=false; break; } l=&t.lane[t.many++]; }
            if(q.id==1) state[l-t.lane]=q.number();
            if(q.id==2) for(U i=0;i+1<q.size;i+=2) l->all|=lanes::way(q.at[i]<<8|q.at[i+1]);
            if(q.id==3) l->lit=lanes::way(q.number());
        }
        for(U i=from;i<t.many;i++) { lanes::Lane &k=t.lane[i]; k.all|=k.lit; k.lit=!state[i] ? 0 : k.lit ? k.lit : k.all; }
    }
    if(!known) return;
    for(U i=0;i<t.many;i++) good=good && t.lane[i].all;
    if(!good) t.many=0;                                   // rather none than half of them
    Set *to=0;
    for(Set &k:sets) if(k.there && k.index==t.index) to=&k;
    if(!to) to=&sets[setAt++%Streets];
    *to=t; fresh=true;
    static U lines; if(lines<30) { ++lines; ihu_log(L"[guide] %u lanes, values %x",t.many,had); }
}
static U arrow(U kind) {
    static const u8 all[]={Ahead,Left,Right,Ahead,Back,Ahead,Ring,Ring,SlightRight,SlightRight,Goal,Ahead,Goal,SlightLeft,SlightRight,Ahead,Ahead,Ahead,Back,Back,Left,Right,SlightLeft,SlightRight,Goal,Goal,Back,Goal};
    if(kind<sizeof all) return all[kind];
    if(kind<47) return kind-27<10 ? Ring+kind-27 : (U)Ring;
    static const u8 rest[]={SharpLeft,SharpRight,SlightLeft,SlightRight,Ahead,SlightLeft,SlightRight};
    return kind<54 ? rest[kind-47] : (U)Ahead;
}
static void add(wchar_t *to,U room,const wchar_t *s) { U n=0; while(to[n]) ++n; while(*s && n+1<room) to[n++]=*s++; to[n]=0; }
// As the phone writes it itself, with its unit; else by the metres
static void length(wchar_t *to,U room,const wchar_t *word,U unit,U metres) {
    static const wchar_t *const units[]={L" km",L" mi",L" m",L" yd",L" ft"};
    wchar_t w[24]; to[0]=0;
    if(word[0]) { bool letter=false; for(const wchar_t *s=word;*s;s++) letter|=(*s|32)>='a' && (*s|32)<='z'; add(to,room,word); if(!letter && unit<5) add(to,room,units[unit]); return; }
    if(metres<1000) wsprintfW(w,L"%u m",metres); else if(metres<10000) wsprintfW(w,L"%u.%u km",metres/1000,metres%1000/100); else wsprintfW(w,L"%u km",metres/1000);
    add(to,room,w);
}
static bool clockNow(U &minutes) {
    static void (*get)(WORD*); static bool tried; WORD t[8]={};
    if(!tried) { tried=true; *(void**)&get=(void*)GetProcAddressW(LoadLibraryW(L"coredll.dll"),L"GetLocalTime"); }
    if(!get) return false;
    get(t); minutes=t[4]*60u+t[5];
    return true;
}
static bool same(const wchar_t *a,const wchar_t *b) { while(*a && *a==*b) ++a,++b; return *a==*b; }
static void gather() {
    static Words n; wchar_t w[24]; U minutes=0; bool clock=false;
    fresh=false;
    // 1 on the way, 3 to 6 it is looking or reckons anew. 2: there
    if(!route.supports || !route.state || route.state==2 || route.state>6) { if(told_) ihu_log(L"[guide] the phone leads no more"); told_=0; return; }
    memset(&n,0,sizeof n);
    // When one arrives: by the clock of the goal, or else by the car's clock and how long it still takes
    if(route.arrives && route.zoned) { minutes=(route.arrives/60+(U)(route.zone+1440))%1440; clock=true; }
    else if(route.timed && clockNow(minutes)) { minutes=(minutes+route.left/60)%1440; clock=true; }
    if(clock) { wsprintfW(w,L"%u:%u%u",minutes/60,minutes%60/10,minutes%10); add(n.arrival,Letters,w); }
    if(route.toGo || route.word[0][0]) { length(w,24,route.word[0],route.unit[0],route.far); if(n.arrival[0]) add(n.arrival,Letters,L"  \x00b7  "); add(n.arrival,Letters,w); }
    if(route.timed) {
        const U k=(route.left+59)/60;
        if(k<60) wsprintfW(w,L"%u min",k); else wsprintfW(w,L"%u h %u min",k/60,k%60);
        if(n.arrival[0]) add(n.arrival,Letters,L"  \x00b7  "); add(n.arrival,Letters,w);
    }
    if(route.toTurn || route.word[1][0]) length(n.far,24,route.word[1],route.unit[1],route.turns);
    for(const Turn &t:turns) if(t.there && t.index==route.turn) { n.arrow=arrow(t.kind); if(n.arrow==Back && t.left) n.arrow=BackRight; add(n.street,Letters,t.street[0] ? t.street : t.words); }
    if(route.showing) for(const Set &s:sets) if(s.there && s.index==route.lane) { n.lanes=s.many; memcpy(n.lane,s.lane,sizeof n.lane); }
    if(!n.arrival[0] && !n.far[0] && !n.street[0]) return;
    const Words &o=words[count&1];
    if(told_ && o.arrow==n.arrow && o.lanes==n.lanes && !memcmp(o.lane,n.lane,sizeof n.lane) && same(o.arrival,n.arrival) && same(o.far,n.far) && same(o.street,n.street)) return;
    if(!told_) ihu_log(L"[guide] the phone leads: arrival %u, distance %u, street %u (1 is there)",(U)(n.arrival[0]!=0),(U)(n.far[0]!=0),(U)(n.street[0]!=0));
    if(!++count) count=2;
    words[count&1]=n;
    __atomic_store_n(&told_,count,__ATOMIC_RELEASE);
}
// ---- what the phone says
static DWORD signs(void*) { proved=sign(question,proof,sizeof proof); __atomic_store_n(&signing,2u,__ATOMIC_RELEASE); return 0; }
static void ask() {
    if(link.asked || !link.known || !link.trusted) return;
    link.asked=true; forget();
    m.start(0x5200); for(U i=1;i<5;i++) m.flag(i);
    m.send();
    ihu_log(L"[guide] the phone is asked for its route");
}
static void message(const u8 *b,U n) {
    const U id=b[4]<<8|b[5]; Parts p={b+6,n-6,0,0,0};
    static U told; if(id!=0x5201 && id!=0x5202 && id!=0x5204 && told<80) { ++told; ihu_log(L"[guide] message %x, %u bytes",id,n); }
    if(id==0x1d00) identify();
    else if(id==0x1d02) { link.known=true; ask(); }
    else if(id==0x1d03) {
        U bad=0; while(p.next()) if(p.id<32) bad|=1u<<p.id;
        ihu_log(L"[guide] the phone refuses way %u, fields %x",link.variant,bad);
        if(link.variant++) link.dead=true; else identify();
    } else if(id==0xaa00) {
        const u8 *at=0; const U k=certificate(at);
        if(!k) { link.dead=true; return; }
        m.start(0xaa01); m.bytes(0,at,k); m.send();
    } else if(id==0xaa02) {
        bool there=false; while(!there && p.next()) there=!p.id;
        if(!there || p.size!=20 || signing==1) { link.dead=true; ihu_log(L"[guide] a question of %u bytes, the chip signs 20",there ? p.size : 0); return; }
        memcpy(question,p.at,20); signing=1;
        HANDLE h=CreateThread(0,0,signs,0,0,0);
        if(h) CloseHandle(h); else signs(0);
    } else if(id==0xaa04) { link.dead=true; ihu_log(L"[guide] the phone does not trust the proof"); }
    else if(id==0xaa05) { link.trusted=true; ask(); }
    else if(link.asked && id==0x5201) onRoute(p);
    else if(link.asked && id==0x5202) onTurn(p);
    else if(link.asked && id==0x5204) onLanes(p);
}
static void messages(const u8 *p,U n) {
    if(n>sizeof text-textSize) { textSize=0; if(n>sizeof text) return; }
    memcpy(text+textSize,p,n); textSize+=n;
    U at=0;
    while(textSize-at>=6) {
        const U k=text[at+2]<<8|text[at+3];
        if(text[at]!=0x40 || text[at+1]!=0x40 || k<6 || k>sizeof text) { at++; continue; }
        if(textSize-at<k) break;
        message(text+at,k); at+=k;
    }
    memmove(text,text+at,textSize-at); textSize-=at;
}
static void take(const u8 *b,U size) {
    const U control=b[4],n=size>9 ? size-10 : 0; const u8 *p=b+9;
    if(control&0x10) { ihu_log(L"[guide] the phone puts an end to it"); link.dead=true; return; }
    if(control&0x80) {
        if(n>=10 && p[0]==1 && !(link.synced && link.up)) { const U most=p[2]<<8|p[3]; link.synced=true; link.seen=b[5]; link.most=most>10 ? most-10 : 1; link.quick=!(p[4]|p[5]|p[6]|p[7]); }
        if(link.synced) packet(0x40,0,0,0);
    }
    if(control&0x40 && !link.up && link.syns && b[6]==link.sent) { link.up=true; ihu_log(L"[guide] the phone answers, packets up to %u, receipts %u",link.most,(U)!link.quick); }
    if(control&0xa0 || !n || !link.up) return;
    if(!link.synced) { link.synced=true; link.seen=(u8)(b[5]-1); }
    if((u8)(b[5]-link.seen)!=1) { if(!link.quick) packet(0x40,0,0,0); return; }    // had it already
    link.seen=b[5];
    if(!link.quick) packet(0x40,0,0,0);
    if(b[7]==10) messages(p,n);
}
static void feed(const u8 *p,U n) {
    while(link.on && !link.dead && n) {
        const U k=n<sizeof raw-rawSize ? n : (U)sizeof raw-rawSize;
        if(!k) { rawSize=0; continue; }                   // a packet larger than we said we take
        memcpy(raw+rawSize,p,k); rawSize+=k; p+=k; n-=k;
        U at=0;
        while(at<rawSize) {
            const u8 *b=raw+at; const U left=rawSize-at;
            U same=0; while(same<sizeof Marker && same<left && b[same]==Marker[same]) same++;
            if(same==sizeof Marker) { at+=same; if(!link.marked) { link.marked=true; syn(); } continue; }
            if(same==left) break;                         // the rest of it is still to come
            if(b[0]!=0xff || b[1]!=0x5a) { at++; continue; }
            if(left<9) break;
            const U size=b[2]<<8|b[3];
            if(sum(b,9) || size<9) { at++; continue; }
            if(left<size) break;
            if(size==9 || !sum(b+9,size-9)) { link.marked=true; take(b,size); }
            at+=size;
        }
        memmove(raw,raw+at,rawSize-at); rawSize-=at;
    }
}
static void begin(const u8 *number) { memset(&link,0,sizeof link); link.on=true; link.most=1500; rawSize=textSize=0; memcpy(mac,number,6); forget(); told_=0; link.markAt=GetTickCount()-Step; ihu_log(L"[guide] the phone's other way is tried"); }
static void end() { if(!link.on) return; link.on=false; told_=0; forget(); }
// With each turn of the session, once it runs
static void step() {
    if(!link.on) return;
    const U t=GetTickCount();
    if(signing==2) { signing=0; if(!link.dead && !link.trusted) { ihu_log(L"[guide] signed: %u bytes",proved); if(proved) { m.start(0xaa03); m.bytes(0,proof,proved); m.send(); } else link.dead=true; } }
    if(link.dead) { if(told_) told_=0; return; }
    if(!link.up) {
        if(!link.marked) { if(t-link.markAt>=Step && link.marks<Starts) { link.markAt=t; if(!link.marks++) link.markAt|=1; if(!put(Marker,sizeof Marker)) link.dead=true; } else if(link.marks>=Starts && t-link.markAt>=Step) { link.dead=true; ihu_log(L"[guide] the phone does not answer here"); } }
        else if(t-link.synAt>=Step) { if(link.syns<Starts) syn(); else { link.dead=true; ihu_log(L"[guide] the phone does not go on"); } }
    }
    if(fresh && t-wroteAt>=250) { wroteAt=t; gather(); }
}
}
