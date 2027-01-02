#pragma once
// The radio's tiles and its list of sources hear of CarPlay by events, which its own CarPlay, DiPO.exe, puts into a
// shared memory for the HMI. DiPO.exe holds them back until it has a session of its own, so the same events are put
// there by us, in the same way and under the same lock. The way was found by looking at how these programs behave;
// the code is our own.
//   the memory, behind its size: +0 room, +4 written, +8 read, +c 1 there is something, +10 the events one after the other:
//   the service and the event, each as its length and 16-bit letters filled up to 4 bytes; 0; what follows: 0 nothing, 1 a number, 3 a text
//   notifyActiveStatus: 0 there is a phone, 1 it has gone.   notifyMediaStatus: 0 another source, 1 plays, 2 pauses, 4 nothing there
//   UpdateSoundStatus: 0 none, 1 plays, 2 pauses.   UpdateFunctionAvailability, notifyStatusAreaUpdate, notifyDimMediaInfoUpdate:
//   the HMI is to ask DiPO.exe anew whether there is CarPlay, for its title, and for what the driver display shows of the music
namespace tiles {
enum : unsigned { Room=0x40000, Gone=4, Other=0, Plays=1, Pauses=2, Unknown=~0u };
static void *(*mutexMake)(void*),*(*signalMake)(void*); static int (*mutexOpen)(void*,const wchar_t*),(*lock)(const void*,unsigned),(*signalOpen)(void*,const wchar_t*,int);
static void (*unlock)(const void*),(*ring)(const void*);
alignas(8) static unsigned mutex[16],bell[16];            // objects of the radio's, with more room than they take
static volatile unsigned *queue;
static bool looked,usable;
static unsigned active=Unknown,media=Unknown,quietSince,turn,titles;
static bool library() {
    HANDLE s=LoadLibraryW(L"NStandardLib.dll"),c=LoadLibraryW(L"coredll.dll");
    HANDLE (*create)(HANDLE,void*,DWORD,DWORD,DWORD,const wchar_t*); void *(*map)(HANDLE,DWORD,DWORD,DWORD,DWORD);
    const struct { HANDLE from; void *to; const wchar_t *name; } all[]={{c,&create,L"CreateFileMappingW"},{c,&map,L"MapViewOfFile"},
        {s,&mutexMake,L"??0NProcSyncObject@@QAA@XZ"},{s,&mutexOpen,L"?Create@NProcSyncObject@@QAAHPB_W@Z"},{s,&lock,L"?SynchronizeStart@NProcSyncObject@@QBAHK@Z"},{s,&unlock,L"?SynchronizeEnd@NProcSyncObject@@QBAXXZ"},
        {s,&signalMake,L"??0NProcWaitObject@@QAA@XZ"},{s,&signalOpen,L"?Create@NProcWaitObject@@QAAHPB_WH@Z"},{s,&ring,L"?Notify@NProcWaitObject@@QBAXXZ"}};
    for(auto &a:all) { void *p=a.from ? (void*)GetProcAddressW(a.from,a.name) : 0; if(!p) { ihu_log(L"[tiles] the radio has no %s",a.name); return false; } memcpy(a.to,&p,sizeof p); }
    SetLastError(0);
    HANDLE h=create(INVALID_HANDLE_VALUE,0,4,0,0x100,L"UI_FUNCDB_QUEUE_EVENT");
    // Only a memory that is there already, and of the size we know
    const bool there=h && GetLastError()==183;
    unsigned *p=there ? (unsigned*)map(h,6,0,0,0) : 0;
    if(!p || p[1]!=Room) { ihu_log(L"[tiles] the radio's events are not there: %u, room %x",(unsigned)there,p ? p[1] : 0); if(!p && h) CloseHandle(h); return false; }
    mutexMake(mutex); signalMake(bell);
    if(!mutexOpen(mutex,L"UI_FUNCDB_QUEUE_SYNC_EVENT") || !signalOpen(bell,L"UI_FUNCDB_CLIENT_EVENTWAIT_NAME",0)) { ihu_log(L"[tiles] no lock, error %u",GetLastError()); return false; }
    queue=p+1;
    return true;
}
static unsigned put(unsigned *to,const wchar_t *s) {
    unsigned n=0;
    while(s[n]) ++n;
    const unsigned words=(n*2+3)/4;
    to[0]=n;
    for(unsigned i=0;i<words;i++) to[1+i]=(unsigned)(WORD)s[i*2]|(i*2+1<n ? (unsigned)(WORD)s[i*2+1]<<16 : 0);
    return 1+words;
}
enum : unsigned { Nothing=0, Number=1, Text=3 };          // what follows an event
static bool post(const wchar_t *event,unsigned value,unsigned kind=Number,const wchar_t *text=0,const wchar_t *from=L"DiPO") {
    unsigned m[48];
    unsigned n=put(m,from);
    n+=put(m+n,event); m[n++]=0; m[n++]=kind;
    if(kind==Number) m[n++]=value; else if(kind==Text) n+=put(m+n,text);
    bool good=false;
    // Whether it was got or not, it is let go of: that harms nobody, and a lock left by a dead program would be ours.
    if(lock(mutex,500)) {
        const unsigned at=queue[1];
        if(queue[0]==Room && !(at&3) && at<=Room-n*4) {
            for(unsigned i=0;i<n;i++) queue[4+at/4+i]=m[i];
            __atomic_store_n(&queue[1],at+n*4,__ATOMIC_RELEASE);
            __atomic_store_n(&queue[3],1u,__ATOMIC_RELEASE);
            good=true;
        }
    }
    unlock(mutex);
    if(good) ring(bell);
    ihu_log(L"[tiles] %s %u: %u (1 is good)",event,value,(unsigned)good);
    return good;
}
// A new title: the HMI is to ask. Two of its parts do: the place between the gauges, and the notice of a new song under the map. That one
// has a number of its own for the source, told to nobody else, and minds the titles of CarPlay only while it is CarPlay's. Up to 1.0.21 we
// set another one at times, and the HMI keeps it when our program is killed: then it was deaf for good. So CarPlay's is told once for
// each phone and with each new title, and only while CarPlay is the source.
enum : unsigned { Apple=0x41 };
static bool sure;                                         // this phone's number was told
static void hear() { sure=true; post(L"UpdateAudioSrcForNextSongEvent",Apple,Number,0,L"DIMChart"); }
static void play(unsigned now) {
    if(now==media) return;
    media=now;
    post(L"UpdateSoundStatus",now==Plays || now==Pauses ? now : 0);
    post(L"notifyMediaStatus",now);
    if((now==Plays || now==Pauses) && !quiet::silent) post(L"notifyDimMediaInfoUpdate",0,Nothing);
}
static bool ready() { if(!looked) { looked=true; usable=library(); } return usable; }
// here: a phone is with us. source: the car's source is CarPlay. music: the phone plays
static void step(bool here,bool source,bool music) {
    if(!here && active!=0) return;                        // nothing was told, nothing is taken back
    if(!ready()) return;
    // DiPO.exe answers otherwise now (quiet.h): the HMI is to ask
    if(!here) for(int i=0;i<12 && quiet::named;i++) Sleep(50);
    // The list of sources on the driver display is made once and kept. None of DiPO.exe's events has it made anew: only a few others do,
    // as when a phone is plugged in, and by then DiPO.exe may not have been answering for a phone yet: CarPlay was missing for good (logi37).
    // NotifyUpdateAppPaneAll is what the radio itself says when its apps have changed. It carries no value.
    if(turn!=quiet::turn) { turn=quiet::turn; post(L"notifyStatusAreaUpdate",0,Nothing); post(L"NotifyUpdateAppPaneAll",0,Nothing,0,L"FavouriteKey"); }
    if(!here || !source) sure=false;
    else if(!sure && !quiet::silent) hear();
    if(!here) { play(Gone); post(L"notifyActiveStatus",1); active=1; media=Unknown; return; }
    if(active!=0) { active=0; quietSince=0; post(L"UpdateFunctionAvailability",0,Text,L"IPodOut"); post(L"notifyStatusAreaUpdate",0,Nothing); post(L"notifyActiveStatus",0); }
    // DiPO.exe has a new title for the driver display (title.h)
    if(quiet::silent) titles=quiet::titles;
    if(titles!=quiet::titles) { titles=quiet::titles; if(source) hear(); post(L"notifyDimMediaInfoUpdate",0,Nothing); }
    // Between two titles there is no sound for a moment: that is no pause.
    const unsigned t=GetTickCount();
    if(music) quietSince=0; else if(!quietSince) quietSince=t|1;
    if(!source) { if(media!=Unknown) play(Other); }
    else if(music) play(Plays);
    else if(media!=Plays || (int)(t-quietSince)>1500) play(Pauses);
}
}
