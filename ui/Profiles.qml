import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: p
    spacing: 16
    property string confirm: ""
    Card {
        Layout.fillWidth: true
        Txt {
            text: "Saved on this device"
            px: 18
            heavy: true
        }
        Txt {
            text: "Each profile remembers separate mouse and trackpad settings. Switching profiles pauses assistance."
            quiet: true
            Layout.fillWidth: true
        }
        Repeater {
            model: bridge.profiles
            delegate: Button {
                id: opt
                required property string modelData
                text: modelData
                Layout.fillWidth: true
                implicitHeight: 61
                property bool current: modelData === bridge.profile
                Accessible.selected: current
                background: Rectangle {
                    radius: 11
                    color: opt.current ? root.tint : opt.hovered ? root.hover : root.bg
                    border.color: opt.activeFocus ? root.accent : "transparent"
                    border.width: 2
                }
                contentItem: RowLayout {
                    Glyph {
                        name: "person"
                        tint: root.accent
                        Layout.leftMargin: 10
                    }
                    Txt {
                        text: opt.text
                        px: 16
                        heavy: true
                        Layout.fillWidth: true
                        Layout.leftMargin: 6
                    }
                    Txt {
                        visible: opt.current
                        text: "Selected"
                        color: root.accent
                        heavy: true
                        Layout.rightMargin: 8
                    }
                }
                onClicked: {
                    p.confirm = "";
                    if (!current)
                        bridge.choose(modelData);
                }
            }
        }
    }
    Card {
        Layout.fillWidth: true
        Txt {
            text: "Copy current settings"
            px: 18
            heavy: true
        }
        RowLayout {
            TextField {
                id: nameEdit
                Layout.fillWidth: true
                implicitHeight: 44
                leftPadding: 14
                maximumLength: 26
                placeholderText: "New profile name"
                font.pixelSize: 15 + root.extra
                color: root.ink
                placeholderTextColor: root.muted
                Accessible.name: "New profile name"
                background: Rectangle {
                    color: root.bg
                    border.color: nameEdit.activeFocus ? root.accent : root.edge
                    border.width: 2
                    radius: 10
                }
                onAccepted: if (add.enabled)
                    add.clicked()
            }
            Act {
                id: add
                symbol: "plus"
                text: "Create profile"
                primary: true
                enabled: nameEdit.text.trim().length > 0
                onClicked: {
                    p.confirm = "";
                    bridge.duplicate(nameEdit.text);
                    nameEdit.text = "";
                }
            }
        }
    }
    RowLayout {
        visible: !p.confirm
        Act {
            text: "Reset profile"
            onClicked: p.confirm = "Reset"
        }
        Act {
            text: "Delete profile"
            visible: bridge.profile !== "Everyday"
            danger: true
            onClicked: p.confirm = "Delete"
        }
    }
    Card {
        Layout.fillWidth: true
        visible: !!p.confirm
        Txt {
            text: p.confirm + " “" + bridge.profile + "”? This clears settings and activity for both devices."
            Layout.fillWidth: true
        }
        RowLayout {
            Act {
                text: "Cancel"
                onClicked: p.confirm = ""
            }
            Act {
                text: p.confirm + " profile"
                danger: true
                onClicked: {
                    if (p.confirm === "Delete")
                        bridge.removeProfile();
                    else
                        bridge.reset();
                    p.confirm = "";
                }
            }
        }
    }
}
