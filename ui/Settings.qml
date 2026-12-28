import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: p
    spacing: 16
    property bool mac: Qt.platform.os === "osx"
    Card {
        Layout.fillWidth: true
        Txt {
            text: "System access"
            px: 18
            heavy: true
        }
        Txt {
            text: bridge.allowed ? "Steady can control the pointer in other apps. Assistance always starts paused." : bridge.needsPosting ? "Accessibility is on. macOS is still blocking pointer events." : "Allow Steady to adjust the pointer in other apps. Your movement stays on this device."
            quiet: true
            Layout.fillWidth: true
        }
        AccessHelp {
            visible: p.mac && !bridge.allowed
            Layout.fillWidth: true
        }
        Act {
            visible: p.mac
            text: bridge.allowed ? "Manage access" : "Open System Settings"
            onClicked: bridge.request()
        }
    }
    Card {
        Layout.fillWidth: true
        gap: 10
        Txt {
            text: "Keyboard shortcuts"
            px: 18
            heavy: true
        }
        Txt {
            visible: !bridge.hotkeys
            text: "A shortcut is in use. Choose another letter."
            color: root.red
        }
        Repeater {
            model: ["Pause or resume", "Drag next item"]
            delegate: RowLayout {
                id: key
                required property int index
                required property string modelData
                property string field: index ? "dragKey" : "pauseKey"
                Txt {
                    text: key.modelData
                    Layout.fillWidth: true
                }
                Txt {
                    text: p.mac ? "Control  +  Option  +" : "Ctrl  +  Alt  +"
                    quiet: true
                }
                ComboBox {
                    id: keybox
                    implicitHeight: 40
                    implicitWidth: 90
                    model: "ABCDEFGHIJKLMNOPQRSTUVWXYZ".split("")
                    currentIndex: model.indexOf(bridge.cfg[key.field])
                    Accessible.name: key.modelData + " shortcut letter"
                    onActivated: {
                        bridge.set(key.field, currentText);
                        currentIndex = Qt.binding(() => model.indexOf(bridge.cfg[key.field]));
                    }
                }
            }
        }
        Txt {
            text: "On a Mac, shortcuts use the physical key positions of a US keyboard."
            visible: p.mac
            quiet: true
            px: 13
        }
    }
    Card {
        Layout.fillWidth: true
        gap: 9
        Txt {
            text: "Appearance"
            px: 18
            heavy: true
        }
        Choices {
            labels: ["System", "Light", "Dark"]
            index: bridge.cfg.theme
            onChosen: i => bridge.set("theme", i)
        }
        Toggle {
            text: "Larger text"
            keyName: "large"
        }
        Rule {}
        Toggle {
            text: "Reduce motion"
            keyName: "reduce"
            detail: bridge.reduce ? "Enabled by your system." : "Limit animation in the interface."
        }
    }
    Txt {
        text: "Steady 0.1.0   ·   No accounts or telemetry"
        quiet: true
        px: 13
    }
}
