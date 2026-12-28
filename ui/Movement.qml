import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    spacing: 16
    Card {
        Layout.fillWidth: true
        gap: 9
        Txt {
            text: "Movement filter"
            px: 18
            heavy: true
        }
        Choices {
            labels: ["Adaptive", "Exponential", "Moving average"]
            index: bridge.cfg.algorithm
            onChosen: i => bridge.set("algorithm", i)
        }
        Txt {
            text: ["Smooth slow movements and respond faster as you speed up.", "Blend each position with the previous one at a consistent rate.", "Blend recent positions across a short time window."][bridge.cfg.algorithm]
            quiet: true
            Layout.fillWidth: true
        }
        Meter {
            label: "Strength"
            keyName: "strength"
        }
        Rule {}
        Toggle {
            text: "Precision mode"
            detail: "Increase smoothing for small targets and detailed work."
            keyName: "precision"
        }
    }
    Card {
        Layout.fillWidth: true
        gap: 8
        Txt {
            text: "Directional control"
            px: 18
            heavy: true
        }
        Txt {
            text: "Adjust how much of the selected strength applies to each axis."
            quiet: true
            Layout.fillWidth: true
        }
        Meter {
            label: "Horizontal"
            keyName: "horizontal"
        }
        Meter {
            label: "Vertical"
            keyName: "vertical"
        }
    }
    RowLayout {
        Act {
            text: "Compare in Lab"
            symbol: "lab"
            primary: true
            onClicked: root.select(4)
        }
        Act {
            text: "Calibrate"
            onClicked: root.select(3)
        }
    }
}
