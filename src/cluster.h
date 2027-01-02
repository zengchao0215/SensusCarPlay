#pragma once
// What the driver display shows of the phone's map, as chosen in the settings. The app writes it down, the receiver reads it each time
// a phone asks what we are, also one that has been waiting since the car started, and again when the app says that something was chosen (live).
// The phone draws all of it. The names in the address are those LIVI uses, and maneuverLayout from what luka-dev/mib2q-carplay-rgi and
// harman-f/mhi2_altscreen_carplay have found out. Apple Maps and Google Maps follow the zoom, Waze does not.
namespace cluster {
// View: 3 is what plays in place of the map, drawn by the phone as well. Its address is one the phone offers for this display itself (luka-dev).
// Eta: 0 no arrival time, 1 the phone draws it on the map, 2 it stands under the map with the next turn (guide.h, under.h), 3 as it is set in the phone
// 6 and 7 were the speed limit sign and the compass: their places in the file stay empty. Place: 1 the directions and the middle of the map higher, 2 lower. Text: 1 smaller, 2 larger.
// Lanes: 1 the lanes stand under the map as well, with Eta 2
// Wheel: 1 the steering wheel is on the right. It is for both displays, and kept here because the phone is told it at the same moment
enum : unsigned { View=0, Side=1, Eta=2, Size=3, Zoom=4, Song=5, Gone=6, Gone2=7, Place=8, Text=9, Lanes=10, Wheel=11, Silent=3, Count=12, Middle=5, Below=2, Music=3 };        // Zoom: 0 to 10, Middle is the app's own. Song: 0 the radio's own notice of a new one, 3 not even that (title.h). 1 and 2 kept it under the map all the time, up to 1.0.21: read as 0.
static const unsigned char Most[Count]={3,3,3,2,10,3,2,2,2,2,1,1},Usual[Count]={0,0,1,0,Middle,0,0,0,0,0,0,0};
static unsigned char now[Count]={0,0,1,0,Middle,0,0,0,0,0,0,0};
static bool below;                                       // whether the route can stand under the map. Not over the cable: the phone refuses it there, so it is not in the settings
static const wchar_t *home;                               // our folder in the radio; none: the usual
static const wchar_t *file() { static wchar_t w[340]; wsprintfW(w,L"%sdata\\map-view",home); return w; }
static bool usual() { for(unsigned i=0;i<Count;i++) if(i!=Song && i!=Wheel && now[i]!=Usual[i]) return false; return true; }
static void load(unsigned char (&to)[Count]) {
    for(unsigned i=0;i<Count;i++) to[i]=Usual[i];
    if(!home) return;
    HANDLE h=CreateFileW(file(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
    if(h==INVALID_HANDLE_VALUE) return;
    unsigned char got[Count]; DWORD n=0;
    const bool ok=ReadFile(h,got,Count,&n,0) && n>=Song;    // before 1.0.20 there was no Song, and up to 1.0.21 nothing behind it
    CloseHandle(h);
    for(unsigned i=0;ok && i<n;i++) if(got[i]>='A' && got[i]-'A'<=(int)Most[i]) to[i]=(unsigned char)(got[i]-'A');
    if(to[Song]!=Silent) to[Song]=0;
    to[Gone]=to[Gone2]=0;
    if(!below) { if(to[Eta]==Below) to[Eta]=Usual[Eta]; to[Lanes]=0; }     // kept by a version that had it
}
static void read() { load(now); }
// One of them as it is in the file now, for a thread of its own
static unsigned one(unsigned what) { unsigned char v[Count]; load(v); return v[what]; }
// The app's side. False: it could not be written down, so it stays as it was
static bool set(unsigned what,unsigned value) {
    if(!home || what>=Count || what==Gone || what==Gone2 || value>Most[what] || (what==Song && value && value!=Silent) || (!below && ((what==Eta && value==Below) || (what==Lanes && value)))) return false;
    read();
    unsigned char all[Count]; DWORD n=0;
    for(unsigned i=0;i<Count;i++) all[i]=(unsigned char)('A'+(i==what ? value : now[i]));
    HANDLE h=CreateFileW(file(),GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
    if(h==INVALID_HANDLE_VALUE) return false;
    const bool ok=WriteFile(h,all,Count,&n,0) && n==Count && FlushFileBuffers(h);
    CloseHandle(h);
    if(ok) now[what]=(unsigned char)value;
    return ok;
}
// The phone draws this many points, and we make the 640 x 480 of the display out of them (plane.h): more points, smaller directions and
// more of the map. The millimetres grow with them, or the phone would only draw everything finer.
static unsigned width() { static const unsigned short w[]={640,720,800}; return w[now[Size]]; }
static unsigned of(unsigned v) { return (v*width()+320)/640; }
// How large the phone believes the picture to be: the smaller, the larger it draws letters and directions
static unsigned millimetres(unsigned v) { static const unsigned char quarters[]={4,5,3}; return (of(v)*quarters[now[Text]]+2)/4; }
// The part it keeps free for the directions. Shorter at the one end, its middle moves to the other
static unsigned top() { return of(now[Place]==2 ? 86 : 42); }
static unsigned high() { return of(now[Place] ? 326 : 370); }
static const char *url() {
    if(now[View]==Music) return "nowplaying://";
    static char all[160];
    static const char *const view[]={"","/map","/instructioncard"},*const eta[]={"no","yes","no","user"},*const side[]={"","&maneuverLayout=leftAligned","&maneuverLayout=rightAligned","&maneuverLayout=topAligned"};
    unsigned n=0;
    const char *const parts[]={"maps:/car/instrumentcluster",view[now[View]],"?showCompass=no&showETA=",eta[now[Eta]],"&showSpeedLimit=user",now[View] ? "" : side[now[Side]]};
    for(const char *part:parts) while(*part) all[n++]=*part++;
    all[n]=0;
    return all;
}
// With what it is to begin: always a map, for an address it does not know might leave the display black. What plays is asked for right after that
static const char *first() { return now[View]==Music ? "maps:/car/instrumentcluster/map" : url(); }
// Chosen while a phone is with us. True: it has to be told the address anew. Some things are settled when it connects and stay as they are:
// the picture with its size, its free part and its millimetres, and whether the phone tells us of its route
static bool live() {
    static char before[160]; unsigned char to[Count];
    const char *u=url(); for(unsigned i=0;i<sizeof before;i++) before[i]=u[i];
    load(to);
    to[Size]=now[Size]; to[Place]=now[Place]; to[Text]=now[Text]; to[Wheel]=now[Wheel]; if(to[Eta]==Below) to[Eta]=now[Eta];
    for(unsigned i=0;i<Count;i++) now[i]=to[i];
    u=url(); for(unsigned i=0;;i++) { if(u[i]!=before[i]) return true; if(!u[i]) return false; }
}
// Directions alone and what plays are windows of their own in the phone. With the address only, they came after the next connection (directions)
// or as a black picture (what plays), so the window that is open is closed first. Between the map with and without directions the address does.
static bool another(unsigned was,unsigned is) { return was!=is && (was>1 || is>1); }
enum : unsigned { Closed=400 };                           // ms from closing the one to asking for the other
// ---- the zoom: the phone only knows steps, says nothing of where it stands, and begins with its own each time. Steps that come too early
// or too fast are lost (CrEaK/mh2p-cluster).
enum : unsigned { First=6000, Pace=600 };
static unsigned begun,lastStep;
static int stands;                                        // where the zoom is by our steps, from the phone's own
static bool asked,stepped;
static void restart() { begun=0; stands=0; asked=stepped=false; }
// 0: nothing to do, 1: the address once more, 2 nearer, 3 further away. pictures: how many of the map have come
static unsigned due(unsigned pictures,unsigned t) {
    if(!pictures) return 0;
    if(!begun) begun=t|1;
    if(!asked) { asked=true; if(!usual()) return 1; }      // seen elsewhere: some phones take the choice only from this, not from the first address
    if(now[View]==Music) return 0;                         // no map that could be zoomed
    const int want=(int)now[Zoom]-(int)Middle;
    if(stands==want || (int)(t-begun)<(int)First || (stepped && (int)(t-lastStep)<(int)Pace)) return 0;
    lastStep=t; stepped=true;
    if(stands<want) { ++stands; return 2; }
    --stands; return 3;
}
}
