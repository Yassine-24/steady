import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Shapes

Item {
    id: g
    property string name
    property color tint: root.ink
    property real size: 20
    implicitWidth: size
    implicitHeight: size
    Accessible.ignored: true
    property var paths: ({
            home: "M3 10 L12 3 L21 10 V20 Q21 21 20 21 H15 V14 H9 V21 H4 Q3 21 3 20 Z",
            wave: "M2 12 H6 L9 4 L14 20 L17 12 H22",
            pointer: "M4 3 L21 11 L13 13 L10 21 Z",
            target: "M21 12 A9 9 0 1 1 3 12 A9 9 0 1 1 21 12 M17 12 A5 5 0 1 1 7 12 A5 5 0 1 1 17 12 M12 12 h.1",
            lab: "M8 3 H16 M10 3 V10 L4 19 Q3 21 6 21 H18 Q21 21 20 19 L14 10 V3 M8 14 H16",
            chart: "M4 20 V14 M9 20 V5 M14 20 V11 M19 20 V3",
            person: "M16 8 A4 4 0 1 1 8 8 A4 4 0 1 1 16 8 M4 21 C4 12 20 12 20 21 Z",
            sliders: "M3 6 H7 M11 6 H21 M3 12 H14 M18 12 H21 M3 18 H7 M11 18 H21 M11 6 A2 2 0 1 1 7 6 A2 2 0 1 1 11 6 M18 12 A2 2 0 1 1 14 12 A2 2 0 1 1 18 12 M11 18 A2 2 0 1 1 7 18 A2 2 0 1 1 11 18",
            arrow: "M9 6 L15 12 L9 18",
            right: "M4 12 H20 M14 6 L20 12 L14 18",
            plus: "M12 4 V20 M4 12 H20",
            minus: "M4 12 H20",
            trackpad: "M5 4 H19 Q22 4 22 7 V17 Q22 20 19 20 H5 Q2 20 2 17 V7 Q2 4 5 4 Z M2 15 H22 M12 15 V20",
            check: "M4 12 L10 18 L20 6",
            power: "M12 3 V11 M6 6 A9 9 0 1 0 18 6",
            pause: "M8 5 V19 M16 5 V19",
            play: "M6 4 L20 12 L6 20 Z",
            lock: "M7 10 V7 A5 5 0 0 1 17 7 V10 M5 10 H19 V21 H5 Z M12 14 V17",
            mouse: "M5 10 A7 7 0 0 1 19 10 V14 A7 7 0 0 1 5 14 Z M12 6 V10",
            drag: "M3 12 H21 M12 3 V21 M6 9 L3 12 L6 15 M18 9 L21 12 L18 15 M9 6 L12 3 L15 6 M9 18 L12 21 L15 18",
            close: "M5 5 L19 19 M5 19 L19 5",
            undo: "M3 11 A9 9 0 1 1 5 18 M3 4 V11 H10"
        })
    Shape {
        width: 24
        height: 24
        scale: g.size / 24
        transformOrigin: Item.TopLeft
        ShapePath {
            strokeColor: g.tint
            strokeWidth: 2
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg {
                path: g.paths[g.name] || ""
            }
        }
    }
}
