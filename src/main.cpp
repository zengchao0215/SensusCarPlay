/* SPDX-License-Identifier: MIT
 * The view program of a tile app on the unit: QtArbiter starts it, it opens a see-through Qt window over the whole
 * screen, answers the HMI, and tells qml/main.qml where to draw. The app itself is that QML file.
 *
 * What the HMI expects was learnt from sls13n's sensus-sdk and sensus-capture and from aaayd's SensusDoom; this code is
 * written anew. No Volvo files and no Qt headers are needed to build it. It is the host of apps/slint-showcase without
 * the drawing. */
#include "qt51.h"
// Read the same integer declarations as the Qt 5.1 script import.
namespace action {
#define var constexpr int
#include "../qml/actions.js"
#undef var
}

enum { SCREEN_W = 768, SCREEN_H = 1024 };

void operator delete(void *) noexcept {}                 /* Qt objects here live as long as the process */
void operator delete(void *, unsigned int) noexcept {}

static wchar_t g_dir[260], g_base[260];                  /* "\HDD3\Qt\0x000000E7\app\" and the folder above it */
#include "shared.h"
#include "decoder.h"
#include "paint.h"
#include "input.h"
#include "export.h"
#include "live.h"
#include "wipe.h"
#include "boot.h"
#include "cluster.h"
#define ihu_log(text,...) ihu_log(L"%u " text,GetTickCount(),##__VA_ARGS__)
#include "voice.h"
#include "night.h"
#include "libraries.h"
#include "full.h"
#include "only.h"
#undef ihu_log
static QString text(const wchar_t *s) { return QString::fromWCharArray((const ushort_t *)s, (int)ihu_wcslen(s)); }

static struct {
  void (*construct)(void *);
  void (*will_done)(const void *, int);
  void (*did_done)(const void *, int);
  void (*full_screen)(const void *);
  void (*describe)(void *, void *name, void *spoken, void *icon, int slider, unsigned, unsigned, unsigned, int);
} ivi;
class SystemUi { public: Layout layout() const; };       /* only to get a method call that returns a struct */
typedef Layout (SystemUi::*LayoutFn)() const;
static LayoutFn ivi_layout;
static void *sysui;

static bool load_ivi()
{
  HANDLE dll = LoadLibraryW(L"IVIExtension.dll");
  if (!dll) { ihu_log(L"[host] IVIExtension.dll: error %u", GetLastError()); return false; }
  void *layout = 0;
  const struct { void **to; const wchar_t *name; } want[] = {
    { (void **)&ivi.construct, L"??0QIVIBuiltInSystemUI@@QAA@XZ" },
    { &layout, L"?getWidgetAttribute@QIVIBuiltInSystemUI@@QBA?AUSystemUI_LayoutInfo@@XZ" },
    { (void **)&ivi.will_done, L"?reportWillSetWidgetStateCompleted@QIVIBuiltInSystemUI@@QBAXW4PausingResult@1@@Z" },
    { (void **)&ivi.did_done, L"?reportDidSetWidgetStateCompleted@QIVIBuiltInSystemUI@@QBAXW4DrawingResult@1@@Z" },
    { (void **)&ivi.full_screen, L"?requestFullScreenView@QIVIBuiltInSystemUI@@QBAXXZ" },
    { (void **)&ivi.describe, L"?registerAppDescriptions@QIVIBuiltInSystemUI@@QAAXVQString@@00W4SliderType@1@III_N@Z" },
  };
  for (unsigned i = 0; i < sizeof want / sizeof *want; i++)
    if (!(*want[i].to = GetProcAddressW(dll, want[i].name))) { ihu_log(L"[host] IVIExtension.dll has no %s", want[i].name); return false; }
  static_assert(sizeof ivi_layout == sizeof layout, "a plain method pointer");
  memcpy(&ivi_layout, &layout, sizeof layout);
  sysui = ihu_alloc(1024);                               /* the real object is far smaller */
  ivi.construct(sysui);
  return true;
}

/* The collapsed tile shows a name and picture that the app gives. The unit would draw them over the open app too, so
 * there they are cleared. The called function takes over the three strings and frees them. */
static void describe(bool collapsed)
{
  wchar_t icon[300];
  void *s[3];
  wsprintfW(icon, L"%stile.png", g_dir);
  new (&s[0]) QString(text(collapsed ? L"SensusCarPlay" : L""));
  new (&s[1]) QString(text(L""));
  new (&s[2]) QString(text(collapsed ? icon : L""));
  ivi.describe(sysui, &s[0], &s[1], &s[2], 0, 0, 0, 0, 0);
}

