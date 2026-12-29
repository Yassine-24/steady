import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: p
    spacing: 16
    property bool mac: Qt.platform.os === "osx"
    function focusShortcuts() {
        shortcutRows.itemAt(0).focusLetter();
    }
    Card {
        Layout.fillWidth: true
        gap: 12
        Txt {
            text: "Which device are you using?"
            px: 20
            heavy: true
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 14
            Repeater {
                model: ["Mouse", "Trackpad"]
                delegate: Button {
                    id: option
                    required property string modelData
                    readonly property string device: modelData.toLowerCase()
                    readonly property bool selected: bridge.cfg.device === device
                    objectName: "device-" + device
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    implicitHeight: 64
                    text: modelData
                    focusPolicy: Qt.StrongFocus
                    Accessible.role: Accessible.RadioButton
                    Accessible.name: text
                    Accessible.checked: selected
                    Accessible.checkable: true
                    Accessible.description: "Switching devices pauses assistance."
                    background: Rectangle {
                        radius: 12
                        color: option.selected ? root.tint : option.hovered ? root.hover : root.bg
                        border.color: option.selected || option.activeFocus ? root.accent : root.outline
                        border.width: option.activeFocus ? 4 : option.selected ? 2 : 1
                    }
                    contentItem: RowLayout {
                        spacing: 12
                        Glyph {
                            Layout.leftMargin: 12
                            name: option.device
                            size: 25
                            tint: option.selected ? root.accent : root.muted
                        }
                        Txt {
                            Layout.fillWidth: true
                            text: option.text
                            px: 17
                            heavy: true
                            color: option.selected ? root.accent : root.ink
                        }
                        Glyph {
                            visible: option.selected
                            Layout.rightMargin: 12
                            name: "check"
                            size: 22
                            tint: root.accent
                        }
                    }
                    onClicked: bridge.selectDevice(device)
                }
            }
        }
        Txt {
            text: "Switch here when you change devices. Steady pauses and remembers your movement and click settings for each one."
            Layout.fillWidth: true
            quiet: true
        }
        Rule {}
        RowLayout {
            spacing: 12
            Txt {
                Layout.fillWidth: true
                text: bridge.deviceName + " strength   " + bridge.cfg.strength + "%"
                heavy: true
            }
            Act {
                text: "Adjust movement"
                onClicked: root.select(1)
            }
            Act {
                text: "Calibrate"
                onClicked: root.select(3)
            }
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
            enabled: !bridge.reduce
            checked: bridge.reduce || bridge.cfg.reduce
            detail: bridge.reduce ? "Enabled by your system." : "Limit animation in the interface."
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
            id: shortcutRows
            model: ["Pause or resume", "Drag next item"]
            delegate: RowLayout {
                id: key
                function focusLetter() {
                    keybox.forceActiveFocus(Qt.TabFocusReason);
                }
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
                    objectName: key.field
                    implicitHeight: 44
                    font.pixelSize: 16 + root.extra
                    palette.button: root.bg
                    palette.buttonText: root.ink
                    palette.base: root.panel
                    palette.text: root.ink
                    palette.window: root.panel
                    palette.windowText: root.ink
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
    Txt {
        text: "Steady 0.2.0   ·   No accounts or telemetry"
        quiet: true
        px: 13
    }
}
