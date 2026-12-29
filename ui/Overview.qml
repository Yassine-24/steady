import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    spacing: 18
    Banner {
        Layout.fillWidth: true
    }
    RowLayout {
        spacing: 18
        Layout.fillWidth: true
        Card {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 1
            gap: 10
            RowLayout {
                Glyph {
                    name: "wave"
                    tint: root.accent
                    size: 22
                }
                Txt {
                    text: "Stabilization"
                    heavy: true
                    px: 17
                    Layout.fillWidth: true
                    Layout.leftMargin: 4
                }
                Act {
                    plain: true
                    symbol: "arrow"
                    Accessible.name: "Stabilization settings"
                    onClicked: root.select(1)
                }
            }
            Meter {
                label: "Strength"
                keyName: "strength"
            }
            Rule {}
            Toggle {
                text: "Precision mode"
                keyName: "precision"
                detail: "Extra control for fine movements"
            }
        }
        Card {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 1
            gap: 10
            RowLayout {
                Glyph {
                    name: "mouse"
                    tint: root.accent
                    size: 22
                }
                Txt {
                    text: "Click assist"
                    heavy: true
                    px: 17
                    Layout.fillWidth: true
                    Layout.leftMargin: 4
                }
                Act {
                    plain: true
                    symbol: "arrow"
                    Accessible.name: "Click settings"
                    onClicked: root.select(2)
                }
            }
            Toggle {
                text: "Click stabilization"
                keyName: "protect"
                detail: "Reduce accidental drags"
            }
            Rule {}
            Toggle {
                text: "Double-click protection"
                keyName: "repeats"
                detail: "Ignore rapid repeat clicks"
            }
        }
    }
    Card {
        Layout.fillWidth: true
        pad: 22
        RowLayout {
            spacing: 16
            Rectangle {
                implicitWidth: 50
                implicitHeight: 50
                radius: 15
                color: root.tint
                Glyph {
                    name: "target"
                    size: 27
                    anchors.centerIn: parent
                    tint: root.accent
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 5
                Txt {
                    text: "Personalize your pointer"
                    px: 17
                    heavy: true
                }
                Txt {
                    text: "Try two settings for your " + bridge.cfg.device + " and choose the one you prefer."
                    quiet: true
                    Layout.fillWidth: true
                }
            }
            Act {
                text: "Calibrate"
                onClicked: root.select(3)
            }
        }
    }
    RowLayout {
        Layout.fillWidth: true
        Txt {
            text: bridge.allowed ? "System access allowed" : bridge.needsPosting ? "Accessibility is on. Pointer events are blocked." : "System access is off. You can still explore the Lab."
            quiet: true
            px: 13
            Layout.fillWidth: true
        }
        Act {
            plain: true
            text: "Open Steady Lab"
            symbol: "lab"
            onClicked: root.select(4)
        }
    }
}
