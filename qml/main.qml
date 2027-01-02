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
    property string version: "1.0.22 cn v2"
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
    property string libraryGuide: libraries===1 ? (libraryCopying ? "正在复制到 U 盘" : "正在读取车机程序")+(libraryCount ? "："+libraryDone+" / "+libraryCount : "")+"。请保持 U 盘连接并停留在此界面。" :
        libraries===2 ? "已保存 "+libraryKept+" / "+libraryCount+" 个文件，可以拔出 U 盘。" :
        libraries===3 ? "未找到 U 盘，请插入后重试。" : "无法复制车机程序，请查看 U 盘上的报告。"
    // CarPlay without a cable: 1 it works, 2 it is over, 3 it broke off. How far it came over Bluetooth;
    // the car's hotspot: 1 ready, 2 not told, 3 it does not go on; knocks: 1 our answer is lost, 2 the phone got through;
    // far: 1 a guest of the hotspot answers the radio, 2 the iPhone was found there, 4 it agreed to connect
    property int blue: 0
    property int blueStep: 0
    property int blueError: 0
    property int hotspot: 0
    property int knocks: 0
    property int far: 0
    property string blueGuide: "无线测试："+(blue===1 ?
        (now ? (mainPictures ? "连接成功，CarPlay 正在无线运行。" : "iPhone 已连接，正在等待画面。") : live ? "iPhone 已断开，可能会自动重连。" : joined ? "iPhone 已通过 Wi-Fi 连接，请解锁并允许使用 CarPlay。" :
         blueStep<2 ? "正在启动。" : blueStep===2 ? "请在 iPhone 上关闭并重新打开蓝牙。如果一分钟内没有反应，请删除车辆配对后重新配对。" :
         blueStep<7 ? "iPhone 正在通信，请稍候。" :
         blueStep===7 ? (hotspot===2 || hotspot===3 ? "请打开车机 Wi-Fi 热点设置并开启热点。" : "iPhone 请求 Wi-Fi，正在准备车机热点。") :
         far>=4 ? "iPhone 已同意连接，请解锁并等待。" : far>=2 ? "已在热点中找到 iPhone，正在请求连接。" : "请确认 iPhone 已连接车机热点，然后等待。") :
        (mainPictures ? "成功，CarPlay 已无线运行。" : live ? "iPhone 已连接，但没有收到画面。" : joined ? "iPhone 已通过 Wi-Fi 连入，但未完成连接。" :
         blue===3 ? "意外停止。" :
         blueStep<2 ? "车机拒绝访问，错误码 "+blueError+"." : blueStep===2 ? "iPhone 未连接。" :
         blueStep<5 ? "iPhone 已连入，但未接受连接。" : blueStep===5 ? "iPhone 已接受连接，但未接受签名。" :
         blueStep===6 ? "iPhone 已接受连接，但未请求 CarPlay。" : blueStep===7 ? "无法使用车机热点。" :
         knocks===1 ? "iPhone 通过 Wi-Fi 发起请求，但未收到回复。" : far>=4 ? "iPhone 已同意连接，但未能连入。" : far>=2 ? "已在热点中找到 iPhone，但它未同意连接。" : far===1 ? "热点中有设备响应，但没有支持 CarPlay 的 iPhone。" : "热点中没有设备响应车机。")+(exported===1 ? " 报告已保存到 U 盘。" : " 请在“设置—测试”中将报告保存到 U 盘。"))
    Timer { running: !!sure; interval: 5000; onTriggered: sure=0 }
    onRunningChanged: sure=0
    signal wantsFullScreen()
    signal probe(int what)
    property bool over: running>1
    property string guide: running===4 ? "接收程序未能启动。" :
        running===3 ? "接收程序意外停止。请在“设置—测试”中将报告保存到 U 盘。" :
        running===2 ? (problem ? "接收程序无法启动。" : live ? "连接已断开。" : joined ? "iPhone 已连入，但未完成连接。" : phone ? "已找到 iPhone，但未连接。" : "车机未发现 iPhone。")+(exported===1 ? " 报告已保存到 U 盘。" : " 请在“设置—测试”中将报告保存到 U 盘。") :
        running===1 ? (step<2 ? "正在准备接收程序，请暂时不要连接 iPhone。" :
                       now ? (mainError ? "iPhone 已连接，但中控画面不可用。请停止并在“设置—测试”中保存报告。" : soundError ? "iPhone 已连接，但车机声音输出不可用，正在重试。" : aside ? (mapPictures ? "地图已显示在驾驶员屏幕。" : "正在等待 iPhone 发送驾驶员屏幕地图。") : "iPhone 已连接。") :
                       live ? "iPhone 已断开，请重新连接或停止接收程序。" :
                       joined ? "iPhone 正在连接，请解锁并允许使用 CarPlay。" :
                       phone ? "正在连接 iPhone，请解锁并允许 CarPlay。" :
                               "请解锁 iPhone 并使用数据线连接。") :
        "请拔下 iPhone，然后点击“连接”。"
    // 0 waiting, 1 good, 2 bad
    function none(text) { return over ? text : "等待中" }
    function row(name,good,bad,yes,no) { return [name, good ? yes : bad ? no : none("未到此步骤"), good ? 1 : bad ? 2 : 0] }
    property var rows: [
        row("车机防火墙", wall===1, wall, "已开放", "错误 "+(wall&65535)),
        row("接收程序", shownToPhone===1, shownToPhone || problem, "已广播", "错误 "+(problem || (shownToPhone&65535))),
        row("iPhone", asked>=200 && asked<300, asked, "已接受请求", asked===1 ? "无响应" : "已拒绝："+asked),
        row("连接接收程序", joined, false, "已连接", ""),
        row("配对", verified===1, verified===2 || paired===2, "已完成", "已拒绝"),
        row("Apple 授权", chip>0 && chip<65536, chip>=65536, "已签名", "芯片未签名"),
        row("声音", sounded, false, soundKind===1 ? "音乐" : soundKind===2 ? "语音" : "已接收", ""),
        row("中控画面", mainPictures && !mainError, mainError, mainWidth+" × "+mainHeight+"   •   "+mainPictures, "错误 "+mainError),
        row("驾驶员显示地图", mapDrawn && !mapDecoder && !mapDisplay, mapDecoder || mapDisplay, "已绘制   •   "+mapDrawn, mapDisplay ? "显示错误 "+mapDisplay : "解码错误 "+(mapDecoder&65535))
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
                                  ["", "正在保存文件", "文件已保存", "需要 U 盘", "复制失败"][libraries] :
                              blue ? (blue===1 ? "无线测试" : "测试完成") :
                              running===1 ? (step<2 ? "正在准备" :
                                  now ? (mainError ? "画面不可用" : "已连接") :
                                  live ? "已断开" : joined || phone ? "正在连接" : "请连接 iPhone") :
                              failed ? "连接失败" : running ? "已断开" : "连接 iPhone"
    property string actionText: running===1 ? "停止" : running ? "重新连接" : "连接"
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
                text: settings ? "设置" : "SensusCarPlay"
            }
            Item {
                objectName: "gear"
                visible: !now || !!mainError || aside || page>0
                width: 178; height: parent.height; anchors.right: parent.right
                Text {
                    anchors.right: parent.right; anchors.rightMargin: 36; anchors.verticalCenter: parent.verticalCenter
                    font.pixelSize: 28; font.bold: settings; color: gearTap.pressed ? "white" : accent
                    text: settings ? "完成" : "设置"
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
                text: banner && now && !mainError && !blue && !aside ? "请在中控屏打开 CarPlay。" :
                      running || blue || libraries ? words : "请打开全屏以开始使用。"
            }
            Rectangle {
                objectName: "wide"
                anchors.horizontalCenter: parent.horizontalCenter
                width: 352; height: 86; radius: 43; color: larger.pressed ? "#0055b7" : "#076bdf"
                Text { objectName: "wideText"; anchors.centerIn: parent; font.pixelSize: 29; font.bold: true; color: "white"; text: "全屏" }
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
                Text { anchors.centerIn: parent; font.pixelSize: 32; font.bold: true; color: "white"; text: "在此显示 CarPlay" }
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
                    text: (blue===1 ? "无线" : "USB") + (now ? " 已连接" : running===1 || blue===1 ? " 运行中" : " 空闲") +
                          (autoStart ? "   •   自动启动已开启" : "")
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
                        color: "white"; text: ["常规","驾驶员显示","测试"][index]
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
                Text { x: 22; y: 7; font.pixelSize: 24; color: "white"; text: "CarPlay 主题" }
                Text { anchors.right: parent.right; anchors.rightMargin: 22; y: 10; font.pixelSize: 20; color: secondary; text: "自动跟随车机" }
                Repeater {
                    model: 3
                    Rectangle {
                        objectName: "theme"+index
                        width: (themeRow.width-36)/3; height: 54; radius: 16
                        x: 10+index*(width+8); y: 42
                        color: theme===index ? "#076bdf" : themeTap.pressed ? "#39393d" : "#2c2c30"
                        Text { anchors.centerIn: parent; font.pixelSize: 23; font.bold: theme===index; color: "white"; text: ["自动","浅色","深色"][index] }
                        MouseArea { id: themeTap; anchors.fill: parent; onClicked: root.probe([Action.ThemeAuto,Action.ThemeLight,Action.ThemeDark][index]) }
                    }
                }
            }
            Rectangle {
                id: wheelRow; objectName: "wheelRow"
                width: parent.width; height: 72; radius: 22; color: surface
                property bool can: libraries!==1 && !now      // the phone is told when it connects
                opacity: can ? 1 : 0.5
                Text { x: 22; y: now ? 6 : 21; font.pixelSize: 24; color: "white"; text: "方向盘位置" }
                Text { visible: now; x: 22; y: 40; font.pixelSize: 19; color: secondary; text: "断开 iPhone 后可更改" }
                Repeater {
                    model: 2
                    Rectangle {
                        objectName: "wheel"+index
                        width: 130; height: 54; radius: 16; y: 9; x: parent.width-10-(2-index)*width-(1-index)*8
                        color: wheelSide===index ? "#076bdf" : wheelTap.pressed ? "#39393d" : "#2c2c30"
                        Text { anchors.centerIn: parent; font.pixelSize: 23; font.bold: wheelSide===index; color: "white"; text: ["左侧","右侧"][index] }
                        MouseArea { id: wheelTap; anchors.fill: parent; enabled: wheelRow.can; onClicked: root.probe(Action.WheelSide+index) }
                    }
                }
            }
            Rectangle {
                objectName: "onlySwitch"
                width: parent.width; height: 72; radius: 22; color: surface
                enabled: libraries!==1; opacity: enabled ? 1 : 0.5
                Text { x: 22; y: 6; font.pixelSize: 24; color: "white"; text: "仅驾驶员显示" }
                Text { x: 22; y: 40; font.pixelSize: 19; color: secondary; text: "CarPlay 不在中控屏显示，直到你手动打开" }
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
                    Text { x: 22; anchors.verticalCenter: parent.verticalCenter; font.pixelSize: 24; color: "white"; text: startup ? "随车启动（实验功能）" : "CarPlay 实时卡片（实验功能）" }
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
                text: autoFailed===2 ? "自动启动已关闭：最近两次随车启动时应用未能打开。你可以重新开启。" :
                          autoFailed ? "无法更改设置。请关闭应用，重新打开后再试。" :
                          autoStart ? "车辆启动约一分钟后，SensusCarPlay 会准备就绪。下次启动车辆后请打开一次应用，之后设置才会保持。如果无法打开，请重新启动车辆，或插入包含 SensusCarPlay-off 文件的 U 盘。" :
                                      "开启后，连接 iPhone 时将自动打开 CarPlay。"
            }
        }
        Text {
            visible: big && page===1
            objectName: "credits"
            x: 54; anchors.bottom: parent.bottom; anchors.bottomMargin: 28; width: parent.width-108
            wrapMode: Text.WordWrap; font.pixelSize: 20; color: secondary
            text: "SensusCarPlay "+root.version+"\n基于 Lasse Heitgres 的 LIVI（https://github.com/f-io/LIVI）。GPL-3.0，不提供担保。"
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
                        property var words: [["地图和导航","仅地图","仅导航","正在播放"],["自动","左侧","右侧","顶部"],["关闭","自动","地图上"],["640 × 480","720 × 540","800 × 600"]][index]
                        property var values: index===2 ? [0,3,1] : [0,1,2,3]
                        property bool can: libraries!==1 && (index!==1 || mapView===0) && (index!==3 || !now)     // the size is settled when the phone connects
                        objectName: "setting"+((action-Action.DriverDisplay)>>4)
                        width: parent.width; height: 104; radius: 22; color: surface; opacity: can ? 1 : 0.5
                        Text { x: 22; y: 7; font.pixelSize: 24; color: "white"; text: ["显示内容","导航信息位置","到达时间","分辨率"][index] }
                        Text { visible: index===3; anchors.right: parent.right; anchors.rightMargin: 22; y: 10; width: parent.width-210; horizontalAlignment: Text.AlignRight; fontSizeMode: Text.HorizontalFit; minimumPixelSize: 14; font.pixelSize: 20; color: secondary; text: now ? "断开 iPhone 后可更改" : "越高：导航信息越小，地图范围越大" }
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
                    Text { x: 22; anchors.verticalCenter: parent.verticalCenter; font.pixelSize: 24; color: "white"; text: "地图缩放" }
                    Text {
                        objectName: "zoomWords"
                        anchors.right: parent.right; anchors.rightMargin: 104; width: 200; horizontalAlignment: Text.AlignHCenter; fontSizeMode: Text.HorizontalFit; minimumPixelSize: 14
                        anchors.verticalCenter: parent.verticalCenter; font.pixelSize: 23; color: mapZoom===5 ? secondary : "white"
                        text: mapZoom===5 ? "标准" : mapZoom<5 ? (5-mapZoom)+" 级缩小" : (mapZoom-5)+" 级放大"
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
                        property var words: [["较小","标准","较大"],["较高","标准","较低"],["关闭","切歌时"]][index]
                        property var values: [[1,0,2],[1,0,2],[3,0]][index]
                        // The first two are settled when the phone connects
                        property bool can: libraries!==1 && (index>1 || !now)
                        objectName: "setting"+((action-Action.DriverDisplay)>>4)
                        width: parent.width; height: 70; radius: 22; color: surface; opacity: can ? 1 : 0.5
                        Text { x: 22; anchors.verticalCenter: parent.verticalCenter; font.pixelSize: 24; color: "white"; text: ["文字大小","地图内容","地图下方歌曲"][index] }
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
                    text: "分辨率、文字大小和地图内容仅可在 iPhone 断开时更改。Waze 不受缩放设置影响。"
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
                            anchors.verticalCenter: parent.verticalCenter; anchors.right: parent.right; width: 360; horizontalAlignment: Text.AlignRight; fontSizeMode: Text.HorizontalFit; minimumPixelSize: 14; font.pixelSize: 24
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
                    text: libraries===1 ? "正在复制…" : "复制车机程序到 U 盘"
                }
                MouseArea { id: copying; anchors.fill: parent; enabled: running!==1 && blue!==1 && libraries!==1; onClicked: root.probe(Action.CopyPrograms) }
            }
            Rectangle {
                objectName: "button5"
                anchors.bottom: parent.bottom; anchors.bottomMargin: 92; x: 44+width; width: (parent.width-76)/2; height: 66; radius: 18
                color: musicTap.pressed ? "#39393d" : surface
                Text { anchors.centerIn: parent; font.pixelSize: 21; color: !musicTap.enabled ? "#85858f" : oldMusic ? warning : accent; text: oldMusic ? "音乐输出：旧方式" : "音乐输出：媒体" }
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
                            text: index===3 ? (blue===1 ? "停止测试" : "无线测试") : index===2 ? (sure ? "确认删除？" : ["清除数据","已清除","未完成"][wiped]) : index ? ["保存到 U 盘","已保存","无 U 盘","保存失败","保存中"][exported] : actionText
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
            Text { visible: !resizeEnabled || !mainPictures; anchors.centerIn: parent; font.pixelSize: 26; color: secondary; text: "正在等待 CarPlay…" }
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
