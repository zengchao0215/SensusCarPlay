"""Desktop Qt 6 preview. With --test: presses the buttons and saves pictures of each state in out/."""
import os, sys
from pathlib import Path
testing = '--test' in sys.argv
if testing:
    os.environ['QT_QPA_PLATFORM'] = 'offscreen'
from PySide6.QtCore import QUrl, QPoint, Qt, QPointF
from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import QQmlExpression, qmlContext
from PySide6.QtQuick import QQuickView, QQuickItem
from PySide6.QtTest import QTest
base = Path(__file__).resolve().parent
if testing:
    (base/'out').mkdir(exist_ok=True)
app = QGuiApplication([])
view = QQuickView()
view.setColor('#03090f')
problems = []
view.engine().warnings.connect(lambda w: problems.extend(x.toString() for x in w))
view.setSource(QUrl.fromLocalFile(str(base/'qml/main.qml')))
root = view.rootObject()
if not root:
    sys.exit(1)
calls = []
root.probe.connect(calls.append)
view.show()
if not testing:
    sys.exit(app.exec())
# Use the same Action import as main.qml.
class Actions:
    def __getattr__(self, name):
        value, undefined = QQmlExpression(qmlContext(root), root, 'Action.'+name).evaluate()
        assert not undefined, name
        return value

action = Actions()
themes = (action.ThemeAuto, action.ThemeLight, action.ThemeDark)
assert len(set(themes + (action.ShowSettings, action.HideSettings, action.EnableLiveTile, action.DisableLiveTile, action.EnableMapOnly, action.DisableMapOnly, action.ShowCarPlay))) == 10
good = dict(running=2, ms=70000, step=6, problem=0, wall=1, shownToPhone=1, phone=1, asked=200, joined=2, paired=1, verified=1, chip=1, session=1, offers=1, live=1,
            mainPictures=1234, mainWidth=748, mainHeight=856, mapPictures=456, mapWidth=640, mapHeight=480, exported=1, now=0, playing=0, mainError=0, mapDecoder=0, mapDrawn=450, mapDisplay=0, soundKind=1, sounded=99, soundError=0)
states = {
    'start': dict(),
    'plug': dict(running=1, ms=9000, step=2, wall=1, shownToPhone=1),
    'call': dict(running=1, ms=19000, step=3, wall=1, shownToPhone=1, phone=1, asked=1),
    'good': good,
    'bad': dict(running=2, ms=180000, step=6, wall=5, shownToPhone=65536+100, phone=1, asked=404, joined=1, verified=2, chip=65536, offers=2, exported=2, mainError=130, mapDecoder=65666),
    'play': dict(running=1, ms=20000, step=5, wall=1, shownToPhone=1, phone=1, asked=200, joined=1, verified=1, chip=1, session=1, offers=1, live=1, now=1, playing=1),
}
def find(item, name):
    for child in item.childItems():
        if child.objectName() == name:
            return child
        hit = find(child, name)
        if hit:
            return hit
def check_layout():
    words, button = find(root, 'words'), find(root, 'connect')
    assert words.y()+words.height() <= button.y()-20, words.property('text')
    guide = find(root, 'testGuide')
    assert guide.property('paintedHeight') <= guide.height(), guide.property('text')

def press(name):
    b = find(root, name)
    p = b.mapToItem(root, QPointF(b.width()/2, b.height()/2)).toPoint()
    QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, p)
