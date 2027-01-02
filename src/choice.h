#pragma once
// "Apple CarPlay" in the list of sources on the driver display. When it is chosen, the HMI puts the radio's own CarPlay into the fourth tile
// and with that ends our app, or hides it. Ours has to stay as it is and only come on the whole screen.
// The HMI keeps the list as a table: for each line a name and the app's number, 0x63 for CarPlay. A number that it does not know makes it do
// nothing at all with the choice, but the line stays and can be chosen. So while a phone is with us the number is another one, and we do
// what is left to do: ask the phone to play, and bring our window to the front. In memory only; the HMI writes the table anew by itself
// whenever its apps change, so it is looked at again and again. Whatever is not as we know it is left alone, and then all is as before (reopen.h).
// What the driver chooses is told to the HMI as an event, in the memory that tiles.h writes to. It is read along as in wheel.h:
//   the event NotifyDataUpdate with a text, "6,sequence,count,31,app,line,1": how many numbers follow, 31 the list of sources, the line from 1, 1 chosen
// Until such an event was heard once in this car the list stays the radio's: a line that nobody answers would be worse than the old way.
// The table, in the HMI's library EBLib.dll: its manager holds a chain of tables, each with a name; a table has columns with names and lines.
namespace choice {
enum : unsigned { Manager=0x421e6754, Kind=0x42180abc, CarPlay=0x63, Nobody=0x61, Lines=20, Columns=128, Sources=0x1f, Often=200, Look=3000 };
enum : unsigned { Alive=1000 };                           // ms: the last sign of our window
static unsigned at,step_,lookAt,width,table_,data_,rows;                  // the first line's number; from line to line
static const wchar_t *why;                                  // told last
static unsigned told;                                     // lines in the report: not without end
static volatile unsigned ours;                            // the lines that are ours now, one bit each
static volatile unsigned chosen;                          // when, 0 never
static unsigned made;
static volatile bool heard;                               // a choice was heard once, now or in an earlier drive
static bool noted;
static wchar_t file[340];
static volatile bool dead;
// The program dies: a line that nobody answers must not stay. Killed, it cannot do that: then the receiver is started once more for it (receiver.cpp)
static LONG onCrash(void **p) {
    if(!fault::fatal(p)) return 0;
    dead=true;
    const unsigned to=CarPlay; DWORD n=0;
    for(unsigned i=0;at && i<rows;i++) if(ours>>i&1) quiet::writeOf(fourth::hmi,(void*)(size_t)(at+i*step_),&to,width,&n);
    ours=0;
    return 0;
}
static void begin(const wchar_t *base) {
    auto handler=(void*(*)(DWORD,LONG(*)(void**)))GetProcAddressW(LoadLibraryW(L"coredll.dll"),L"AddVectoredExceptionHandler");
    if(handler) handler(1,onCrash);
    wsprintfW(file,L"%sdata\\choice.bin",base);
    HANDLE h=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
    if(h==INVALID_HANDLE_VALUE) return;
    CloseHandle(h); heard=noted=true;
}
static void note() {
    if(!heard || noted) return;
    noted=true;
    HANDLE h=CreateFileW(file,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
    if(h!=INVALID_HANDLE_VALUE) CloseHandle(h);
}
static bool word(unsigned from,unsigned &v) { return fourth::get(from,&v,4); }
static bool same(unsigned from,const char *name) {
    // At any address: what is read has to begin at a multiple of four
    unsigned v[8]; const unsigned off=from&3; unsigned n=0; while(name[n]) ++n;
    if(from<0x10000 || off+n+1>sizeof v || !fourth::get(from-off,v,(off+n+4)&~3u)) return false;
    const char *p=(const char*)v+off;
    for(unsigned i=0;i<=n;i++) if(p[i]!=name[i]) return false;
    return true;
}
static bool no(const wchar_t *what) { if(why!=what && told<40) { ++told; why=what; ihu_log(L"[choice] the list on the driver display is left alone: %s",what); } at=0; ours=0; return false; }
// The table of that name
static unsigned table(unsigned manager) {
    unsigned cell=0;
    if(!word(manager+4,cell)) return 0;
    for(int i=0;i<1000 && cell;i++) {
        unsigned c[3],e[2];
        if(!fourth::get(cell,c,12) || !fourth::get(c[2],e,8)) return 0;
        if(same(e[0],"DIMChart_SourceListDB")) return e[1];
        cell=c[1];
    }
    return 0;
}
// Where a column stands in a line. kinds: four bits for each, the first one the highest. Small ones share a word, the first in its upper part
static unsigned place(const unsigned *kinds,unsigned which,unsigned &kind) {
    unsigned off=0,before=99,run=0;
    for(unsigned i=0;i<=which;i++) {
        kind=kinds[i/8]>>(7-i%8)*4&15;
        const unsigned most=kind==1 ? 24 : kind==5 ? 4 : kind==4 || kind==6 ? 2 : 1;
        if(i && kind==before && run+1<most) ++run; else { if(i) off+=4; run=0; }
        before=kind;
    }
    return off+(kind==4 ? 2-run*2 : kind==5 ? 3-run : 0);
}
static bool find() {
    unsigned m=0,strings[3],unit=0,db=0,t[17]; static unsigned plan[Columns/8+Columns];
    if(!fourth::hmi && !fourth::find()) return no(L"no HMI");
    // Only in the very program that was looked at (fourth.h)
    unsigned note[8];
    if(!fourth::place(note)) { fourth::drop(); return no(L"not the HMI we know, or not ready"); }
    if(!word(Manager,m) || !m || !fourth::get(m+0x3c,strings,8) || !strings[0] || !word(m+0x54,unit) || unit>16) return no(L"no manager");
    if(!(db=table(m))) return no(L"not made yet");
    if(!fourth::get(db,t,sizeof t) || t[0]!=Kind) return no(L"another kind of table");
    const unsigned columns=t[0x14/4],lines=t[0x18/4],size=t[0x34/4],data=t[0xc/4],head=t[0x3c/4];
    if(!(t[0x38/4]&255) || !data) return no(L"still empty");
    if(why==0 && told<40) { ++told; ihu_log(L"[choice] the table: %u columns, %u lines of %u bytes, texts by %u",columns,lines,size,unit); }
    if(!columns || columns>Columns || !lines || lines>5000 || size<4 || size>8192 || size&3) return no(L"another size");
    // Behind three words: the columns' kinds, eight in a word, and then their names, as numbers in the list of all texts
    const unsigned kinds=(columns-1)/8+1,names=unit==1 ? columns : (columns+1)/2;
    if(!fourth::get(head+12,plan,(kinds+names)*4)) return no(L"no plan");
    for(unsigned i=0;i<columns;i++) {
        const unsigned id=unit==1 ? plan[kinds+i] : plan[kinds+i/2]>>(i&1 ? 0 : 16)&0xffff;
        if(!same(strings[1]+unit*id,"appid")) continue;
        unsigned kind=0; const unsigned off=place(plan,i,kind);
        width=kind==5 ? 1 : kind==4 ? 2 : 4;
        if((kind && kind!=3 && kind!=4 && kind!=5) || off+width>size) { ihu_log(L"[choice] column %u is of kind %u, at %u",i,kind,off); return no(L"another kind of number"); }
        at=data+off; step_=size; table_=db; data_=data; rows=lines<Lines ? lines : (unsigned)Lines; why=0;
        if(told<40) ihu_log(L"[choice] the list on the driver display is found: column %u of kind %u, at %u",i,kind,off);
        return true;
    }
    return no(L"no such column");
}
// here: a phone is with us
static void keep(bool here) {
    const unsigned t=GetTickCount();
    // The end is not put off
    if((here || !ours) && lookAt && (int)(t-lookAt)<(int)(at ? (unsigned)Often : (unsigned)Look)) return;
    if(dead || (!here && !ours && made) || fourth::never || !quiet::readOf || !quiet::writeOf) return;
    lookAt=t|1;
    note();
    // Its place is asked for anew each time the numbers do not look like apps: the HMI may have begun anew
    if(!at && !find()) return;
    unsigned mine=0,changed=0,now[4];
    if(!fourth::get(table_,now,16) || now[0]!=Kind || now[3]!=data_) { fourth::drop(); no(L"it has gone"); return; }
    here=here && heard;
    for(unsigned i=0;i<rows;i++) {
        const unsigned where=at+i*step_,shift=(where&3)*8; unsigned v=0; DWORD n=0;
        if(!word(where&~3u,v)) { fourth::drop(); no(L"it has gone"); return; }
        v=v>>shift&(width==4 ? ~0u : (1u<<width*8)-1);
        const unsigned from=here ? CarPlay : Nobody,to=here ? Nobody : CarPlay;
        if(v==from) {
            if(!quiet::writeOf(fourth::hmi,(void*)(size_t)where,&to,width,&n) || n!=width) { no(L"it cannot be written"); return; }
            v=to; ++changed;
        }
        if(v==Nobody) mine|=1u<<i;
    }
    if(changed && told<40) { ++told; ihu_log(L"[choice] Apple CarPlay on the driver display is %s, lines %x",here ? L"ours" : L"the radio's again",here ? mine : 0); }
    ours=here ? mine : 0; made=1;
}
// The numbers of such a text, 0: another one. q: its length and the letters
static unsigned numbers(const volatile unsigned *q,unsigned (&v)[7]) {
    const unsigned n=q[0]; unsigned k=0,digits=0;
    if(n<13 || n>60) return 0;
    for(unsigned &x:v) x=0;
    for(unsigned i=0;i<n;i++) {
        const unsigned c=q[1+i/2]>>(i&1)*16&0xffff;
        if(c==',') { if(!digits || ++k>6) return 0; digits=0; }
        else if(c>='0' && c<='9' && ++digits<10) v[k]=v[k]*10+(c-'0');
        else return 0;
    }
    return k==6 && digits && v[0]==6;
}
// The event stays where it was put, also after the HMI has taken it. count: a phone is with us
static unsigned heldKey,heldAt,others; static bool first=true,inside;
static void listen(bool count) {
    const volatile unsigned *q=__atomic_load_n(&tiles::queue,__ATOMIC_ACQUIRE);
    if(!q) return;
    static const char name[]="NotifyDataUpdate";
    enum : unsigned { Look=256 };
    const unsigned written=q[1],t=GetTickCount();
    unsigned v[7],best[7]={}; bool any=false,in=false; unsigned where=0;
    for(unsigned i=4;i<4+Look;i++) {
        if(q[i]!=16 || q[i+1]!=('N'|'o'<<16)) continue;
        bool is=true;
        for(unsigned k=0;k<8 && is;k++) is=q[i+1+k]==((unsigned)name[k*2]|(unsigned)name[k*2+1]<<16);
        // Behind the name: how it is told, 3 a text, its length and letters
        if(!is || q[i+10]!=tiles::Text || !numbers(q+i+11,v)) continue;
        const bool now=written>=(i+12+(q[i+11]+1)/2-4)*4;
        if(any && !now) continue;
        any=true; in=now; where=i+11; for(unsigned k=0;k<7;k++) best[k]=v[k];
    }
    // The sequence tells one from the next. Should it not, one is new that is there again after the HMI has taken it
    auto sum=[&best] { unsigned s=0; for(unsigned k=1;k<7;k++) s=s*31+best[k]; return s; };
    unsigned key=sum();
    // Not counted as written yet: it may be half the old one. A moment later it is whole
    if(any && !in && key!=heldKey) { Sleep(1); if(numbers(q+where,v)) { for(unsigned k=0;k<7;k++) best[k]=v[k]; key=sum(); } }
    const bool fresh=any && !first && (key!=heldKey || (in && !inside && (int)(t-heldAt)>500));
    first=false; inside=any && in;
    if(any && (fresh || !heldAt)) { heldKey=key; heldAt=t|1; }
    if(!fresh) return;
    if(others<40) { ++others; ihu_log(L"[choice] the driver display tells: %u %u, list %u, app %u, line %u, %u",best[1],best[2],best[3],best[4],best[5],best[6]); }
    const unsigned line=best[5];
    if(best[3]!=Sources || best[6]!=1 || line-1>=Lines) return;
    heard=true;
    if(!count) return;
    const bool us=ours>>(line-1)&1;
    ihu_log(L"[choice] line %u was chosen on the driver display, ours: %u",line,(unsigned)us);
    if(!us) return;
    chosen=t|1;
    shared::press(1);                                     // play, and never a pause; with the music the car's source follows (route.h)
}
// Our window, as it is, comes on the whole screen. After Home it may be off the screen, with all four tiles closed. The radio cannot be asked
// to open a tile: opening the app once more does nothing, and reading the tiles anew leaves "Loading" on them for good (both seen in logi44).
// So then the phone plays, and the tile stays as it is until the driver taps it.
static void show(unsigned window,bool seen) {
    const unsigned t=GetTickCount(),c=chosen;
    if(!c) return;
    chosen=0; shared::area->allowed=1;
    if(!window || (int)(t-window)>=(int)Alive) { ihu_log(L"[choice] there is no window, it is opened"); reopen::direct=true; reopen::chosen=(t-reopen::Settled)|1; }
    else if(seen) ++reopen::full;
    else ihu_log(L"[choice] our app runs off the screen: it plays, and its tile is left as it is");
}
// One round of present.h
static void step(bool here,unsigned window,bool seen) { keep(here); if(here) show(window,seen); else chosen=0; }
}