// ---- the middle screen's way into the decoder
static hw::Counter watching;                             // the phone is visible, in either layout
alignas(8) static unsigned char work[projection::LiveInput::Room+projection::Queue::Capacity];
static projection::LiveInput input(work);
static bool resumed=true;
static bool never() { return false; }
static bool mainPaused() { if(hw::motion.takes.get()) return false; resumed=true; return true; }
static void mainWant() { shared::area->wantMain=1; }
static const hw::Byte *mainPeek(hw::U &n,hw::U &w,hw::U &h,bool) {
  if(resumed) { resumed=false; input.attach(shared::area); mainWant(); }
  if(!input.step(GetTickCount())) return 0;
  hw::motion.inputTag=input.queue.tag;
  n=input.size;
  if(projection::inspect(input.data,n).mask&projection::NalSps) { w=(unsigned)input.w; h=(unsigned)input.h; }
  return input.data;
}
static void mainPop() { input.prepared=false; }
static void startDecoder() {
  hw::ended.put(0); hw::broken.put(0); resumed=true;
  hw::source={never,mainPaused,mainPeek,mainPop,mainWant,hw::native::clear};
  HANDLE h=CreateThread(0,0,hw::run,0,0,0);
  if(h) CloseHandle(h); else { ihu_log(L"[host] no thread for the decoder, error %u",GetLastError()); hw::ended.put(0x10000|116); }
}

// The report goes to the stick on a thread of its own: a slow stick would hold up the window, which also has to answer the radio
namespace saver {
enum { Idle=0, Working=1, Done=2 };
static volatile int state; static unsigned result;
static DWORD __stdcall run(void*) { result=stick::run(g_base); __atomic_store_n(&state,(int)Done,__ATOMIC_RELEASE); return 0; }
static bool start() {
  state=Working;
  HANDLE h=CreateThread(0,0,run,0,0,0);
  if(h) CloseHandle(h); else { ihu_log(L"[host] no thread for the stick, error %u",GetLastError()); state=Idle; }
  return h!=0;
}
}
/* ---- the object that gets Qt's signals ---- */

// Qt 5.1 metadata: last two slots take an int and no arguments respectively.
#define NAMES "TileShell\0onWill\0\0onDid\0onFrame\0onFull\0onProbe\0onDraw"
#define ENTRY(i, at, n) { -1, n, 0, 8 * 16 - i * 16 + at }
static const struct { QByteArrayData d[8]; char s[sizeof NAMES]; } tile_strings = {
  { ENTRY(0,0,9), ENTRY(1,10,6), ENTRY(2,17,0), ENTRY(3,18,5), ENTRY(4,24,7), ENTRY(5,32,6), ENTRY(6,39,7), ENTRY(7,47,6) }, NAMES };
static const unsigned tile_data[] = {
  7,0,0,0,6,14,0,0,0,0,0,0,0,0,
  1,0,44,2,0x0a, 3,0,45,2,0x0a, 4,0,46,2,0x0a, 5,0,47,2,0x0a,
  6,1,48,2,0x0a, 7,0,51,2,0x0a,
  43,43,43,43,43,2,2,43,0 };
static void tile_metacall(QObject *o, QMetaObject::Call c, int id, void **a);
extern const QMetaObject *const object_meta __asm__("__imp_?staticMetaObject@QObject@@2UQMetaObject@@B");
static QMetaObject tile_meta = { 0, &tile_strings, tile_data, tile_metacall, 0, 0 };

enum { COLLAPSED = 2, TILE = 3, FULL = 4 };              /* Layout.state */

class TileShell : public QObject {
public:
  explicit TileShell(QQuickView *v) : QObject(0), view(v), last(), shown(false), described(0), frames(0), settle(0), blank(0) {}
  const QMetaObject *metaObject() const override { return &tile_meta; }
  int qt_metacall(QMetaObject::Call c, int id, void **a) override
  {
    id = QObject::qt_metacall(c, id, a);
    if (id >= 0 && c == QMetaObject::InvokeMetaMethod) { if (id < 6) tile_metacall(this, c, id, a); id -= 6; }
    return id;
  }

  // The buttons for play, next and previous come as keys, to the app that has the car's sound. After shell.cpp of
  // SensusAndroidAutoPlus by aaayd. At times only the end of a press is told.
  int pressed=0; unsigned keysLogged=0;
  bool eventFilter(QObject *,QEvent *e) override {
    const int type=e->type();
    if(type!=QEvent::KeyPress && type!=QEvent::KeyRelease) return false;
    QKeyEvent *k=reinterpret_cast<QKeyEvent*>(e);
    const int code=k->key(),key=code==0x01000080 || code==0x01000085 || code==0x01000086 ? 3 : code==0x01000083 ? 4 : code==0x01000082 ? 5 : 0;
    if(keysLogged++<200) ihu_log(L"[host] key %x %s",code,type==QEvent::KeyPress ? L"down" : L"up");
    if(!key) return false;
    if(k->isAutoRepeat()) return true;
    const bool now=type==QEvent::KeyPress || pressed!=key;
    pressed=type==QEvent::KeyPress ? key : 0;
    if(now && shared::area && shared::area->status.now) shared::press((unsigned)key);
    return true;
  }

