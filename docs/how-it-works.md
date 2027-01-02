# How it works

All of this was found out on one IHU 3.2 and with one iPhone. The code is the reference.

## Two programs

| | |
|---|---|
| `SensusCarPlayReceiver.exe` | talks to the phone, decodes the map and draws it on the driver display. It goes on when the radio closes the app |
| `SensusCarPlay.exe` | the app with its Qt window: decodes and draws the centre picture, passes on touches, plays and records |

They share a piece of memory ([shared.h](../src/shared.h)): the centre pictures, the finger, the sound both ways, and the state.

## 1. The phone comes to us

[finder.h](../src/finder.h), [wall.h](../src/wall.h)

The cable gives a network between the phone and the radio. Over Bonjour the receiver announces itself as `_airplay._tcp`, looks for the phone's
CarPlay service, and asks it over HTTP (`/ctrl-int/1/connect`) to connect to our number.

The radio's firewall (Windows Filtering Platform) lets nobody in to an unknown port. Our rules let the phone in to our ports, from 52100
on, and keep it from port 7000, the car's receiver. The session with the firewall is a dynamic one: the rules are gone when the program ends,
also after a crash. The door of the car's receiver is shut only if ours is open.

## 2. Pairing and Apple's authentication

[pairing.h](../src/pairing.h), [crypto.c](../src/crypto.c), [chip.h](../src/chip.h)

Pairing is SRP-6a, X25519, Ed25519 and ChaCha20-Poly1305. The keys of paired phones stay in the app's folder.

Then the phone wants a proof that this is a car. The radio has a chip for that, behind the driver `IPD1:`. It gives a certificate and signs 20
bytes. It has to be left alone for 300 ms while it signs. Neither the certificate nor a signature is ever written to a file.

## 3. The session

[session.h](../src/session.h), [plist.h](../src/plist.h)

An encrypted control line (RTSP with binary property lists), a line for events, a clock, and one stream for each screen and sound. We tell the phone
of two displays:

| | Size | |
|---|---|---|
| centre | 748 × 856 | with a touch screen |
| driver display | 640 × 480, of which 464 × 380 are free of the gauges | `maps:/car/instrumentcluster?showCompass=no&showETA=yes&showSpeedLimit=user` |

With that address the phone chooses the driver display's content itself. Google Maps brings its own picture there, with its information.

**Day and night** ([night.h](../src/night.h)). As in SensusAndroidAutoPlus, the window reads the first word of
`QVICIFCarSignal::GetInfo()` once a second. It can already say day (1) or night (2) while the general update notification
is still waiting for other signals. The first reading counts at once. Until then, the receiver can use the radio's stored
night mode, even when it starts before the window. A manual choice in `data\theme` takes precedence and survives Clear data.

