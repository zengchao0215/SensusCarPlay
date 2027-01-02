#pragma once
// What the phone plays, for the driver display: title, artist and album. The HMI asks the radio's own CarPlay, DiPO.exe, for
// them, also while the phone is with us; it had nothing to say, as it asks the phone for them only in a session of its own.
// The question is a call without values in the radio's own library (NIPodSystemApdh::StartNowPlaying), and any program can put
// it. DiPO.exe then hears of each title and keeps it in the next of five places. Which place it reads for the HMI it only
// changes in a session of its own: so that one number is set here, as DiPO.exe would, and tiles.h has the HMI ask anew.
// The picture DiPO.exe fetches as well, and lays it in a shared memory, but only while its part for that counts as begun: that mark is
// set here, and taken away at the end. With it DiPO.exe would also mute the car's music by what the phone plays; the two values that
// lead there are kept at 0, as without a session. The HMI takes a title once: so it is told when the picture is there, as DiPO.exe does it.
// Only in the very DiPO.exe that quiet.h knows, in memory only, and never while it has a session of its own. The way was found
// by looking at how these programs behave; the code is our own. No title is in the report.
namespace title {
enum : unsigned { Places=5, First=0x2c, Size=0x30, Place=0x3c, Music=1,        // of a place: +4 what it holds
    Begun=8, State=0x18, Picture=0x1d, Plays=0x20, Ours=0x2d,        // of the manager: its part has begun; the picture 0 none, 1 on its way, 2 there; whose it was; the two for muting
    Settle=600, Late=4000,                               // ms: until a new title's picture is asked for; how long a title waits for it
    Wait=1000, Again=15000, Most=3 };                    // ms after the session began; until it is asked again; how often
static wchar_t mark[340];                                 // a file, there only while the radio's library is at work
static bool off,said;
static void *(*make)(void*); static int (*start)(void*);
alignas(8) static unsigned box[16];                       // the radio's object, with more room than it takes
static volatile unsigned busy;
static unsigned since,askAt,asks,told=~0u,seen=~0u,newAt,state=~0u;
static bool marked,bare;                                  // the mark is ours; the title was told without its picture
static void begin(const wchar_t *base) {
    wsprintfW(mark,L"%s",boot::in(base,L"title-try"));
    off=boot::there(mark);
    if(off) ihu_log(L"[title] the radio's library did not come back the last time: no titles");
}
// On a thread of its own: nobody knows how long the radio takes. Should it take the receiver with it, that happens once only.
static DWORD ask(void*) {
    const unsigned t=GetTickCount();
    boot::put(mark,1);
    HANDLE d=LoadLibraryW(L"NDeviceLib.dll");
    const struct { void *to; const wchar_t *name; } all[]={{&make,L"??0NIPodSystemApdh@@QAA@XZ"},{&start,L"?StartNowPlaying@NIPodSystemApdh@@QAA?AW4NIPOD_ER@NIPodSystemCommon@@XZ"}};
    bool good=true;
    for(auto &a:all) { void *p=d ? (void*)GetProcAddressW(d,a.name) : 0; if(!p) { good=false; ihu_log(L"[title] the radio has no %s",a.name); } memcpy(a.to,&p,sizeof p); }
    if(good) {
        if(!box[0]) make(box);
        const int e=start(box);
        ihu_log(L"[title] the phone is asked what it plays: %d (0 is good), %u ms",e,GetTickCount()-t);
    } else off=true;
    DeleteFileW(mark);
    __atomic_store_n(&busy,0u,__ATOMIC_RELEASE);
    return 0;
}
static bool read(unsigned at,void *to,unsigned n) { DWORD got=0; return at>=0x10000 && at<0x40000000 && quiet::readOf(quiet::program,(const void*)(size_t)at,to,n,&got) && got==n; }
static bool put(unsigned at,const void *v,unsigned n) { DWORD done=0; return quiet::writeOf(quiet::program,(void*)(size_t)at,v,n,&done) && done==n; }
// The mark goes with the phone. One left by a run of ours that was killed goes as well: without a session of its own DiPO.exe has none
static void unmark() {
    unsigned manager=0,face=0,m[3]; unsigned char own=1; const unsigned none=0;
    if(!quiet::program) return;
    if(!read(quiet::addresses.titleManager,&manager,4) || manager&3 || !read(manager,m,sizeof m) || !read(quiet::addresses.face,&face,4) || face&3 || m[1]!=face || !read(face+quiet::Own,&own,1)) return;
    if(!own && m[2]==1 && !put(manager+Begun,&none,4)) return;
    marked=false;
}
// On the thread of quiet.h, five times a second, while its program is there and known
static void step() {
    static bool looked;
    if(!quiet::shown) { since=asks=0; told=seen=state=~0u; bare=false; if(marked || (!looked && quiet::program)) { looked=true; unmark(); } return; }
    if(quiet::silent) { if(marked) unmark(); told=~0u; return; }        // nothing new for the HMI; chosen again, the song is told at once
    if(off || !quiet::program) return;
    const unsigned t=GetTickCount();
    if(!since) since=t|1;
    unsigned manager=0,face=0,m[12],place=0,holds=0; unsigned char own=1;
    if(!read(quiet::addresses.titleManager,&manager,4) || manager&3 || !read(manager,m,sizeof m) || !read(quiet::addresses.face,&face,4) || face&3 || !read(face+quiet::Own,&own,1) || !read(face+Place,&place,4)) return;
    // The manager knows its face, and its number is one of the places: else it is not what we think
    const unsigned now=m[3];
    if(m[1]!=face || m[0]&3 || now>=Places || place>=Places) { if(!said) { said=true; ihu_log(L"[title] not as we know it: %u, place %u and %u",(unsigned)(m[1]==face),now,place); } return; }
    if(own) { marked=false; return; }                     // its own session, and its own mark
    if(!read(m[0]+First+now*Size+4,&holds,4)) return;
    // Before the phone is asked: with the answer DiPO.exe fetches the picture that belongs to it. The one it had last it would not fetch again
    const unsigned one=1,none=0;
    if(m[2]!=1) { const bool good=put(manager+Picture,&none,1) && put(manager+Begun,&one,4); if(!marked) ihu_log(L"[title] the picture is wanted as well: %u (1 is good)",(unsigned)good); marked=good; }
    else marked=true;
    if(m[11]>>8&255) put(manager+Ours,&none,1);
    if(m[8]) put(manager+Plays,&none,4);
    if(m[6]!=state) { state=m[6]; ihu_log(L"[title] the picture: %u (0 none, 1 on its way, 2 there)",state); }
    if((int)(t-since)>=(int)Wait && !busy && asks<Most && (!asks || (holds!=Music && (quiet::source&255)==0x5d && (int)(t-askAt)>=(int)Again))) {
        askAt=t; ++asks; busy=1;
        HANDLE h=CreateThread(0,0,ask,0,0,0);
        if(h) CloseHandle(h); else { busy=0; ihu_log(L"[title] no thread, error %u",GetLastError()); }
    }
    // The title is written after its number: only what is still the same the next time counts
    const unsigned what=now|holds<<8|(m[7]&255)<<24;
    if(what!=seen) { seen=what; newAt=t|1; ihu_log(L"[title] place %u holds %u (1 is music), the HMI's is %u, the next is passed over: %u",now,holds,place,m[7]&255); return; }
    // Told already, but the picture took its time: once more
    const bool late=told==now && bare && state==2;
    if(!asks || holds!=Music || (told==now && !late)) return;
    const int age=(int)(t-newAt);
    if(age<(int)Settle || (state==1 && age<(int)Late)) return;
    const bool good=place==now || put(face+Place,&now,4);
    ihu_log(L"[title] a title for the driver display, place %u, %s: %u (1 is good), after %d ms",now,state==2 ? L"with its picture" : L"no picture",(unsigned)good,age);
    told=now; bare=state!=2;
    if(good) quiet::titles=quiet::titles+1;
}
}