root.setProperty('nativeHost', 1); root.setProperty('activePane', 1)
for full, box in ((1, (10, 56, 748, 856)), (0, (10, 200, 748, 397))):
    for key, value in zip(('full', 'placeX', 'placeY', 'placeWidth', 'placeHeight'), (full, *box)):
        root.setProperty(key, value)
    for name, state in states.items():
        for key in good:
            root.setProperty(key, state.get(key, 0))
        QTest.qWait(60)
        assert view.grabWindow().save(str(base/f'out/{name}-{"full" if full else "tile"}.png'))
        if full:
            check_layout()
            calls.clear()
            if name == 'play':
                a, b = QPoint(10+100, 56+200), QPoint(10+300, 56+500)
                QTest.mousePress(view, Qt.LeftButton, Qt.NoModifier, a); QTest.mouseMove(view, b); QTest.qWait(30); QTest.mouseRelease(view, Qt.LeftButton, Qt.NoModifier, b)
                told = [((c & 1023), c >> 10 & 1023, (c-action.Touch) >> 20) for c in calls]
                assert told[0] == (100, 200, 1) and told[-1] == (300, 500, 0) and (300, 500, 3) in told, told
                # A third finger no longer opens Settings.
                calls.clear()
                touch = QTest.touchEvent(view, QTest.createTouchDevice(), False)
                c = QPoint(510, 556)
                touch.press(0, a).press(1, b).press(2, c).commit()
                touch.release(0, a).release(1, b).release(2, c).commit()
                assert len(calls) == 4 and all(v >= action.Touch for v in calls) and root.property('page') == 0, calls
                # The host selects General when the icon request arrives, even if a finger is still down.
                calls.clear()
                QTest.mousePress(view, Qt.LeftButton, Qt.NoModifier, a)
                root.setProperty('page', 1)
                QTest.mouseRelease(view, Qt.LeftButton, Qt.NoModifier, a)
                assert len(calls) == 3 and calls[1:] == [calls[0]-0x100000, action.ShowSettings], calls
                assert not find(root, 'carplay').isVisible() and find(root, 'switch').isVisible()
                calls.clear()
                press('theme2'); press('theme1'); press('theme0')
                assert calls == [action.ThemeDark, action.ThemeLight, action.ThemeAuto] and root.property('page') == 1, calls
                press('tab2'); press('gear')
                assert calls[-1] == action.HideSettings and find(root, 'carplay').isVisible()
                calls.clear()
                QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, a)
                assert [(v-action.Touch) >> 20 for v in calls] == [1, 0], calls
                root.setProperty('page', 1); root.setProperty('full', 0)
                assert root.property('page') == 0 and calls[-1] == action.HideSettings
                root.setProperty('full', 1)
                continue
            # The first screen: one button, and the settings while no phone is connected
            press('connect'); assert calls == {'start': [action.Connect], 'plug': [action.Stop], 'call': [action.Stop], 'good': [action.Connect], 'bad': [action.Connect]}[name], (name, calls)
            words = find(root, 'words'); assert words.property('text') and words.y()+words.height() < 800, name
            assert not find(root, 'button0').isVisible() and not find(root, 'switch').isVisible() and find(root, 'gear').isVisible()
            press('gear'); assert root.property('page') == 1 and find(root, 'switch').isVisible() and not find(root, 'connect').isVisible()
            for on, bad in ((0, 0), (1, 0), (0, 1), (0, 2)):
                root.setProperty('autoStart', on); root.setProperty('autoFailed', bad); QTest.qWait(20)
                intro = find(root, 'explain')
                assert intro.y() >= find(root, 'switch').y()+find(root, 'switch').height()+12
                assert intro.mapToItem(find(root, 'credits'), QPointF(0, intro.height())).y() <= -12, (on, bad, intro.height())
                calls.clear(); press('switch'); assert calls == [action.DisableAutoStart if on else action.EnableAutoStart], calls
                if name == 'start': view.grabWindow().save(str(base/f'out/settings-{on}{bad}.png'))
            root.setProperty('autoFailed', 0)
            for chosen in (1, 0):
                root.setProperty('mapOnly', chosen); QTest.qWait(20); calls.clear(); press('onlySwitch'); assert calls == [action.DisableMapOnly if chosen else action.EnableMapOnly], (name, calls)
                if name == 'start' and chosen: view.grabWindow().copy(8, 56, 752, 856).save(str(base/'out/settings-only.png'))
            calls.clear(); press('wheel1'); press('wheel0'); assert calls == [action.WheelSide+1, action.WheelSide], calls
            kept = root.property('now'); root.setProperty('now', 1); root.setProperty('page', 1); QTest.qWait(20); calls.clear(); press('wheel1'); assert not calls; root.setProperty('now', kept); root.setProperty('page', 1); QTest.qWait(20)
            for k in (1, 2, 0):
                calls.clear(); press('theme'+str(k)); assert calls == [themes[k]], calls
                root.setProperty('theme', k); QTest.qWait(20)
                for j in range(3):
                    segment = find(root, 'theme'+str(j))
                    assert (segment.property('color').name() == '#076bdf') == (k == j)
                    assert segment.childItems()[0].property('paintedWidth') < segment.width()-8
            for enabled in (0, 1):
                root.setProperty('resizeEnabled', enabled)
                calls.clear(); press('resizeSwitch')
                if name == 'start' and enabled: view.grabWindow().copy(8, 56, 752, 856).save(str(base/'out/settings-live.png'))      # docs/live-tile-setting.png
                assert calls == ([] if state.get('running') == 1 else [action.DisableLiveTile if enabled else action.EnableLiveTile]), (name, calls)
            # The driver display: each choice tells its setting and number, and what goes with the directions only rests without them
            press('tab2'); assert root.property('page') == 3 and find(root, 'setting2').isVisible() and not find(root, 'switch').isVisible(); QTest.qWait(20)
            for k in range(3):
                segment, reference = find(root, 'theme'+str(k)), find(root, 'map3'+str(k))
                assert segment.mapToItem(reference, QPointF()).x() == 0 and segment.size() == reference.size()
            # The list goes on below: a finger moves it, and presses nothing on its way; each page begins at its top
            flick, words, bar = find(root, 'mapList'), find(root, 'mapWords'), find(root, 'mapBar'); calls.clear()
            most = flick.property('contentHeight')-flick.height(); assert most > 0 and bar.isVisible() and not flick.property('contentY') and flick.y()+flick.height() == 856
            top = bar.y(); b = find(root, 'map01'); a = b.mapToItem(root, QPointF(b.width()/2, b.height()/2)).toPoint()+QPoint(0, 400)
            QTest.mousePress(view, Qt.LeftButton, Qt.NoModifier, a)
            for k in range(1, 21): QTest.mouseMove(view, a-QPoint(0, 20*k)); QTest.qWait(5)
            QTest.qWait(150); QTest.mouseRelease(view, Qt.LeftButton, Qt.NoModifier, a-QPoint(0, 400)); QTest.qWait(300)
            assert abs(flick.property('contentY')-most) < 1 and not calls and bar.y() > top and bar.y()+bar.height() <= 856, (flick.property('contentY'), most, calls)
            assert words.mapToItem(root, QPointF(0, words.height())).y() <= 56+856-12
            if name == 'start': view.grabWindow().copy(8, 56, 752, 856).save(str(base/'out/settings-map-below.png'))
            press('tab0'); press('tab2'); QTest.qWait(20); assert not flick.property('contentY')
            if name == 'start': view.grabWindow().copy(8, 56, 752, 856).save(str(base/'out/settings-map.png'))      # docs/driver-display-settings.png
            calls.clear(); want = []
            for setting, all_ in ((0, (0, 1, 2, 3)), (1, (0, 1, 2, 3)), (2, (0, 1, 3)), (3, (0, 1, 2)), (9, (0, 1, 2)), (8, (0, 1, 2)), (5, (0, 3))):
                flick.setProperty('contentY', most if setting > 4 else 0)
                want += [action.DriverDisplay+16*setting+k for k in all_]
                for k in all_:
                    b = find(root, f'map{setting}{k}'); assert b.childItems()[0].property('paintedWidth') < b.width()-8, (setting, k); press(f'map{setting}{k}')
            flick.setProperty('contentY', 0); press('zoom0'); press('zoom1')
            assert calls == want+[action.MapZoom+4, action.MapZoom+6], calls
            # Nothing of the route under the map is offered; what plays has no zoom and no directions
            flick.setProperty('contentY', most); calls.clear(); assert not any(find(root, k) for k in ('map22', 'map100', 'map101', 'setting10', 'setting6', 'setting7'))
            root.setProperty('mapEta', 1); root.setProperty('mapView', 3); QTest.qWait(20); calls.clear()
            flick.setProperty('contentY', 0)
            for k in ('zoom0', 'zoom1', 'map12'): press(k)
            assert not calls, calls
            for key, value in dict(mapView=1, mapSide=3, mapEta=0, mapSize=2, mapZoom=0).items(): root.setProperty(key, value)
            QTest.qWait(20); calls.clear(); press('map12'); press('zoom0'); press('zoom1'); assert calls == [action.MapZoom+1], calls
            root.setProperty('mapEta', 0)
            root.setProperty('mapView', 0); QTest.qWait(20)
            if name == 'start': view.grabWindow().copy(8, 56, 752, 856).save(str(base/'out/settings-map-chosen.png'))      # docs/driver-display-chosen.png
            for key, value in dict(mapView=0, mapSide=0, mapEta=1, mapSize=0, mapZoom=10).items(): root.setProperty(key, value)
            QTest.qWait(20); calls.clear(); press('zoom1'); assert not calls; root.setProperty('mapZoom', 5)
            # With a phone: the size waits until it has gone; what is chosen there can be left
            root.setProperty('now', 1); root.setProperty('page', 3); QTest.qWait(20); calls.clear()
            for k in ('map30', 'map31', 'map32'): press(k)
            flick.setProperty('contentY', most)
            for k in ('map91', 'map82'): press(k)
            flick.setProperty('contentY', 0); assert not calls, calls; press('map20'); press('map02'); press('map11'); assert calls == [action.MapEta, action.MapView+2, action.MapSide+1], calls
            if name == 'start': view.grabWindow().copy(8, 56, 752, 856).save(str(base/'out/settings-map-connected.png'))
            root.setProperty('mapEta', 1); root.setProperty('now', 0); root.setProperty('page', 3); QTest.qWait(20)
            press('tab1'); assert root.property('page') == 2; press('tab0'); assert root.property('page') == 1; press('tab1'); QTest.qWait(20)
            view.grabWindow().save(str(base/f'out/{name}-test.png')); calls.clear()
            press('button0'); press('button1')
            assert calls == {'start': [action.Connect], 'plug': [action.Stop], 'call': [action.Stop], 'good': [action.Connect, action.SaveReport], 'bad': [action.Connect, action.SaveReport]}[name], (name, calls)
            calls.clear(); press('button2'); first = list(calls); view.grabWindow().save(str(base/f'out/{name}-sure.png'))
            press('button2'); assert not first and calls == ([] if state.get('running') == 1 else [action.ClearData]), (name, first, calls)
            calls.clear(); press('button3'); assert calls == ([] if state.get('running') == 1 else [action.WirelessTest]), (name, calls)
            calls.clear(); press('button4'); assert calls == ([] if state.get('running') == 1 else [action.CopyPrograms]), (name, calls)
            for old in (1, 0):
                root.setProperty('oldMusic', old); QTest.qWait(20); calls.clear(); press('button5'); assert calls == [action.MediaOutput if old else action.LegacyOutput], (name, calls)
            for step in range(1, 5):
                root.setProperty('libraryCount', 61); root.setProperty('libraryDone', 12); root.setProperty('libraryKept', 60); root.setProperty('libraries', step); QTest.qWait(20)
                check_layout()
                if name == 'good': view.grabWindow().save(str(base/f'out/libraries-{step}.png'))
                if step == 1: calls.clear(); [press(f'button{i}') for i in range(6)]; assert not calls, (name, calls)
            root.setProperty('libraries', 0)
            for blue, step in [(1, 1), (1, 2), (1, 4)]+[(1, i) for i in (7, 8, 9)]+[(2, i) for i in range(1, 10)]+[(3, 2)] if name == 'start' else []:
                root.setProperty('blue', blue); root.setProperty('blueStep', step); root.setProperty('far', 0 if blue == 2 and step < 9 else (0, 2, 7)[step % 3]); QTest.qWait(20)
                check_layout()
                calls.clear(); press('button0'); press('button1'); press('button3'); assert calls == ([action.WirelessTest] if blue == 1 else [action.Connect, action.SaveReport, action.WirelessTest]), (blue, step, calls)
                if step in (2, 7, 8, 9): view.grabWindow().save(str(base/f'out/bluetooth-{blue}-{step}.png'))
            if name in ('call', 'good'):    # without a cable: the receiver works at the same time
                root.setProperty('blueStep', 9); root.setProperty('knocks', 1); root.setProperty('blue', 1 if name == 'call' else 2); QTest.qWait(20)
                calls.clear(); press('button0'); press('button3'); assert calls == ([action.WirelessTest] if name == 'call' else [action.Connect, action.WirelessTest]), (name, calls)
                view.grabWindow().save(str(base/f'out/air-{name}.png'))
            root.setProperty('blue', 0)
            root.setProperty('wiped', 2); QTest.qWait(20)
            for b in ('button0', 'button1', 'button2', 'button3', 'button4', 'button5'):
                for t in find(root, b).childItems():
                    assert not t.property('text') or t.width() < find(root, b).width()-8, (name, t.property('text'), t.width())
            root.setProperty('wiped', 0)
            for i in range(9):
                row = find(root, f'row{i}')
                assert row.property('text') and row.width() < 470, (name, i, row.property('text'), row.width())
            press('gear'); assert root.property('page') == 0 and find(root, 'connect').isVisible()
            if name == 'call':    # The driver display only: the phone is there, and CarPlay is a button away
                assert not find(root, 'showCarPlay').isVisible()
                root.setProperty('held', 1); root.setProperty('now', 1); QTest.qWait(20)
                shows, words = find(root, 'showCarPlay'), find(root, 'words')
                assert shows.isVisible() and words.y()+words.height() <= shows.y()-20 and words.property('text') == 'Waiting for the iPhone to send its map to the driver display.'
                root.setProperty('mapPictures', 5); QTest.qWait(20); assert words.property('text') == 'The map is on the driver display.'
                view.grabWindow().save(str(base/'out/held-full.png'))
                calls.clear(); press('showCarPlay'); press('connect'); assert calls == [action.ShowCarPlay, action.Stop], calls
                press('gear'); assert root.property('page') == 1; calls.clear(); press('onlySwitch'); assert calls == [action.EnableMapOnly], calls
                press('gear'); root.setProperty('held', 0); root.setProperty('mapPictures', 0); QTest.qWait(20); assert not shows.isVisible() and not find(root, 'gear').isVisible(); root.setProperty('now', 0); QTest.qWait(20)
            # The phone comes while the settings are open: afterwards the first screen is there
            press('gear'); root.setProperty('now', 1); QTest.qWait(20); assert root.property('page') == 0 and find(root, 'gear').isVisible() == bool(state.get('mainError')); root.setProperty('now', state.get('now', 0))
