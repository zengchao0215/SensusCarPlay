import QtQuick 2.0
import "actions.js" as Action

Item {
    id: root
    width: 768; height: 1024
    property int placeX: 0
    property int placeY: 0
    property int placeWidth: 0
    property int placeHeight: 0
    property int banner: 0
    property int full: 0
    property int resizeEnabled: 0
    property int tileVideo: 0
    property int touchWide: 748                          // what the right edge of the picture is for the phone
    property int videoWidth: 0
    property int videoHeight: 0
    property int videoY: 0
    // The radio keeps the touches in the upper part of the open tile (banner), but its own titles are only 66 high. Ours is too, and
    // what is below it begins 6 lines later: so much higher than the part that can be touched. Buttons stay in that part.
    property string version: "1.0.22 beta"
    property int activePane: 0
    property int nativeHost: 0
    property int running: 0
    property int ms: 0
    property int step: 0
    property int problem: 0
    property int wall: 0
    property int shownToPhone: 0
    property int phone: 0
    property int asked: 0
    property int joined: 0
    property int paired: 0
    property int verified: 0
    property int chip: 0
    property int session: 0
    property int offers: 0
    property int live: 0
    property int mainPictures: 0
    property int mainWidth: 0
    property int mainHeight: 0
    property int mapPictures: 0
    property int mapWidth: 0
    property int mapHeight: 0
    property int exported: 0
    property int now: 0
    property int playing: 0
    property int mainError: 0
    property int mapDecoder: 0
    property int mapDrawn: 0
    property int mapDisplay: 0
    property int soundKind: 0
    property int sounded: 0
    property int soundError: 0
    property int wiped: 0
    property int sure: 0
    // Copying the radio's libraries: 1 it goes on, 2 done, 3 no stick, 4 failed
    property int libraries: 0
    property int libraryDone: 0
    property int libraryCount: 0
    property int libraryKept: 0
    property int libraryCopying: 0
    property string libraryGuide: libraries===1 ? (libraryCopying ? "Copying to the USB stick" : "Reading the radio programs")+(libraryCount ? ": "+libraryDone+" of "+libraryCount : "")+". Keep the stick in and this screen open." :
        libraries===2 ? "Saved "+libraryKept+" of "+libraryCount+" files. You can remove the USB stick." :
        libraries===3 ? "No USB stick found. Plug one in and tap again." : "The radio programs could not be copied. The report on the USB stick says why."
    // CarPlay without a cable: 1 it works, 2 it is over, 3 it broke off. How far it came over Bluetooth;
    // the car's hotspot: 1 ready, 2 not told, 3 it does not go on; knocks: 1 our answer is lost, 2 the phone got through;
    // far: 1 a guest of the hotspot answers the radio, 2 the iPhone was found there, 4 it agreed to connect
    property int blue: 0
    property int blueStep: 0
    property int blueError: 0
    property int hotspot: 0
    property int knocks: 0
    property int far: 0
    property string blueGuide: "Wireless test: "+(blue===1 ?
        (now ? (mainPictures ? "it works, CarPlay runs without a cable." : "the iPhone is connected, waiting for the picture.") : live ? "the iPhone disconnected. It may come again." : joined ? "the iPhone has reached us over Wi-Fi. Unlock it and allow CarPlay." :
         blueStep<2 ? "starting." : blueStep===2 ? "on the iPhone turn Bluetooth off and on. If nothing happens in a minute, remove the car there and pair it again." :
         blueStep<7 ? "the iPhone is talking to us. Please wait." :
         blueStep===7 ? (hotspot===2 || hotspot===3 ? "please open the car’s Wi-Fi hotspot settings and turn the hotspot on." : "the iPhone wants the Wi-Fi, getting the car’s hotspot ready.") :
         far>=4 ? "the iPhone agreed to connect. Unlock it and wait." : far>=2 ? "the iPhone was found on the hotspot, asking it to connect." : "check that the iPhone is on the car’s hotspot, then wait.") :
        (mainPictures ? "success, CarPlay ran without a cable." : live ? "the iPhone connected, but no picture came." : joined ? "the iPhone reached us over Wi-Fi, but did not finish." :
         blue===3 ? "it stopped unexpectedly." :
         blueStep<2 ? "the car did not let us in, error "+blueError+"." : blueStep===2 ? "the iPhone did not come." :
         blueStep<5 ? "the iPhone came, but did not accept us." : blueStep===5 ? "the iPhone accepted us, but not the signature." :
         blueStep===6 ? "the iPhone accepted us, but did not ask for CarPlay." : blueStep===7 ? "the car did not give us its hotspot." :
         knocks===1 ? "the iPhone called us over Wi-Fi, but our answer did not get back." : far>=4 ? "the iPhone agreed to connect, but did not reach us." : far>=2 ? "the iPhone was found on the hotspot, but did not agree to connect." : far===1 ? "a device on the hotspot answered, but no iPhone with CarPlay." : "nothing on the hotspot answered the radio.")+(exported===1 ? " The report is on the USB stick." : " Save the report to a USB stick (Settings, Test)."))
    Timer { running: !!sure; interval: 5000; onTriggered: sure=0 }
    onRunningChanged: sure=0
    signal wantsFullScreen()
    signal probe(int what)
    property bool over: running>1
    property string guide: running===4 ? "The receiver did not start." :
        running===3 ? "The receiver stopped unexpectedly. Save the report to a USB stick (Settings, Test)." :
        running===2 ? (problem ? "The receiver could not begin." : live ? "Disconnected." : joined ? "The iPhone joined but did not finish connecting." : phone ? "The iPhone was found but did not connect." : "The car did not see the iPhone.")+(exported===1 ? " The report is on the USB stick." : " Save the report to a USB stick (Settings, Test).") :
        running===1 ? (step<2 ? "Preparing the receiver. Do not plug in the iPhone yet." :
                       now ? (mainError ? "iPhone connected, but the centre picture does not work. Stop and save the report (Settings, Test)." : soundError ? "iPhone connected, but the car's sound output does not work. Trying again." : aside ? (mapPictures ? "The map is on the driver display." : "Waiting for the iPhone to send its map to the driver display.") : "iPhone connected.") :
                       live ? "The iPhone disconnected. Plug it in again or stop the receiver." :
                       joined ? "The iPhone is connecting. Unlock it and allow CarPlay." :
                       phone ? "Calling the iPhone. Unlock it and allow CarPlay." :
                               "Now unlock the iPhone and plug it in with a cable.") :
        "Unplug the iPhone, then tap Connect."
    // 0 waiting, 1 good, 2 bad
    function none(text) { return over ? text : "waiting" }
    function row(name,good,bad,yes,no) { return [name, good ? yes : bad ? no : none("not reached"), good ? 1 : bad ? 2 : 0] }
    property var rows: [
        row("Car firewall", wall===1, wall, "open", "error "+(wall&65535)),
        row("Our receiver", shownToPhone===1, shownToPhone || problem, "announced", "error "+(problem || (shownToPhone&65535))),
        row("iPhone", asked>=200 && asked<300, asked, "accepted the call", asked===1 ? "no answer" : "refused: "+asked),
        row("Connection to us", joined, false, "yes", ""),
        row("Pairing", verified===1, verified===2 || paired===2, "done", "rejected"),
        row("Apple authorisation", chip>0 && chip<65536, chip>=65536, "signed", "chip did not sign"),
        row("Sound", sounded, false, soundKind===1 ? "music" : soundKind===2 ? "speech" : "received", ""),
        row("Centre picture", mainPictures && !mainError, mainError, mainWidth+" × "+mainHeight+"   •   "+mainPictures, "error "+mainError),
        row("Driver display map", mapDrawn && !mapDecoder && !mapDisplay, mapDecoder || mapDisplay, "drawn   •   "+mapDrawn, mapDisplay ? "display error "+mapDisplay : "decoder error "+(mapDecoder&65535))
    ]
    // What the driver display shows of the phone's map (cluster.h)
    property int mapView: 0
    property int mapSide: 0
    property int mapEta: 1
    property int mapSize: 0
    property int mapZoom: 5
    property int mapSong: 0
    property int mapPlace: 0
    property int mapText: 0
    property int mapLanes: 0
    property int wheelSide: 0
    // The driver display only (only.h): 1 it is chosen; held: CarPlay is kept off this screen now
    property int mapOnly: 0
    property int held: 0
    property bool aside: !!held && !!now && running===1 && !mainError
    property int theme: 0                                 // CarPlay: auto, light, dark
    property int autoStart: 0
    property int oldMusic: 0                             // music goes the way it did before 1.0.7
    property int autoFailed: 0                           // 1 it could not be changed, 2 it went off by itself
    property bool big: !!full || !nativeHost
    property int page: 0                                 // 0 the first screen, 1 settings, 2 test, 3 driver display
    property bool settings: big && page>0
    onSettingsChanged: {
        if(settings) finger.lift()
        root.probe(settings ? Action.ShowSettings : Action.HideSettings)
    }
    onNowChanged: page=0
    onFullChanged: if(!full && now) page=0
    onActivePaneChanged: if(!activePane && now) page=0
    property string words: libraries && running!==1 && blue!==1 ? libraryGuide : blue ? blueGuide : guide
    // Keep graphics static and use the system font on the head unit.
    property color surface: "#1c1c1e"
    property color secondary: "#b1b1ba"
    property color accent: "#64b2ff"
    property color warning: "#ffb340"
    property color positive: "#42df80"
    property bool failed: running===3 || running===4 || (running===2 && !live) ||
                          !!mainError || blue===3 || libraries>=3
    property string headline: libraries && running!==1 && blue!==1 ?
                                  ["", "Saving files", "Files saved", "USB drive needed", "Copy failed"][libraries] :
                              blue ? (blue===1 ? "Wireless test" : "Test complete") :
                              running===1 ? (step<2 ? "Getting ready" :
                                  now ? (mainError ? "Display unavailable" : "Connected") :
                                  live ? "Disconnected" : joined || phone ? "Connecting" : "Plug in your iPhone") :
                              failed ? "Connection failed" : running ? "Disconnected" : "Connect your iPhone"
    property string actionText: running===1 ? "Stop" : running ? "Reconnect" : "Connect"
    property bool canConnect: libraries!==1 && exported!==4 && blue!==1 && (running!==1 || step>1)

    // The radio owns this part of the tile. All controls stay below it.
    Rectangle {
        objectName: "header"
        visible: !!activePane && banner>0
        // All of the part where the touches are the radio's. Icon and words stand in line with those of the radio's tiles above
        x: placeX; y: placeY-banner; width: placeWidth; height: Math.max(0,banner-6)
        color: "#17171d"; clip: true
        Rectangle { objectName: "logoField"; width: 160; height: parent.height; color: "#2a2c34" }
        Image { objectName: "logo"; x: 80-width/2; anchors.verticalCenter: parent.verticalCenter; width: Math.min(106,parent.height-8); height: width; smooth: true; source: "logo.png" }
        Text {
            objectName: "headerText"
            x: 172; anchors.verticalCenter: parent.verticalCenter
            font.pixelSize: 40; color: "white"; text: "SensusCarPlay"
        }
    }
    Rectangle {
        id: pane
        visible: activePane || !nativeHost
        x: placeX; y: placeY
        width: placeWidth || root.width; height: placeHeight || root.height
        color: !big && banner && !tileVideo ? "#17171d" : "#09090b"; radius: !big && banner ? 26 : 0; clip: true
        Item {
            visible: big
            width: parent.width; height: 100
            Image { visible: !settings; x: 22; y: 10; width: 80; height: 80; source: "logo.png" }
            Text {
                x: settings ? 36 : 104; anchors.verticalCenter: parent.verticalCenter
                font.pixelSize: settings ? 40 : 30; font.bold: true; color: "white"
                text: settings ? "Settings" : "SensusCarPlay"
            }
            Item {
                objectName: "gear"
                visible: !now || !!mainError || aside || page>0
                width: 178; height: parent.height; anchors.right: parent.right
                Text {
                    anchors.right: parent.right; anchors.rightMargin: 36; anchors.verticalCenter: parent.verticalCenter
                    font.pixelSize: 28; font.bold: settings; color: gearTap.pressed ? "white" : accent
                    text: settings ? "Done" : "Settings"
                }
                MouseArea { id: gearTap; anchors.fill: parent; onClicked: page=page ? 0 : 1 }
            }
        }
        Column {
            visible: !big && !tileVideo
            anchors.centerIn: parent; width: parent.width-72; spacing: pane.height>440 ? 18 : 22
            Image { visible: pane.height>440; anchors.horizontalCenter: parent.horizontalCenter; height: 150; width: Math.round(150*sourceSize.width/sourceSize.height); smooth: true; source: "devices.png" }
            Text {
                visible: pane.height>300
                width: parent.width; horizontalAlignment: Text.AlignHCenter; font.pixelSize: pane.height>440 ? 40 : 36
                font.bold: true; color: "white"; text: banner ? headline : "SensusCarPlay"
            }
            Text {
                objectName: "tileWords"
                width: parent.width; horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap; maximumLineCount: 3; elide: Text.ElideRight
                font.pixelSize: pane.height>440 ? 28 : 26; color: failed ? warning : secondary
                text: banner && now && !mainError && !blue && !aside ? "Open CarPlay on the centre display." :
                      running || blue || libraries ? words : "Open full screen to get started."
            }
            Rectangle {
                objectName: "wide"
                anchors.horizontalCenter: parent.horizontalCenter
                width: 352; height: 86; radius: 43; color: larger.pressed ? "#0055b7" : "#076bdf"
                Text { objectName: "wideText"; anchors.centerIn: parent; font.pixelSize: 29; font.bold: true; color: "white"; text: "Full screen" }
            }
        }
        Item {
            visible: big && page===0
            anchors.fill: parent
            Image {
                id: illustration
                anchors.horizontalCenter: parent.horizontalCenter
                // Leave room for multiline diagnostics without moving the button.
                y: Math.min(Math.round(parent.height*0.19), (aside ? showButton.y : connectButton.y)-illustration.height-heading.height-instructions.height-84)
                source: "devices.png"
            }
            Text {
                id: heading
                anchors.horizontalCenter: parent.horizontalCenter; y: illustration.y+illustration.height+42
                color: "white"; font.pixelSize: 46; font.bold: true; text: headline
            }
            Text {
                id: instructions; objectName: "words"
                anchors.horizontalCenter: parent.horizontalCenter; y: heading.y+heading.height+14
                width: parent.width-88; horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap; font.pixelSize: 27
                color: failed ? warning : secondary; text: words
            }
            Rectangle {
                id: showButton; objectName: "showCarPlay"
                visible: aside
                anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: connectButton.top; anchors.bottomMargin: 16
                width: parent.width-128; height: 96; radius: 48
                color: showTap.pressed ? "#0055b7" : "#076bdf"
                Text { anchors.centerIn: parent; font.pixelSize: 32; font.bold: true; color: "white"; text: "Show CarPlay here" }
                MouseArea { id: showTap; anchors.fill: parent; onClicked: root.probe(Action.ShowCarPlay) }
            }
            Rectangle {
                id: connectButton; objectName: "connect"
                anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom; anchors.bottomMargin: 102
                width: parent.width-128; height: 96; radius: 48
                color: !start.enabled ? surface : running===1 ? (start.pressed ? "#652527" : "#3e1a1e") :
                       start.pressed ? "#0055b7" : "#076bdf"
                Text {
                    anchors.centerIn: parent; font.pixelSize: 32; font.bold: true
                    color: !start.enabled ? secondary : running===1 ? "#ff7572" : "white"
                    text: actionText
                }
                MouseArea {
                    id: start
                    anchors.fill: parent; enabled: canConnect
                    onClicked: { libraries=0; root.probe(running===1 ? Action.Stop : Action.Connect) }
                }
            }
            Row {
                anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom; anchors.bottomMargin: 34
                spacing: 12
                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter; width: 14; height: 14; radius: 7
                    color: now ? positive : running===1 || blue===1 ? accent : "#85858f"
                }
                Text {
                    font.pixelSize: 22; color: secondary
                    text: (blue===1 ? "Wireless" : "USB") + (now ? " connected" : running===1 || blue===1 ? " active" : " idle") +
                          (autoStart ? "   •   Auto-start on" : "")
                }
            }
        }
        Rectangle {
            visible: settings
            x: 32; y: 102; width: parent.width-64; height: 72; radius: 20; color: surface
            Repeater {
                model: 3
                Rectangle {
                    property int leads: [1,3,2][index]
                    objectName: "tab"+(leads-1)
                    width: (parent.width-14)/3; height: 62; radius: 16; x: 5+index*(width+2); y: 5
                    color: page===leads ? "#444449" : tabTap.pressed ? "#303034" : "transparent"
                    Text {
                        anchors.centerIn: parent; width: parent.width-16; horizontalAlignment: Text.AlignHCenter; fontSizeMode: Text.HorizontalFit; minimumPixelSize: 14; font.pixelSize: 25; font.bold: page===leads
                        color: "white"; text: ["General","Driver display","Test"][index]
                    }
                    MouseArea { id: tabTap; anchors.fill: parent; onClicked: page=leads }
                }
            }
        }
        Column {
            visible: big && page===1
            x: 32; y: 194; width: parent.width-64; spacing: 12
            Rectangle {
                id: themeRow
                width: parent.width; height: 104; radius: 22; color: surface
                enabled: libraries!==1 && exported!==4; opacity: enabled ? 1 : 0.5
                Text { x: 22; y: 7; font.pixelSize: 24; color: "white"; text: "CarPlay theme" }
                Text { anchors.right: parent.right; anchors.rightMargin: 22; y: 10; font.pixelSize: 20; color: secondary; text: "Auto follows the car" }
                Repeater {
                    model: 3
                    Rectangle {
                        objectName: "theme"+index
                        width: (themeRow.width-36)/3; height: 54; radius: 16
                        x: 10+index*(width+8); y: 42
                        color: theme===index ? "#076bdf" : themeTap.pressed ? "#39393d" : "#2c2c30"
                        Text { anchors.centerIn: parent; font.pixelSize: 23; font.bold: theme===index; color: "white"; text: ["Auto","Light","Dark"][index] }
                        MouseArea { id: themeTap; anchors.fill: parent; onClicked: root.probe([Action.ThemeAuto,Action.ThemeLight,Action.ThemeDark][index]) }
                    }
                }
            }
            Rectangle {
                id: wheelRow; objectName: "wheelRow"
                width: parent.width; height: 72; radius: 22; color: surface
                property bool can: libraries!==1 && !now      // the phone is told when it connects
                opacity: can ? 1 : 0.5
                Text { x: 22; y: now ? 6 : 21; font.pixelSize: 24; color: "white"; text: "Steering wheel" }
                Text { visible: now; x: 22; y: 40; font.pixelSize: 19; color: secondary; text: "disconnect the iPhone to change it" }
                Repeater {
                    model: 2
                    Rectangle {
                        objectName: "wheel"+index
                        width: 130; height: 54; radius: 16; y: 9; x: parent.width-10-(2-index)*width-(1-index)*8
                        color: wheelSide===index ? "#076bdf" : wheelTap.pressed ? "#39393d" : "#2c2c30"
                        Text { anchors.centerIn: parent; font.pixelSize: 23; font.bold: wheelSide===index; color: "white"; text: ["Left","Right"][index] }
                        MouseArea { id: wheelTap; anchors.fill: parent; enabled: wheelRow.can; onClicked: root.probe(Action.WheelSide+index) }
                    }
                }
            }
            Rectangle {
                objectName: "onlySwitch"
                width: parent.width; height: 72; radius: 22; color: surface
                enabled: libraries!==1; opacity: enabled ? 1 : 0.5
                Text { x: 22; y: 6; font.pixelSize: 24; color: "white"; text: "Driver display only" }
                Text { x: 22; y: 40; font.pixelSize: 19; color: secondary; text: "CarPlay stays off this screen until you ask for it" }
                Rectangle {
                    anchors.right: parent.right; anchors.rightMargin: 24; y: 8; width: 98; height: 56; radius: 28
                    color: mapOnly ? positive : "#525257"
                    Rectangle { x: mapOnly ? 46 : 4; y: 4; width: 48; height: 48; radius: 24; color: "white" }
                }
                MouseArea { anchors.fill: parent; onClicked: root.probe(mapOnly ? Action.DisableMapOnly : Action.EnableMapOnly) }
            }
            Repeater {
                model: 2
                Rectangle {
                    property bool startup: index===1
                    property bool checked: startup ? !!autoStart : !!resizeEnabled
                    objectName: startup ? "switch" : "resizeSwitch"
                    width: parent.width; height: 72; radius: 22; color: surface
                    enabled: libraries!==1 && (startup || (running!==1 && blue!==1)); opacity: enabled ? 1 : 0.5
                    Text { x: 22; anchors.verticalCenter: parent.verticalCenter; font.pixelSize: 24; color: "white"; text: startup ? "Start with the car (experimental)" : "Live CarPlay tile (experimental)" }
                    Rectangle {
                        anchors.right: parent.right; anchors.rightMargin: 24; y: 8; width: 98; height: 56; radius: 28
                        color: checked ? positive : "#525257"
                        Rectangle { x: checked ? 46 : 4; y: 4; width: 48; height: 48; radius: 24; color: "white" }
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.probe(startup ? (checked ? Action.DisableAutoStart : Action.EnableAutoStart) :
                                                       (checked ? Action.DisableLiveTile : Action.EnableLiveTile))
                    }
                }
            }
            Text {
                objectName: "explain"
                x: 22; width: parent.width-44; wrapMode: Text.WordWrap; font.pixelSize: 20; color: autoFailed ? warning : secondary
                text: autoFailed===2 ? "It went off by itself: the app did not open the last two times it was started with the car. You can turn it on again." :
                          autoFailed ? "The setting could not be changed. Close the app, open it and try again." :
                          autoStart ? "SensusCarPlay gets ready about a minute after the car is started. After the next start, open the app once: only then does it stay on. If the app does not open, restart the car once more, or plug in a USB stick with a file named SensusCarPlay-off." :
                                      "Turn this on to open CarPlay automatically when you plug in your iPhone."
            }
        }
        Text {
            visible: big && page===1
            objectName: "credits"
            x: 54; anchors.bottom: parent.bottom; anchors.bottomMargin: 28; width: parent.width-108
            wrapMode: Text.WordWrap; font.pixelSize: 20; color: secondary
            text: "SensusCarPlay "+root.version+"\nBased on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). GPL-3.0, no warranty."
        }
        // ---- the map on the driver display. Each setting has room for 16 choices
        Flickable {
            id: mapList; objectName: "mapList"
            visible: big && page===3
            x: 32; y: 194; width: parent.width-64; height: parent.height-194
            clip: true; contentWidth: width; contentHeight: mapColumn.height+32
            flickableDirection: Flickable.VerticalFlick; boundsBehavior: Flickable.StopAtBounds
            onVisibleChanged: contentY=0
            Column {
                id: mapColumn
                width: parent.width; spacing: 8
                Repeater {
                    model: 4
                    Rectangle {
                        id: choice
                        property int action: [Action.MapView,Action.MapSide,Action.MapEta,Action.MapSize][index]
                        property int chosen: [mapView,mapSide,mapEta,mapSize][index]
                        property var words: [["Map + directions","Map only","Directions","Now playing"],["Auto","Left","Right","Top"],["Off","Auto","On map"],["640 × 480","720 × 540","800 × 600"]][index]
                        property var values: index===2 ? [0,3,1] : [0,1,2,3]
                        property bool can: libraries!==1 && (index!==1 || mapView===0) && (index!==3 || !now)     // the size is settled when the phone connects
                        objectName: "setting"+((action-Action.DriverDisplay)>>4)
                        width: parent.width; height: 104; radius: 22; color: surface; opacity: can ? 1 : 0.5
                        Text { x: 22; y: 7; font.pixelSize: 24; color: "white"; text: ["Show","Position of directions","Arrival time","Resolution"][index] }
                        Text { visible: index===3; anchors.right: parent.right; anchors.rightMargin: 22; y: 10; width: parent.width-210; horizontalAlignment: Text.AlignRight; fontSizeMode: Text.HorizontalFit; minimumPixelSize: 14; font.pixelSize: 20; color: secondary; text: now ? "disconnect the iPhone to change it" : "higher: smaller directions, more map" }
                        Repeater {
                            model: choice.words.length
                            Rectangle {
                                property int value: choice.values[index]
                                objectName: "map"+((choice.action-Action.DriverDisplay)>>4)+value
                                width: (choice.width-20-(choice.words.length-1)*8)/choice.words.length; height: 54; radius: 16
                                x: 10+index*(width+8); y: 42
                                color: choice.chosen===value ? "#076bdf" : pick.pressed ? "#39393d" : "#2c2c30"
                                Text { anchors.centerIn: parent; width: parent.width-16; height: parent.height; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; fontSizeMode: Text.HorizontalFit; minimumPixelSize: 14; font.pixelSize: 23; font.bold: choice.chosen===parent.value; color: "white"; text: choice.words[index] }
                                MouseArea { id: pick; anchors.fill: parent; enabled: choice.can; onClicked: root.probe(choice.action+parent.value) }
                            }
                        }
                    }
                }
                Rectangle {
                    objectName: "mapZoom"
                    width: parent.width; height: 70; radius: 22; color: surface; opacity: can ? 1 : 0.5
                    property bool can: libraries!==1 && mapView!==3
                    Text { x: 22; anchors.verticalCenter: parent.verticalCenter; font.pixelSize: 24; color: "white"; text: "Map zoom" }
                    Text {
                        objectName: "zoomWords"
                        anchors.right: parent.right; anchors.rightMargin: 104; width: 200; horizontalAlignment: Text.AlignHCenter; fontSizeMode: Text.HorizontalFit; minimumPixelSize: 14
                        anchors.verticalCenter: parent.verticalCenter; font.pixelSize: 23; color: mapZoom===5 ? secondary : "white"
                        text: mapZoom===5 ? "Standard" : mapZoom<5 ? (5-mapZoom)+" further away" : (mapZoom-5)+" closer"
                    }
                    Repeater {
                        model: 2
                        Rectangle {
                            objectName: "zoom"+index
                            width: 84; height: 54; radius: 18; y: 8; x: index ? parent.width-width-10 : parent.width-408
                            color: zoomTap.pressed ? "#39393d" : "#2c2c30"
                            Text { anchors.centerIn: parent; font.pixelSize: 36; color: zoomTap.enabled ? "white" : "#85858f"; text: index ? "+" : "−" }
                            MouseArea { id: zoomTap; anchors.fill: parent; enabled: root.libraries!==1 && mapView!==3 && (index ? mapZoom<10 : mapZoom>0); onClicked: root.probe(Action.MapZoom+mapZoom+(index ? 1 : -1)) }
                        }
                    }
                }
                Repeater {
                    model: 3
                    Rectangle {
                        id: line
                        property int action: [Action.TextSize,Action.MapPlace,Action.Song][index]
                        property int chosen: [mapText,mapPlace,mapSong][index]
                        property var words: [["Smaller","Standard","Larger"],["Higher","Standard","Lower"],["Off","On change"]][index]
                        property var values: [[1,0,2],[1,0,2],[3,0]][index]
                        // The first two are settled when the phone connects
                        property bool can: libraries!==1 && (index>1 || !now)
                        objectName: "setting"+((action-Action.DriverDisplay)>>4)
                        width: parent.width; height: 70; radius: 22; color: surface; opacity: can ? 1 : 0.5
                        Text { x: 22; anchors.verticalCenter: parent.verticalCenter; font.pixelSize: 24; color: "white"; text: ["Text size","Map content","Song under the map"][index] }
                        Repeater {
                            model: line.words.length
                            Rectangle {
                                property int value: line.values[index]
                                objectName: "map"+((line.action-Action.DriverDisplay)>>4)+value
                                width: 130; height: 54; radius: 16; y: 8; x: parent.width-10-(line.words.length-index)*width-(line.words.length-1-index)*8
                                color: line.chosen===value ? "#076bdf" : tap.pressed ? "#39393d" : "#2c2c30"
                                Text { anchors.centerIn: parent; width: parent.width-12; horizontalAlignment: Text.AlignHCenter; fontSizeMode: Text.HorizontalFit; minimumPixelSize: 14; font.pixelSize: 23; font.bold: line.chosen===parent.value; color: "white"; text: line.words[index] }
                                MouseArea { id: tap; anchors.fill: parent; enabled: line.can; onClicked: root.probe(line.action+parent.value) }
                            }
                        }
                    }
                }
                Text {
                    objectName: "mapWords"
                    x: 22; width: parent.width-44; wrapMode: Text.WordWrap; font.pixelSize: 19; color: secondary
                    text: "Resolution, Text size and Map content can only be chosen while the iPhone is disconnected. Waze ignores the zoom."
                }
            }
        }
        // How far the list is: it goes on below
        Rectangle {
            objectName: "mapBar"
            visible: mapList.visible && mapList.contentHeight>mapList.height
            x: parent.width-18; width: 6; radius: 3; color: "#85858f"
            y: mapList.y+mapList.visibleArea.yPosition*(mapList.height-16); height: mapList.visibleArea.heightRatio*(mapList.height-16)
        }
        // ---- the test: how far it has come, and the reports
        Item {
            visible: big && page===2
            anchors.fill: parent
            Text {
                id: help; objectName: "testGuide"
                x: 36; y: 189; width: parent.width-(running===1 && !blue ? 160 : 72); height: 108; verticalAlignment: Text.AlignVCenter
                wrapMode: Text.WordWrap; font.pixelSize: 21; color: failed ? warning : secondary; text: words
            }
            Text {
                anchors.right: parent.right; anchors.rightMargin: 52; anchors.verticalCenter: help.verticalCenter
                font.pixelSize: 19; color: secondary; text: running===1 && !blue ? Math.floor(ms/1000)+" s" : ""
            }
            Rectangle {
                x: 32; y: 306; width: parent.width-64; height: 376; radius: 22; color: surface
            }
            Column {
                id: rowsList
                x: 54; y: 314; width: parent.width-108
                Repeater {
                    model: 9
                    Item {
                        width: parent.width; height: 40
                        Rectangle { width: parent.width; height: 1; visible: index>0; color: "#35353a" }
                        Text { anchors.verticalCenter: parent.verticalCenter; font.pixelSize: 23; color: "white"; text: rows[index][0] }
                        Text {
                            objectName: "row"+index
                            anchors.verticalCenter: parent.verticalCenter; anchors.right: parent.right; font.pixelSize: 24
                            color: [secondary,positive,warning][rows[index][2]]; text: rows[index][1]
                        }
                    }
                }
            }
            Rectangle {
                objectName: "button4"
                anchors.bottom: parent.bottom; anchors.bottomMargin: 92; x: 32; width: (parent.width-76)/2; height: 66; radius: 18
                color: copying.pressed ? "#39393d" : surface
                Text {
                    anchors.centerIn: parent; font.pixelSize: 21; color: copying.enabled ? accent : "#85858f"
                    text: libraries===1 ? "Copying…" : "Copy programs to USB"
                }
                MouseArea { id: copying; anchors.fill: parent; enabled: running!==1 && blue!==1 && libraries!==1; onClicked: root.probe(Action.CopyPrograms) }
            }
            Rectangle {
                objectName: "button5"
                anchors.bottom: parent.bottom; anchors.bottomMargin: 92; x: 44+width; width: (parent.width-76)/2; height: 66; radius: 18
                color: musicTap.pressed ? "#39393d" : surface
                Text { anchors.centerIn: parent; font.pixelSize: 21; color: !musicTap.enabled ? "#85858f" : oldMusic ? warning : accent; text: oldMusic ? "Music output: old way" : "Music output: media" }
                MouseArea { id: musicTap; anchors.fill: parent; enabled: libraries!==1; onClicked: root.probe(oldMusic ? Action.MediaOutput : Action.LegacyOutput) }
            }
            Row {
                anchors.bottom: parent.bottom; anchors.bottomMargin: 16; x: 32; spacing: 12
                Repeater {
                    model: 4
                    Rectangle {
                        objectName: "button"+index
                        width: (pane.width-100)/4; height: 66; radius: 18
                        color: tap.pressed ? "#39393d" : index===2 && sure ? "#9d2226" : surface
                        Text {
                            anchors.centerIn: parent; font.pixelSize: 20
                            color: !tap.enabled ? "#85858f" : index===2 ? (sure ? "white" : "#ff716c") :
                                   (!index && running===1) || (index===3 && blue===1) ? "#ff716c" : accent
                            text: index===3 ? (blue===1 ? "Stop test" : "Wireless test") : index===2 ? (sure ? "Delete?" : ["Clear data","Data deleted","Incomplete"][wiped]) : index ? ["Save to USB","Saved","No drive","Save failed","Saving"][exported] : actionText
                        }
                        MouseArea { id: tap; anchors.fill: parent;
                            enabled: libraries!==1 && exported!==4 && (index===3 ? running!==1 || blue===1 : blue!==1 && (index===2 ? running!==1 : index ? over || blue>1 : canConnect))
                            onClicked: {
                                if(index!==1) libraries=0;
                                if(index===3) root.probe(Action.WirelessTest);
                                else if(index!==2) root.probe(index ? Action.SaveReport : running===1 ? Action.Stop : Action.Connect);
                                else if(sure) { sure=0; root.probe(Action.ClearData) }
                                else sure=1;
                            }
                        }
                    }
                }
            }
        }
        // The host draws the phone's picture over this.
        Rectangle {
            objectName: "carplay"
            x: Math.floor((parent.width-width)/2); y: tileVideo ? videoY : 0
            width: tileVideo ? videoWidth : parent.width; height: tileVideo ? videoHeight : parent.height
            visible: !!playing && !settings && (big || !!tileVideo); z: 1; color: "black"
            Text { visible: !resizeEnabled || !mainPictures; anchors.centerIn: parent; font.pixelSize: 26; color: secondary; text: "Waiting for CarPlay…" }
            // As Qt 5.1 has it. It says nothing of a finger that leaves while there are more than maximumTouchPoints,
            // so let them all in and choose here which two go to the phone.
            MultiPointTouchArea {
                id: finger; objectName: "fingers"
                anchors.fill: parent; enabled: !!full || !!tileVideo
                minimumTouchPoints: 1; maximumTouchPoints: 10
                property var slots: ({})                 // phone slot and last position of each finger
                // The icon request can arrive while a finger is still on the picture.
                function lift() {
                    for(var held in slots) root.probe(slots[held].up);
                    slots=({});
                }
                // One number for one finger: x, y, 1 down and 3 moves, and which of the two it is.
                function tell(points,bits) {
                    for(var i=0;i<points.length;i++) {
                        var p=points[i], id=p.pointId;
                        if(slots[id]===undefined) {
                            var used=0;
                            for(var k in slots) used|=1<<slots[k].index;
                            if(!bits || used===3) continue;
                            slots[id]={index:used&1};
                        }
                        var rows=tileVideo ? 484 : 856;
                        var x=Math.max(0,Math.min(touchWide-1,Math.floor(p.x*touchWide/width))), y=Math.max(0,Math.min(rows-1,Math.floor(p.y*rows/height)));
                        slots[id].up=Action.Touch+x+y*1024+slots[id].index*0x800000;
                        root.probe(slots[id].up+bits*0x100000);
                        if(!bits) delete slots[id];
                    }
                }
                onPressed: tell(touchPoints,1)
                onUpdated: tell(touchPoints,3)
                onReleased: tell(touchPoints,0)
                onCanceled: tell(touchPoints,0)
            }
        }
        // A touch outside live video still opens the whole screen.
        MouseArea { id: larger; anchors.fill: parent; z: tileVideo ? 0 : 3; enabled: !full && !!nativeHost; onClicked: root.wantsFullScreen() }
    }
}