  /* A change of place begins, or only a swipe: agree, and stay visible until it is known how it ends. */
  void onWill() {
    whole.begins(GetTickCount()); described = 0; settle = SETTLE;
    if(shown && dynamic()) { hw::willAt.put(whole.moveAt|1); view->as<QQuickWindow>()->update(); }
    ivi.will_done(sysui, 1 /* no capture */);
  }
  void endMove() {
    if(hw::willAt.take()) view->as<QQuickWindow>()->update();
    look();
  }
  /* It is done. Answer at once: waiting for a new frame leaves the unit's spinner up. */
  void onDid() { whole.ends(); endMove(); ivi.did_done(sysui, 0 /* drawn */); settle = SETTLE; }
  void onFrame() { if (!frames++) ihu_log(L"[host] first frame"); }
  void askFull() { ihu_log(L"[host] asking for full screen, %u", whole.asked); if (sysui) ivi.full_screen(sysui); }
  void onFull() { whole.touched(GetTickCount()); if (whole.ask(GetTickCount())) askFull(); }

  check::Status seen={};
  DWORD readAt=0,changedAt=0;
  int running=0;                                         // 1 checking, 2 done, 3 gone without a word, 4 did not start
  void state(int s) { running=s; set("running",s); }
  void publish() {
    const struct { const char *name; unsigned value; } all[]={
      {"ms",seen.ms},{"step",seen.step},{"problem",seen.problem},{"wall",seen.wall},{"shownToPhone",seen.shown},{"phone",seen.phone},{"asked",seen.asked},
      {"joined",seen.joined},{"paired",seen.paired},{"verified",seen.verified},{"chip",seen.chip},{"session",seen.session},{"offers",seen.offers},{"live",seen.live},
      {"mainPictures",seen.main},{"mainWidth",seen.mainWidth},{"mainHeight",seen.mainHeight},{"mapPictures",seen.map},{"mapWidth",seen.mapWidth},{"mapHeight",seen.mapHeight},
      {"exported",seen.exported},{"now",seen.now},{"mapDecoder",seen.decoder},{"mapDrawn",seen.drawn},{"mapDisplay",seen.display},{"soundKind",seen.soundKind},{"sounded",seen.sounded}};
    for(auto &v:all) set(v.name,(int)v.value);
  }
  void readStatus() {
    const DWORD now=GetTickCount();
    if(running>1 || now-readAt<500) return;
    readAt=now;
    const check::Status s=shared::area ? shared::area->status : check::Status{};
    if(s.magic==check::Magic && (s.run!=seen.run || s.ms!=seen.ms || s.step!=seen.step)) {
      const bool first=!seen.magic;
      seen=s; changedAt=now; publish();
      if(s.step==check::StepDone) state(2); else if(running!=1 && !first) state(1);
    }
    if(running==1 && now-changedAt>15000) {
      state(3);
      // It cannot end its sound and the microphone any more, nor put back what it has changed on the driver display (mend() in receiver.cpp)
      shared::hush();
      static wchar_t path[320],word[]=L"by-app mend";
      wsprintfW(path,L"%sSensusCarPlayReceiver.exe",g_dir);
      if(!ihu_spawn(path,word)) ihu_log(L"[host] nothing can be put back, error %u",GetLastError());
    }
  }
  // The Bluetooth test: 0 none, 1 it works, 2 it is over, 3 gone without a word
  int blue=0; DWORD blueAt=0; unsigned blueBeat=0;
  void readBlue() {
    if(!shared::area) return;
    auto &b=shared::area->blue;
    if(blue!=1) { if(blue || !b.beat || b.done) return; blue=1; blueAt=GetTickCount(); }      // one that an earlier window has started
    if(b.beat!=blueBeat) { blueBeat=b.beat; blueAt=GetTickCount(); }
    if(__atomic_load_n(&b.done,__ATOMIC_ACQUIRE)) blue=2; else if(GetTickCount()-blueAt>15000) { blue=3; shared::area->stop=1; }
    if(blue==1 && running>1) b.stop=1;
    set("hotspot",(int)b.hotspot); set("knocks",(int)b.knocks); set("far",(int)b.far);
    set("blueStep",(int)b.step); set("blueError",(int)b.error); set("blue",blue);
  }
  unsigned currentArea() const { return shared::area ? __atomic_load_n(&shared::area->confirmed,__ATOMIC_ACQUIRE) : 0; }
  bool dynamic() const {
    const unsigned area=currentArea();
    return shared::area && shared::area->status.now && (area==shared::Whole || area==shared::Tile);
  }
  // The picture for the tile, as large as it fits below our title (shared.h)
  void position(bool tile) {
    int w=place.w,h=place.h,y=0;
    if(tile) {
      const int high=(w*shared::TileHeight+shared::Canvas/2)/shared::Canvas;
      if(high<=h) h=high; else w=(h*shared::Canvas+shared::TileHeight/2)/shared::TileHeight;
      y=(place.h-h)/2;
      set("videoWidth",w); set("videoHeight",h); set("videoY",y);
    }
    const int x=(place.w-w)/2;
    hw::where=hw::Rect{place.x+x,SCREEN_H-place.y-y-h,w,h};
    hw::tile.put(tile);
    set("tileVideo",tile);
  }
  bool settings=false, settingsPending=false;
  void watch() {
    const unsigned confirmed=currentArea();
    const bool animate=(confirmed==shared::Whole || confirmed==shared::Tile) && (shared::tag()&3);
    const bool tile=last.state==TILE && (animate || confirmed==shared::Tile);
    const bool live=shared::area && running==1 && shown && !held() && shared::area->status.now && !hw::ended.get() && !hw::broken.get();
    const auto video=shared::mainVideo(!live ? shared::Hidden : last.state==TILE ? shared::Tile : shared::Whole,confirmed);
    // Keep the black video surface behind the scaled picture. The phone
    // only gets touches when it agrees with the radio and the fade is over.
    hw::animate.put(animate && video.decode);
    const bool picture=!settings && (video.show || (animate && video.decode));
    // How much of the picture is shown, and what a touch at the right edge stands for. A phone without areas uses all of it
    const int across=tile || (shared::area && shared::area->status.mainWidth==shared::Canvas && shared::area->across==shared::Canvas) ? shared::Canvas : shared::MainWidth;
    if(across!=touchWide) { touchWide=across; hw::across.put(across); set("touchWide",across); }
    if(shown && (picture && tile)!=(hw::tile.get()!=0)) position(picture && tile);
    hw::motion.takes.put(video.decode);
    if(picture!=(watching.get()!=0)) {
      watching.put(picture);
      set("playing",picture);
      view->as<QQuickWindow>()->update();
      ihu_log(picture ? L"[host] CarPlay on the screen" : L"[host] CarPlay off the screen, %u pictures drawn",hw::motion.drawn.get());
    } else if(video.decode && (hw::motion.ready.get()==hw::Motion::Fresh || hw::redraw.get())) view->as<QQuickWindow>()->update();
    const int bad=(int)(hw::broken.get() ? hw::broken.get() : hw::ended.get()&0xffff);
    if(bad!=mainError) { mainError=bad; set("mainError",bad); }
    const int mute=shared::area ? (int)shared::area->soundError : 0;
    if(mute!=soundError) { soundError=mute; set("soundError",mute); }
  }
  int mainError=0,touchWide=0,soundError=0;
  // CarPlay shall be seen: it was chosen on the driver display (reopen.h), or a phone has come
  unsigned fullSeen=0; DWORD fullAgain=0; bool phone=false;
  // "Start with the car". The radio opens an app that was in the fourth tile by itself, and it listens then, too. A receiver
  // that works already is seen within a second.
  DWORD autoAt=0;
  void automatic() {
    const DWORD now=GetTickCount();
    if(autoAt && (int)(now-autoAt)>=0) {
      autoAt=0;
      const bool serving=shared::area && shared::area->serving && (int)(now-shared::area->serving)<5000;
      const int how=boot::opened(g_base,g_dir,serving);
      set("autoStart",how==1); set("autoFailed",how==2 ? 2 : 0);
      if(how==1 && !running && blue!=1) { ihu_log(L"[host] start with the car: listening for the phone"); onProbe(action::Connect); }
    }
    if(!shared::area) return;
    const bool with=running==1 && shared::area->status.now;
    tellOnly();
    if(with && !phone && !held()) {
      if(dynamic()) { whole.there(); whole.cameAt=0; }
      else whole.came(now);
    }
    const unsigned request=__atomic_exchange_n(&shared::area->viewRequest,0u,__ATOMIC_ACQ_REL);
    if(request && shown && with && !held()) {
      settingsPending=request==shared::OpenSettings;
      if(last.state==TILE && dynamic()) onFull();
    }
    // Wait for the radio to expand a live tile and for QML to know the phone is connected.
    if(!shown || !with || (last.state==TILE && !whole.left && !whole.moving)) settingsPending=false;
    if(settingsPending && last.state==FULL && seen.now) {
      settingsPending=false;
      set("page",1);
    }
    phone=with;
    const unsigned asks=shared::area->wantFull;
    if(asks!=fullSeen) {
      fullSeen=asks;
      allow(true);
      ihu_log(L"[host] CarPlay shall come forward, state %u",last.state);
      if(last.state==TILE) whole.touched(now); else if(last.state!=FULL) { askFull(); fullAgain=(now+1200)|1; }
    }
    if(fullAgain && (int)(now-fullAgain)>=0) { fullAgain=0; if(last.state!=FULL && last.state!=TILE) askFull(); }
  }
  // "Driver display only" (only.h)
  bool mapOnly=false; int heldTold=-1;
  bool held() const { return only::held(mapOnly,shared::area ? shared::area->allowed : 0); }
  void tellOnly() { const int now=held(); if(now!=heldTold) { heldTold=now; set("held",now); } }
  void allow(bool yes) { if(shared::area) shared::area->allowed=yes; tellOnly(); }
  void showMap() { static const char *const names[]={"mapView","mapSide","mapEta","mapSize","mapZoom","mapSong",0,0,"mapPlace","mapText","mapLanes","wheelSide"}; for(unsigned i=0;i<cluster::Count;i++) if(names[i]) set(names[i],(int)cluster::now[i]); }
  void showLibraries() { set("libraryDone",(int)libraries::done); set("libraryCount",(int)libraries::count); set("libraryKept",(int)libraries::kept); set("libraryCopying",(int)libraries::copying); set("libraries",(int)libraries::state); }
  void onProbe(int what) {
    if(what>=action::Touch) {
      const unsigned area=currentArea();
      if(shared::area && watching.get() && !hw::blockTouch.get() &&
         (!area || area==(last.state==TILE ? shared::Tile : shared::Whole))) shared::touch((unsigned)what&0xffffff);
      return;
    }
    if(what==action::ShowSettings || what==action::HideSettings) { settings=what==action::ShowSettings; watch(); return; }
    if(libraries::state==libraries::Working || saver::state) return;
    if(what==action::CopyPrograms) { if(running!=1 && blue!=1) { libraries::start(g_base); showLibraries(); } return; }
    if(what==action::EnableAutoStart || what==action::DisableAutoStart) {
      const bool done=boot::set(g_base,g_dir,what==action::EnableAutoStart),now=boot::wanted(g_base);
      ihu_log(L"[host] start with the car: %s%s",now ? L"on" : L"off",done ? L"" : L", it could not be changed");
      set("autoStart",now); set("autoFailed",!done); autoAt=0;
      if(what==action::EnableAutoStart && done && running!=1 && blue!=1) onProbe(action::Connect);      // from now on, not only from the next start
      return;
    }
    if(what==action::EnableLiveTile || what==action::DisableLiveTile) {
      if(running==1 || blue==1) return;
      const wchar_t *file=boot::in(g_base,L"tile-video");
      if(what==action::EnableLiveTile) boot::put(file,1); else DeleteFileW(file);
      set("resizeEnabled",boot::there(file));
      return;
    }
    if(what==action::EnableMapOnly || what==action::DisableMapOnly) {
      // The driver display only (only.h), also while a phone is with us
      const wchar_t *file=boot::in(g_base,L"map-only");
      if(what==action::EnableMapOnly) boot::put(file,1); else DeleteFileW(file);
      mapOnly=boot::there(file);
      whole.there(); whole.cameAt=0; fullAgain=0;          // what is still being asked for by itself
      ihu_log(L"[host] CarPlay on the driver display only: %s",mapOnly ? L"on" : L"off");
      set("mapOnly",mapOnly); allow(false);
      return;
    }
    if(what==action::ShowCarPlay) { ihu_log(L"[host] CarPlay is wanted on the centre screen"); allow(true); return; }
    if(what==action::ThemeAuto || what==action::ThemeLight || what==action::ThemeDark) {
      const unsigned mode=what==action::ThemeAuto ? night::Auto : what==action::ThemeLight ? night::Light : night::Dark;
      if(night::selectMode(g_base,mode)) set("theme",mode);
      else ihu_log(L"[host] could not save the CarPlay theme");
      return;
    }
    if(what>=action::DriverDisplay) {
      // What the driver display shows (cluster.h): 16 codes for each setting, starting with View
      const unsigned k=(what-action::DriverDisplay)>>4,v=what&15;
      ihu_log(L"[host] setting %u: %u, %s",k,v,cluster::set(k,v) ? L"kept" : L"NOT kept");
      if(shared::area) __atomic_add_fetch(&shared::area->chosen,1u,__ATOMIC_RELEASE);
      showMap();
      return;
    }
    if(what==action::MediaOutput || what==action::LegacyOutput) {
      // The way music is played (voice.h), kept for the next start
      const wchar_t *file=boot::in(g_base,L"music-old");
      if(what==action::LegacyOutput) boot::put(file,4); else DeleteFileW(file);
      voice::old=boot::there(file);
      ihu_log(L"[host] music goes %s",voice::old ? L"the old way" : L"to the output for media");
      set("oldMusic",voice::old);
      return;
    }
    if(what==action::SaveReport) { set("exported",saver::start() ? 4 : 3); return; }     // 4: it goes on
    if(what==action::Stop) { if(shared::area) shared::area->stop=1; return; }
    if(what==action::WirelessTest) {
      if(!shared::area) return;
      if(blue==1) { shared::area->blue.stop=1; return; }
      if(running==1) return;
    }
    if(blue==1) return;
    if(what==action::ClearData) {
      // Not while a receiver works, also one that this app has not noticed yet.
      if(running==1 || (!running && shared::area && shared::area->status.step && shared::area->status.step!=check::StepDone)) return;
      ihu_log_end();
      const unsigned left=wipe::run(g_base);
      if(shared::area) { shared::clear(); memset(shared::area->sound,0,sizeof shared::area->sound); memset(shared::area->mic,0,sizeof shared::area->mic); shared::area->status=check::Status{}; }
      seen=check::Status{};
      publish(); state(0);
      set("wiped",left ? 2 : 1);
      return;
    }
    if((what!=action::Connect && what!=action::WirelessTest) || running==1) return;
    const bool air=what==action::WirelessTest;
    set("wiped",0); blue=0; set("blue",0);
    wchar_t path[320];
    if(!shared::area) { state(4); return; }
    if((hw::ended.get() && hw::ended.get()!=(0x10000|114)) || hw::broken.get()) { if(hw::ended.get()) startDecoder(); else hw::broken.put(0); }
    shared::area->status=check::Status{};
    memset(&shared::area->blue,0,sizeof shared::area->blue); memset(&shared::area->air,0,sizeof shared::area->air); blueBeat=0;
    shared::area->air.on=air;
    seen=check::Status{};
    publish();
    wsprintfW(path,L"%sSensusCarPlayReceiver.exe",g_dir);
    static wchar_t word[]=L"by-app";                      // else it could take itself for started by the radio
    if(!ihu_spawn(path,word)) { ihu_log(L"[host] the receiver did not start, error %u",GetLastError()); state(4); return; }
    changedAt=GetTickCount();
    state(1);
    if(!air) return;
    set("blueStep",0); set("blueError",0); set("hotspot",0); set("knocks",0); set("far",0);
    wsprintfW(path,L"%sSensusCarPlayBluetooth.exe",g_dir);
    if(ihu_spawn(path,0)) { blue=1; blueAt=GetTickCount(); }
    else { ihu_log(L"[host] the wireless test did not start, error %u",GetLastError()); blue=3; shared::area->stop=1; }
    set("blue",blue);
  }
  void begin() {
    set("nativeHost",1);
    set("resizeEnabled",boot::there(boot::in(g_base,L"tile-video")));
    mapOnly=boot::there(boot::in(g_base,L"map-only")); set("mapOnly",mapOnly);
    voice::old=boot::there(boot::in(g_base,L"music-old")); set("oldMusic",voice::old);
    cluster::home=g_base; cluster::read(); showMap();
    hw::native::begin(g_base);
    if(shared::open()) { startDecoder(); voice::begin(); }
    tellOnly();
    night::begin(g_base); set("theme",night::selected);
    readStatus();
    if(shared::area) fullSeen=shared::area->wantFull;
    set("autoStart",boot::wanted(g_base)); autoAt=(GetTickCount()+2500)|1;
    if(!sysui) return;
    look();
    settle=SETTLE;
    startTimer(20,Qt::CoarseTimer);
  }

protected:
  void timerEvent(QTimerEvent *) override {
    const unsigned now=GetTickCount();
    if(shared::area) { shared::area->window=now|1; shared::area->seen=shown; }
    night::poll(now);
    readStatus(); readBlue(); automatic();
    if(libraries::state==libraries::Working) { libraries::look(); showLibraries(); }
    if(__atomic_load_n(&saver::state,__ATOMIC_ACQUIRE)==saver::Done) { saver::state=saver::Idle; set("exported",(int)saver::result); }
    watch();
    // Without a live tile the app automatically asks for the whole screen (full.h).
    // Not after Home, or nobody could leave it.
    if (whole.stuck(GetTickCount())) { ihu_log(L"[host] the car does not say how the move ended"); endMove(); }
    if (last.state == TILE && whole.ask(GetTickCount())) askFull();
    if (settle > 0) {                                    /* the unit may settle the place a little after its signal */
      settle--;
      if (settle % 12 == 0 && sysui) look();
      if (shown && !frames && ++blank % 100 == 0) {      /* shown for two seconds, nothing drawn: show it again */
        ihu_log(L"[host] nothing drawn yet, showing the window again");
        view->as<QWindow>()->hide();
        view->as<QWindow>()->show();
        if (blank < 500) settle = SETTLE;
      }
    }
  }


private:
  void set(const char *name, int v)
  {
    QObject *root = reinterpret_cast<QObject *>(view->rootObject());
    if (root) root->setProperty(name, QVariant(v));
  }