view.grabWindow().save(str(base/'out/live-tile.png'))
# The open tile as the car gives it: the radio takes the touches in the upper 179
for key, value in dict(placeX=8, placeY=499, placeWidth=748, placeHeight=397, banner=179).items():
    root.setProperty(key, value)
QTest.qWait(60)
header, logo = find(root, 'header'), find(root, 'logo')
assert header.isVisible() and (header.y(), header.height()) == (320, 173) and logo.width() == 106 and find(root, 'logoField').width() == 160
assert abs(logo.y()+logo.height()/2-173/2) < 1
view.grabWindow().save(str(base/'out/header-tile.png'))
# With live video: the same title, and the picture in all of the rest
for key, value in dict(videoWidth=748, videoHeight=397, videoY=0, touchWide=912, tileVideo=1, playing=1).items():
    root.setProperty(key, value)
QTest.qWait(40); video, name_ = find(root, 'carplay'), find(root, 'headerText')
assert (header.y(), header.height()) == (320, 173) and name_.mapToItem(root, QPointF(0, 0)).x() == 180 and abs(name_.y()+name_.height()/2-173/2) < 1 and abs(logo.mapToItem(root, QPointF(logo.width()/2, logo.height()/2)).x()-88) < 1
assert (video.mapToItem(root, QPointF(0, 0)).x(), video.mapToItem(root, QPointF(0, 0)).y(), video.width(), video.height()) == (8, 499, 748, 397)
calls.clear(); QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, QPoint(708, 500)); QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, QPoint(8, 895))
assert [(c & 1023, c >> 10 & 1023) for c in calls] == [(853, 1)]*2 + [(0, 482)]*2, calls
view.grabWindow().save(str(base/'out/header-live.png')); calls.clear()
for key in ('tileVideo', 'playing'): root.setProperty(key, 0)
QTest.qWait(20)
# Whatever it says, the words stay above the button, all of it below the title, and the button where touches arrive
for name, state in states.items():
    for key in good:
        root.setProperty(key, state.get(key, 0))
    QTest.qWait(20)
    words, wide = find(root, 'tileWords'), find(root, 'wide')
    assert words.mapToItem(root, QPointF(0, 0)).y() >= 392 and words.y()+words.height() <= wide.y(), (name, words.property('text'))
    assert wide.mapToItem(root, QPointF(0, 0)).y() >= 499 and wide.mapToItem(root, QPointF(0, wide.height())).y() <= 499+397-12, name
    if name in ('plug', 'bad'): view.grabWindow().save(str(base/f'out/panel-{name}.png'))
