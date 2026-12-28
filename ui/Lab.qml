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
        bridge.pause();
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
            implicitHeight: 178
            property bool night: root.dark
            onNightChanged: requestPaint()
            function generate() {
                if (lab.trial)
                    return;
                bridge.resetFilter();
                let data = [], time = 0, energy = 0, delay = 0, total = 0;
                for (let i = 0; i < 601; i++) {
                    let t = i / 200, y = lab.amplitude * Math.sin(t * lab.hz * 2 * Math.PI);
                    let r = bridge.apply(100 * t, y, t, lab.strength, lab.algorithm, lab.hz);
                    if (i >= 100) {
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
                lab.jitter = lab.amplitude ? 100 * (1 - Math.sqrt(2 * energy / total) / lab.amplitude) : 0;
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
                model: ["Original", "With tremor", "Filtered"]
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
                        px: 13
                    }
                }
            }
            Item {
                Layout.fillWidth: true
            }
            Txt {
                text: "100 px/s   ·   2 seconds"
                quiet: true
                px: 12
            }
        }
        Rule {}
        GridLayout {
            columns: 3
            Layout.fillWidth: true
            columnSpacing: 18
            Repeater {
                model: [["Oscillation removed", lab.amplitude ? lab.jitter.toFixed(1) + "%" : "—"], ["Simulated delay", lab.lag.toFixed(1) + " ms"], ["Filter compute", lab.us.toFixed(2) + " µs"]]
                delegate: ColumnLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    Layout.preferredWidth: 180
                    spacing: 3
                    Txt {
                        text: modelData[0]
                        quiet: true
                        px: 13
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
            labels: ["Adaptive", "Exponential", "Moving average", "Off", "Tuned notch"]
            index: lab.algorithm
            onChosen: i => lab.algorithm = i
        }
        Txt {
            visible: lab.algorithm === 4
            Layout.fillWidth: true
            text: "Lab only. The notch is tuned to the simulated frequency. Real movements may differ."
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
    RowLayout {
        visible: !lab.trial
        Act {
            text: "Try targets"
            primary: true
            symbol: "target"
            onClicked: lab.test()
        }
        Txt {
            visible: !lab.result
            text: "Uses these Lab settings and pauses system assistance."
            quiet: true
            Layout.fillWidth: true
            px: 13
        }
        Txt {
            visible: !!lab.result
            text: lab.result ? lab.result.accuracy + "% first try  ·  " + lab.result.ms + " ms per target  ·  Saved to Activity" : ""
            Layout.fillWidth: true
            quiet: true
        }
    }
    Card {
        visible: lab.trial
        Layout.fillWidth: true
        Txt {
            text: "Click each ring with the pointer dot"
            heavy: true
            px: 19
        }
        Txt {
            text: range.hits + " of 8 targets   ·   " + (range.attempts - range.hits) + " misses   ·   " + range.micros.toFixed(2) + " µs last filter step"
            quiet: true
        }
        Range {
            id: range
            Layout.fillWidth: true
            implicitHeight: 310
            strength: lab.strength
            algo: lab.algorithm
            amplitude: lab.amplitude
            hz: lab.hz
            onComplete: score => {
                score.label = "Lab";
                lab.result = score;
                bridge.saveTrial({
                    title: "Lab target test",
                    strength: lab.strength,
                    rows: [score],
                    note: ["Adaptive", "Exponential", "Moving average", "Off", "Tuned notch"][lab.algorithm] + "  ·  " + lab.hz + " Hz, " + lab.amplitude + " px simulated movement"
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
