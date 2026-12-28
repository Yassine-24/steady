import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: m
    property string label
    property string keyName: ""
    property string unit: "%"
    property real lo: 0
    property real hi: 100
    property real val: keyName ? bridge.cfg[keyName] : 0
    signal adjust(real value)
    Layout.fillWidth: true
    spacing: 0
    RowLayout {
        Layout.fillWidth: true
        Txt {
            text: m.label
            px: 15
            Layout.fillWidth: true
        }
        Txt {
            text: Math.round(sl.value) + m.unit
            color: root.accent
            heavy: true
            px: 15
        }
    }
    Slider {
        id: sl
        Layout.fillWidth: true
        implicitHeight: 42
        from: m.lo
        to: m.hi
        stepSize: 1
        value: m.val
        Accessible.name: m.label
        focusPolicy: Qt.StrongFocus
        live: true
        onMoved: {
            if (m.keyName)
                bridge.set(m.keyName, value);
            else
                m.adjust(value);
        }
        background: Rectangle {
            x: sl.leftPadding
            y: (sl.height - height) / 2
            width: sl.availableWidth
            height: 6
            radius: 3
            color: root.track
            Rectangle {
                height: parent.height
                width: sl.visualPosition * parent.width
                radius: 3
                color: root.accent
            }
        }
        handle: Rectangle {
            x: sl.leftPadding + sl.visualPosition * (sl.availableWidth - width)
            y: (sl.height - height) / 2
            width: 24
            height: 24
            radius: 12
            color: "white"
            border.color: sl.activeFocus ? root.accent : "#b8c2d2"
            border.width: sl.activeFocus ? 3 : 1
            Rectangle {
                z: -1
                y: 2
                width: 24
                height: 24
                radius: 12
                color: "#220e2847"
            }
        }
    }
}
