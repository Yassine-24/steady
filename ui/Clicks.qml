import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    spacing: 16
    Txt {
        visible: bridge.remaining > 0
        text: "The trial only adjusts movement. Click and drag settings apply when you enable assistance."
        Layout.fillWidth: true
        quiet: true
    }
    Card {
        Layout.fillWidth: true
        Toggle {
            keyName: "protect"
            text: "Click stabilization"
            detail: "Hold your click in place during small slips. Move farther to start a normal drag."
        }
        Meter {
            visible: bridge.cfg.protect
            keyName: "radius"
            label: "Movement tolerance"
            lo: 1
            hi: 12
            unit: " pt"
        }
    }
    Card {
        Layout.fillWidth: true
        Toggle {
            keyName: "repeats"
            text: "Double-click protection"
            detail: "Ignore a second press near the same spot. Turn this off if you have trouble double-clicking."
        }
        Meter {
            visible: bridge.cfg.repeats
            keyName: "repeatMs"
            label: "Ignore repeats within"
            lo: 30
            hi: 200
            unit: " ms"
        }
        Txt {
            visible: bridge.cfg.repeats
            text: "Use a shorter interval if deliberate double-clicks are missed."
            quiet: true
            Layout.fillWidth: true
        }
    }
    Card {
        Layout.fillWidth: true
        RowLayout {
            Glyph {
                name: "drag"
                tint: root.accent
            }
            Txt {
                text: "On-demand drag"
                px: 18
                heavy: true
                Layout.fillWidth: true
            }
            Txt {
                text: root.keys + bridge.cfg.dragKey
                quiet: true
            }
        }
        Txt {
            text: "Choose Drag next item from the menu bar or press the shortcut. Click once to pick up an item. Click again to drop it."
            Layout.fillWidth: true
        }
        Txt {
            text: "Pausing requests cancellation. Test with a disposable item first. Some apps may complete the drop."
            quiet: true
            Layout.fillWidth: true
        }
        RowLayout {
            Act {
                visible: !bridge.remaining
                text: bridge.state ? (bridge.state > 1 ? "Cancel drag" : "Drag next item") : "Enable assistance"
                primary: true
                onClicked: bridge.state ? bridge.arm() : root.enable(false)
            }
            Act {
                text: "Edit shortcuts"
                plain: true
                onClicked: root.editShortcuts()
            }
        }
    }
}
