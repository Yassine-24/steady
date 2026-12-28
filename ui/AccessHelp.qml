import QtQuick
import QtQuick.Layouts

ColumnLayout {
    spacing: 8
    Txt {
        text: "Already enabled? A previous copy may be listed. Remove that entry with − and add this app with +."
        Layout.fillWidth: true
        quiet: true
    }
    Txt {
        text: bridge.appLocation
        Layout.fillWidth: true
        wrapMode: Text.WrapAnywhere
        px: 12
        quiet: true
    }
    RowLayout {
        Act {
            text: "Show in Finder"
            onClicked: bridge.revealApplication()
        }
        Act {
            plain: true
            text: "Check again"
            onClicked: {
                bridge.checkAccess()
                if (!bridge.allowed)
                    root.say(bridge.needsPosting ? "Pointer events are still blocked." : "This copy still needs Accessibility access.")
            }
        }
    }
}
