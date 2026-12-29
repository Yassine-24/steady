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
    property real filterHz: hz
    property int count: 8
    property int hits: 0
    property int attempts: 0
    property int firstHits: 0
    property bool first: true
    property double started: 0
    property double pausedAt: 0
    property double stamp: 0
    property real px: width * .5
    property real py: height * .5
    property bool keyboard: false
    property real rawX: width * .5
    property real rawY: height * .5
    property var targets: [[.25, .5, 30], [.74, .48, 26], [.50, .21, 23], [.51, .76, 28], [.16, .25, 24], [.82, .74, 22], [.28, .76, 26], [.74, .26, 22]]
    readonly property var goal: targets[hits % targets.length]
    readonly property bool onTarget: Math.hypot(px - width * goal[0], py - height * goal[1]) <= goal[2]
    readonly property bool pointerVisible: mouse.containsMouse || keyboard
    property bool ready: false
    signal complete(var score)
    onVisibleChanged: {
        if (!visible) {
            ready = false;
            keyboard = false;
            flash.stop();
        }
    }
    Connections {
        target: root
        function onActiveChanged() {
            if (!arena.ready || !arena.started)
                return;
            if (!root.active)
                arena.pausedAt = bridge.nowMs();
            else if (arena.pausedAt) {
                arena.started += bridge.nowMs() - arena.pausedAt;
                arena.pausedAt = 0;
                bridge.resetFilter();
            }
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
        if (onTarget)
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
        updatePoint(rawX, rawY, bridge.nowMs());
    }
    function begin() {
        bridge.resetFilter();
        flash.stop();
        hits = attempts = firstHits = 0;
        first = true;
        started = stamp = pausedAt = 0;
        ready = true;
        keyboard = false;
        px = rawX = mouse.containsMouse ? mouse.mouseX : width / 2;
        py = rawY = mouse.containsMouse ? mouse.mouseY : height / 2;
        Qt.callLater(function () {
            if (!arena.ready || !arena.visible)
                return;
            if (!arena.started) {
                arena.px = arena.rawX = mouse.containsMouse ? mouse.mouseX : arena.width / 2;
                arena.py = arena.rawY = mouse.containsMouse ? mouse.mouseY : arena.height / 2;
            }
            arena.forceActiveFocus(Qt.TabFocusReason);
        });
    }
    function updatePoint(x, y, now) {
        if (!started)
            started = now;
        // A click can share a timestamp with a different move. Never discard
        // its coordinates or reset the filter on a zero sample interval.
        now = Math.max(stamp + .001, now);
        stamp = now;
        let phase = 2 * Math.PI * hz * (now - started) / 1000;
        rawX = x;
        rawY = y;
        let simX = x + amplitude * Math.sin(phase);
        let simY = y + amplitude * .65 * Math.cos(phase);
        let v = bridge.apply(simX, simY, (now - started) / 1000, strength, algo, filterHz);
        px = v[0];
        py = v[1];
    }
    function press(x, y) {
        if (!ready)
            return;
        let now = bridge.nowMs();
        if (!started || (!keyboard && (rawX !== x || rawY !== y)))
            updatePoint(x, y, now);
        attempts++;
        if (onTarget) {
            flash.stop();
            if (first)
                firstHits++;
            hits++;
            first = true;
            if (hits === count) {
                ready = false;
                complete({
                    accuracy: Math.round(100 * firstHits / count),
                    firstHits: firstHits,
                    count: count,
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
        color: arena.pointerVisible && arena.onTarget ? root.accent : root.tint
        border.color: flash.running && !arena.onTarget ? root.red : root.accent
        border.width: 3
    }
    Txt {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 6
        text: arena.pointerVisible && arena.onTarget ? (arena.keyboard ? "On target. Press Space." : "On target. Click now.") : flash.running ? "Missed. Try again." : "Arrow keys to move   ·   Shift for small steps   ·   Space to select"
        px: 14
        color: arena.pointerVisible && arena.onTarget ? root.accent : flash.running ? root.red : root.muted
        visible: arena.activeFocus || flash.running
    }
    Timer {
        id: flash
        interval: 1250
    }
    Rectangle {
        visible: arena.pointerVisible
        x: arena.px - 9
        y: arena.py - 9
        width: 18
        height: 18
        radius: 9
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
                arena.updatePoint(e.x, e.y, bridge.nowMs());
            }
        }
        onPressed: e => {
            arena.keyboard = false;
            arena.press(e.x, e.y);
        }
    }
    Timer {
        interval: 8
        repeat: true
        // Don't start the next round's clock merely because the pointer is
        // still over the previous ring while someone reads the instructions.
        running: arena.visible && arena.ready && arena.started > 0 && !arena.pausedAt && arena.pointerVisible
        onTriggered: arena.updatePoint(arena.keyboard ? arena.rawX : mouse.mouseX, arena.keyboard ? arena.rawY : mouse.mouseY, bridge.nowMs())
    }
}
