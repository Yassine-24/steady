import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Text {
    property int px: 14
    property bool heavy: false
    property bool quiet: false
    font.pixelSize: px + root.extra
    font.weight: heavy ? Font.DemiBold : Font.Normal
    color: quiet ? root.muted : root.ink
    textFormat: Text.PlainText
    wrapMode: Text.WordWrap
    verticalAlignment: Text.AlignVCenter
}
