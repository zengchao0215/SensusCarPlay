import QtQuick 2.0

// Shown when main.qml does not load. The radio waits for our window for good and then opens no other app either, so
// there has to be one. As plain as possible: nothing here may fail.
Item {
    id: root
    width: 768; height: 1024
    property int placeX: 0
    property int placeY: 0
    property int placeWidth: 0
    property int placeHeight: 0
    property int full: 0
    signal wantsFullScreen()
    signal probe(int what)
    Rectangle {
        x: placeX; y: placeY
        width: placeWidth || root.width; height: placeHeight || root.height
        color: "#09090b"
        Text {
            anchors.centerIn: parent; width: parent.width-72
            horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
            font.pixelSize: 28; color: "white"
            text: "SensusCarPlay 无法加载界面。\n请从 Homebrew 安装其他版本。"+(full ? "\n\n如果已插入 U 盘，报告保存在 U 盘中。" : "")
        }
        MouseArea { anchors.fill: parent; enabled: !full; onClicked: root.wantsFullScreen() }
    }
}
