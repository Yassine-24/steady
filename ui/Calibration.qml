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
    property double start: 0
    property int remainingTime: 10
    property bool skipped: false
    property bool lag: false
    property var titles: ["", "Resting stability", "Point and click", "Trace the line", "Click stability", "Drag and drop", "Setting A", "Setting B", "Which felt better?"]
    property var hints: ["", "Click the center, then hold the pointer as still as feels comfortable for 10 seconds.", "Click the rings using your usual movement. The small dot marks your position.", "Click the filled circle, follow the line without holding down the button, then click the ring.", "", "Drag the filled circle into the ring and release. Try it twice.", "Use the small dot to click the rings. Notice how it feels when you change direction.", "Repeat the same exercise with the second setting. You decide which to keep.", "Choose the setting you feel most comfortable using. You can also keep your original settings."]
    function leave() {
        rest.stop();
        skipped = false;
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
        bridge.pause();
        root.session = true;
        full = comprehensive;
        stage = 1;
    }
    function trial(i) {
        stage = i;
        targets.begin();
    }
    function compare() {
        fit = bridge.fit(1 - referenceScore.accuracy / 100, deviation, slip);
        trial(6);
    }
    function save(which) {
        let chosen = which === "A" ? fit.a : fit.b;
        let note = "Chose " + which + "  ·  " + fit.rms.toFixed(1) + " pt resting variation";
        if (skipped)
            note = "Chose " + which + "  ·  Resting exercise skipped";
        if (fit.hz)
            note += "  ·  " + fit.hz.toFixed(1) + " Hz peak";
        if (full)
            note += "  ·  " + failed + " missed drops  ·  " + slip.toFixed(1) + " pt click slip";
        if (lag)
            note += "  ·  Delay noticed";
        bridge.finish({
            title: (full ? "Comprehensive" : "Quick") + " calibration",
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
            text: "Find what feels right"
            px: 23
            heavy: true
        }
        Txt {
            text: "Start with your natural movement. Steady will prepare two settings for you to try, then save the one you choose."
            Layout.fillWidth: true
            quiet: true
            px: 15
        }
        Repeater {
            model: [["Quick", "Hold still for 10 seconds and click targets.", "target"], ["Comprehensive", "Add line tracing, click stability and drag exercises.", "wave"]]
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
            text: "Both options pause system assistance. You can stop at any time. Raw movements stay in memory only for this session."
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
        RowLayout {
            Txt {
                text: cal.titles[cal.stage]
                heavy: true
                px: 21
                Layout.fillWidth: true
            }
            Txt {
                text: cal.full ? "Comprehensive" : "Quick"
                quiet: true
            }
        }
        Txt {
            Layout.fillWidth: true
            quiet: true
            text: cal.stage === 4 ? (cal.responses < 3 ? "Click the circle " + (3 - cal.responses) + " more times with a short pause between clicks." : "Double-click the circle once.") : cal.hints[cal.stage]
        }
        Rectangle {
            id: field
            objectName: "field"
            Layout.fillWidth: true
            implicitHeight: 290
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
                        cal.start = Date.now();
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
                }
            }
            Timer {
                id: rest
                interval: 10
                repeat: true
                onTriggered: {
                    let elapsed = (Date.now() - cal.start) / 1000;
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
                    height: 3
                    color: root.track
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
                        drag.target: ball
                        drag.minimumX: 0
                        drag.maximumX: drop.width - ball.width
                        drag.minimumY: 0
                        drag.maximumY: drop.height - ball.height
                        onReleased: {
                            if (Math.hypot(ball.x + 24 - zone.x - 42, ball.y + 24 - zone.y - 42) <= 42)
                                cal.drops++;
                            else
                                cal.failed++;
                            ball.x = drop.width * .2 - 24;
                            ball.y = drop.height * .5 - 24;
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
            implicitHeight: 288
            count: 6
            strength: cal.stage === 6 ? cal.fit.a : cal.stage === 7 ? cal.fit.b : 0
            algo: cal.stage === 2 ? 3 : bridge.cfg.algorithm
            onComplete: score => {
                if (cal.stage === 2) {
                    score.label = "Original";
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
            visible: targets.visible || cal.stage === 3 || cal.stage === 5
            quiet: true
            text: targets.visible ? targets.hits + " of 6 targets" : cal.stage === 3 ? (cal.line + 1) + " of 3 lines" : cal.drops + " of 2 placements"
        }
        ColumnLayout {
            visible: cal.stage === 8
            Layout.fillWidth: true
            spacing: 10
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
                            text: score.index ? "Setting " + score.modelData.label : "Original"
                            heavy: true
                            Layout.fillWidth: true
                        }
                        Txt {
                            text: score.modelData.accuracy + "% first try"
                            Layout.preferredWidth: 148
                        }
                        Txt {
                            text: score.modelData.ms + " ms / target"
                            Layout.preferredWidth: 158
                        }
                        Txt {
                            text: (score.index === 1 ? cal.fit.a : score.index === 2 ? cal.fit.b : 0) + "%"
                            quiet: true
                        }
                    }
                }
            }
            CheckBox {
                text: "I noticed a delay"
                checked: cal.lag
                onClicked: cal.lag = checked
                palette.windowText: root.ink
                palette.text: root.ink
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
                    onClicked: cal.trial(6)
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
                text: "Skip to comparison"
                plain: true
                onClicked: {
                    cal.full = false;
                    cal.compare();
                }
            }
        }
    }
}
