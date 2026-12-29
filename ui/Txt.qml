import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Text {
    property int px: 15
    property bool heavy: false
    property bool quiet: false
    font.pixelSize: Math.max(14, px) + root.extra
    font.weight: heavy ? Font.DemiBold : Font.Normal
    color: quiet ? root.muted : root.ink
    textFormat: Text.PlainText
    wrapMode: Text.Wrap
    verticalAlignment: Text.AlignVCenter
}