  enum { SETTLE = 300 };                                 /* beats: six seconds */

  void look()
  {
    SystemUi *ui = reinterpret_cast<SystemUi *>(sysui);
    Layout l = (ui->*ivi_layout)();
    int now = l.state == COLLAPSED ? 1 : 2;
    if (described != now) { described = now; describe(now == 1); }
    if (whole.moving && l.state != TILE && l.state != FULL) return;
    put(l);
  }

  void put(const Layout &l)
  {
    bool visible = (l.state == TILE || l.state == FULL) && l.w > 0 && l.h > 0;
    if (memcmp(&l, &last, sizeof l)) {
      last = l;
      if (l.state == FULL) { if (whole.asked) ihu_log(L"[host] full screen after %u requests", whole.asked); whole.asked = 0; whole.there(); }
      ihu_log(L"[host] place %d,%d %d x %d, free from %d,%d, state %u", l.x, l.y, l.w, l.h, l.free_x, l.free_y, l.state);
      if (visible) {
        place = l;
        if (shared::area && (l.state == TILE || l.state == FULL)) shared::area->moved = GetTickCount()|1;
        banner = 0;                                      /* there the unit takes the touches: room for a title */
        if (l.state == TILE && l.free_y > l.y && l.free_y < l.y + l.h) { banner = l.free_y - l.y; place.y += banner; place.h -= banner; }
        if (place.w > SCREEN_W) place.w = SCREEN_W;
        if (place.h > SCREEN_H) place.h = SCREEN_H;
        set("placeX", place.x);
        set("placeY", place.y);
        set("placeWidth", place.w);
        set("placeHeight", place.h);
        set("banner", banner);
        set("full", l.state == FULL);
        position(l.state==TILE && currentArea()==shared::Tile);
        if(shown) watch();   // gate touch and drawing before the next timer tick
      }
    }
    if(shared::area && !whole.moving)
      __atomic_store_n(&shared::area->place,!visible ? shared::Hidden : l.state==TILE ? shared::Tile : shared::Whole,__ATOMIC_RELEASE);
    if (visible == shown) return;
    shown = visible;
    if (shown && l.state == TILE && !dynamic() && !held()) whole.opened(GetTickCount()); else whole.there();
    set("activePane", shown);
    ihu_log(shown ? L"[host] shown" : L"[host] hidden");
    if (!shown) { view->as<QWindow>()->hide(); return; }
    view->as<QWindow>()->show();
    view->as<QWindow>()->requestActivate();
  }

