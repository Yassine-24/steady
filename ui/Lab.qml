import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: lab
    objectName: "lab"
    spacing: 14
    property int algorithm: bridge.cfg.algorithm
    property int strength: bridge.cfg.strength
    property int amplitude: 5
    property int hz: 6
    readonly property real filterHz: algorithm === 4 && bridge.cfg.notchHz100 ? bridge.cfg.notchHz100 / 100 : hz
    property bool simulate: false
    readonly property var filters: ["Adaptive", "Exponential", "Moving average", "Off", "Tuned notch"]
    property bool trial: false
    property bool frozen: root.still
    property var result: null
    property real us: 0
    property double jitter: 0
    property double lag: 0
    property var line: []
    property real shift: 0
    function leave() {
        trial = false;
        root.session = false;
        graph.generate();
    }
    function test() {
        root.session = true;
        trial = true;
        result = null;
        range.begin();
    }
    Component.onCompleted: graph.generate()
    onStrengthChanged: if (graph)
        graph.generate()
    onAlgorithmChanged: if (graph)
        graph.generate()
    onHzChanged: if (graph)
        graph.generate()
    onAmplitudeChanged: if (graph)
        graph.generate()
    onFrozenChanged: if (lab.frozen)
        graph.requestPaint()
    Card {
        visible: !lab.trial
        Layout.fillWidth: true
        pad: 16
        gap: 6
        RowLayout {
            Layout.fillWidth: true
            spacing: 14
            Act {
                text: "Try targets"
                primary: true
                symbol: "target"
                onClicked: lab.test()
            }
            CheckBox {
                text: "Add simulated shake to the dot"
                checked: enabled && lab.simulate
                enabled: lab.amplitude > 0
                implicitHeight: 44
                font.pixelSize: 15 + root.extra
                palette.windowText: root.ink
                palette.text: root.ink
                palette.base: root.bg
                palette.mid: root.outline
                palette.highlight: root.accent
                palette.light: root.hover
                onClicked: lab.simulate = checked
            }
        }
        Txt {
            text: lab.result ? "Last trial   ·   " + lab.result.firstHits + " of " + lab.result.count + " on first try   ·   " + (lab.result.ms / 1000).toFixed(2) + " s per target   ·   See Activity" : "Try eight targets with your " + bridge.deviceName.toLowerCase() + ". System assistance pauses."
            quiet: true
            Layout.fillWidth: true
        }
    }
    Card {
        visible: !lab.trial
        Layout.fillWidth: true
        pad: 18
        gap: 9
        RowLayout {
            Txt {
                text: "Simulated movement"
                heavy: true
                px: 17
                Layout.fillWidth: true
            }
            Act {
                text: lab.frozen ? "Play" : "Freeze"
                symbol: lab.frozen ? "play" : "pause"
                plain: true
                onClicked: lab.frozen = !lab.frozen
            }
        }
        Canvas {
            id: graph
            Layout.fillWidth: true
            implicitHeight: Math.max(112, Math.min(178, root.height - 640))
            Accessible.role: Accessible.Graphic
            Accessible.name: "Simulated movement before and after filtering. " + (lab.amplitude ? lab.jitter.toFixed(1) + "% less oscillation." : "No simulated shake.")
            property bool night: root.dark
            onNightChanged: requestPaint()
            function generate() {
                if (lab.trial)
                    return;
                bridge.resetFilter();
                // The graph displays two seconds at 200 Hz after a 0.5 s
                // warmup. Compare measured RMS over those exact same samples.
                let data = [], time = 0, energy = 0, inputEnergy = 0, delay = 0, total = 0;
                for (let i = 0; i < 500; i++) {
                    let t = i / 200, y = lab.amplitude * Math.sin(t * lab.hz * 2 * Math.PI);
                    let r = bridge.apply(100 * t, y, t, lab.strength, lab.algorithm, lab.filterHz);
                    if (i >= 100) {
                        inputEnergy += y * y;
                        energy += r[1] * r[1];
                        delay += (100 * t - r[0]) * 10;
                        time += r[2];
                        total++;
                    }
                    data.push([y, r[1]]);
                }
                lab.line = data;
                lab.us = time / total;
                lab.lag = delay / total;
                lab.jitter = inputEnergy ? 100 * (1 - Math.sqrt(energy / inputEnergy)) : 0;
                requestPaint();
            }
            onPaint: {
                let c = getContext("2d");
                c.reset();
                c.fillStyle = root.bg;
                c.beginPath();
                c.roundedRect(0, 0, width, height, 12, 12);
                c.fill();
                c.lineWidth = 1;
                c.strokeStyle = root.edge;
                c.beginPath();
                for (let i = 1; i < 12; i++) {
                    let x = i * width / 12;
                    c.moveTo(x, 0);
                    c.lineTo(x, height);
                }
                for (let j = 1; j < 6; j++) {
                    let y = j * height / 6;
                    c.moveTo(0, y);
                    c.lineTo(width, y);
                }
                c.stroke();
                for (let k = 0; k < 3; k++) {
                    c.strokeStyle = k === 0 ? root.muted : k === 1 ? (root.dark ? "#fba982" : "#cc6135") : root.accent;
                    c.lineWidth = k === 2 ? 3 : 1.5;
                    c.beginPath();
                    let scale = (height * .4) / Math.max(9, lab.amplitude);
                    for (let n = 0; n < 401 && lab.line.length; n++) {
                        let j = 100 + (n + Math.floor(lab.shift)) % 400;
                        let py = height * .5 + (k === 0 ? 0 : lab.line[j][k - 1]) * scale;
                        if (n === 0)
                            c.moveTo(0, py);
                        else
                            c.lineTo(width * n / 400, py);
                    }
                    c.stroke();
                }
            }
            Timer {
                interval: 33
                repeat: true
                running: !lab.frozen && graph.visible && root.active
                onTriggered: {
                    lab.shift = (lab.shift + 2) % 400;
                    graph.requestPaint();
                }
            }
        }
        RowLayout {
            spacing: 18
            Repeater {
                model: ["Straight path", "Simulated", "Filtered"]
                delegate: Row {
                    required property string modelData
                    required property int index
                    spacing: 6
                    Rectangle {
                        width: 14
                        height: 4
                        radius: 2
                        anchors.verticalCenter: parent.verticalCenter
                        color: index === 0 ? root.muted : index === 1 ? "#dc7445" : root.accent
                    }
                    Txt {
                        text: modelData
                        quiet: true
                    }
                }
            }
            Item {
                Layout.fillWidth: true
            }
            Txt {
                text: "100 px/s   ·   2 s"
                quiet: true
            }
        }
        Rule {}
        GridLayout {
            columns: 3
            Layout.fillWidth: true
            columnSpacing: 18
            Repeater {
                model: [["Shake reduction", lab.amplitude ? lab.jitter.toFixed(1) + "%" : "—"], ["Simulated delay", lab.lag.toFixed(1) + " ms"], ["Filter time", lab.us.toFixed(2) + " µs"]]
                delegate: ColumnLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    Layout.preferredWidth: 180
                    spacing: 3
                    Txt {
                        text: modelData[0]
                        quiet: true
                    }
                    Txt {
                        text: modelData[1]
                        heavy: true
                        px: 19
                    }
                }
            }
        }
    }
    Card {
        visible: !lab.trial
        Layout.fillWidth: true
        gap: 14
        Choices {
            labels: lab.filters
            index: lab.algorithm
            onChosen: i => lab.algorithm = i
        }
        Txt {
            visible: lab.algorithm === 4
            Layout.fillWidth: true
            text: bridge.cfg.notchHz100 ? "Using your calibrated frequency of " + lab.filterHz.toFixed(2) + " Hz. The frequency slider changes only the simulation." : "Preview only. The filter follows the simulated frequency. Complete Calibration to tune it to your movement."
            quiet: true
            px: 13
        }
        RowLayout {
            spacing: 24
            Meter {
                label: "Strength"
                val: lab.strength
                onAdjust: v => lab.strength = v
                Layout.preferredWidth: 1
            }
            Meter {
                label: "Frequency"
                val: lab.hz
                lo: 1
                hi: 12
                unit: " Hz"
                onAdjust: v => lab.hz = v
                Layout.preferredWidth: 1
            }
            Meter {
                label: "Amplitude"
                val: lab.amplitude
                hi: 24
                unit: " px"
                onAdjust: v => lab.amplitude = v
                Layout.preferredWidth: 1
            }
        }
    }
    Card {
        visible: lab.trial
        Layout.fillWidth: true
        Txt {
            text: "Move the dot into each ring and click"
            heavy: true
            px: 19
            Layout.fillWidth: true
        }
        Txt {
            text: range.hits + " of 8 targets   ·   Misses " + (range.attempts - range.hits) + "   ·   " + lab.filters[lab.algorithm] + "   ·   " + (range.amplitude ? "Simulated shake" : "No added shake")
            quiet: true
            Layout.fillWidth: true
        }
        Range {
            id: range
            Layout.fillWidth: true
            implicitHeight: 310
            strength: lab.algorithm === 3 ? 0 : lab.strength
            algo: lab.algorithm
            amplitude: lab.simulate ? lab.amplitude : 0
            hz: lab.hz
            filterHz: lab.filterHz
            onComplete: score => {
                score.label = "Lab";
                lab.result = score;
                let filter = lab.filters[lab.algorithm] + (lab.algorithm === 4 ? " at " + lab.filterHz + " Hz" : "");
                let simulation = range.amplitude ? lab.hz + " Hz, " + range.amplitude + " px simulated movement" : "No added shake";
                bridge.saveTrial({
                    title: "Lab target test",
                    strength: range.strength,
                    rows: [score],
                    note: filter + "  ·  " + simulation + "  ·  Misses " + score.misses
                });
                lab.leave();
            }
        }
        Act {
            text: "End trial"
            onClicked: lab.leave()
        }
    }
}
