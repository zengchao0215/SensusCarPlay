#pragma once
// Which app the radio's fourth tile belongs to. When CarPlay is chosen on the driver display, the HMI notes its own CarPlay
// there and hides our window without ending it (logi36): the driver is left with a tile that shows nothing. So once our window
// is on the screen again, the note is put back to what it was when our app was opened from the list of apps, and the HMI
// is told to look at that tile anew.
// The HMI keeps the four notes one after the other, each an app and, for apps like ours (100), its number among them. Only in the
// very program that was looked at: the object that holds them has to begin with the address known from it. In
// memory only; the HMI itself saves its tiles when the car is switched off, as it does after a tap on our icon.
namespace fourth {
enum : unsigned { Root=0x2a34a50, Kind=0x1f18d98, Buffer=0x18, Tile=3*8, OwnCarPlay=0x63, App=0x64, Often=500, Tries=20 };
static HANDLE hmi;
static bool never,trusted=true;                           // trusted: the driver has opened our app, not we
static bool taken;                                        // since we look, another app like ours was opened in the place of ours
static unsigned lookAt,mine,app,number,same,written;      // mine: our number, 0 not known; what was read last, and how often
static wchar_t file[340];
static bool get(unsigned at,void *to,unsigned n) { DWORD got=0; return at>=0x10000 && !(at&3) && quiet::readOf(hmi,(const void*)(size_t)at,to,n,&got) && got==n; }
static void drop() { if(hmi) CloseHandle(hmi); hmi=0; }
static bool find() {
    static programs::Process p;
    DWORD id=0;
    HANDLE h=quiet::snapshot(0x40000002,0);
    if(!h || h==INVALID_HANDLE_VALUE) return false;
    p.size=sizeof p;
    if(quiet::first(h,&p)) do { if(programs::same(p.exe,L"HMIManager.exe")) id=p.id; p.size=sizeof p; } while(!id && quiet::next(h,&p));
    quiet::done(h);
    return id && ((hmi=quiet::openOf(0,0,id)) || (hmi=quiet::openOf(0x1f0fff,0,id)));
}
// Where the four notes are, 0: not in this program
static unsigned place(unsigned (&note)[8]) {
    unsigned holder=0,object=0,kind=0,at=0;
    if(!get(Root,&holder,4) || !get(holder,&object,4) || !get(object,&kind,4)) return 0;
    if(kind!=Kind) { never=true; ihu_log(L"[fourth] another HMI, %x: its tiles are left alone",kind); return 0; }
    if(!get(object+Buffer,&at,4) || !get(at,note,sizeof note)) return 0;
    for(int i=0;i<3;i++) if(!note[i*2] || note[i*2]>0xff) return 0;           // map, media, phone: there is always something
    return note[6]<=0xff ? at : 0;
}
static void begin(const wchar_t *base) {
    wsprintfW(file,L"%sdata\\tile.bin",base);
    HANDLE h=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
    DWORD n=0; unsigned v=0;
    if(h==INVALID_HANDLE_VALUE) return;
    if(ReadFile(h,&v,4,&n,0) && n==4) mine=v;
    CloseHandle(h);
}
static void learn(unsigned v) {
    mine=v;
    ihu_log(L"[fourth] our app is number %u among the apps",v);
    HANDLE h=CreateFileW(file,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
    DWORD n=0;
    if(h==INVALID_HANDLE_VALUE) return;
    WriteFile(h,&v,4,&n,0); CloseHandle(h);
}
static void opened() { trusted=false; same=0; }           // by us: the note may be of any app
// Chosen on the driver display (reopen.h). The films of logi38 and logi39 show the radio's CarPlay in the tile while the note still says
// ours. To look at that one tile does nothing with an app like ours (logi39). To read all of them, as the HMI does it for another driver's
// profile, loads the tile of the noted app, and the HMI opens it. To be seen in the car.
static bool waiting;
static unsigned media;                                    // the app of the second tile, when the HMI was to read them all
static void reload() { waiting=true; lookAt=0; }
enum : unsigned { Nothing=0, One=1, All=2 };
// seen: our window is on the screen. What the HMI is to be told, once: to look at the fourth tile, or at all of them
static unsigned step(bool seen) {
    static unsigned note[8];
    const unsigned t=GetTickCount();
    if(never || !quiet::next || (lookAt && (int)(t-lookAt)<(int)Often)) return Nothing;
    lookAt=t|1;
    if(!hmi && !find()) return Nothing;
    const unsigned at=place(note);
    if(!at) { if(waiting) ihu_log(L"[fourth] after the choice the note cannot be read"); waiting=false; drop(); return Nothing; }
    if(note[6]!=app || note[7]!=number) {
        ihu_log(L"[fourth] the tile is of app %u, number %u (99 the radio's CarPlay, 100 one like ours)",note[6],note[7]);
        if(app) taken=note[6]==App && mine && note[7]!=mine;
        if(app) trusted=true;                             // somebody has put another one there, and it was not us
        app=note[6]; number=note[7]; same=0;
    }
    const bool now=waiting; waiting=false;
    if(now) {
        media=note[2];
        ihu_log(L"[fourth] after the choice the note says app %u, number %u; ours is %u; the tile for media is of app %u, number %u",app,number,mine,note[2],note[3]);
        if(app==App && mine && number==mine) return All;
    } else {
        if(!seen) { same=0; return Nothing; }
        if(++same<3) return Nothing;                        // for a second
    }
    if(!now && app==App && number && trusted && number!=mine) learn(number);
    if(app!=OwnCarPlay || !mine || written>=Tries) return Nothing;
    // The number first: with the radio's CarPlay it says nothing
    const unsigned v[2]={mine,App}; DWORD n=0;
    ++written;
    const bool good=quiet::writeOf(hmi,(void*)(size_t)(at+Tile+4),&v[0],4,&n) && n==4 && quiet::writeOf(hmi,(void*)(size_t)(at+Tile),&v[1],4,&n) && n==4;
    ihu_log(L"[fourth] the tile is given back to our app: %u (1 is good)",(unsigned)good);
    if(good) { app=App; number=mine; } else written=Tries;
    same=0;
    return !good ? Nothing : now ? All : One;
}
}
