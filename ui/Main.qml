import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    topPadding: 0
    title: "Steady"
    visible: true
    width: 1060
    height: 760
    minimumWidth: 930
    minimumHeight: 640
    property int page: 0
    readonly property bool dark: bridge.cfg.theme === 2 || (bridge.cfg.theme === 0 && Qt.styleHints.colorScheme === Qt.Dark)
    readonly property bool still: bridge.reduce || bridge.cfg.reduce
    readonly property int extra: bridge.cfg.large ? 2 : 0
    readonly property color bg: dark ? "#15171d" : "#f7f8fb"
    readonly property color side: dark ? "#1f222b" : "#edf0f6"
    readonly property color panel: dark ? "#222631" : "#ffffff"
    readonly property color edge: dark ? "#383f4d" : "#dfe4ed"
    readonly property color outline: dark ? "#78869d" : "#8491a6"
    readonly property color track: dark ? "#475063" : "#dee5ee"
    readonly property color ink: dark ? "#f6f8fd" : "#161e30"
    readonly property color muted: dark ? "#b3bdcf" : "#57647a"
    readonly property color accent: dark ? "#89baff" : "#195acf"
    readonly property color hover: dark ? "#303748" : "#e5ebf5"
    readonly property color tint: dark ? "#233c60" : "#e8f0ff"
    readonly property color red: dark ? "#ff979e" : "#b51c32"
    readonly property string keys: Qt.platform.os === "osx" ? "Control + Option + " : "Ctrl + Alt + "
    readonly property var pages: ["Overview", "Stabilization", "Click assist", "Calibration", "Steady Lab", "Activity", "Profiles", "Settings"]
    readonly property var icons: ["home", "wave", "mouse", "target", "lab", "chart", "person", "sliders"]
    property string notice: ""
    property bool session: false
    onSessionChanged: bridge.session(session)
    color: bg
    function say(t) {
        notice = t;
        hideNote.restart();
    }
    function reveal() {
        if (visibility === Window.Minimized)
            showNormal();
        else
            show();
        raise();
        requestActivate();
    }
    onActiveChanged: if (active) bridge.checkAccess()
    function enable(trial) {
        bridge.checkAccess();
        access.wantTrial = trial;
        if (!bridge.allowed)
            access.open();
        else
            bridge.enable(trial);
    }
    function editShortcuts() {
        select(7);
        Qt.callLater(function () {
            if (root.page === 7 && body.item)
                body.item.focusShortcuts();
        });
    }
    function select(i) {
        if (i !== page) {
            if (session) {
                say("Finish or exit this exercise first.");
                return;
            }
            page = i;
        }
    }
    onClosing: function (e) {
        if (session) {
            body.item.leave();
            page = 0;
        }
        if (bridge.state > 1)
            bridge.pause();
        // The menu bar owns the session. Reuse the native window on reopen
        // so macOS retains its title bar configuration and display buffers.
        if (Qt.platform.os === "osx" && root.visible && bridge.canHide) {
            e.accepted = false;
            root.hide();
        }
    }
    Connections {
        target: bridge
        function onNeedsAccess(trial) {
            access.wantTrial = trial;
            access.open();
        }
        function onLive() {
            if (bridge.state && access.opened)
                access.close();
        }
        function onShowWindow() {
            root.reveal();
        }
        function onMessage(text) {
            root.say(text);
        }
    }
    function cancelOrPause() {
        if (access.opened)
            access.close();
        else if (bridge.state)
            bridge.pause();
        else if (root.session)
            body.item.leave();
        else
            root.select(0);
    }
    Shortcut {
        sequence: "Esc"
        autoRepeat: false
        onActivated: root.cancelOrPause()
    }
    Shortcut {
        sequences: [StandardKey.Quit]
        onActivated: Qt.quit()
    }
    Shortcut {
        sequences: [StandardKey.Preferences]
        onActivated: root.select(7)
    }
    Rectangle {
        id: rail
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 214 + root.extra * 6
        color: root.side
        Rectangle {
            width: 1
            height: parent.height
            color: root.edge
            anchors.right: parent.right
        }
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 14
            anchors.topMargin: Qt.platform.os === "osx" ? 42 : 22
            spacing: 4
            RowLayout {
                Layout.leftMargin: 9
                Layout.bottomMargin: 23
                spacing: 10
                Image {
                    source: "qrc:/assets/logo.svg"
                    sourceSize: Qt.size(84, 84)
                    Layout.preferredWidth: 37
                    Layout.preferredHeight: 37
                }
                Txt {
                    text: "Steady"
                    px: 23
                    heavy: true
                    font.letterSpacing: -.8
                }
            }
            Repeater {
                model: 8
                delegate: ColumnLayout {
                    id: slot
                    required property int index
                    Layout.fillWidth: true
                    spacing: 6
                    Txt {
                        visible: slot.index === 4 || slot.index === 6
                        Layout.leftMargin: 14
                        Layout.topMargin: 16
                        text: slot.index === 4 ? "Explore" : "Personal"
                        heavy: true
                        quiet: true
                        px: 12
                    }
                    Button {
                        id: nav
                        property bool selected: root.page === slot.index
                        Layout.fillWidth: true
                        implicitHeight: 44
                        focusPolicy: Qt.StrongFocus
                        text: root.pages[slot.index]
                        Accessible.selected: selected
                        onClicked: root.select(slot.index)
                        background: Rectangle {
                            radius: 11
                            color: nav.selected ? root.panel : nav.hovered ? root.hover : "transparent"
                            border.width: nav.activeFocus ? 2 : 0
                            border.color: root.accent
                        }
                        contentItem: RowLayout {
                            spacing: 12
                            Glyph {
                                Layout.leftMargin: 6
                                name: root.icons[slot.index]
                                tint: nav.selected ? root.accent : root.muted
                                size: 19
                            }
                            Txt {
                                text: nav.text
                                color: nav.selected ? root.accent : root.ink
                                heavy: nav.selected
                                px: 15
                                Layout.fillWidth: true
                            }
                        }
                    }
                }
            }
            Item {
                Layout.fillHeight: true
            }
            RowLayout {
                Layout.leftMargin: 13
                Layout.bottomMargin: 9
                spacing: 7
                Glyph {
                    name: "lock"
                    size: 15
                    tint: root.muted
                }
                Txt {
                    text: "Works offline"
                    quiet: true
                    px: 12
                }
            }
        }
    }
    Item {
        anchors.left: rail.right
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        readonly property int pad: width < 760 ? 24 : 36
        Item {
            id: header
            height: 92
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: parent.pad
            anchors.rightMargin: parent.pad
            Txt {
                id: pageTitle
                anchors.verticalCenter: parent.verticalCenter
                anchors.verticalCenterOffset: 8
                text: root.pages[root.page]
                px: 29
                heavy: true
                font.letterSpacing: -.8
            }
            RowLayout {
                anchors.left: pageTitle.right
                anchors.leftMargin: 12
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.verticalCenterOffset: 8
                spacing: 10
                Item { Layout.fillWidth: true }
                Txt {
                    text: bridge.profile
                    quiet: true
                    Layout.minimumWidth: 0
                    Layout.preferredWidth: Math.min(175, implicitWidth + 6)
                    wrapMode: Text.NoWrap
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }
                Act {
                    visible: !root.session && root.page !== 7
                    plain: true
                    symbol: bridge.cfg.device
                    text: bridge.deviceName
                    Accessible.name: "Change input device. Current device is " + bridge.deviceName
                    onClicked: root.select(7)
                }
                Rectangle {
                    implicitWidth: tag.implicitWidth + 24
                    implicitHeight: 32
                    radius: 16
                    color: root.panel
                    border.color: root.edge
                    Row {
                        id: tag
                        anchors.centerIn: parent
                        spacing: 7
                        Rectangle {
                            anchors.verticalCenter: parent.verticalCenter
                            width: 8
                            height: 8
                            radius: 4
                            color: bridge.state ? "#1cb17b" : "#929cad"
                        }
                        Txt {
                            text: bridge.status + (bridge.remaining ? " · " + bridge.remaining + "s" : "")
                            px: 13
                            heavy: true
                        }
                    }
                }
                Act {
                    text: "Pause"
                    visible: bridge.state > 0 && root.page !== 0
                    onClicked: bridge.pause()
                }
            }
        }
        Flickable {
            id: scroll
            anchors.top: header.bottom
            anchors.bottom: parent.bottom
            width: parent.width
            contentWidth: width
            contentHeight: body.height + 36
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {
                policy: scroll.contentHeight > scroll.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
                width: 14
            }
            Loader {
                id: body
                // Native delivery can route Esc to the focused item directly.
                Keys.onEscapePressed: event => {
                    event.accepted = true;
                    if (!event.isAutoRepeat)
                        root.cancelOrPause();
                }
                x: scroll.parent.pad
                width: scroll.width - 2 * x
                source: ["Overview.qml", "Movement.qml", "Clicks.qml", "Calibration.qml", "Lab.qml", "Activity.qml", "Profiles.qml", "Settings.qml"][root.page]
                onLoaded: scroll.contentY = 0
            }
            Connections {
                target: root
                function onActiveFocusItemChanged() {
                    let item = root.activeFocusItem;
                    if (!item || !item.activeFocus || !body.item || !item.visualFocus)
                        return;
                    let obj = item;
                    while (obj && obj !== body)
                        obj = obj.parent;
                    if (!obj)
                        return;
                    let y = item.mapToItem(body, 0, 0).y;
                    if (y < scroll.contentY)
                        scroll.contentY = Math.max(0, y - 10);
                    else if (y + item.height > scroll.contentY + scroll.height)
                        scroll.contentY = y + item.height - scroll.height + 10;
                }
            }
        }
    }
    Popup {
        id: access
        objectName: "accessPopup"
        property bool wantTrial: true
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        width: 530
        padding: 26
        closePolicy: Popup.CloseOnEscape
        background: Rectangle {
            color: root.panel
            radius: 20
            border.color: root.edge
        }
        contentItem: ColumnLayout {
            spacing: 16
            Glyph {
                name: "lock"
                size: 29
                tint: root.accent
            }
            Txt {
                text: bridge.allowed ? "Steady has access" : bridge.needsPosting ? "Allow pointer events" : "Allow cursor control"
                heavy: true
                px: 23
            }
            Txt {
                Layout.fillWidth: true
                quiet: true
                text: bridge.allowed ? "Choose when to start. You can pause from the menu bar at any time." : bridge.needsPosting ? "Accessibility is on. macOS is still blocking pointer events. Allow Steady to control the pointer across apps, then return here." : "In System Settings, go to Privacy & Security → Accessibility and allow this copy of Steady. The Lab and calibration work without access."
            }
            AccessHelp {
                visible: !bridge.allowed
                Layout.fillWidth: true
            }
            RowLayout {
                Act {
                    text: "Later"
                    onClicked: access.close()
                }
                Item {
                    Layout.fillWidth: true
                }
                Act {
                    primary: true
                    text: bridge.allowed ? (access.wantTrial ? "Start trial" : "Enable assistance") : "Open System Settings"
                    onClicked: {
                        if (bridge.allowed) {
                            access.close();
                            bridge.enable(access.wantTrial);
                        } else
                            bridge.request();
                    }
                }
            }
        }
    }
    Rectangle {
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 26
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(660, msg.implicitWidth + 44)
        height: msg.height + 24
        radius: 14
        color: root.ink
        visible: hideNote.running
        Txt {
            id: msg
            text: root.notice
            anchors.centerIn: parent
            width: parent.width - 44
            color: root.bg
            heavy: true
            Accessible.role: Accessible.AlertMessage
        }
        Timer {
            id: hideNote
            interval: 5200
        }
    }
}