  QQuickView *view;
  Layout last, place; int banner = 0;
  bool shown;
  int described;                                         /* the tile's text: 0 to be given, 1 given, 2 cleared */
  unsigned frames;
  int settle, blank;
  FullScreen whole;
};

static void tile_metacall(QObject *o, QMetaObject::Call c, int id, void **a)
{
  TileShell *t = static_cast<TileShell *>(o);
  if (c != QMetaObject::InvokeMetaMethod) return;
  switch (id) {
    case 0: t->onWill(); break;
    case 1: t->onDid(); break;
    case 2: t->onFrame(); break;
    case 3: t->onFull(); break;
    case 4: t->onProbe(*(int*)a[1]); break;
    case 5: if(const unsigned e=hw::paint(watching.get()!=0)) if(!hw::broken.get()) { hw::broken.put(e); ihu_log(L"[host] the picture cannot be drawn: %u",e); } break;
  }
}

static void link(void *from, const char *signal, TileShell *to, const char *slot)
{
  /* "2" and "1" are what Qt's SIGNAL and SLOT macros put in front */
  QMetaObject::Connection c = QObject::connect(reinterpret_cast<QObject *>(from), signal, to, slot, Qt::AutoConnection);
  if (!c.d) {
    wchar_t w[64];
    int i = 0;
    for (; signal[i] && i < 63; i++) w[i] = signal[i];
    w[i] = 0;
    ihu_log(L"[host] NOT connected: %s", w);
  }
}

