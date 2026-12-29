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
            labels: bridge.cfg.notchHz100 ? ["Adaptive", "Exponential", "Moving average", "Tuned notch"] : ["Adaptive", "Exponential", "Moving average"]
            index: bridge.cfg.algorithm === 4 ? 3 : bridge.cfg.algorithm
            onChosen: i => bridge.set("algorithm", i === 3 ? 4 : i)
        }
        Txt {
            text: bridge.cfg.algorithm === 4 ? "Reduce repeating movement at " + (bridge.cfg.notchHz100 / 100).toFixed(2) + " Hz, measured during calibration. Choose Adaptive if movement feels uneven." : ["Smooth small shakes and respond faster as you speed up.", "Blend each position with the previous one at a consistent rate.", "Blend recent positions across a short time window."][bridge.cfg.algorithm]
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
        visible: !bridge.cfg.notchHz100
        Layout.fillWidth: true
        RowLayout {
            spacing: 16
            Txt {
                Layout.fillWidth: true
                text: "For a repeating shake, try the 10-second resting test. If Steady finds a regular pattern, you can choose Tuned notch here."
            }
            Act {
                text: "Calibrate"
                onClicked: root.select(3)
            }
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
            text: "Lower a slider for less smoothing in that direction. Set it to zero to turn smoothing off."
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
            visible: !!bridge.cfg.notchHz100
            text: "Calibrate"
            onClicked: root.select(3)
        }
    }
}
