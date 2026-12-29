import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    spacing: 16
    Card {
        Layout.fillWidth: true
        Txt {
            text: "Input processing"
            heavy: true
            px: 18
        }
        Txt {
            text: bridge.timing
            px: 17
            color: root.accent
            Layout.fillWidth: true
        }
        Txt {
            text: "Measured on this computer during the latest session. The 1 ms limit applies to each event. Display delay requires a separate test."
            quiet: true
            Layout.fillWidth: true
        }
    }
    Card {
        visible: bridge.history.length === 0
        Layout.fillWidth: true
        pad: 36
        Glyph {
            name: "chart"
            tint: root.accent
            size: 36
            Layout.alignment: Qt.AlignHCenter
        }
        Txt {
            text: "Your results will appear here"
            px: 21
            heavy: true
            Layout.alignment: Qt.AlignHCenter
        }
        Txt {
            text: "Complete a Lab trial or save a calibration to track your progress."
            quiet: true
            Layout.alignment: Qt.AlignHCenter
        }
        Act {
            text: "Open Steady Lab"
            primary: true
            onClicked: root.select(4)
            Layout.alignment: Qt.AlignHCenter
        }
    }
    Repeater {
        model: bridge.history
        delegate: Card {
            id: rec
            required property var modelData
            property var r: modelData
            Layout.fillWidth: true
            gap: 10
            RowLayout {
                Txt {
                    text: rec.r.title || ""
                    heavy: true
                    px: 17
                    Layout.fillWidth: true
                }
                Txt {
                    text: rec.r.when || ""
                    quiet: true
                    px: 13
                }
            }
            Repeater {
                model: rec.r.rows || []
                delegate: RowLayout {
                    id: row
                    required property var modelData
                    Txt {
                        text: row.modelData.label
                        Layout.preferredWidth: 98
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 9
                        radius: 6
                        color: root.track
                        Rectangle {
                            width: parent.width * row.modelData.accuracy / 100
                            height: parent.height
                            color: root.accent
                            radius: 6
                        }
                    }
                    Txt {
                        text: row.modelData.accuracy + "%"
                        Layout.preferredWidth: 60
                        horizontalAlignment: Text.AlignRight
                    }
                    Txt {
                        text: row.modelData.ms + " ms"
                        Layout.preferredWidth: 92
                        horizontalAlignment: Text.AlignRight
                    }
                }
            }
            Txt {
                text: (rec.r.device ? rec.r.device + "  ·  " : "") + "First-click accuracy  ·  Time per target  ·  " + (rec.r.strength ?? "—") + "% strength"
                px: 13
                quiet: true
                Layout.fillWidth: true
            }
            Txt {
                text: rec.r.note || ""
                visible: !!text
                quiet: true
                Layout.fillWidth: true
            }
        }
    }
}
