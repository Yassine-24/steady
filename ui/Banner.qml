import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: banner
    radius: 21
    color: root.dark ? "#21345a" : "#e1edff"
    clip: true
    implicitHeight: 206 + root.extra * 6
    Canvas {
        id: art
        anchors.fill: parent
        property bool night: root.dark
        onNightChanged: requestPaint()
        onPaint: {
            let c = getContext("2d"), w = width, h = height;
            c.reset();
            c.beginPath();
            c.roundedRect(0, 0, w, h, 21, 21);
            c.clip();
            let g = c.createLinearGradient(w * .27, 0, w, h * .5);
            g.addColorStop(0, night ? "#21345a" : "#e1edff");
            g.addColorStop(.55, night ? "#23559b" : "#b7d8ff");
            g.addColorStop(1, night ? "#13275e" : "#689eff");
            c.fillStyle = g;
            c.fillRect(0, 0, w, h);
            for (let i = 0; i < 5; i++) {
                let d = i * .10;
                c.beginPath();
                c.moveTo(w * .21, h * 1.26);
                c.bezierCurveTo(w * .42, h * (1.06 + d), w * .51, h * (.06 + d), w * .68, h * (.44 + d));
                c.bezierCurveTo(w * .85, h * (.8 + d), w * .89, h * (-.13 + d * 1.6), w * 1.1, h * (-.1 + d * 1.8));
                c.lineTo(w * 1.1, h * 1.5);
                c.lineTo(0, h * 1.5);
                c.closePath();
                let a = c.createLinearGradient(w * .39, h, w * .93, h * .42);
                a.addColorStop(0, "#008ad7ff");
                a.addColorStop(.46, ["#72ffffff", "#559fe1ff", "#6674c4ff", "#aa4298fc", "#cc2170f3"][i]);
                a.addColorStop(1, ["#866db1ff", "#762988f8", "#ad2e66df", "#cc234bc8", "#dd18399d"][i]);
                c.fillStyle = a;
                c.fill();
            }
            for (let j = 0; j < 30; j++) {
                let d = j * .014;
                c.beginPath();
                c.moveTo(w * .41, h * (1.1 + d));
                c.bezierCurveTo(w * .59, h * (1.13 - d * 2.8), w * .82, h * (.05 + d * 2.4), w * 1.1, h * (.41 + d * 1.5));
                c.strokeStyle = "rgba(255,255,255,0.32)";
                c.lineWidth = .8;
                c.stroke();
            }
            c.translate(w * .76, h * .44);
            for (let r of [40, 62, 84]) {
                c.beginPath();
                c.arc(0, 0, r, 0, Math.PI * 2);
                c.fillStyle = "rgba(255,255,255,.085)";
                c.fill();
                c.strokeStyle = "rgba(255,255,255,.5)";
                c.lineWidth = 1.1;
                c.stroke();
            }
            c.rotate(-.22);
            for (let j = 5; j >= 0; j--) {
                c.save();
                c.translate(-19 + j, -26 + j * 2);
                c.beginPath();
                c.moveTo(0, 4);
                c.quadraticCurveTo(-1, -3, 5, 1);
                c.lineTo(49, 32);
                c.quadraticCurveTo(55, 37, 47, 38);
                c.lineTo(25, 39);
                c.lineTo(8, 55);
                c.quadraticCurveTo(2, 60, 2, 51);
                c.closePath();
                c.fillStyle = j ? "rgba(21,55,137,.13)" : "white";
                c.fill();
                if (!j) {
                    c.lineWidth = 2;
                    c.strokeStyle = "#f9fdff";
                    c.stroke();
                }
                c.restore();
            }
        }
    }
    ColumnLayout {
        anchors.left: parent.left
        anchors.leftMargin: 28
        anchors.verticalCenter: parent.verticalCenter
        spacing: 10
        Txt {
            px: 25
            heavy: true
            font.letterSpacing: -.6
            text: bridge.remaining ? "Movement trial" : bridge.state === 3 ? "Drag in progress" : bridge.state === 2 ? "Click an item to drag" : bridge.state ? "Assistance is on" : "Cursor assistance"
        }
        Txt {
            px: 14
            color: root.dark ? "#d1e1fc" : "#405878"
            Layout.maximumWidth: parent.parent.width * .51
            text: bridge.state === 3 ? "Click to drop. Pause to request cancellation." : bridge.state ? "Press " + root.keys + bridge.cfg.pauseKey + " to pause." : "Enable until you pause, or try movement smoothing for 30 seconds."
        }
        RowLayout {
            Layout.topMargin: 12
            spacing: 10
            Act {
                primary: true
                text: bridge.state ? "Pause" : "Enable assistance"
                symbol: bridge.state ? "pause" : "power"
                onClicked: bridge.state ? bridge.pause() : root.enable(false)
            }
            Act {
                visible: !bridge.remaining
                text: bridge.state ? (bridge.state > 1 ? "Cancel drag" : "Drag next item") : "Try for 30s"
                onClicked: bridge.state ? bridge.arm() : root.enable(true)
            }
        }
    }
}
