# SensusCarPlay

An independent CarPlay receiver for Volvo Sensus IHU 3.2: CarPlay on the centre screen and a separate map on the driver display. Package 0x000000E9. This is an unofficial project, not affiliated with Volvo or Apple, and you use it at your own risk. **Working in the car: the picture on the centre screen and touch, the map with route information on the driver display without flicker, music, Siri and phone calls.** In Homebrew, add `klusekP/SensusCarPlay`.

Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)

## If the iPhone does not connect

If the app stays on "iPhone: waiting", or the car shows a CarPlay connection error, the car's own CarPlay may be taking the iPhone first. These steps helped a user with a V60 (MY2020, IHU 3.2):

1. In the car's settings, turn off the automatic start of Apple CarPlay.
2. Plug the iPhone in and open the car's own CarPlay by hand once.
3. Unplug the iPhone.
4. Open SensusCarPlay and tap **Connect**.
5. Only now plug the iPhone in again.

This is a workaround and may not help in every car. If it does not, please [open an issue](https://github.com/klusekP/SensusCarPlay-Source/issues) with your car's model and year, IHU version, iOS version and the report from **Settings > Test > Save to USB**.

## 1.0.22-beta • More choices for the driver display

- **The driver display follows your choices while CarPlay is on.** Zoom, arrival time, what is shown and where the directions stand no longer need a new connection. Resolution, Text size and Map content are settled when the iPhone connects and are greyed out until it is disconnected. [All settings, with pictures](docs/settings.md).
- **New under Settings > Driver display:**
  - **Text size:** smaller or larger letters and directions, as sharp as before.
  - **Map content:** the directions and the middle of the map higher or lower between the gauges.
  - **Arrival time: Auto** leaves it to the setting in the iPhone.
- **Steering wheel: Left or Right**, under **Settings > General**: the iPhone arranges CarPlay for the side you sit on. Choose it before the iPhone is connected.
- **Driver display only**, under **Settings > General**, off as shipped: the map stays on the driver display and the sound goes on, while the centre screen keeps what is on it until you ask for CarPlay.
- **Navigation prompts are played apart from the music**, so the volume knob can set them on their own. The music is lowered for a prompt and comes back after it.
- **Song under the map** has two choices now, **Off** and **On change**. **Always** is gone; whoever had it gets **On change**.
- **CarPlay no longer comes to the front by itself** when you have opened another app.
- **The map between the gauges changes between light and dark** together with the centre screen.
- **More reliable:** after a lost connection over the cable the app keeps trying instead of giving up, and a sound output that fails is set aside without stopping the others.
- **One more version of the car's own CarPlay program is known** (0f5d5c05): its error message is kept away there as well, and the song gets to the driver display.
- Thanks to Egor Blinov ([escaton](https://github.com/escaton)) for the navigation prompts and the theme of the map, to Pavels Urbanovics ([paveurba](https://github.com/paveurba)) for Driver display only, to [rexdivakar](https://github.com/rexdivakar) for the reconnection and the safer sound output, to [zengchao0215](https://github.com/zengchao0215) for the second CarPlay version, and to [chazstephens](https://github.com/chazstephens) for the sound test!

## 1.0.21-beta • Light and dark, smooth changes of size

- **CarPlay follows the car's day and night:** new under **Settings > General > CarPlay theme**. **Auto**, the default, changes between light and dark together with the car; a short shadow changes nothing. **Light** and **Dark** keep one of them. For Auto, set the appearance of CarPlay on the iPhone to Automatic.
- **Smooth change between the open tile and the whole screen:** the picture grows, shrinks and fades over instead of jumping.
- **The SensusCarPlay icon on the CarPlay screen opens the app's settings**, and CarPlay plays on behind them. Until now it led to the car's own screen; for that, use the car's Home button or the one in the CarPlay dock.
- **IHU 3.1:** Homebrew now offers the app for these radios as well, after reports from three cars.
- Thanks to Egor Blinov ([escaton](https://github.com/escaton)) for the theme, the smooth changes and the settings icon, to Roland Wunderlich ([rolandwunderlich](https://github.com/rolandwunderlich)) for IHU 3.1, and to [Prada369](https://github.com/Prada369) for the notes on how the car's own CarPlay starts!

## 1.0.20-beta • The song on the driver display

- **Title, artist, album and cover of what the iPhone plays** are now passed on to the driver display, to the place where the radio shows its own music. To see them there, turn off the map on the driver display in the car's settings.
- The app has the radio's own CarPlay ask the iPhone for them. This works only with the version of the car's CarPlay program that the app knows; with any other nothing changes.
- **Song under the map:** new under **Settings > Driver display**. **On change**, the default: only the car's own short notice of a new song. **Always**: the title and artist stay under the map with a small cover on the left, where the car's own navigation shows "Position" and the street. The car's own notice of a new song does not appear then, and the place keeps its size. When you choose another setting, "Position" is back within a few seconds. **Off**: no songs on the driver display at all, also not with its map turned off. While the car's navigation gives directions, they are shown as usual.
- **Siri with the voice button on the steering wheel:** hold it to talk to Siri, press it briefly for the car's own voice control.
- Thanks to [josepho-dd](https://github.com/josepho-dd) for the comparison with the factory CarPlay!

## 1.0.19-beta • Your map on the driver display

- **New settings for the driver display**, under **Settings > Driver display**. [All settings, with pictures](docs/driver-display.md).
  - **Resolution:** 640 × 480, 720 × 540 or 800 × 600. A higher one makes the directions smaller and shows more of the map, in every navigation app.
  - **Map zoom:** up to five steps closer or further away. Apple Maps and Google Maps follow it, Waze does not.
  - **What is shown, and where:** the map with directions, the map only or the directions only; directions on the left, on the right or at the top; arrival time on or off. These are meant for Apple Maps, other apps may ignore them.
  - The choices are kept and count from the next connection on. With nothing changed, the map looks as before.
- **Smoother picture on the centre screen:** the graphics chip now reads the decoder's pictures directly instead of having them copied. If the radio does not support it, the app goes on as before.
- **The live tile keeps its picture** while it changes between the tile and the whole screen.
- **Start with the car** is no longer switched off by two short drives, and an update has to prove itself again.
- **More reliable:** the app tries again when the car's sound output fails, a phone that stops answering does not block **Stop** any more, an old map goes away when its decoder has given up, and **Save to USB** does not freeze the screen.
- Thanks to Egor Blinov ([escaton](https://github.com/escaton)) for the smoother picture and the live tile, and to Alec Meelan ([alecmeelan](https://github.com/alecmeelan)) for the code review and its fixes!

## 1.0.18-beta • CarPlay in the open tile

- **CarPlay can stay visible in the open tile on the home screen**, not only on the whole screen. The iPhone redraws its picture for the smaller space, and it fills the tile below the title. Every touch there goes to the iPhone. The button at the top of the CarPlay dock opens the whole screen.
- **New look of the tile:** the title covers the whole part of the tile that belongs to the radio, and its icon and letters are in line with those of the radio's own tiles. It is the same while the app waits for the iPhone.
- **With the live tile on, the whole screen looks the same as with it off:** as sharp, with icons and bar of the same size, and with round corners, in the tile as well.
- The live picture is an experiment and off by default: stop the receiver, open **Settings > General > Live CarPlay tile**, turn it on and connect as usual. With the switch off CarPlay stays on the whole screen, as before. [How to turn it on, with a picture](docs/live-tile.md).
- **With the automatic start of Apple CarPlay turned off in the car's settings**, the app now asks the radio by itself to change the iPhone over to CarPlay, about five seconds after it is plugged in. The car's own CarPlay does not have to be opened.
- **For cars where the iPhone is found but does not connect:** the app now also accepts an IPv4 address from the iPhone, asks again when no address comes, and announces itself anew if the iPhone's connection does not show it. The report says more about each of these steps.
- The live tile was made by Egor Blinov ([escaton](https://github.com/escaton)). Thank you!

## 1.0.17-beta • Clearer directions, softer music

- **The voice of the navigation is clearer.** The iPhone sent it in the quality of a telephone call (8 kHz), because it takes the lowest one it is offered. It is now offered only the quality of music (44.1 kHz), as the factory CarPlay does.
- **Music from the iPhone is turned down for as long as somebody speaks**, and comes back right after that. Until now it stayed low for about two seconds more.
- **Over the radio or another source of the car**, directions now ask for the car's sound the way the factory CarPlay does, and pass on how much the iPhone wants it turned down, so that the radio is not muted. If the car does not allow it, the app goes back to the way it did it before.

## 1.0.16-beta • Tidying up touch and the wireless test

- **Two fingers on the map work in the car.** A finger that is on the screen while the iPhone disconnects is no longer still down for the next connection.
- **Wireless test no longer switches the source of the car's internet.** The test in the car showed that it does not help: the radio then cannot reach the hotspot at all. If a test of 1.0.14 or 1.0.15 was cut short, the car's own SIM is put back at the next start.
- The report of the wireless test no longer repeats the same error hundreds of times.
- Wireless CarPlay does not work yet: the iPhone joins the car's hotspot, but does not reach the radio from there.

## 1.0.15-beta • The app opens again

**1.0.14 does not open in the car: please update.** Its screen used something that the car's Qt 5.1 does not have. The car then waited for the app and did not open others, such as Homebrew, either. If that happened: hold the button below the centre screen until the radio restarts, then open Homebrew first and update.

- The app opens again, with two fingers on the map as described for 1.0.14.
- If the screen of the app cannot be loaded, a plain one with a message is shown, so that the car does not go on waiting.
- **With a USB stick plugged in, the reports are written to it from the start**, in the folder `SensusCarPlay`, as well as in the car. Reports of the same name from before are replaced. Without a stick nothing changes.
- Each version is now checked against what Qt 5.1 has before it is released.

## 1.0.14-beta • Two fingers on the map, and a try at wireless

CarPlay over the cable works as in 1.0.13.

- **Two fingers on the centre screen** are now passed on to the phone, so the map can be zoomed and turned the way it is in a factory CarPlay. One finger works as before.
- **Wireless test** now also, once the phone is there over Bluetooth, asks the car's connectivity module to take its internet from the radio for the length of the test, in case that is what lets the phone reach the radio through the hotspot. It is put back to the car's own SIM when the test ends, and the next start puts it back too, should the test be cut short. The car may be without its own internet while the test runs.
- The report of that test now says whether the car really changed the source, what the radio's routes and network counters are before, during and after it, and what kind of address knocks at the receiver. These are only read; whole addresses are not in the report.

## 1.0.13-beta • Readings for wireless CarPlay and for two fingers on the map

CarPlay over the cable works as in 1.0.12. This version only collects what is needed for the next steps.

- **Copy programs to USB** (Settings, **Test**) now copies the radio's programs that talk to the car's connectivity module, which makes the Wi-Fi hotspot. It only reads them. The files belong to Volvo and may contain the name and password of your hotspot: do not publish them.
- **Wireless test** also reads three more values from the module. They may tell the hotspot's channel and where the car takes its internet from.
- The report says how many fingers the centre screen notices at once. Two fingers do not zoom the map yet.
- **Not tested in the car yet.**

## 1.0.12-beta • The car icon in CarPlay works

- The icon that iOS adds to the CarPlay screen now has the look and the name of SensusCarPlay, instead of an empty placeholder.
- Tapping it does what the car's Home button does: the home screen of the car opens with its tiles closed. The music and the map on the driver display go on.
- **Not tested in the car yet.** If the app does not recognise the Home button in your car's software, tapping the icon does nothing.

## 1.0.11-beta • No more "Loading" on the tile, new look

- New look of the connection screen, the small view and the settings, by KristupasTrr. The whole small view can now be tapped to open the full screen.
- The words “Loading…” no longer stay on the SensusCarPlay tile after you choose **Apple CarPlay** on the driver display while all tiles on the home screen are closed. In that case the music starts and you tap the tile to open CarPlay.
- 1.0.10 was tested in the car: choosing **Apple CarPlay** on the driver display brings the music and the running app back at once, without loading it again.
- **The change to the tile is not tested in the car yet.**

## 1.0.10-beta • The new way of choosing Apple CarPlay now takes effect

- 1.0.9 did not recognise the radio's list of sources, so everything still worked the old way: after choosing **Apple CarPlay** on the driver display the app was sometimes closed and loaded again, or an empty grey tile was left. Both the reading of the list and the reading of the choice are corrected.
- The app takes over **Apple CarPlay** only after it has noticed a choice on the driver display at least once. **After the update, connect the iPhone and choose another source there first**, for example FM. This is needed only once.
- **Not tested in the car yet.**

## 1.0.9-beta • Choosing Apple CarPlay on the driver display keeps the app running

- Choosing **Apple CarPlay** on the driver display should now only start the iPhone's music and bring the running app to the full screen. Until now the radio closed the app and it had to load again, which took about 4 seconds.
- When you choose the radio or another source, the app keeps running in the background, with the map on the driver display.
- The empty grey tile after pressing Home should be gone. It came from the radio's own CarPlay, which is no longer opened.
- If the radio's list is not as expected, the app leaves it alone and everything works as in 1.0.8.
- **Not tested in the car yet.**

## 1.0.8-beta • Icon and name on the small view, the tile after choosing CarPlay from the home screen

- The small view now has a bar at the top with the app's icon and name. That area used to be black.
- If you had left CarPlay with the Home button and then chose **Apple CarPlay** on the driver display, the radio put its own empty CarPlay in place of our tile. The app now asks the radio to bring the SensusCarPlay tile back. Tap it to open CarPlay.
- **Not tested in the car yet.**

## 1.0.7-beta • Better sound for music

- Music now goes to the radio's output for media, the one the factory CarPlay uses. Until now it went to the output for directions and short sounds, probably the reason for the poor quality. Siri and calls are unchanged.
- If the radio refuses that output, the app goes back to the old way by itself. **If you hear no music at all**, disconnect the iPhone, open the settings, choose **Test** and tap **Music output**, so that it says “old way”. Then connect the iPhone again.
- The media tile no longer stays at “Loading…” after you choose **Apple CarPlay** on the driver display. This was a mistake in 1.0.6.
- If you had left CarPlay with the Home button before choosing it on the driver display, its tile now stays as it is. Tap it to open CarPlay.
- **Tested in the car:** music sounds clearly better.

## 1.0.6-beta • Back to CarPlay after choosing it on the driver display

- After you chose **Apple CarPlay** on the driver display, the radio showed an empty tile with the phone's name instead of our window. The app now asks the radio to load the SensusCarPlay tile itself. If that does not work, it opens the window as before.
- The iPhone's music should no longer stop after the app is opened again.
- **Not tested in the car yet.**

## 1.0.5-beta • Start with the car (experimental)

The **Start with the car** switch in the settings works again. It is off by default. **It works in the car (tested with 1.0.6).**

1. Open the app, go to the settings and turn the switch on.
2. Turn the car off, lock it and wait a few minutes until the radio has shut down completely. Then start the car and wait about 2 minutes.
3. Open the app. This has to succeed **once** before autostart is turned on permanently.
4. The next time you start the car, connect the iPhone after about 2 minutes. CarPlay should open by itself.

**If the app does not open** (the spinner keeps turning forever):
- Restart the radio. Autostart turns itself off for the next start until the app's window has opened at least once.
- After two failed starts the switch turns off for good.
- You can also insert a USB drive with a file named `SensusCarPlay-off.txt` (it can be empty). It turns autostart off within about 10 seconds and saves the reports to the USB drive. Then restart the radio and delete that file from the USB drive.

## 1.0.4-beta • Calls started right after connecting

- A call now waits until the car's Bluetooth has let go of the phone (usually about 1 s, at most 2.5 s after connecting). This only affects calls started immediately after the iPhone is connected. This change has not been tested in the car yet.

## 1.0.3-beta • New icon, sound stays after choosing CarPlay on the driver display

- A new, dark and calmer icon. Only the plus is in colour.
- After you choose CarPlay on the driver display, the app no longer closes its own window, because that made the sound disappear.
- An attempt to fix the bottom tile, which turns into an empty “iPhone” after that choice (not tested in the car yet). If it still changes, open the app from the app list.

## 1.0.2-beta • Apple CarPlay back in the source list

- “Apple CarPlay” could disappear completely from the media list on the driver display. The radio builds this list once and remembers it, so if it did so a moment too early, CarPlay never appeared. The app now makes the radio rebuild the list after the iPhone is connected and after it is disconnected.
- **Not tested in the car yet.**

## 1.0.1-beta • The app opens again, the tile after choosing CarPlay on the driver display

- **Important: in 1.0.0, turning on “Start with the car” prevented the app from opening after the car was restarted** (the radio showed a spinner forever). Starting with the car has been removed and the switch is inactive. Disconnect the iPhone, install this version and restart the radio.
- The small view has a **Full screen** button in the middle, with the connection status above it. The iPhone's picture is now shown only in full screen.
- Every time the iPhone is connected, the app asks for full screen, also when the radio has moved it back to a tile.
- After CarPlay was chosen on the driver display, the radio hid the app's window and left the factory CarPlay (“iPhone”) on the fourth tile, where it was empty. The app now returns to the screen by itself, and the tile gets the app's number back.
- The radio assigns numbers to apps itself. To let the app learn its own number, **open it once from the app list** with the phone connected and leave it on the screen for a few seconds.
- When the window has to be reopened, the sound disappears for a few seconds.
- The change is in the radio's memory. The radio saves the tile layout itself when it shuts down, just as it does after you tap an app's icon.
- **Not tested in the car yet, try it only while parked.**

## 1.0.0-beta • New screen

- When the app opens, there is a single **Connect** button in the middle. Disconnect the iPhone, tap the button, then connect the phone with a cable.
- The gear in the top right corner, visible when no phone is connected, opens the settings with two tabs: **Settings** and **Test**. **Test** holds the whole previous screen with the report and the buttons.
- **Do not turn on “Start with the car” in this version.** The app did not open after the car was restarted.

## 0.21.1-alpha • The “iPhone” tile opens our app

- After several source changes on the driver display, the factory CarPlay (“iPhone” with a logo) stayed on the bottom tile while our app kept running out of sight. Tapping that tile should now open our app. The sound may disappear for a moment.
- **Not tested in the car yet.**

## 0.21.0-alpha • Calls the way the factory CarPlay does them

- For calls, the iPhone is offered the same audio formats as by the factory CarPlay (8, 16 and 24 kHz). Previously it chose 32 kHz, which the radio's call output does not accept.
- Before a call, the microphone driver is switched to call mode with echo cancellation, and switched back afterwards.
- While CarPlay is in use, the radio is asked to release Bluetooth, and to restore it after the iPhone is disconnected. **If Bluetooth does not come back by itself, open the app again or turn it on in the radio's settings.**
- The map on the driver display reaches lower, almost to the thin line, and the directions are spaced away from the top edge.
- Tested in the car (V90CC, IHU 3.2): calls and the new map position work.

## 0.20.2-alpha • Choosing CarPlay on the driver display

- Working in the car: “Apple CarPlay” is in the source list and disappears after the phone is disconnected.
- After CarPlay was chosen on the driver display, the radio put its own CarPlay on the fourth tile and closed the app's window, and the sound with it. The app now asks the radio to open the window again. The connection to the iPhone and the map on the driver display are not interrupted.
- The text on the media tile is sent once more after such a choice.
- **Not tested in the car yet, try it only while parked.**

## 0.20.1-alpha • Steering wheel buttons

- Some presses of “next”, “previous” and “play/pause” were lost. The app now reads them more often and does not mistake the start of a new press for the end of the previous one.
- **Not tested in the car yet.**

## 0.20.0-alpha • Apple CarPlay in the source list (attempt)

- The radio adds “Apple CarPlay” to the source list only when its own CarPlay program answers that it has a phone. The app now sets that answer while the iPhone is connected and reverts it at the end.
- The change is only in the radio's memory. No file in the car is changed, and restarting the radio removes it.
- **Not tested in the car yet, try it only while parked.**

## 0.19.0-alpha • Source list on the driver display, another approach

- 0.18.0 in the car: the media tile shows “Media from Apple CarPlay”, but CarPlay is still missing from the source list on the driver display.
- The app sends three more of the factory CarPlay's events, including the one about media for the driver display.
- The **Get screen programs** button copies to a USB drive the two radio programs that draw the tiles and the source list, for analysis at home. It only reads them. These are Volvo's files: do not publish them.
- **Not tested in the car yet, try it only while parked.** If the screen goes dark while copying, remove the USB drive.

## 0.18.0-alpha • Tiles and source list, second approach

- In 0.17.0 the buttons worked in the car, but the text on the tiles and the source list did not change.
- The app now also sends the radio's screen the events the factory CarPlay uses to say: there is an iPhone, playing, paused, disconnected.
- **Not tested in the car yet, try it for the first time only while parked.** If the radio behaves strangely, tap **Stop** and disconnect the iPhone.

## 0.17.0-alpha • Buttons in the car and CarPlay in the source list

- The next, previous and play/pause buttons on the steering wheel and below the screen: when CarPlay is the source, the radio passes them only to the factory CarPlay. The app now reads them from there and passes them to the iPhone.
- After the iPhone connects, the app reports to the radio that CarPlay is running, as the factory one does. “Apple CarPlay” should appear in the source list, also on the driver display. Choosing it in the list on the driver display plays music from the iPhone.
- Source switching from 0.16.0 works in the car.
- **The buttons and the source list have not been tested in the car yet, try them for the first time only while parked.**

## 0.16.0-alpha • CarPlay is the radio's audio source

- When you play music from the iPhone, the app asks the radio to switch the source to “CarPlay”, as the factory CarPlay does. When you choose FM radio, the iPhone should stop.
- After the iPhone is disconnected, and after **Stop**, the app asks for the previous source to be restored.
- If the radio refuses, the method from 0.15.1 is used: the iPhone plays and FM is muted.
- After music is stopped in CarPlay, the radio does not come back by itself: choose it on the media tile. The factory CarPlay behaves the same way.
- The libraries from 0.15.3 were copied in the car without problems.
- **Not tested in the car yet, try it for the first time only while parked.** If the radio behaves strangely, tap **Stop** and choose a source on the radio.

## 0.15.3-alpha • More careful copying of the DiPO libraries

- **0.15.2 froze the radio** after **Get DiPO libraries** was tapped (seen in the car, cause not established). Do not use that button in 0.15.2.
- The app now reads the libraries only from the memory of the running `DiPO.exe`, loads nothing extra and does not look into other programs. It first saves the files in its own folder and then to the USB drive, slowly and at low priority. It stops by itself after 5 minutes.
- **Not tested in the car yet. Try it only while parked.** If the screen goes dark, remove the USB drive.

## 0.15.2-alpha • A button for copying the DiPO libraries

The factory CarPlay (`DiPO.exe`) shows “Media from Apple CarPlay” and “Phone from Apple CarPlay” on the tiles. Finding out how to do the same requires the libraries it uses.

- New **Get DiPO libraries** button: insert a USB drive, tap the button and wait for “Saved … of … DiPO libraries”. The iPhone is not needed. It may take a few minutes.
- The files go to the `SensusCarPlay` folder on the USB drive (`…-pamiec.bin`). The app only reads them and changes nothing in the radio. These are Volvo's files, do not publish them.
- **Stop** no longer saves the radio's libraries, unless the map did not work on the driver display.
- Sound works as in 0.15.1. **Not tested in the car yet.**

## 0.15.1-alpha • CarPlay music after the radio

In the car test of 0.15.0, CarPlay music did not come back after the radio had been turned on: the car refused to give the app audio. **The fixes have not been tested in the car yet.**

- After a refusal, the app asks the radio for audio the way the factory CarPlay does for short sounds. The radio should go quiet, and may play again after music is stopped in CarPlay.
- The app reads which source is playing. When you choose another one, it stops the music on the iPhone.
- **Stop** with a USB drive inserted also saves three of the radio's libraries (`-pamiec.bin` files) for analysis at home. These are Volvo's files, do not publish them.

## 0.15.0-alpha • Siri and call audio, music after the radio

A trial version. **It has not been tested in the car yet**; the results come from tests on a computer.

- **Calls and Siri:** the app asks the radio for audio with the same function as the factory CarPlay. The radio should mute whatever is playing and then resume it. Calls always work this way. Siri does so when something other than music from the iPhone is playing. If the radio refuses, the previous method is used.
- **Music after an interruption:** when another source takes over the audio, the iPhone is told that it is temporary. If the car gives the audio back within 30 seconds, the iPhone should resume the music by itself. After that time the driver starts the music, as with the factory CarPlay.
- **Reports:** those from the three previous runs are kept, so the next start does not erase the traces of an error.

## 0.14.2-alpha • No additional program

The app no longer starts a separate program to read the names of the Bluetooth functions. They are read at the end of **Wireless test**, if someone runs it. **This version has not been tested in the car yet.**

## 0.14.1-alpha • Full screen

It was reported that the app does not switch to full screen. Earlier logs show that the car sometimes loses that request, and the app repeated it only once. **The fixes have not been tested in the car yet.**

- The app asks for full screen up to 8 times, every 2 seconds. After you tap the tile, it starts asking again.
- If the car does not confirm that it has finished moving the app, the app no longer waits forever.
- The one-time reading of the Bluetooth function names no longer puts load on the radio while the app is opening.

The wireless CarPlay test works as in 0.14.0, described below.

## 0.14.0-alpha • The radio looks for the iPhone itself

An attempt at CarPlay without a cable. Until now the radio waited for the iPhone to make contact. Now it looks for the iPhone in the car's hotspot itself and sends it a connection request, as LIVI does. **This version has not been tested in the car yet**, and it is not known whether the car's hotspot will let the radio through to the phone. CarPlay over a cable works as in 0.13.0.

1. Leave the car on the internet connection from its own SIM card. Personal Hotspot on the iPhone is not needed.
2. Turn on the car's Wi-Fi hotspot and connect the iPhone to it.
3. Disconnect the cable, open the app and tap **Wireless test**. Then turn Bluetooth off and on on the iPhone.
4. Unlock the iPhone and wait 3 minutes. Tap **Stop test**, then **Save to USB**.

The app shows whether anything in the hotspot answers the radio, whether it found the iPhone and whether the iPhone agreed to connect.

## 0.13.0-alpha • CarPlay back at the bottom

In 0.12.0 sound after reconnecting and the buttons **worked in the car**, but the app moved to the media section. It now returns to the bottom of the home screen, like the factory CarPlay, and the radio stays in the media section. **This version has not been tested in the car yet.** It is not known whether the car will provide audio and buttons at the bottom the way it does in the media section. If it does not, you can go back to 0.12.1 in Homebrew.

- When the car refuses audio, the app asks for it again sooner than before.
- **Preparation for calls:** when connecting, the iPhone asks the car to disconnect Bluetooth. The app does not do that yet. On its first run it saves the names of the radio's Bluetooth functions, without running them, in order to find the right one.
- **SensusCarPlay Tile** is no longer needed and is removed from the repository. Remove it in Homebrew.

## 0.12.0-alpha • Sound after reconnecting, and buttons

This concerns CarPlay over a cable. **This version has not been tested in the car yet.**

- **Sound:** once audio had been given up to another source, the car refused it to the app until the app was restarted. The app is now registered in the car as a media app, like the radio, and after a refusal it asks for audio again in several ways.
- **The play, next and previous track buttons** reach the iPhone when CarPlay owns the audio. It is not yet known whether the car also passes on the steering wheel buttons this way.

After the update, the app may appear where the media apps are. The method of receiving the buttons comes from SensusAndroidAutoPlus (aaayd, GPL-3.0). The attempts at CarPlay without a cable are on hold for now.

## 0.11.1-alpha • The route from the hotspot to the radio

In the car, the iPhone **reported that it was ready for CarPlay without a cable**, but we gave it the wrong address and it did not reach the radio. A measurement with a computer showed that the car's hotspot lets traffic through to the radio only when the car has internet over Bluetooth. The app now waits for that connection before inviting the iPhone, and when the address changes it invites it again immediately. **This version has not been tested in the car yet.**

1. While parked, turn on **Personal Hotspot** on the iPhone and, in the car, choose internet **over Bluetooth** from that iPhone.
2. Turn on the car's Wi-Fi hotspot and connect the iPhone to it.
3. Disconnect the cable, open the app and tap **Wireless test**.
4. In the iPhone's Settings, disconnect the car in Bluetooth and connect it again. When it asks about CarPlay, agree.
5. Check that internet over Bluetooth has come back. If not, turn it on in the car once more.
6. Finally tap **Stop test**, then **Save to USB**.

## 0.11.0-alpha • An attempt at CarPlay without a cable

The Bluetooth test succeeded completely in the car: the iPhone accepted the car and asked for Wi-Fi. The **Wireless test** button now goes all the way: it gives the iPhone the car's hotspot and the address of our receiver. If the iPhone reaches it, CarPlay starts without a cable, with picture, sound and the map on the driver display. **This version has not been tested in the car yet.** It is not known whether the car's hotspot will let the iPhone through to the radio. CarPlay over a cable works as before.

1. While parked, turn on the Wi-Fi hotspot in the car's settings and connect the iPhone to it, manually this one time.
2. Disconnect the cable, open the app and tap **Wireless test**.
3. Turn Bluetooth off and on in the iPhone's Settings. If nothing happens for a minute, remove the car from the Bluetooth list and pair it again.
4. When the iPhone asks about CarPlay, agree.
5. Finally tap **Stop test**, then **Save to USB**.

If the hotspot is off, the app turns it on and **leaves it on**. The car is then not connected to another Wi-Fi network. Only the iPhone receives the hotspot's name and password; they are not in the report. The method of reading the hotspot comes from SensusAndroidAutoPlus (aaayd, GPL-3.0).

## 0.10.1-alpha • Fix for the Bluetooth test

In a car with IHU 3.2, **the iPhone opened our service and accepted us as a car with wireless CarPlay**. The test stopped at sending the certificate of the Apple chip, because the radio did not accept such a large piece of data. The data now goes in smaller parts. The test itself runs as in 0.10.0, and if the iPhone goes silent it ends after 45 seconds. This fix has not been tested in the car yet.

## 0.10.0-alpha • Bluetooth test

The new **Bluetooth test** button checks whether the iPhone would agree to CarPlay without a cable. **This is only a test: there is no wireless CarPlay yet.** CarPlay over a cable works as in 0.9.0.

1. While parked, disconnect the iPhone from the cable, open the app and tap **Bluetooth test**.
2. When the app asks for it, remove the car from the Bluetooth list on the iPhone and pair it again. You have 5 minutes, and you can leave the app during that time.
3. After the result, tap **Save to USB**. `bluetooth.txt` is also saved to the USB drive, without names or addresses.

For the duration of the test, the app adds two services to the car's Bluetooth and removes them at the end. It does not change the car's services, settings or files. The method comes from SensusAndroidAutoPlus (aaayd, GPL-3.0). The iPhone may show a CarPlay error during the test, because nothing answers its request for Wi-Fi. If Bluetooth behaves strangely after the test, restart the radio.

## 0.9.0-alpha • One kind of content on the driver display

- The driver display always shows what 0.8.0 called **iPhone's choice**. In Apple Maps and Google Maps this shows the map together with route information (tested in the car).
- All buttons are gone from the tile: the choice of content as well as **+** and **−**. Only the CarPlay preview remains, and tapping it opens full screen.
- The app is in English.
- It was also confirmed in the car that suppressing the error message, added in 0.8.1, works.

## 0.8.1-alpha • No CarPlay error message

- While the iPhone is connected to this app, the factory CarPlay skips its own errors, so it should not show the “Apple CarPlay connection error” message. After the app is stopped or the iPhone is disconnected, it reports them again.
- This works only with the version of the factory program that was checked. The change is in memory, disappears when the radio is restarted, and does not touch Volvo's files.

## 0.8.0-alpha • Route information on the driver display

- On the home screen tile, next to the CarPlay preview, you choose what the driver display shows: **Map**, **Map and time** (with the arrival time), **iPhone's choice** or **Turn only**. The change works during a connection and is remembered.
- The **+** and **−** buttons on the other side of the preview zoom the map on the driver display in and out.
- Everything is drawn by the iPhone and applies to Apple Maps. What it shows with other navigation apps has to be checked in the car.

## 0.7.1-alpha • Microphone in ChatGPT and calls

- **ChatGPT:** with its audio format (44.1 kHz), the microphone packets were too large for one network frame. They are now smaller.
- **Phone calls:** when the microphone is silent for a second and a half, the app asks the radio for it in a different way.
- **Home screen:** the tile shows the live CarPlay preview again, and tapping it opens full screen. The attempt to collapse the tile automatically did not work and was removed.

## 0.7.0-alpha • Map without flicker

- **Driver display:** the map has its own memory, and the display reads that instead of the factory map. The navigation keeps drawing into its own memory, which is then not visible. This method comes from [SensusAndroidAutoPlus](https://github.com/aaayd/SensusAndroidAutoPlus) (aaayd, GPL-3.0), where it worked in a car with IHU 3.2. **According to its author, the radio once restarted a few seconds after such a map was turned on, for an unknown reason.** For that reason, test it only while parked.
- After a stop, a crash or the iPhone being disconnected, the factory map returns. If this method fails, the app draws as before, with flicker.
- **Calls:** removed a constant audio delay of about half a second that could appear on a different output.
- Copies of the libraries and the navigation are now saved to the USB drive only if this method fails.

## 0.6.0-alpha • Calls and the small tile

- **Microphone:** it always works the way it did when Siri could be heard, and is amplified up to 10 times. When the phone is speaking, it is turned down so that the other person does not hear themselves.
- **Phone calls:** when the radio is handling the call itself over Bluetooth, our audio is muted. The app then tries other outputs, the next one in each call. Disconnecting the phone from the car in Bluetooth may be more reliable.
- **Home screen:** after you leave with the Home button, the app taps the bar above the tile for you to collapse it. If the radio does not accept this, a low bar remains instead of the large picture. Tapping it opens full screen.
- **Report:** copies of the libraries and the navigation are read from the correct addresses. These are Volvo's files and may contain your location: do not share them.

## 0.5.0-alpha • Replies and full screen

- **Replies from Siri and callers:** they reach the app but cannot be heard in the car, probably because the radio mutes music while we hold the microphone. The first four conversations after tapping **Connect** try four different methods, and from the fifth on the first one is used again: the microphone is released when the phone is speaking.
- **Full screen immediately** after opening. After you leave with the home screen button, a tile with the picture remains, and tapping it opens full screen.
- **Driver display:** the app no longer clears the map by mistake, and delivers its picture just before the display refreshes. The flicker should be less frequent, but it will not disappear.
- The report on the USB drive now also contains copies of the libraries and the navigation from the radio's memory (`*-pamiec.bin` and `*-dane.bin` files, up to 150 MB in total). These are Volvo's files and may contain your location: do not share them.

## 0.4.1-alpha • Clearing data

**Clear data** removes everything the app has saved from the radio: reports, pairing keys for phones, and `mapa.h264` from version 0.2.x. You have to tap it twice, and the receiver must be stopped. The iPhone pairs again at the next connection. The app does not delete files on the USB drive.

## 0.4.0-alpha • Sound

- **Sound from the car's speakers:** music, navigation and calls. When you choose the radio, the iPhone is told to pause. Navigation prompts then try to play on a second output.
- **The car's microphone** for calls and Siri.
- **Small view:** instead of text it shows CarPlay live, with touch and a **Full screen** button.
- **Driver display:** the factory navigation (`Navi.exe`) draws in the same place as we do, hence the flicker. Our map is now drawn at every display refresh, which should reduce it but will not remove it.
- After you tap **Stop**, the app copies to your USB drive, next to the report, `GraphicsLib.dll`, `Navi.exe` and the libraries it draws with, plus a dump of its memory (`Navi-pamiec.bin`), to work out how to stop that second map. These are Volvo's files, and the dump may contain your location or destinations: do not share them.

Sound works until the radio closes the app. The audio and microphone code is based on SensusAndroidAutoPlus (aaayd, GPL-3.0).

## 0.3.0-alpha • Picture

The connection and both pictures were tested in the car in version 0.2.3. This version displays them:

- **Centre:** CarPlay at 748 × 856 with single-finger touch.
- **Driver display:** a 640 × 480 map, independent of what is on the centre screen. The app can be hidden and the map stays. It disappears 3 s after the iPhone stops responding. The 12.3" digital display is required.
- **Sound:** the receiver tells the iPhone that it does not play audio. Music and navigation voice should stay on the phone or go over Bluetooth.

While parked, disconnect the iPhone, tap **Connect** and connect it with a cable when the app asks for it. The receiver runs without a time limit. To turn it off, disconnect the iPhone and tap **Stop**. Until then the factory CarPlay does not work. The `odbiornik.txt` report no longer contains a sample of the map.

## 0.2.3-alpha • Signature from the Apple chip

In 0.2.2 the iPhone entered our receiver and paired with it, but the Apple chip did not sign the connection because the app asked it for the result too early. It now waits 300 ms, like the factory program.

A new icon, in a size that matches the Homebrew icon.

## 0.2.2-alpha • Why the iPhone does not come in

In 0.2.1 the iPhone accepted the call but did not connect. The report now records the radio's firewall rules, the packets it rejected, the connections on the ports of both receivers and how both are announced. Read only, without addresses. If the iPhone does not come in within 40 s, the app calls it to the factory receiver, whose port is closed, and after 65 s it poses as that receiver: it uses its number until the end of the attempt, in memory only.

## 0.2.1-alpha • Fixed firewall

In 0.2.0 the radio rejected the rules that were meant to let the iPhone in but accepted the block, so the app cut itself off. Each port now has its own rule, and the block is turned on only when letting the iPhone in works. The report gives the time of each step.

## 0.2.0-alpha • Connection

While parked, disconnect the iPhone, tap **Connect** and connect it with a cable when the app asks for it. Unlock the phone and agree to CarPlay. The attempt lasted at most 3 minutes.

The app announces its own receiver, calls the iPhone, pairs with it, signs the connection with the radio's Apple chip and asks for two pictures: 748 × 856 for the centre and 640 × 480 with the map. The 0.2.x versions only counted the frames.

- During the attempt, the radio's firewall does not let the iPhone into the factory receiver (port 7000). The rules disappear when the attempt ends.
- The app does not change the radio's files or settings. In its own folder it keeps the receiver's key and the keys of paired phones.
- The `odbiornik.txt` report goes to the `SensusCarPlay` folder on the USB drive, without names, addresses or keys. The 0.2.x versions also saved `mapa.h264`, which may show where you are.

After the attempt, disconnect the iPhone and connect it again, and the factory CarPlay should return. If it does not, restart the radio.

License: GPL-3.0-or-later. Components: `NOTICE.txt`.

Source code: https://github.com/klusekP/SensusCarPlay-Source (a copy of this version is in the `source` folder).
