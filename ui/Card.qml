import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    color: root.panel
    radius: 18
    border.color: root.edge
    border.width: 1
    property int pad: 21
    default property alias contents: stack.data
    implicitHeight: stack.implicitHeight + 2 * pad
    implicitWidth: 300
    property alias gap: stack.spacing
    ColumnLayout {
        id: stack
        x: parent.pad
        y: parent.pad
        width: parent.width - 2 * parent.pad
        spacing: 14
    }
}
