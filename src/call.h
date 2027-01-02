#pragma once
// Without a cable: the radio goes to the phone, instead of only waiting for it. Looks for the phone among the guests of
// the car's hotspot and asks it to connect, as the receivers of LIVI and mhi2-wireless-carplay do. It also shows whether
// a way from the radio to the hotspot is there at all.
// Bonjour's own multicast may not get through the car's connectivity module, so each guest is asked by itself.
#include "dns.h"
namespace call {
using u8=unsigned char; using U=unsigned;
enum : U { Net=192u<<24|168u<<16|55u<<8, Port=finder::FirstPort+finder::Ports, Few=40, Patience=120 };      // the hotspot's network, as a computer in it saw
enum : U { Answers=1, Found=2, Agreed=4 };                // what the app is told, in blue.far
static volatile U stop;
static struct { HANDLE (*open)(); DWORD (*echo)(HANDLE,DWORD,const void*,WORD,const void*,void*,DWORD,DWORD); BOOL (*close)(HANDLE); } icmp;
static sock::S line=sock::None;
static U phone,phonePort,sent,refused; static int fault;
static U swap(U v) { return v>>24|(v>>8&0xff00)|(v&0xff00)<<8|v<<24; }
static sock::Address address(U ip,U port) { sock::Address a=sock::any(); const U n=swap(ip); memcpy(a.b+4,&n,4); sock::setPort(a,port); return a; }
static void question(U ip,const char *name,U kind) {
    static u8 q[400];
    const U n=dns::question(q,sizeof q,name,kind);
    if(!n) return;
    if(sock::sendTo(line,q,n,address(ip,5353))==(int)n) ++sent; else { ++refused; const int e=sock::fault(); if(e!=fault) { fault=e; ihu_log(L"[call] a question does not go out: %d",e); } }      // the same reason is told once
}
static void look(U ip) { question(ip,"_carplay-ctrl._tcp.local",12); }
static void listen() {
    static u8 b[1600]; static dns::Found f; static U odd;
    u8 ready=0;
    for(int most=8;most && sock::wait(&line,1,&ready,1)>0 && ready;most--) {
        sock::Address from=sock::any();
        const int n=sock::receiveFrom(line,b,sizeof b,from);
        if(n<=0) return;
        U ip; memcpy(&ip,from.b+4,4); ip=swap(ip);
        if(!dns::read(b,(U)n,f)) { if(odd++<5) ihu_log(L"[call] .%u says something else, %d bytes",ip&255,n); continue; }
        if(!f.port) { ihu_log(L"[call] .%u has a CarPlay service, its port is asked",ip&255); question(ip,f.name,33); continue; }
        if(phone!=ip || phonePort!=f.port) ihu_log(L"[call] the phone is .%u, port %u",ip&255,f.port);
        phone=ip; phonePort=f.port;
        shared::area->blue.far|=Found;
    }
}
// 0: it answers. 11010: nothing came. Another number: a box on the way says that it cannot be reached, or the radio does.
static U ping(HANDLE h,U ip,U ms) {
    static U reply[64];
    static const u8 data[8]={};
    memset(reply,0,sizeof reply);
    if(!icmp.echo(h,swap(ip),data,sizeof data,0,reply,sizeof reply,ms)) { const U e=GetLastError(); return reply[1] ? reply[1] : e ? e : 11010; }
    return reply[1];
}
static void text(char *to,U ip) { for(int i=24;i>=0;i-=8) { const U v=ip>>i&255; if(v>99) *to++=(char)('0'+v/100); if(v>9) *to++=(char)('0'+v/10%10); *to++=(char)('0'+v%10); if(i) *to++='.'; } *to=0; }
// The phone that gives the internet is the first in the network of our private address.
static U giver() {
    for(U i=0;i<places::way;i++) { U a; if(places::parse(places::ours[i],a) && a>>8==(172u<<16|20u<<8|10u)) return (a&~15u)|1; }
    return 0;
}
static DWORD run(void*) {
    line=sock::door(Port,true);
    if(line==sock::None) { ihu_log(L"[call] no socket: %d",sock::fault()); return 0; }
    HANDLE d=LoadLibraryW(L"iphlpapi.dll"),h=0;
    if(d) { *(void**)&icmp.open=(void*)GetProcAddressW(d,L"IcmpCreateFile"); *(void**)&icmp.echo=(void*)GetProcAddressW(d,L"IcmpSendEcho"); *(void**)&icmp.close=(void*)GetProcAddressW(d,L"IcmpCloseHandle"); }
    if(icmp.open && icmp.echo && icmp.close) h=icmp.open();
    if(!h || h==INVALID_HANDLE_VALUE) { h=0; ihu_log(L"[call] no echo, error %u",GetLastError()); }
    const bool tells=finder::load();
    if(tells) finder::announce();
    static u8 alive[256]; static U why[4],times[4];
    U at=1,round=0,toldAt=0,here=0,askedAt=0,pause=0,tries=0,lookedAt=0;
    phone=phonePort=sent=refused=0; fault=0; memset(alive,0,sizeof alive); memset(why,0,sizeof why); memset(times,0,sizeof times);
    while(!stop) {
        if(finder::connectionState()&finder::Transport) { tries=0; pause=3000; askedAt=GetTickCount(); Sleep(200); continue; }        // it is here
        if(tells && finder::ref[0]) { sock::S s=(sock::S)finder::api.socket(finder::ref[0]); u8 ready=0; if(sock::wait(&s,1,&ready,1)>0 && ready && finder::api.process(finder::ref[0])) finder::drop(0); }
        // Those that answered are asked again and again, a phone may take a while to begin its service.
        if(!lookedAt || GetTickCount()-lookedAt>2500) {
            lookedAt=GetTickCount()|1;
            places::look();
            look(224u<<24|251u);
            if(const U g=giver()) look(g);
            for(U i=1;i<255;i++) if(alive[i]) look(Net|i);
        }
        look(Net|at);
        if(h) {
            const U e=ping(h,Net|at,Patience);
            if(!e) { ++here; if(!alive[at]) { alive[at]=1; ihu_log(L"[call] %s answers: .%u",at==1 ? L"the hotspot itself" : L"a guest of the hotspot",at); } if(at>1) shared::area->blue.far|=Answers; }
            else for(U i=0;i<4;i++) if(!times[i] || why[i]==e) { why[i]=e; ++times[i]; break; }
        } else Sleep(Patience);
        listen();
        if(phone && tries<40 && (!askedAt || GetTickCount()-askedAt>pause)) {
            ++tries;
            finder::phone=address(phone,phonePort);
            text(finder::host,phone);
            U n=0; while(finder::host[n]) n++;
            finder::host[n++]=':'; for(U v=10000;v;v/=10) if(phonePort>=v) finder::host[n++]=(char)('0'+phonePort/v%10);
            finder::host[n]=0;
            const bool yes=finder::ask(pairing::me.mac);
            if(yes) shared::area->blue.far|=Agreed;
            pause=yes ? 8000 : 1500; askedAt=GetTickCount()|1;
        }
        // The first addresses are given to guests first; all of them each fourth time.
        if(++at>(round%4==3 ? 254u : (U)Few)) {
            if(round<4 || (round%8==7 && GetTickCount()-toldAt>60000)) toldAt=GetTickCount(),ihu_log(L"[call] round %u: %u answer, %u questions sent, %u not; no answer: %u x %u, %u x %u, %u x %u",round+1,here,sent,refused,why[0],times[0],why[1],times[1],why[2],times[2]);
            at=1; ++round; here=sent=refused=0; memset(why,0,sizeof why); memset(times,0,sizeof times);
        }
    }
    if(h) icmp.close(h);
    if(tells) finder::drop(0);
    sock::close(line); line=sock::None;
    return 0;
}
}
