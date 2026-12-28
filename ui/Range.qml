import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: arena
    objectName: "arena"
    property int strength: 0
    property int algo: -1
    property real amplitude: 0
    property real hz: 6
    property int count: 8
    property int hits: 0
    property int attempts: 0
    property int firstHits: 0
    property bool first: true
    property double started: 0
    property double stamp: 0
    property real px: width * .5
    property real py: height * .5
    property bool keyboard: false
    property real rawX: width * .5
    property real rawY: height * .5
    property real simX: px
    property real simY: py
    property real micros: 0
    property var targets: [[.25, .5, 28], [.74, .48, 24], [.50, .21, 20], [.51, .78, 26], [.16, .25, 20], [.82, .74, 18], [.28, .78, 24], [.74, .26, 19]]
    readonly property var goal: targets[hits % targets.length]
    property bool ready: false
    signal complete(var score)
    onVisibleChanged: {
        if (!visible) {
            ready = false;
            keyboard = false;
            flash.stop();
        }
    }
    color: root.bg
    radius: 14
    clip: true
    border.color: activeFocus ? root.accent : root.edge
    border.width: activeFocus ? 2 : 1
    activeFocusOnTab: true
    Accessible.role: Accessible.Pane
    Accessible.focusable: true
    Accessible.name: "Target " + (hits + 1) + " of " + count + ". Use the arrows to move and Space to select."
    Accessible.description: {
        let dx = Math.round(width * goal[0] - px), dy = Math.round(height * goal[1] - py);
        if (Math.hypot(dx, dy) <= goal[2])
            return "On target";
        return [dx ? Math.abs(dx) + (dx < 0 ? " points left" : " points right") : "", dy ? Math.abs(dy) + (dy < 0 ? " points up" : " points down") : ""].filter(Boolean).join(", ");
    }
    Keys.onPressed: e => {
        if (!ready)
            return;
        let dx = (e.key === Qt.Key_Right ? 1 : 0) - (e.key === Qt.Key_Left ? 1 : 0);
        let dy = (e.key === Qt.Key_Down ? 1 : 0) - (e.key === Qt.Key_Up ? 1 : 0);
        if (!dx && !dy && e.key !== Qt.Key_Space)
            return;
        e.accepted = true;
        keyboard = true;
        if (e.key === Qt.Key_Space) {
            if (!e.isAutoRepeat)
                press(rawX, rawY);
            return;
        }
        let step = (e.modifiers & Qt.ShiftModifier) ? 3 : 15;
        rawX = Math.max(0, Math.min(width, rawX + step * dx));
        rawY = Math.max(0, Math.min(height, rawY + step * dy));
        updatePoint(rawX, rawY, Date.now());
    }
    function begin() {
        bridge.resetFilter();
        hits = attempts = firstHits = 0;
        first = true;
        started = stamp = 0;
        ready = true;
        keyboard = false;
        px = rawX = width / 2;
        py = rawY = height / 2;
        Qt.callLater(function () {
            if (!arena.ready || !arena.visible)
                return;
            if (!arena.started) {
                arena.px = arena.rawX = arena.width / 2;
                arena.py = arena.rawY = arena.height / 2;
            }
            arena.forceActiveFocus(Qt.TabFocusReason);
        });
    }
    function updatePoint(x, y, now) {
        if (!started)
            started = now;
        if (stamp === now)
            return;
        stamp = now;
        let phase = 2 * Math.PI * hz * (now - started) / 1000;
        rawX = x;
        rawY = y;
        simX = x + amplitude * Math.sin(phase);
        simY = y + amplitude * .65 * Math.cos(phase);
        let v = bridge.apply(simX, simY, (now - started) / 1000, strength, algo, hz);
        px = v[0];
        py = v[1];
        micros = v[2];
    }
    function press(x, y) {
        if (!ready)
            return;
        let now = Date.now();
        if (!started || (!keyboard && (rawX !== x || rawY !== y)))
            updatePoint(x, y, now);
        attempts++;
        if (Math.hypot(px - width * goal[0], py - height * goal[1]) <= goal[2]) {
            if (first)
                firstHits++;
            hits++;
            first = true;
            if (hits === count) {
                ready = false;
                complete({
                    accuracy: Math.round(100 * firstHits / count),
                    ms: Math.round((now - started) / count),
                    misses: attempts - count
                });
            }
        } else {
            first = false;
            flash.restart();
        }
    }
    Rectangle {
        width: arena.goal[2] * 2
        height: width
        radius: width / 2
        x: arena.width * arena.goal[0] - radius
        y: arena.height * arena.goal[1] - radius
        color: root.tint
        border.color: flash.running ? root.red : root.accent
        border.width: 3
        Rectangle {
            width: 10
            height: 10
            radius: 5
            anchors.centerIn: parent
            color: parent.border.color
        }
    }
    Txt {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 6
        text: flash.running ? "Missed. Try again." : "Arrows to move   ·   Shift for fine steps   ·   Space to select"
        px: 12
        quiet: true
        visible: arena.activeFocus || flash.running
    }
    Timer {
        id: flash
        interval: 220
    }
    Rectangle {
        visible: mouse.containsMouse || arena.keyboard
        x: arena.px - 7
        y: arena.py - 7
        width: 14
        height: 14
        radius: 7
        color: root.ink
        border.width: 2
        border.color: root.bg
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: arena.ready ? Qt.BlankCursor : Qt.ArrowCursor
        onEntered: {
            bridge.resetFilter();
            arena.keyboard = false;
        }
        onPositionChanged: e => {
            if (arena.ready) {
                arena.keyboard = false;
                arena.updatePoint(e.x, e.y, Date.now());
            }
        }
        onPressed: e => arena.press(e.x, e.y)
    }
    Timer {
        interval: 8
        repeat: true
        running: arena.visible && arena.ready && (mouse.containsMouse || arena.keyboard)
        onTriggered: arena.updatePoint(arena.keyboard ? arena.rawX : mouse.mouseX, arena.keyboard ? arena.rawY : mouse.mouseY, Date.now())
    }
}