static void on_qt_message(QtMsgType kind, const QMessageLogContext &, const QString &s) { ihu_log(L"[qt %d] %s", (int)kind, (const wchar_t *)s.utf16()); }

/* ---- start ---- */

/* QtArbiter passes the ID of this run and the package ID. Qt reads them to register the process with the unit, so they
 * must reach it; CE leaves the program's name out of the command line, and it is put back in front. */
static char *g_argv[18];
static int g_argc;
static void read_arguments()
{
  static char buf[1200];
  int o = 0;
  bool quoted = false;
  g_argv[g_argc++] = buf;
  const char *name = "stopwatch.exe";
  while ((buf[o++] = *name++)) {}
  for (const wchar_t *c = ihu_cmdline; c && *c && g_argc < 17 && o < 1190;) {
    if (*c == ' ' || *c == '\t') { c++; continue; }
    g_argv[g_argc++] = buf + o;
    for (; *c && o < 1190 && (quoted || (*c != ' ' && *c != '\t')); c++) {
      if (*c == '"') quoted = !quoted;
      else buf[o++] = *c < 128 ? (char)*c : '?';
    }
    buf[o++] = 0;
  }
}

extern "C" int ihu_main(void)
{
  wchar_t path[320];
  int n = (int)GetModuleFileNameW(0, g_dir, 260);
  while (n > 0 && g_dir[n - 1] != L'\\') n--;
  g_dir[n] = 0;
  for (n--; n > 0 && g_dir[n - 1] != L'\\'; n--) {}
  for (int i = 0; i < n; i++) g_base[i] = g_dir[i];
  wsprintfW(path, L"%sdata", g_base);
  CreateDirectoryW(path, 0);
  wsprintfW(path, L"%sdata\\view.log", g_base);
  // A few runs in one file: the radio ends the app and starts it again as it likes.
  HANDLE old = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
  if (old != INVALID_HANDLE_VALUE) { const DWORD size = GetFileSize(old, 0); CloseHandle(old); if (size > 150000) DeleteFileW(path); }
  ihu_log_to_file(path);
  ihu_log(L"[host] SensusCarPlay in %s, arguments: %s", g_dir, ihu_cmdline ? ihu_cmdline : L"");
  read_arguments();
  static const wchar_t *const reports[] = { L"view.log" };
  live::begin(g_base, reports, 1, 1000);                 /* before anything that can fail */

  qInstallMessageHandler(on_qt_message);
  new (ihu_alloc(1024)) QGuiApplication(g_argc, g_argv, 0x050100);
  QQuickView *view = new (ihu_alloc(1024)) QQuickView(0);
  view->setResizeMode(QQuickView::SizeRootObjectToView);
  view->as<QWindow>()->resize(SCREEN_W, SCREEN_H);
  view->as<QQuickWindow>()->setColor(QColor(Qt::transparent));

  bool hmi = load_ivi();
  tile_meta.superdata = object_meta;
  TileShell *shell = new (ihu_alloc(sizeof(TileShell) + 64)) TileShell(view);
  reinterpret_cast<QObject*>(view)->installEventFilter(shell);
  link(view, "2frameSwapped()", shell, "1onFrame()");
  if (hmi) {
    link(sysui, "2notifyWillSetWidgetState()", shell, "1onWill()");
    link(sysui, "2notifyDidSetWidgetState()", shell, "1onDid()");
  } else sysui = 0;
  wsprintfW(path, L"%sqml\\main.qml", g_dir);
  view->setSource(QUrl::fromLocalFile(text(path)));
  if (!view->rootObject()) {                             /* without a window the radio waits for good, and opens no other app */
    ihu_log(L"[host] main.qml does not load, the plain screen instead");
    wsprintfW(path, L"%sqml\\problem.qml", g_dir);
    view->setSource(QUrl::fromLocalFile(text(path)));
  }
  if (view->rootObject()) link(view->rootObject(), "2wantsFullScreen()", shell, "1onFull()");
  else { ihu_log(L"[host] no screen at all"); live::finish(); return 1; }
  link(view->rootObject(),"2probe(int)",shell,"1onProbe(int)");
  // Before the pictures are swapped, on the thread that draws.
  QObject::connect(reinterpret_cast<QObject*>(view),"2afterRendering()",shell,"1onDraw()",Qt::DirectConnection);
  if (!hmi) { live::finish(); return 2; }
  shell->begin();
  ihu_log(L"[host] running");
  return QGuiApplication::exec();
}
