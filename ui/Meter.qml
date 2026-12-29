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
    readonly property int increment: hi - lo >= 50 ? 5 : 1
    signal adjust(real value)
    function update(requested) {
        let value = Math.min(hi, Math.max(lo, Math.round(requested)));
        if (keyName)
            bridge.set(keyName, value);
        else
            adjust(value);
    }
    Layout.fillWidth: true
    spacing: 4
    RowLayout {
        Layout.fillWidth: true
        Txt {
            text: m.label
            Layout.fillWidth: true
        }
        Txt {
            text: Math.round(sl.value) + m.unit
            color: root.accent
            heavy: true
        }
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        Act {
            objectName: "less-" + m.keyName
            symbol: "minus"
            horizontalPadding: 8
            enabled: m.val > m.lo
            Accessible.name: "Decrease " + m.label + " by " + m.increment + m.unit
            onClicked: m.update(m.val - m.increment)
        }
        Slider {
            id: sl
            Layout.fillWidth: true
            Layout.minimumWidth: 52
            implicitHeight: 44
            from: m.lo
            to: m.hi
            stepSize: 1
            snapMode: Slider.SnapAlways
            value: m.val
            Accessible.name: m.label
            focusPolicy: Qt.StrongFocus
            live: true
            onMoved: m.update(value)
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
                width: 26
                height: 26
                radius: 13
                color: sl.pressed ? root.tint : root.panel
                border.color: sl.activeFocus ? root.accent : root.outline
                border.width: sl.activeFocus ? 4 : 2
            }
        }
        Act {
            objectName: "more-" + m.keyName
            symbol: "plus"
            horizontalPadding: 8
            enabled: m.val < m.hi
            Accessible.name: "Increase " + m.label + " by " + m.increment + m.unit
            onClicked: m.update(m.val + m.increment)
        }
    }
}
