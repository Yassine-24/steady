import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

AbstractButton {
    id: t
    property string detail: ""
    property string keyName: ""
    Layout.fillWidth: true
    implicitHeight: Math.max(44, caption.implicitHeight + 4)
    focusPolicy: Qt.StrongFocus
    hoverEnabled: true
    checkable: true
    checked: !!bridge.cfg[keyName]
    onClicked: bridge.set(keyName, !bridge.cfg[keyName])
    Accessible.role: Accessible.CheckBox
    Accessible.name: text
    Accessible.description: detail
    background: Rectangle {
        radius: 10
        color: t.hovered ? root.hover : "transparent"
        border.width: t.activeFocus ? 2 : 0
        border.color: root.accent
    }
    Column {
        id: caption
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width - 60
        spacing: 3
        Txt {
            width: parent.width
            text: t.text
            px: 15
        }
        Txt {
            width: parent.width
            text: t.detail
            quiet: true
            px: 13
            visible: !!text
        }
    }
    Rectangle {
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        width: 44
        height: 26
        radius: 13
        color: t.checked ? root.accent : (root.dark ? "#747e91" : "#717d91")
        Rectangle {
            width: 22
            height: 22
            radius: 11
            x: t.checked ? 20 : 2
            y: 2
            color: "white"
            Behavior on x {
                enabled: !root.still
                NumberAnimation {
                    duration: 120
                }
            }
        }
    }
}