Both displays report the current theme in `/info`. After RECORD and whenever the theme changes, the receiver follows
[LIVI](https://github.com/f-io/LIVI/blob/3fc3df441745535061249e5487ababaa4c39f4b5/native/crates/livi-cp/src/stack/events.rs#L110-L149).
It sends `setNightMode` for the main map and `uiAppearanceUpdate` to each display. The driver display also gets
`mapAppearanceUpdate` with its own UUID so the navigation app can redraw the map during the session.

## 4. The pictures

[decoder.h](../src/decoder.h), [paint.h](../src/paint.h)

Both streams are H.264 and go through the car's decoder, Renesas OpenMAX IL. The centre picture is drawn with OpenGL ES over the app's Qt window.

## 5. The driver display

[plane.h](../src/plane.h), [dim.h](../src/dim.h)

The car's navigation draws its map into two buffers, and does so whenever it likes. Drawing into the same two flickers. So the display is told to read
from two buffers of our own: the driver `DTD1:` has the two addresses in its registers `0x1B6` and `0x1B7`. The navigation goes on with
its own buffers, unseen. This way is aaayd's, from SensusAndroidAutoPlus.

* The registers are changed only if they hold exactly the addresses that the radio's library gives.
* The car's addresses are put back at the end and after a crash. If the program was killed, the app starts it once more, only for that, after 15 seconds; if the app is gone too, the next start does it.
* The map goes away three seconds after the phone was last heard, or after its decoder has given up, so that an old map never stays in front of the driver.

According to aaayd, the radio once restarted a few seconds after such a map was switched on, for an unknown reason. We have not seen it.

## 6. The sound

[voice.h](../src/voice.h)

The car gives its loudspeakers to an app that asks for them as a media source. Asked for the microphone as well, it silences the music output, so the
microphone is opened without asking. That works for Siri. In a phone call it is nearly dead, because the car holds the same call over Bluetooth.
Then the app asks for it in two other ways. This is still open.

Calls, and the assistant while the radio plays, use the way of the car's own CarPlay since 0.15.0 ([lent.h](../src/lent.h)): the car quiets its own
sound until we say that it is over. The phone is told in the same words as well: sound that another source gets is borrowed for 30 seconds,
then taken. At first the voice output took no sound in a call; that was solved in 0.21.0, see "Calls" below. Once the driver has chosen the radio,
the car refuses us its media sound, so since 0.15.1 music went the same way as short sounds. In the car that works, but the music sounds poor.

Since 0.16.0 the app also asks the radio to make CarPlay its source while the phone plays music (`src/route.h`), with the message that the radio's own
CarPlay sends for it. Then choosing the radio is a change of source, and the phone is told to stop. The source that played before is asked for again when
the phone has gone. In the car this works, within 0.2 to 0.6 seconds. If the radio refuses twice, the way described above stays.

The radio's own CarPlay plays music on the output "Compress Audio Output" and only short sounds on "RG Output", the one for directions, and for music it asks for nothing but the
source. Until 1.0.6 our music went to "RG Output" even while CarPlay was the source. Since 1.0.7 the app waits up to 2 seconds for the source and then plays on
"Compress Audio Output" at the phone's rate, without asking for the sound of short ones. If CarPlay does not become the source, or that output does not open or takes nothing, music goes the
old way. "Music output" in the tab Test chooses the old way by hand (the file `data\music-old`). In the car music sounds clearly better this way (1.0.7).

For navigation prompts the radio's own CarPlay offers the iPhone 44.1 and 48 kHz only. The iPhone takes the lowest format it is offered, so an app that also offers 8 kHz gets the
quality of a telephone call. The iPhone sends `duckAudio` with a time and a level in decibels before a prompt, and `unduckAudio` after it. The factory CarPlay
can request a notice with `GetSoundOutStatus` (kind `0x13`) and speaks on "RG Output2".

While the phone plays music on the media output, the app keeps stream 100 there and sends stream 101 to "RG Output2" for each prompt.
This gives the car separate audio to adjust with the volume knob. Music keeps playing while the app waits for the notice.
The radio lowers the current source, including FM, by the amount requested with the notice.
Releasing the notice alone can leave the source quiet on IHU 3.2. [restore.h](../src/restore.h) sends one request to clear
the attenuation after release. It runs on its own thread so a slow reply cannot interrupt playback.
The phone can send silence between prompts, so the app releases the notice after speech and ducking end, even if stream 101 stays open.
If `unduckAudio` is lost, two seconds of silence are enough to start bringing the music back.
If the radio cannot restore the level, the notice fails or the output stalls, the app mixes directions into CarPlay music and lowers it locally.
After two consecutive failures the app mixes subsequent prompts immediately. A successful prompt clears the count.
Reconnecting the phone or restarting the receiver enables separate output again. Restarting an audio stream alone keeps the count.
The old music output still uses that mix because it already holds the radio's short sound request.

While CarPlay is the source, the radio hands the buttons for next, previous and play only to its own CarPlay; to the app comes no key at all (seen in the
car with 0.16.0). Since 0.17.0 they are read along where the radio's programs call each other (`src/wheel.h`). The radio's own CarPlay also tells
the HMI when it runs; since 0.17.0 the app does so too (`src/present.h`), as "Apple CarPlay" was missing among the sources. In the car the buttons
work, but this alone changed neither the tiles nor the sources. Since 0.18.0 the app also puts the events into the HMI's queue with which the
radio's own CarPlay tells that there is a phone and that it plays (`src/tiles.h`). In the car the media tile then says that the music comes from
Apple CarPlay, but CarPlay is still missing among the sources on the driver display. The three more events of 0.19.0 did not change that.
The HMI adds it only while `DiPO.exe` answers that it has a phone to show. Since 0.20.0 one number in that program's memory says so for as long as
the phone is with us ([quiet.h](../src/quiet.h)). No file is changed. In the car the list has it.
The HMI makes that list once and keeps it. It makes it anew when a phone is plugged in or its apps have changed, but not for any event of `DiPO.exe`, so with 1.0.1 CarPlay was once missing for a
whole session: the list had been made just before the number was set. Since 1.0.2 the app sends `NotifyUpdateAppPaneAll` (of `FavouriteKey`) after each change of the number, which the
radio itself sends when its apps have changed. Not tried in the car yet.
When it is chosen there, the radio puts its own CarPlay into the fourth tile and ends our window, and with it the sound; the phone and the map stay.
Since 0.20.2 the receiver then asks the radio to open the window again ([reopen.h](../src/reopen.h)). In the car that worked (after 1.6 s),
but the radio notes which app each tile belongs to, and an app opened this way is not noted: the tile stays the radio's own CarPlay, the next choice does not end our window, and after
Home the driver sees that tile. So since 0.21.1 it is a door: when the radio tells its CarPlay that it is on the screen (function 0, value 3), our app is ended if it still runs unseen,
and opened. That is not tried in the car yet.

The car gives its sound to one program at a time. Seen in the car: it was given once, and refused after another source had had it. The app is
registered for media sound (`AudioPriority = 0`) in the place for other apps (`Category = 3`), where the car has its own CarPlay; 0.12 was a media app (`Category = 1`). Since 0.12.0 a refused request is repeated in other ways; the report says which one helped.
To an app with media sound the car's Qt hands three buttons as keys (play, next, previous). They go to the phone as the "Media" device of `/info`.

In the car (0.21.1) the radio never told its CarPlay so for that tile, and it did not end our window either: it only hid it. So since 1.0.1 a window that is hidden after
the choice is asked to come on the whole screen; ending and opening it anew (1.0.1, 1.0.2) left it hidden and silent, so since 1.0.3 it is left alone, and never ended. Opened by us, it can stay behind the radio's own empty CarPlay, as the HMI does not know of it (logi39). So since 1.0.6 the HMI is first told `NotifyUpdateHomeScreenWidgetAll`: it reads its notes of all four tiles anew and opens the app of the fourth, which is ours. Only if no window comes within 4 seconds do we open it. In the car the window came back after 1.5 seconds, but the media tile stayed at "Loading" from then on, whatever played (logi40): the HMI resets that tile and starts nothing that would end it. So since 1.0.7 `NotifyUpdateHomeScreenWidgetOne` with 1 follows 1.5 seconds later, with which the HMI also loads the radio's screen into it. When our window was off the screen already before the choice, 1.0.7 sent nothing at all, thinking that our tile was left alone then. It is not: the radio's empty CarPlay takes its place (logi41). Reading the tiles anew brings ours back, but at "Loading", as the app runs already and nobody tells the HMI that it was opened. So since 1.0.8 we tell it, with `NotifyLaunchQtApp` and our number. Neither this nor the loading of the media tile was tried in the car yet. The HMI also keeps a note of the app in each tile
([fourth.h](../src/fourth.h)). Once our window is seen, the note of the fourth tile is put back to our app's number, which is learnt when the app was opened from the
list of apps, and the HMI is told `NotifyUpdateHomeScreenWidgetOne`. Any other build of the HMI is left alone. Not tried in the car yet.

When the radio opens an app like ours it gives it the sound (source 92), and CarPlay loses it; the music stopped some seconds after the window had come back. Within 30 seconds after such an opening, and only when our window has just come to its place, that is not taken for a choice of the driver: CarPlay is asked for as the source again (voice.h, route.h), three times at most.


**Our app stays open** (since 1.0.10, [choice.h](../src/choice.h); it works in the car). The HMI keeps the list on the driver display as a table in memory, with an app's number for each line: `0x63` for CarPlay.
It is this number that makes it swap the tile and end our app. With a number it does not know, it does nothing with the choice. So while a phone is with us that line has `0x61`, and it gets `0x63` back when the phone
has gone. The HMI makes the table anew whenever its apps change, so it is looked at five times a second. The choice itself is read from the memory for events between the radio's programs: `NotifyDataUpdate` with
the text `6,sequence,count,31,app,line,1`, where 31 is this list. Then the phone is asked to play, the car's source follows, and our window comes on the whole screen as it is. If it is off the screen, with all four tiles closed after Home, only the music comes: the radio cannot be asked to open a tile, and reading the tiles anew left "Loading" on ours (logi44). The table is found by its name and that of its column, and only in the build of the HMI
that we know; otherwise everything is as described above. 1.0.9 refused the table for its size and expected numbers instead of a text, so it changed nothing (logi43). The line is taken over only after a choice was heard once
(`data/choice.bin`), so that it is never left without anybody to answer.

**Two fingers** (since 1.0.14, [session.h](../src/session.h)). The touch HID the phone is given (after info.rs of LIVI) describes two fingers; the QML passes up to two touch points, each with its place and whether it is down, through shared memory (`x | y<<10 | down<<20 | id<<23`). The session keeps both and sends one report of both whenever either changes, so the phone can zoom and turn the map as it does in a factory CarPlay. 1.0.13 only counted how many the screen notices (the car reported two).
The radio has Qt 5.1, and one property it does not know keeps the whole screen from loading: 1.0.14 had `mouseEnabled`, from Qt 5.3. [tests/qml51.py](../tests/qml51.py) compares the QML with what 5.1.1 has, and [problem.qml](../qml/problem.qml) is shown if it does not load all the same.

**The SensusCarPlay icon** ([session.h](../src/session.h)). iOS sends `requestUI` without a URL when the icon is tapped. The receiver asks the window to open Settings. In the live tile the window first asks for the whole screen. Video keeps decoding while Settings is open. **Done** brings the picture back.

**Home** ([home.h](../src/home.h)). The dock can still ask to go Home with `requestViewArea`. The app then tells the HMI of the car's Home button, with `NotifyRmtCtlEvent` of `IPILib.dll`: its number, and 0 when it is let go. The number is read from the HMI's table `keyTable` in `\windows\initDB.dat`, where Home is called `cancel`. If the table is not as known, nothing is pressed.

**Calls** (since 0.21.0 as the radio's own CarPlay has them; they work in the car, a V90CC with IHU 3.2). The iPhone is offered 8, 16 and 24 kHz only: with 32 kHz, which it chose before,
the "Voice Output" refused the format, took 48 kHz instead and then stopped after a second. The radio is asked for its sound (kind `0x11`), the microphone's driver is told of the
call with `waveInMessage` (`0x6b` 2, `0x75` 1 for a wide band, `0x64` to begin with the removal of the echo), and both run at the phone's rate; afterwards `0x65`, `0x75` 0, `0x6b` 0.
The iPhone says `disableBluetooth` at the start of each session. The radio's own CarPlay then sends the HMI the event `requestBTDeactive`, and `requestBTActive` when the phone has
gone; so do we ([release.h](../src/release.h)). The HMI answers about a second later (function 10); since 1.0.4 a call waits for that, 2.5 seconds at most. A mark in a file has the next start give Bluetooth back after a bad end.

## 7. The car's own CarPlay

[quiet.h](../src/quiet.h)

It waits in vain for the phone and shows "Apple CarPlay connection error" after 20 seconds. `DiPO.exe` has a switch at `0xD03F9` that makes it ignore
such errors, which it uses itself when it starts anew. We set this byte while a phone is with us, and clear it afterwards. Before that, the
code from `0x1E000` to `0x38000` has to have the checksum `4971FD1F` (FNV-1a over 32-bit words). Any other program is left alone.

**The voice button on the wheel** ([wheel.h](../src/wheel.h), since 1.0.20). The HMI tells `DiPO.exe` of it whether or not its own voice control answers as well: button 5, down, held after 800 ms, up. Its
own CarPlay then sends the phone `requestSiri` with `siriAction` 2 for held and 3 for up. We do the same; a short press is left to the car.

**The song on the driver display** ([title.h](../src/title.h), since 1.0.20). After `notifyDimMediaInfoUpdate` the HMI asks `DiPO.exe` for title, artist and album (its function 23), also while the phone is
with us. `DiPO.exe` has the phone send them with `NIPodSystemApdh::StartNowPlaying`, but only at the start of a session of its own. We make the same call. It keeps each title in the next of five
places, and tells its HMI side the number of the place only in a session of its own; so that number is set by us, under the same check of the program as above. The cover:
`DiPO.exe` fetches it from the phone and lays it in the shared memory `DiPOAppSharedMemoryKey`, but only while its information part counts as begun. We set that mark while the phone is with us, and keep
the two values at 0 through which it would then mute the car's music. The HMI takes a title once, so it is told when the cover is there, or after four seconds without it.

### Choices while the phone is connected

The app counts up a number in the shared memory with each choice ([shared.h](../src/shared.h)). The receiver then reads the file again, sends the map's address once more with `showUI` if it has become another one, at most twice a second, and
makes up the difference in the zoom with steps. The size of the picture and the route are agreed on when the phone connects, so they stay as they are until then ([cluster.h](../src/cluster.h), `live`).
**Directions** and **Now playing** are windows of their own in the phone: the one that is open is closed with `stopUI` first, and the address follows 400 ms later.

### The route under the map

[guide.h](../src/guide.h), [under.h](../src/under.h). **Not in the settings any more** (`cluster::below`): on a cable the phone offers the channel and then refuses each message with 400, as it only opens it without one. The code stays for a way that works. The phone offers `iAPChannel` in its first `SETUP`; only then, and only if chosen, we name it among the enabled features. It opens
a stream of type 130, encrypted as the others, with packages of a head of 32 bytes around iAP2; what we say goes as the command `iAPSendMessage`. There we tell who we are, with a route guidance component, prove it with the car's chip, and ask with
`0x5200`. The phone answers with `0x5201` (state, arrival, distances, which turn) and `0x5202` (one turn: kind and street), and then only with what changes. The display gets it in its lines for directions, at most once a second, the arrow as a PNG from `data`.
LIVI leaves this way alone on a cable, too. If the phone does not answer there within 20 seconds, nothing more is tried and the rest of CarPlay goes on.

The lanes come over the same way (`5204`, and with the route which of them counts just now). [lanes.h](../src/lanes.h) makes a PNG of them, as the display takes one in the fifth line of its directions.

The other choices are in what the phone reads when it connects (`/info`): the side of the steering wheel is `rightHandDrive`, **Text size** changes the millimetres of the display, **Map content** its `safeArea`. The arrival time is a part of the map's address, which can be sent anew at any time. So are a compass and the speed limit sign; they are not among the settings, and the address asks for no compass and leaves the sign to the phone.

**Now playing** in place of the map is `nowplaying://`, which the iPhone names among the addresses for this display (luka-dev/mib2q-carplay-rgi). The session still begins with a map and asks for it right after, as an address the iPhone does not know might leave the display black.

**The place under the map** ([under.h](../src/under.h)). Where the car's navigation writes "Position" and the street, the HMI calls a function of `DIMManager.exe` through
the shared memory `UI_FUNCDB_QUEUE_FUNCTION_nn`. We put the same call with the route, in the lines for directions, which are wide and have an arrow but are higher than the street's. So that no street flashes up in between, the HMI's own call is turned aside: in the program's table of
functions its line gets the address of a function that only empties the call, and the real address stands in the free line 20, which only we call. What the HMI wanted to write stays readable. The last
one is written again when the route goes, and directions of the car's navigation put everything back at once. All this happens only in the very program we know (addresses and sums), in memory only, and is
undone at the end, after a crash, and by the next start. The HMI writes there only when the street changes, so after ten seconds without a word from it ours does not wait any longer.
What stood there before is then unknown: at the end the HMI gets the event `ReLoadingDimDisplay`, as after a lost connection to the display, and forgets what it wrote. It writes again only at a word
from the navigation, which a parked car does not give, so `ICDTbTInfoUpdated` of `Guide` follows, every 0.4 s until it has written, six times at most. The HMI then has `DIMManager.exe` draw the road sign, and writes
when that is done; but of a sign that is kept there already nothing is told. So function 14, which throws the kept ones away, is called before.

The radio's own notice of a new song lies over this for four seconds, in the same place, with the whole title. It comes from a part of the HMI (`NextSong`) that listens to the same `notifyDimMediaInfoUpdate` as the place between the gauges, but only while the
source it was last told is CarPlay (0x41). It is told by an event that nobody else listens to, `UpdateAudioSrcForNextSongEvent` of `DIMChart`. Until 1.0.21 a setting of ours, **Always**, gave it Android Auto's number (0x43), and the HMI keeps that when our program
is killed: then the notice was missing for good. So CarPlay's number is told for each phone and with each title ([tiles.h](../src/tiles.h)).

## 8. Start with the car

[boot.h](../src/boot.h), [service.h](../src/service.h), [reopen.h](../src/reopen.h). **Since 1.0.5; it works in the car (seen with 1.0.6).**

The radio starts a program by itself, about a minute after it was switched on or before it opens the app, if the app's manifest names it as `ServiceProcessName1`.
Ours names the receiver, in a line that is a comment as shipped; the switch in the settings changes its first letter in place. The radio reads that at its next start.

In 1.0.0 the receiver ran and the phone connected to it, but the app's own window never came up: the radio waits for a service to report to its app manager. The radio's
Qt does that when a `QCoreApplication` is made from the command line the radio has given, as Homebrew's service does it. So a receiver started by the radio loads `Qt5Core.dll` and leaves its
first thread to it. One started by the app has nothing to do with Qt. The radio's own CarPlay answers with `NotifyAppActivateFinEvent` (issue #2); that is the next thing to try if this is not enough.

Whatever goes wrong, the app has to open again:
- The first thing the service does is to put the line to sleep. It comes back once the app's window was seen to open while the service runs.
- After two starts that were bad, or without that window, the switch goes off. Once it has worked it takes five: a drive of less than half a minute looks like a bad start.
- Once it has worked the line stays. If the window later does not come although the radio was asked for it, it sleeps again.
- An update has to show anew that its window opens.
- A file or folder on a USB stick whose name begins with `SensusCarPlay-off` turns it off and gets the reports.

There is a second way: an app that was in the fourth tile is opened by the radio after some 70 seconds, and listens for the phone then if the switch is on. When the phone comes and
there is no window, QtArbiter is asked to open it.

What the radio does not give yet just after its start, Bonjour and the firewall, is asked for again. The receiver ends when Homebrew has an update
of the app ready, but not while CarPlay is on.

## 9. Without a cable

[bluetooth.h](../src/bluetooth.h), [hotspot.h](../src/hotspot.h), [places.h](../src/places.h)

**Bluetooth.** An iPhone looks for a service in the car's Bluetooth, `00000000-deca-fade-deca-deafdecacaff`. The radio does not use the Bluetooth of Windows CE
(`btdrt.dll`) but a driver of its own, with `btapi4.dll` in front of it. Each program has its own services there, and they are gone when the program ends. How to
use it is from `bt.c` of SensusAndroidAutoPlus. The phone opens the service, and they speak iAP2: who we are, the proof of the car's chip, then
the phone asks for the Wi-Fi (`0x5702`). All of this was seen in the car. The radio refuses to send 928 bytes at once (error 18), so larger messages go in pieces.

**The hotspot.** The car's connectivity module makes it, not the radio. `Telematics.exe` tells its name and password to any program that asks (command `0x40b`), whether
it is on (`0x400`), and switches it on. The phone gets name, password and a channel (`0x5703`). The car does not tell the channel. A computer in the hotspot saw 6, so this is told most of the time.

**The session.** With `0x4301` the phone gets our receiver's port, its names, and the private addresses of the radio. The receiver is
the same as on the cable, but over IPv4, with the firewall rules to match.

**The way to the radio.** The module lets the hotspot's guests through to the radio only while the car has its internet over Bluetooth. Measured in the car with a computer: the radio then has
a second address, from the phone that gives the internet, and our receiver answers there. The inner address (198.18) never answered. The phone is told such an address when there is one, otherwise the inner one, and again when it changes.

**The radio goes to the phone** ([call.h](../src/call.h), [dns.h](../src/dns.h), since 0.14.0, not tried in a car). An iPhone has a service `_carplay-ctrl._tcp` and may wait until the receiver asks it there to connect (`GET /ctrl-int/1/connect`), as LIVI and
mhi2-wireless-carplay do. Multicast may not pass the module, so each address of the hotspot's network (192.168.55.x, as seen in one car) gets an echo and a Bonjour question of its own. The report says who answered.

**The source of the car's internet is no way in.** 1.0.14 and 1.0.15 switched it in the test (command `0x30f`, 2 the car's own SIM, 1 the radio's side). The car did it, but the radio lost its default route and reached not even
the hotspot itself, and nothing arrived from the phone either, though it was in the hotspot. Since 1.0.16 nothing is switched, [source.h](../src/source.h) only undoes what a test cut short has left. [traces.h](../src/traces.h) has the radio's routes, its counters and
who is at our door in the report: a guest's own address there would mean plain routing, that of a box between NAT.

Not known yet: whether the module lets the radio through to its guests. The report says whether connections were begun at our door and not finished, which would mean that the phone reaches us but our answer
does not get back.

## What the program writes

Into its own folder `data` on the radio, and the reports also to a USB stick if one is plugged in ([live.h](../src/live.h), since 1.0.15: from the first line on, read from the file in the radio every two seconds): the report, its own key, the keys of paired phones, and notes for putting the driver display back. **Clear
data** deletes them. **Copy programs to USB** copies the programs that speak with the car's connectivity module to your USB stick, for looking at them at home; they may hold the name and password of your hotspot.
**These belong to Volvo: keep them to yourself.** Nothing of them is copied without that button.