for key in good:
    root.setProperty(key, states['play'].get(key, 0))
QTest.qWait(20)
root.setProperty('banner', 0); assert not header.isVisible()
for key, value in dict(placeX=10, placeY=200, placeWidth=748, placeHeight=397).items():
    root.setProperty(key, value)
QTest.qWait(60)
asked = []
root.wantsFullScreen.connect(lambda: asked.append(1))
# The tile: a touch opens the whole screen, with a picture and without. The phone hears nothing of it.
calls.clear(); assert root.property('playing') == 1; QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, QPoint(300, 240))
assert asked == [1] and not calls, (asked, calls)
asked.clear(); QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, QPoint(400, 398)); assert asked == [1] and not calls; asked.clear()
b, w, t = (find(root, n) for n in ('wide', 'tileWords', 'wideText'))
def middle(o): return o.mapToItem(root, QPointF(o.width()/2, o.height()/2))
assert b.isVisible() and not find(root, 'carplay').isVisible() and abs(middle(b).x()-384) < 2 and middle(w).y() < middle(b).y() and t.property('lineCount') == 1 and t.width() < b.width()-40
press('wide'); assert asked == [1] and not calls; asked.clear()
# In the live tile only the margins open the whole screen. Both ends of the video
# must reach the phone, even when the banner leaves just 397 pixels.
for key, value in dict(videoWidth=589, videoHeight=397, videoY=0, tileVideo=1).items():
    root.setProperty(key, value)
QTest.qWait(20)
assert find(root, 'carplay').isVisible() and not b.isVisible()
calls.clear()
QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, QPoint(89, 200))
QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, QPoint(677, 596))
points = [(c & 1023, c >> 10 & 1023) for c in calls]
assert points == [(0, 0)]*2 + [(910, 482)]*2 and not asked, (points, asked)
QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, QPoint(30, 240))
assert asked == [1] and len(calls) == 4
asked.clear(); calls.clear()
QTest.mousePress(view, Qt.LeftButton, Qt.NoModifier, QPoint(384, 399))
QTest.mouseMove(view, QPoint(550, 500)); QTest.qWait(30)
QTest.mouseRelease(view, Qt.LeftButton, Qt.NoModifier, QPoint(550, 500))
gesture = [(c & 1023, c >> 10 & 1023, (c-action.Touch) >> 20) for c in calls]
assert gesture[0] == (456, 242, 1) and (713, 365, 3) in gesture and gesture[-1] == (713, 365, 0) and not asked, gesture
root.setProperty('tileVideo', 0)
root.setProperty('playing', 0)
QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, QPoint(300, 240))
assert asked == [1] and not problems, (asked, problems)
print('OK')
