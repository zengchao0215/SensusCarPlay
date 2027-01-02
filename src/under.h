#pragma once
// The phone's route under the map on the driver display (guide.h), where the car's own navigation writes "Position" and the street: arrival,
// distance, street and an arrow, as long as the phone leads the way. Only with "Arrival time: under the map" (cluster.h, Eta).
// The HMI has DIMManager.exe write there, by a call through a shared memory: which function, a head (what comes, what goes, how many
// lines), and for each line its number, kind, alignment, what to do when it is too long, and its text. The same call can be put by us.
// Were it only that, each new street would flash up between two of our lines. So the way of the HMI's call is turned aside, as with the
// addresses of the map (plane.h): DIMManager.exe has a table of its functions, one address each. The one for this place gets the address of
// a function that only empties the call, and the real one stands in the first free line behind the table, for us alone. Nothing of the
// navigation then reaches the display, and nothing flickers. What the HMI wanted to write stays readable: it is kept, and written when
// the route goes. If it is more than the street, the car's own directions, all is put back at once and ours waits until they are over.
// The HMI writes there only when the street changes: in a parked car never. So ours does not wait for it, only long enough to see
// that the car's own navigation does not lead the way just now; it would write every few seconds.
// The lines are those for directions: they are wide and have an arrow, but are higher than the street's, and cover the lower edge of the map.
// The radio's own notice of a new song comes over it for four seconds.
// Only in the very DIMManager.exe that was looked at, in memory only. The way was found by looking at how these programs behave.
// What stood there before our program ran cannot be read. So at the end the HMI is told what it is told when the display was away
// (ReLoadingDimDisplay): then it forgets what it wrote. It writes when its navigation says that something has changed (ICDTbTInfoUpdated), and
// so in a parked car never of itself: that is said as well, until "Position" is there again. For that it waits until
// DIMManager.exe has drawn the road sign, which is told of a new one only: so the ones that are kept there are thrown away before (Forget).
// No text is in the report, neither the street nor the route.
#include "guide.h"
#include "arrows.h"
namespace under {
enum : unsigned { Table=0xbe878, Area=4, Forget=14, Spare=20, Entry=0x17764, EntryEnd=0x178a4, EntrySum=0xde8c749f, Draw=0x34ee4, DrawEnd=0x350c4, DrawSum=0x063a2cf1,
    Known=0xbd670, Push=0x89a8, Clear=0x86a8,             // a place that holds the address of the radio's function Push, and where both are in their library
    Room=0x10400, Server=0xe0000, Slots=16, Lines=4, Most=600, Text=60,
    Tick=40, Setting=2000, Retry=3000, Patience=10000, Ask=400, Asks=6, Tries=60, Often=900 };        // ms; how often in a row a call may find the way busy
static const unsigned table[Spare]={0x17204,0x17338,0x174f0,0x17624,Entry,0x178a4,0x17a50,0x168dc,0x16920,0x16964,0x169a4,0x169ec,0x16a94,0x17d14,0x17090,0x170b8,0x170fc,0x1713c,0x1717c,0x171bc};
static const unsigned emptying[7]={0xe5903030,0xe3a02000,0xe5832000,0xe5903034,0xe5832000,0xe5802044,0xe12fff1e};
struct Words { unsigned n,w[Most]; };                     // a call behind its function's number
static volatile unsigned over;
static volatile unsigned aside;                           // the HMI's way is turned aside
static HANDLE program;
static bool standing;                                     // our lines stand on the display, until the street is written there again: the next call has to take them away by their number
static bool never,lanesToo;                               // lanesToo: the lanes as well, a setting of its own
static unsigned clearAt,findAt;
static volatile unsigned *way;                            // the memory of the calls: +0 room, +1 written, +2 read, +3 state (0 free, 1 asked, 4 answered), +4 the words
alignas(8) static unsigned mutex[16],bell[2][16];
static Words last;                                        // what the HMI wrote last
static unsigned trim=1;                                   // how the HMI has a line cut that is too long; 1 until one of its messages has told
static bool made,owed;                                    // last is not the HMI's but ours, empty; a run that was killed has left its lines on the display
static bool have,street;                                  // there is one; it is only the street
static bool get(unsigned at,void *to,unsigned n) { DWORD got=0; return quiet::readOf(program,(const void*)(size_t)at,to,n,&got) && got==n; }
static bool set(unsigned slot,unsigned v) { DWORD n=0; return quiet::writeOf(program,(void*)(size_t)(Table+slot*4),&v,4,&n) && n==4; }
static void drop() { if(program) CloseHandle(program); program=0; way=0; aside=0; have=standing=false; }
static bool sum(unsigned from,unsigned to,unsigned want) {
    static unsigned part[128]; unsigned s=0x811c9dc5;
    if((to-from)/4>128 || !get(from,part,to-from)) return false;
    for(unsigned i=0;i<(to-from)/4;i++) s=(s^part[i])*0x01000193u;
    return s==want;
}
// The program, and that it is the one we know. left: turned aside by a run of ours that was killed
static bool open(unsigned &id,bool &left) {
    static programs::Process p; unsigned now[Spare+2],push=0,code[7]; id=0; left=false;
    HANDLE h=quiet::snapshot(0x40000002,0);
    if(!h || h==INVALID_HANDLE_VALUE) return false;
    p.size=sizeof p;
    if(quiet::first(h,&p)) do { if(programs::same(p.exe,L"DIMManager.exe")) id=p.id; p.size=sizeof p; } while(!id && quiet::next(h,&p));
    quiet::done(h);
    if(!id || (!(program=quiet::openOf(0,0,id)) && !(program=quiet::openOf(0x1f0fff,0,id)))) return false;
    bool good=get(Table,now,sizeof now) && get(Known,&push,4) && sum(Entry,EntryEnd,EntrySum) && sum(Draw,DrawEnd,DrawSum);
    clearAt=push-Push+Clear;
    good=good && push>0x40000000 && !(clearAt&3) && get(clearAt,code,sizeof code) && !memcmp(code,emptying,sizeof code);
    if(good) left=now[Area]==clearAt && now[Spare]==Entry;
    for(unsigned i=0;good && i<Spare;i++) good=now[i]==table[i] || (i==Area && left);
    if(good && (left || (!now[Spare] && !now[Spare+1]))) return true;
    ihu_log(L"[under] another program writes on the driver display: it is left alone");
    never=true; drop();
    return false;
}
static bool restore() {
    if(!aside) return true;
    // The HMI's way first: ours may only go when nobody needs it
    const bool good=set(Area,Entry) && set(Spare,0);
    if(good) aside=0;
    return good;
}
static bool divert() {
    aside=1;                                              // first: a crash clears it as well
    if(set(Spare,Entry) && set(Area,clearAt)) return true;
    ihu_log(L"[under] the table cannot be written, error %u",GetLastError());
    restore(); never=true;
    return false;
}
static void repair() {
    unsigned id; bool left;
    if(!quiet::next || !open(id,left)) return;
    if(left) { aside=1; owed=true; ihu_log(L"[under] left turned aside by the last run, put back: %u (1 is good)",(unsigned)restore()); }
    drop();
}
static LONG onCrash(void **p) { if(fault::fatal(p) && program) restore(); return 0; }
// The memory of the calls. Which one is DIMManager's, the list of all servers tells
static bool connect(unsigned id) {
    static HANDLE (*create)(HANDLE,void*,DWORD,DWORD,DWORD,const wchar_t*); static void *(*map)(HANDLE,DWORD,DWORD,DWORD,DWORD);
    static unsigned mine=~0u; static volatile unsigned *mapped;
    if(!__atomic_load_n(&tiles::queue,__ATOMIC_ACQUIRE)) return false;       // tiles.h has the radio's functions for the lock
    if(!create) { HANDLE c=LoadLibraryW(L"coredll.dll"); *(void**)&map=(void*)GetProcAddressW(c,L"MapViewOfFile"); *(void**)&create=(void*)GetProcAddressW(c,L"CreateFileMappingW"); if(!create || !map) { never=true; return false; } }
    auto memory=[](const wchar_t *name) -> unsigned* {
        SetLastError(0);
        HANDLE h=create(INVALID_HANDLE_VALUE,0,4,0,0x100,name);
        const bool there=h && GetLastError()==183;        // only one that is there already
        unsigned *p=there ? (unsigned*)map(h,6,0,0,0) : 0;
        if(!p && h) CloseHandle(h);
        return p;
    };
    static unsigned *all;
    if(!all && !(all=memory(L"UI_FUNCDB_SHAREDINFO_MEMORY"))) return false;
    // Behind its size: +80 how many, +1488 the name of each one's own bell, every 80, +2888 the number of its program
    const unsigned *list=all+1,many=list[0x80/4];
    unsigned n=0;
    while(n<many && n<40 && list[0x2888/4+n]!=id) ++n;
    if(n>=many || n>=40) { static bool said; if(!said) { said=true; ihu_log(L"[under] not among the %u servers",many); } return false; }
    if(n!=mine) {
        wchar_t name[80];
        wsprintfW(name,L"UI_FUNCDB_QUEUE_FUNCTION_%02u",n);
        unsigned *p=memory(name);
        if(!p || p[1]!=Room) { ihu_log(L"[under] no way to server %u, room %x",n,p ? p[1] : 0); never=true; return false; }
        memset(mutex,0,sizeof mutex); memset(bell,0,sizeof bell);
        tiles::mutexMake(mutex); tiles::signalMake(bell[0]); tiles::signalMake(bell[1]);
        wsprintfW(name,L"UI_FUNCDB_QUEUE_SYNC_FUNCTION_%02u",n); bool good=tiles::mutexOpen(mutex,name);
        wsprintfW(name,L"UI_FUNCDB_SERVER_FUNCWAIT_%02u",n); good=good && tiles::signalOpen(bell[0],name,0);
        const WORD *own=(const WORD*)((const unsigned char*)list+0x1488+n*0x80); unsigned k=0;
        while(k<63 && own[k]) { name[k]=(wchar_t)own[k]; ++k; }
        name[k]=0; good=good && k && tiles::signalOpen(bell[1],name,0);
        if(!good) { ihu_log(L"[under] no lock for server %u, error %u",n,GetLastError()); never=true; return false; }
        mine=n; mapped=p+1;
        ihu_log(L"[under] the driver display is server %u",n);
    }
    way=mapped;
    return true;
}
// ---- what is written. From w[0]: 1, the head's three, 1, then 16 each of number, kind, alignment, trimming, choice and length, 16 texts, five words more
enum : unsigned { Head=1, Ids=5, Kinds=Ids+Slots, Aligns=Kinds+Slots, Trims=Aligns+Slots, Lengths=Ids+5*Slots, Texts=Ids+6*Slots };
static unsigned size(unsigned letters) { return 1+(letters*2+3)/4; }
// All of it has to be as we know it. Its length in words, 0: something else. The HMI reads the answer in the same way: 16 of each. An emptied
// call it reads from its first word, three words too early; so the last three lengths, always 0, become three empty texts, and from there on
// all fits again, to the same end. That is why the lines from "many" on have to be empty.
static unsigned whole(const unsigned *w,unsigned room) {
    const unsigned many=w[Head+2]; unsigned at=Texts;
    if(w[0]!=1 || w[4]!=1 || !many || many>=Slots || w[Head]>0xffff) return 0;
    for(unsigned k=0;k<6;k++) for(unsigned i=0;i<Slots;i++) if(const unsigned v=w[Ids+k*Slots+i]) if(i>=many || v>0xff) return 0;
    for(unsigned i=0;i<Slots;i++) {
        if(at>=room || w[at]>(i<many ? 0xffu : 0u)) return 0;
        at+=size(w[at]);
    }
    return at+5<=room ? at+5 : 0;
}
static bool onlyStreet(const Words &m) { return !m.w[Head] && m.w[Head+2]==Lines && m.w[Kinds]==1 && m.w[Kinds+1]==1; }
// What stands there without a street, for as long as the HMI has not written one: two lines without letters
static void nothing(Words &to) {
    memset(&to,0,sizeof to);
    to.w[0]=to.w[4]=1; to.w[Head+2]=Lines;
    for(unsigned i=0;i<Lines;i++) { to.w[Ids+i]=i+1; to.w[Aligns+i]=1; }
    for(unsigned i=0;i<2;i++) { to.w[Kinds+i]=1; to.w[Trims+i]=trim; }
    unsigned at=Texts+Slots;
    to.w[at]=to.w[at+1]=to.w[at+2]=~0u; to.w[at+3]=1;
    to.n=at+5;
}
// The phone's route in the lines for directions. Which of them is where no program tells, only the display itself: 1 stands above, 2 is the distance,
// 3 the street, 4 the arrow, 5 the lanes, up to 417 x 48. Kind 0 is a picture, its text the file; DIMManager.exe takes one here from a file only, and passes a PNG on as it is
enum : unsigned { Way=1, Ways=10 };                       // the kind of the lines for directions, and how many they are
static void route(Words &to,const guide::Words &r,const wchar_t *picture,const wchar_t *lanes) {
    const wchar_t *const text[]={r.arrival,r.far,r.street,picture,lanes}; unsigned at=Texts;
    memset(to.w,0,Texts*4);
    to.w[0]=to.w[4]=1; to.w[Head]=Way; to.w[Head+1]=standing ? Way : 0; to.w[Head+2]=Ways;
    for(unsigned i=0;i<Slots;i++) {
        unsigned n=0;
        if(i<5) while(n<(i<3 ? (unsigned)Text : 250u) && text[i][n]) ++n;
        if(i<Ways) { to.w[Ids+i]=i+1; to.w[Kinds+i]=i<3; to.w[Aligns+i]=2; to.w[Trims+i]=trim; }
        to.w[Lengths+i]=to.w[at]=n;
        for(unsigned k=0;k<(n+1)/2;k++) to.w[at+1+k]=(unsigned)(WORD)text[i][k*2]|(k*2+1<n ? (unsigned)(WORD)text[i][k*2+1]<<16 : 0);
        at+=size(n);
    }
    to.w[at]=to.w[at+1]=to.w[at+2]=~0u;
    to.w[at+3]=1; to.w[at+4]=0;
    to.n=at+5;
}
// The arrow as a file, written once in each run. 0: it cannot be written, then there is none
static const wchar_t *arrow(unsigned which) {
    static wchar_t file[340]; static bool there[sizeof Arrows/sizeof *Arrows];
    if(which>=sizeof there || !cluster::home) return L"";
    wsprintfW(file,L"%sdata\\arrow-%u",cluster::home,which);
    if(there[which]) return file;
    DWORD put=0; HANDLE h=CreateFileW(file,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
    if(h==INVALID_HANDLE_VALUE) return L"";
    there[which]=WriteFile(h,Arrows[which].at,Arrows[which].size,&put,0) && put==Arrows[which].size;
    CloseHandle(h);
    return there[which] ? file : L"";
}
// The lanes as a file, a new one only when they are others. Two names in turn: the last one may just be read
static const wchar_t *lanePicture(const guide::Words &r) {
    static wchar_t file[340]; static lanes::Lane had[lanes::Most]; static unsigned many,turn;
    if(!lanesToo || !r.lanes || !cluster::home) return L"";
    if(many==r.lanes && !memcmp(had,r.lane,sizeof had)) return file;
    many=0; turn^=1; wsprintfW(file,L"%sdata\\lanes-%u",cluster::home,turn);
    const unsigned char *at; const unsigned size=lanes::picture(r.lane,r.lanes,at); DWORD put=0;
    HANDLE h=size ? CreateFileW(file,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0) : INVALID_HANDLE_VALUE;
    if(h==INVALID_HANDLE_VALUE) return L"";
    const bool good=WriteFile(h,at,size,&put,0) && put==size;
    CloseHandle(h);
    if(!good) return L"";
    many=r.lanes; memcpy(had,r.lane,sizeof had);
    return file;
}
// ---- the calls, all under the lock that the HMI takes as well
// The HMI puts its words and reads the answer without the lock. Nobody does so any more when all was read, or when nothing has moved for a second.
// An emptied call has no length that could tell; listen() knows it, and takes its number away once it was read
static bool still() {
    static unsigned a,b,c,since; const unsigned t=GetTickCount();
    if(!since || a!=way[1] || b!=way[2] || c!=way[4]) { a=way[1]; b=way[2]; c=way[4]; since=t|1; }
    return (int)(t-since)>1000;
}
static bool unused() { const bool rest=still(); return !way[3] && (rest || (way[1] ? way[1]==way[2] : way[4]!=(Server|Area))); }
// shortcut: the answer to our call wakes the HMI too. Were it just waiting for another program, it would give that one call up. To
// know that, the memories of all servers had to be watched; one call a second is not worth it.
static bool call(unsigned slot,const Words &m) {
    if(!tiles::lock(mutex,50)) { tiles::unlock(mutex); return false; }
    if(way[0]!=Room || !unused()) { tiles::unlock(mutex); return false; }
    way[4]=Server|slot;
    for(unsigned i=0;i<m.n;i++) way[5+i]=m.w[i];
    way[2]=0; way[1]=(m.n+1)*4;
    __atomic_store_n(&way[3],1u,__ATOMIC_RELEASE);
    // Rung while the lock is ours: the server then stands first in the line for it, and we next. As long as our answer lies there, the HMI
    // cannot put anything, and gives up
    tiles::ring(bell[0]); tiles::ring(bell[1]);
    Sleep(2);
    tiles::unlock(mutex);
    bool good=false;
    for(unsigned t=GetTickCount();;) {
        const bool late=(int)(GetTickCount()-t)>1000;
        if(tiles::lock(mutex,200)) {
            const unsigned s=way[3];
            if((s!=1 && s!=2) || late) {
                // Its answer, the head without what stood before it, counts as read, and is not taken for the HMI's. If the HMI was quicker, all is its own already
                if(s==4) { way[3]=0; if(way[4]==m.w[Head] && way[5]==m.w[Head+1] && way[6]==m.w[Head+2]) { way[2]=way[1]; way[4]=~0u; } }
                else if(s) { way[1]=way[2]=0; way[3]=0; }
                good=s==4 || !s;
                tiles::unlock(mutex);
                break;
            }
        }
        tiles::unlock(mutex);
        if(late) break;
        Sleep(1);
    }
    return good;
}
// The answer to another message of the HMI's: the same rows of 16 are in all of them, only the head differs. How they are aligned and trimmed goes
// into the report, for the numbers have no names; the trimming is one for all of them
static void learn(const unsigned *raw,unsigned n) {
    static unsigned told,last_;
    for(unsigned k=3;k<80 && k+7*Slots<=n;k++) {
        const unsigned *r=raw+k; unsigned many=0; bool good=r[0]!=0;
        while(many<Slots && r[many] && (!many || r[many]>r[many-1])) ++many;       // the numbers of the lines go up
        for(unsigned i=0;good && i<6*Slots;i++) good=r[i]<256 && (i%Slots<many || !r[i]);
        unsigned at=6*Slots,sum=many;
        for(unsigned i=0;good && i<Slots;i++) { good=k+at<n && r[at]==r[5*Slots+i]; if(good) at+=size(r[at]); }
        if(!good || many<2) continue;
        for(unsigned i=0;i<4*Slots;i++) sum=(sum^r[i])*0x01000193u;
        for(unsigned i=0;i<many;i++) if(r[Slots+i]==1) { trim=r[3*Slots+i]; break; }
        if(sum!=last_ && told<30) { ++told; last_=sum; ihu_log(L"[under] another message, %u lines; kinds %u %u %u %u %u, aligned %u %u %u %u %u, trimmed %u %u",many,r[16],r[17],r[18],r[19],r[20],r[32],r[33],r[34],r[35],r[36],r[48],r[49]); }
        return;
    }
}
// Has the HMI written something? lost: it was turned aside, and does not stand on the display
static bool listen(bool &lost) {
    static Words now; static unsigned raw[Most],rawKey; unsigned others=0; bool strange=false;
    lost=false;
    if(!tiles::lock(mutex,20)) { tiles::unlock(mutex); return false; }
    unsigned n=0; const bool rest=still();
    if(way[0]==Room && !way[3]) {
        if(!way[1]) {
            // Emptied, but still there, until the HMI puts the next one. Seen once it has read it to the end
            if(way[4]==(Server|Area)) {
                for(unsigned i=0;i<Most;i++) now.w[i]=way[5+i];
                // What we do not know is kept as it is, with more behind it than belongs to it: the display takes what it needs
                if(!(n=whole(now.w,Most))) { strange=true; n=Most; }
                if(rest || (!strange && way[2]==(n-2)*4)) { way[4]=0; lost=true; } else n=0;
            }
        } else if(way[1]>=(Texts-2+Slots+5)*4 && way[1]<=(Most-2)*4 && way[4]!=~0u && (rest || way[1]==way[2])) {
            // The answer: the same without the two words that say that something follows
            now.w[0]=now.w[4]=1;
            for(unsigned i=0;i<3;i++) now.w[Head+i]=way[4+i];
            for(unsigned i=Ids;i<Most;i++) now.w[i]=way[4+i-2];
            n=whole(now.w,Most);
            if(n && (n-2)*4!=way[1]) n=0;
            if(n) way[4]=~0u;                             // seen
        }
        const unsigned key=way[1]*31+way[4]*7+way[5]+way[7]*13;
        if(!n && way[4]!=~0u && way[1]>=7*Slots*4 && way[1]<=Most*4 && key!=rawKey && (rest || way[1]==way[2])) { rawKey=key; others=way[1]/4; for(unsigned i=0;i<others;i++) raw[i]=way[4+i]; }
    }
    tiles::unlock(mutex);
    if(others) learn(raw,others);
    if(!n) return false;
    now.n=n;
    const bool was=have && street;
    last=now; have=true; made=false; street=!strange && onlyStreet(last);
    static unsigned told;
    if((!was || !street) && told<40) { ++told; ihu_log(L"[under] the HMI writes %u lines, %u for %u, %s; aligned %u %u, trimmed %u %u",last.w[Head+2],last.w[Head],last.w[Head+1],street ? L"the street" : strange ? L"nothing we know" : L"directions",last.w[Aligns],last.w[Aligns+1],last.w[Trims],last.w[Trims+1]); }
    return true;
}
// ---- one round. wanted: the phone leads the way. on: the setting; as long as it is on, what the HMI writes is followed, for the next route
static unsigned busy,shown,openAt; static bool tired,back;        // back: the HMI's own is to be written again
static unsigned asks,askAt;                               // how often the HMI is still to be asked for its own
static bool forget;                                       // the road signs are to be thrown away before
static void end() {
    if(!aside) return;
    if(!restore()) { static bool said; if(!said) { said=true; ihu_log(L"[under] the HMI's way cannot be put back, error %u",GetLastError()); } return; }
    ihu_log(L"[under] the place is the navigation's again");
    back=have; busy=0; shown=0;
}
static void step(bool wanted,bool on) {
    static Words m; static unsigned wroteAt;
    const unsigned t=GetTickCount();
    if(never || !quiet::next) return;
    if(tired) wanted=false;
    if(!program) {
        unsigned id; bool left;
        if((!on && !owed) || (findAt && (int)(t-findAt)<(int)Retry)) return;
        findAt=t|1;
        if(!open(id,left)) return;
        if(left) { aside=1; owed=true; restore(); }
        if(!connect(id)) { drop(); return; }
        shown=0; back=false; openAt=t;
        if(owed) { nothing(last); have=street=made=back=standing=true; owed=false; busy=0; }
    }
    if(!on && !aside && !back && !asks) { drop(); return; }
    // The program may have begun anew: then its table is as it was, and the HMI writes all again
    unsigned now=0;
    if(!get(Table+Area*4,&now,4) || now!=(aside ? clearAt : (unsigned)Entry)) { ihu_log(L"[under] the program of the driver display has gone"); drop(); return; }
    bool lost; const bool news=listen(lost);
    if(news && !lost) { shown=0; back=standing; busy=0; }       // it stands on the display, in place of ours and of what was owed; once more if our lines for directions are still beside it
    if(news && lost && !aside) { back=true; busy=shown=0; }     // it came just before its way was put back
    if(aside && (!wanted || !street)) end();
    // It has forgotten what it wrote (below); only at a word from the car's navigation does it look again
    if(asks && (have || aside)) asks=0;
    if(asks && forget && (int)(t-askAt)>=(int)Ask) { static const Words none={}; if(call(Forget,none)) { forget=false; ihu_log(L"[under] the road signs are thrown away"); } else if(++busy>Tries) forget=false; return; }
    if(asks && (int)(t-askAt)>=(int)Ask) { askAt=t; --asks; const bool good=tiles::post(L"ICDTbTInfoUpdated",0,tiles::Nothing,0,L"Guide"); if(!asks) ihu_log(L"[under] the HMI writes nothing of its own: %u",(unsigned)good); }
    if(back) {
        m=last;
        if(standing) m.w[Head+1]=Way;                         // away with our lines
        if(call(Area,m)) {
            back=standing=false;
            if(made) {
                have=made=false; openAt=askAt=t; asks=Asks; forget=true; busy=0;
                ihu_log(L"[under] the HMI is asked to write all anew: %u (1 is good)",(unsigned)tiles::post(L"ReLoadingDimDisplay",0,tiles::Nothing,0,L"DimManager"));
            }
        } else if(++busy>Tries) { back=false; ihu_log(L"[under] it could not be written again"); }
        return;
    }
    if(!wanted || (have ? !street : (int)(t-openAt)<(int)Patience)) return;
    if(!have) { nothing(last); have=street=made=true; ihu_log(L"[under] the HMI has written nothing here yet: the route does not wait for it"); }
    const unsigned told=guide::told_;
    if(!told || shown==told) return;
    if(standing && (int)(t-wroteAt)<(int)Often) return;       // the distance changes all the time
    if(!aside) { if(!divert()) return; ihu_log(L"[under] the place is ours"); }
    const guide::Words &r=guide::words[told&1];
    route(m,r,arrow(r.arrow),lanePicture(r));
    if(call(Spare,m)) { standing=true; shown=told; busy=0; wroteAt=t; static unsigned said; if(said<20) { ++said; ihu_log(L"[under] the route is written, %u, %u and %u letters, arrow %u, %u lanes",m.w[Lengths],m.w[Lengths+1],m.w[Lengths+2],r.arrow,m.w[Lengths+4] ? r.lanes : 0u); } }
    else if(++busy>Tries) { ihu_log(L"[under] the driver display does not take it"); tired=true; end(); }
}
static DWORD run(void*) {
    unsigned readAt=0; bool on=false,before=false,repaired=false;
    auto handler=(void*(*)(DWORD,LONG(*)(void**)))GetProcAddressW(LoadLibraryW(L"coredll.dll"),L"AddVectoredExceptionHandler");
    if(handler) handler(1,onCrash);
    while(!over) {
        if(!repaired && quiet::next) { repaired=true; repair(); }
        const unsigned t=GetTickCount();
        if(!readAt || (int)(t-readAt)>(int)Setting) { readAt=t|1; quiet::silent=cluster::one(cluster::Song)==cluster::Silent; on=cluster::one(cluster::Eta)==cluster::Below; const bool also=cluster::one(cluster::Lanes)!=0; if(also!=lanesToo) { lanesToo=also; shown=0; } }
        const bool want=on && quiet::shown && guide::told_!=0;
        if(want==before) step(want,on);                      // seen twice: a short break is no news
        before=want;
        Sleep(program ? Tick : 200);
    }
    for(int i=0;i<40 && (aside || back || asks);i++) { step(false,false); Sleep(Tick); }
    restore(); drop();
    return 0;
}
}
