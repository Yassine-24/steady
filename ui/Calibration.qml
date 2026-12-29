import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: cal
    objectName: "calibration"
    spacing: 16
    property int stage: 0
    property bool full: false
    property var referenceScore: null
    property var a: null
    property var b: null
    property var fit: ({
            a: 65,
            b: 35
        })
    property real slip: 0
    property real deviation: 0
    property int failed: 0
    property int line: 0
    property int responses: 0
    property int drops: 0
    property bool missedDrop: false
    property double start: 0
    property int remainingTime: 10
    property bool skipped: false
    property bool skippedDrag: false
    property bool lag: false
    readonly property int step: full || stage <= 2 ? stage : stage - 3
    readonly property var titles: ["", "Rest your hand", "Without smoothing", "Trace the line", "Click stability", "Drag and drop", "Setting A", "Setting B", "Which felt better?"]
    readonly property var hints: ["", "Click Start once and release. Rest your hand for 10 seconds. It’s fine if the pointer moves.", "Move the dot into each ring and click. Take your time. You’ll try the same six rings with two settings.", "Click the filled circle. Follow the line without holding the button, then click the ring.", "", "Drag the solid circle to the ring and release. You can skip this step if dragging is difficult.", "Click the six rings again. Notice how the dot feels when you change direction.", "Try the same six rings with the second setting. You can compare the results next.", "Pick the one that felt easier. Each round had six targets. You can repeat both or leave your settings as they are."]
    function leave() {
        rest.stop();
        skipped = false;
        skippedDrag = false;
        root.session = false;
        bridge.clearSamples();
        stage = 0;
        start = 0;
        line = 0;
        responses = 0;
        drops = 0;
        failed = 0;
        slip = 0;
        deviation = 0;
        lag = false;
        missedDrop = false;
        remainingTime = 10;
        trace.tracing = false;
        referenceScore = a = b = null;
    }
    function interruptHold() {
        if (!rest.running)
            return;
        rest.stop();
        remainingTime = 10;
        bridge.clearSamples();
        root.say("Hold interrupted. Click Start when ready.");
    }
    Connections {
        target: root
        function onActiveChanged() {
            if (!root.active)
                cal.interruptHold();
        }
    }
    function begin(comprehensive) {
        leave();
        root.session = true;
        full = comprehensive;
        stage = 1;
    }
    function trial(i) {
        stage = i;
        targets.begin();
    }
    function compare() {
        fit = bridge.fit(1 - referenceScore.firstHits / referenceScore.count, deviation, slip);
        trial(6);
    }
    function save(which) {
        let chosen = which === "A" ? fit.a : fit.b;
        let note = "Chose " + which + "  ·  " + fit.rms.toFixed(1) + " pt resting variation";
        if (skipped)
            note = "Chose " + which + "  ·  Resting exercise skipped";
        if (fit.hz)
            note += "  ·  " + fit.hz.toFixed(1) + " Hz peak";
        if (full) {
            let dropsNote = failed === 1 ? "1 missed drop" : failed + " missed drops";
            note += "  ·  " + (skippedDrag ? "Drag exercise skipped" : dropsNote) + "  ·  " + slip.toFixed(1) + " pt click slip";
        }
        if (lag)
            note += "  ·  Delay noticed";
        bridge.finish({
            title: (full ? "Full" : "Quick") + " calibration",
            rows: [referenceScore, a, b],
            note: note,
            strength: chosen,
            full: full,
            radius: fit.radius
        });
        leave();
        root.select(5);
    }
    Component.onDestruction: {
        rest.stop();
        bridge.clearSamples();
    }
    Card {
        visible: cal.stage === 0
        Layout.fillWidth: true
        gap: 18
        pad: 26
        Txt {
            text: "Find what feels right for your " + bridge.deviceName.toLowerCase()
            Layout.fillWidth: true
            px: 23
            heavy: true
        }
        Txt {
            text: "Try six targets with your usual movement, then repeat with settings A and B. You choose what to save."
            Layout.fillWidth: true
            quiet: true
            px: 15
        }
        Repeater {
            model: [["Quick", "Try an optional 10-second hold, then click the targets.", "target"], ["Full", "Also try tracing, clicking and dragging.", "wave"]]
            delegate: Rectangle {
                id: mode
                required property var modelData
                required property int index
                Layout.fillWidth: true
                implicitHeight: Math.max(114, details.implicitHeight + 40)
                color: root.bg
                radius: 15
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 18
                    spacing: 16
                    Rectangle {
                        implicitWidth: 47
                        implicitHeight: 47
                        radius: 14
                        color: root.tint
                        Glyph {
                            name: mode.modelData[2]
                            size: 25
                            tint: root.accent
                            anchors.centerIn: parent
                        }
                    }
                    ColumnLayout {
                        id: details
                        Layout.fillWidth: true
                        Txt {
                            text: mode.modelData[0]
                            px: 17
                            heavy: true
                        }
                        Txt {
                            text: mode.modelData[1]
                            Layout.fillWidth: true
                            quiet: true
                        }
                    }
                    Act {
                        text: mode.index ? "Start full" : "Start quick"
                        primary: mode.index === 0
                        onClicked: cal.begin(mode.index === 1)
                    }
                }
            }
        }
        Txt {
            text: "Both options pause system assistance. Press Esc to stop without saving. Steady discards the pointer positions when you finish."
            quiet: true
            Layout.fillWidth: true
        }
    }
    Card {
        visible: cal.stage === 0
        Layout.fillWidth: true
        Txt {
            text: "Prefer a starting point?"
            heavy: true
            px: 16
        }
        RowLayout {
            Repeater {
                model: ["Light · 30%", "Balanced · 55%", "Strong · 80%"]
                delegate: Act {
                    required property string modelData
                    required property int index
                    text: modelData
                    onClicked: {
                        bridge.set("strength", 30 + 25 * index);
                        root.say("Strength updated for " + bridge.profile + ".");
                    }
                }
            }
        }
    }
    Card {
        Layout.fillWidth: true
        visible: cal.stage !== 0
        gap: 10
        RowLayout {
            Txt {
                text: cal.titles[cal.stage]
                heavy: true
                px: 21
                Layout.fillWidth: true
            }
            Txt {
                text: bridge.deviceName + "   ·   Step " + cal.step + " of " + (cal.full ? 8 : 5)
                quiet: true
            }
        }
        Txt {
            Layout.fillWidth: true
            Layout.minimumHeight: 44
            px: 16
            text: cal.stage === 4 ? (cal.responses < 3 ? "Click the circle three times. Pause briefly between clicks." : "Double-click the circle once.") : cal.hints[cal.stage]
        }
        Rectangle {
            id: field
            objectName: "field"
            Layout.fillWidth: true
            implicitHeight: 268
            color: root.bg
            radius: 14
            visible: [1, 3, 4, 5].includes(cal.stage)
            property real cx: width * .5
            property real cy: height * .5
            Rectangle {
                id: spot
                visible: cal.stage === 1 || cal.stage === 4
                anchors.centerIn: parent
                width: 94
                height: 94
                radius: 47
                color: root.tint
                border.width: 2
                border.color: root.accent
                Txt {
                    anchors.centerIn: parent
                    text: cal.stage === 1 ? (rest.running ? cal.remainingTime + " s" : "Start") : (cal.responses < 3 ? "Click" : "Double")
                    color: root.accent
                    heavy: true
                }
                Accessible.role: Accessible.Button
                Accessible.name: textForAction()
                function textForAction() {
                    return cal.stage === 1 ? "Start resting test" : "Click stability target";
                }
            }
            MouseArea {
                id: hold
                anchors.fill: parent
                onExited: cal.interruptHold()
                visible: spot.visible
                hoverEnabled: true
                property real dx
                property real dy
                property bool valid: false
                onPressed: e => {
                    valid = Math.hypot(e.x - field.cx, e.y - field.cy) < 47;
                    if (!valid)
                        return;
                    dx = e.x;
                    dy = e.y;
                    if (cal.stage === 1 && !rest.running) {
                        cal.start = bridge.nowMs();
                        rest.start();
                    }
                }
                onReleased: e => {
                    if (cal.stage === 4 && valid && cal.responses < 3) {
                        cal.slip += Math.hypot(dx - e.x, dy - e.y) / 3;
                        cal.responses++;
                    }
                }
                onDoubleClicked: e => {
                    if (valid && cal.responses >= 3 && cal.stage === 4)
                        cal.stage = 5;
                    else
                        e.accepted = false;
                }
            }
            Timer {
                id: rest
                interval: 10
                repeat: true
                onTriggered: {
                    let elapsed = (bridge.nowMs() - cal.start) / 1000;
                    bridge.sample(hold.mouseX, hold.mouseY, elapsed);
                    cal.remainingTime = Math.max(0, Math.ceil(10 - elapsed));
                    if (elapsed >= 10) {
                        stop();
                        cal.trial(2);
                    }
                }
            }
            Item {
                id: trace
                anchors.fill: parent
                visible: cal.stage === 3
                property bool tracing: false
                property int n: 0
                property real sum: 0
                property real ax: width * (cal.line === 1 ? .5 : .18)
                property real ay: height * (cal.line === 0 ? .5 : .15)
                property real bx: width - ax
                property real by: height - ay
                Rectangle {
                    x: trace.ax
                    y: trace.ay
                    width: Math.hypot(trace.bx - x, trace.by - y)
                    height: 4
                    color: trace.tracing ? root.accent : root.muted
                    transformOrigin: Item.Left
                    rotation: Math.atan2(trace.by - y, trace.bx - x) * 180 / Math.PI
                }
                Rectangle {
                    x: trace.ax - 22
                    y: trace.ay - 22
                    width: 44
                    height: 44
                    radius: 22
                    color: trace.tracing ? root.muted : root.accent
                }
                Rectangle {
                    x: trace.bx - 24
                    y: trace.by - 24
                    width: 48
                    height: 48
                    radius: 24
                    color: root.tint
                    border.width: 3
                    border.color: root.accent
                }
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    preventStealing: true
                    onPositionChanged: e => {
                        if (!trace.tracing)
                            return;
                        let dx = trace.bx - trace.ax, dy = trace.by - trace.ay;
                        trace.sum += Math.abs(dy * (e.x - trace.ax) - dx * (e.y - trace.ay)) / Math.hypot(dx, dy);
                        trace.n++;
                    }
                    onClicked: e => {
                        if (!trace.tracing && Math.hypot(e.x - trace.ax, e.y - trace.ay) < 30) {
                            trace.tracing = true;
                            trace.sum = trace.n = 0;
                        } else if (trace.tracing && Math.hypot(e.x - trace.bx, e.y - trace.by) < 30) {
                            cal.deviation += trace.sum / Math.max(1, trace.n) / 3;
                            trace.tracing = false;
                            if (++cal.line === 3)
                                cal.stage = 4;
                        }
                    }
                }
            }
            Item {
                id: drop
                anchors.fill: parent
                visible: cal.stage === 5
                Rectangle {
                    id: zone
                    anchors.verticalCenter: parent.verticalCenter
                    x: parent.width * .8 - 42
                    width: 84
                    height: 84
                    radius: 42
                    color: root.tint
                    border.width: 3
                    border.color: root.accent
                }
                Rectangle {
                    id: ball
                    width: 48
                    height: 48
                    radius: 24
                    color: root.accent
                    x: parent.width * .2 - 24
                    y: parent.height * .5 - 24
                    MouseArea {
                        anchors.fill: parent
                        preventStealing: true
                        drag.target: ball
                        drag.smoothed: false
                        drag.minimumX: 0
                        drag.maximumX: drop.width - ball.width
                        drag.minimumY: 0
                        drag.maximumY: drop.height - ball.height
                        function returnBall() {
                            ball.x = Qt.binding(() => drop.width * .2 - 24);
                            ball.y = Qt.binding(() => drop.height * .5 - 24);
                        }
                        onCanceled: returnBall()
                        onReleased: {
                            cal.missedDrop = Math.hypot(ball.x + 24 - zone.x - 42, ball.y + 24 - zone.y - 42) > 42;
                            if (!cal.missedDrop)
                                cal.drops++;
                            else
                                cal.failed++;
                            returnBall();
                            if (cal.drops === 2)
                                cal.compare();
                        }
                    }
                }
            }
        }
        Range {
            id: targets
            visible: [2, 6, 7].includes(cal.stage)
            Layout.fillWidth: true
            implicitHeight: 268
            count: 6
            strength: cal.stage === 6 ? cal.fit.a : cal.stage === 7 ? cal.fit.b : 0
            algo: cal.stage === 2 ? 3 : (cal.fit.algorithm ?? 0)
            filterHz: cal.fit.frequency ?? 0
            onComplete: score => {
                if (cal.stage === 2) {
                    score.label = "Unfiltered";
                    cal.referenceScore = score;
                    if (cal.full)
                        cal.stage = 3;
                    else
                        cal.compare();
                } else if (cal.stage === 6) {
                    score.label = "A";
                    cal.a = score;
                    cal.trial(7);
                } else {
                    score.label = "B";
                    cal.b = score;
                    cal.stage = 8;
                }
            }
        }
        Txt {
            visible: targets.visible || (cal.stage >= 3 && cal.stage <= 5)
            Layout.fillWidth: true
            color: cal.stage === 5 && cal.missedDrop ? root.red : root.muted
            text: targets.visible ? targets.hits + " of 6 targets" : cal.stage === 3 ? "Line " + (cal.line + 1) + " of 3   ·   " + (trace.tracing ? "Follow the line to the ring." : "Click the filled circle to start.") : cal.stage === 4 ? cal.responses + " of 3 single clicks" : cal.drops + " of 2 placements" + (cal.missedDrop ? "   ·   Missed the ring. Try again." : "")
        }
        ColumnLayout {
            visible: cal.stage === 8
            Layout.fillWidth: true
            spacing: 10
            Txt {
                visible: !cal.skipped && (!!cal.fit.hz || bridge.cfg.algorithm === 4)
                Layout.fillWidth: true
                quiet: true
                text: cal.fit.hz ? ("Steady detected a regular pattern at " + cal.fit.hz.toFixed(2) + " Hz. " + (bridge.cfg.algorithm === 4 ? "Both settings use this new tune." : "Save A or B to make Tuned notch available in Stabilization.")) : "No regular pattern found. Both settings use Adaptive."
            }
            Repeater {
                model: cal.stage === 8 ? [cal.referenceScore, cal.a, cal.b] : []
                delegate: Rectangle {
                    id: score
                    required property var modelData
                    required property int index
                    Layout.fillWidth: true
                    implicitHeight: 70
                    radius: 12
                    color: root.bg
                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 15
                        Txt {
                            text: score.index ? score.modelData.label + "   ·   " + (score.index === 1 ? cal.fit.a : cal.fit.b) + "% strength" : "Unfiltered"
                            heavy: true
                            Layout.fillWidth: true
                        }
                        Txt {
                            text: score.modelData.firstHits + " of " + score.modelData.count + " on first try"
                            Layout.preferredWidth: 164
                        }
                        Txt {
                            text: (score.modelData.ms / 1000).toFixed(2) + " s per target"
                            Layout.preferredWidth: 152
                            quiet: true
                        }
                    }
                }
            }
            CheckBox {
                text: "I noticed a delay"
                implicitHeight: 44
                font.pixelSize: 15 + root.extra
                checked: cal.lag
                onClicked: cal.lag = checked
                palette.windowText: root.ink
                palette.text: root.ink
                palette.base: root.bg
                palette.mid: root.outline
                palette.highlight: root.accent
                palette.light: root.hover
            }
            RowLayout {
                Act {
                    text: "Save A"
                    primary: true
                    onClicked: cal.save("A")
                }
                Act {
                    text: "Save B"
                    primary: true
                    onClicked: cal.save("B")
                }
                Act {
                    text: "Try both again"
                    onClicked: {
                        cal.lag = false;
                        cal.trial(6);
                    }
                }
            }
        }
        RowLayout {
            Act {
                text: cal.stage === 8 ? "Keep original settings" : "Exit exercise"
                onClicked: cal.leave()
            }
            Act {
                visible: cal.stage > 0 && cal.stage < 8
                text: "Restart"
                plain: true
                onClicked: cal.begin(cal.full)
            }
            Act {
                visible: cal.stage === 1
                text: "Skip hold"
                plain: true
                onClicked: {
                    rest.stop();
                    bridge.clearSamples();
                    cal.skipped = true;
                    cal.trial(2);
                }
            }
            Act {
                visible: cal.stage >= 3 && cal.stage <= 5
                text: cal.stage === 5 ? "Skip dragging" : "Skip to comparison"
                plain: true
                onClicked: {
                    // Keep the click measurements when only dragging is skipped.
                    cal.skippedDrag = cal.stage === 5;
                    cal.full = cal.skippedDrag;
                    cal.compare();
                }
            }
        }
    }
}
