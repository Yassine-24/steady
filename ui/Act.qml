import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Button {
    id: b
    property string symbol: ""
    property bool primary: false
    property bool plain: false
    property bool danger: false
    property color tone: primary ? "white" : danger ? root.red : plain ? root.accent : root.ink
    horizontalPadding: plain ? 7 : 16
    implicitWidth: contentItem.implicitWidth + horizontalPadding * 2
    implicitHeight: 40 + root.extra
    opacity: enabled ? 1 : .46
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: text
    contentItem: Row {
        spacing: b.symbol && b.text ? 8 : 0
        Glyph {
            visible: !!b.symbol
            name: b.symbol
            size: 17
            tint: b.tone
            anchors.verticalCenter: parent.verticalCenter
        }
        Txt {
            text: b.text
            px: 14
            heavy: true
            color: b.tone
            anchors.verticalCenter: parent.verticalCenter
        }
    }
    background: Rectangle {
        radius: 11
        color: b.primary ? (b.down ? "#143cae" : b.hovered ? "#174cca" : "#215de0") : b.down ? root.edge : b.hovered ? root.hover : b.plain ? "transparent" : root.panel
        border.width: b.activeFocus ? 2 : b.primary || b.plain ? 0 : 1
        border.color: b.activeFocus ? (b.primary ? "#8ec8ff" : root.accent) : root.edge
    }
}
