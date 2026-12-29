import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    id: c
    property var labels: []
    property int index: 0
    signal chosen(int value)
    Layout.fillWidth: true
    spacing: 8
    Repeater {
        model: c.labels
        delegate: Button {
            id: opt
            required property int index
            required property string modelData
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            implicitHeight: Math.max(44, contentItem.implicitHeight + 12)
            text: modelData
            focusPolicy: Qt.StrongFocus
            Accessible.name: text
            Accessible.selected: c.index === index
            background: Rectangle {
                radius: 10
                color: c.index === opt.index ? root.tint : opt.hovered ? root.hover : root.bg
                border.color: c.index === opt.index || opt.activeFocus ? root.accent : root.outline
                border.width: opt.activeFocus ? 3 : 1
            }
            contentItem: Txt {
                text: opt.text
                heavy: c.index === opt.index
                color: heavy ? root.accent : root.ink
                horizontalAlignment: Text.AlignHCenter
            }
            onClicked: c.chosen(index)
        }
    }
}
