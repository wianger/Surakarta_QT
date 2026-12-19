pragma ComponentBehavior: Bound

import QtQuick

// The board: grid, loops with their corner arcs, coordinates, pieces, highlights and the move
// animation. It scales with its size; squares are numbered y * n + x as in GameController.
Item {
    id: board
    required property GameController game
    readonly property int n: game.boardSize
    readonly property real side: Math.min(width, height)
    readonly property real gap: side * 0.25          // room for the arcs around the grid
    readonly property real unit: (side - 2 * gap) / (n - 1)
    readonly property real ox: (width - side) / 2 + gap
    readonly property real oy: (height - side) / 2 + gap
    readonly property real radius: unit * 0.38
    // Read once for all squares when the game changes, not once per square.
    readonly property var cells: game.cells
    readonly property var targets: game.targets
    readonly property var lastMove: game.lastMove

    // The move being animated: the piece travels along `route` (square units) to square `movingTo`,
    // while `capturedColor` (or -1) stays on that square until it arrives.
    property var route: []
    property int movingTo: -1
    property int capturedColor: -1
    property real progress: 1

    function px(x) { return ox + x * unit }
    function py(y) { return oy + y * unit }
    function pointAt(t) {
        if (route.length === 0)
            return Qt.point(0, 0)
        const f = t * (route.length - 1), i = Math.min(Math.floor(f), route.length - 2), r = f - i
        const a = route[i], b = route[i + 1]
        return Qt.point(px(a.x + (b.x - a.x) * r), py(a.y + (b.y - a.y) * r))
    }

    Connections {
        target: board.game
        function onMoved(to, route, captured) {
            travel.stop()
            board.route = route
            board.movingTo = to
            board.capturedColor = captured
            travel.duration = Math.max(250, Math.min(1500, route.length * 25))
            board.progress = 0
            travel.start()
        }
    }
    NumberAnimation {
        id: travel
        target: board
        property: "progress"
        to: 1
        easing.type: Easing.InOutQuad
        onFinished: board.movingTo = -1
    }

    Canvas {
        id: lines
        anchors.fill: parent
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            ctx.strokeStyle = "#3c3c3c"
            ctx.lineWidth = Math.max(1, board.unit / 40)
            ctx.beginPath()
            for (let k = 0; k < board.n; k++) {
                ctx.moveTo(board.px(k), board.py(0)); ctx.lineTo(board.px(k), board.py(board.n - 1))
                ctx.moveTo(board.px(0), board.py(k)); ctx.lineTo(board.px(board.n - 1), board.py(k))
            }
            ctx.stroke()
            // Each loop leaves the grid at a corner and comes back on the other side: a 3/4 circle
            // outside the board, about the corner (the inside quarter is the angle from s to e).
            const corners = [[0, 0, 0, 0.5], [board.n - 1, 0, 0.5, 1], [board.n - 1, board.n - 1, 1, 1.5], [0, board.n - 1, 1.5, 2]]
            ctx.lineWidth = Math.max(1.5, board.unit / 30)
            for (let ring = 1; ring < board.n / 2; ring++) {
                ctx.strokeStyle = ring % 2 ? "#3f6fb5" : "#c0504d"
                for (const c of corners) {
                    ctx.beginPath()
                    ctx.arc(board.px(c[0]), board.py(c[1]), ring * board.unit, c[3] * Math.PI, c[2] * Math.PI, false)
                    ctx.stroke()
                }
            }
        }
        Connections {
            target: board
            function onWidthChanged() { lines.requestPaint() }
            function onHeightChanged() { lines.requestPaint() }
            function onNChanged() { lines.requestPaint() }
        }
    }

    // Coordinates as in the protocol: letters for x, numbers for y from Black's side.
    Repeater {
        model: board.n
        Text {
            required property int index
            text: String.fromCharCode(65 + index)
            font.pixelSize: board.unit * 0.22
            color: "#666666"
            x: board.px(index) - width / 2
            y: board.py(0) - board.radius * 1.4 - height
        }
    }
    Repeater {
        model: board.n
        Text {
            required property int index
            text: index + 1
            font.pixelSize: board.unit * 0.22
            color: "#666666"
            x: board.px(0) - board.radius * 1.4 - width
            y: board.py(index) - height / 2
        }
    }

    Repeater {
        id: squares
        model: board.n * board.n
        Item {
            id: square
            required property int index
            readonly property int sx: index % board.n
            readonly property int sy: Math.floor(index / board.n)
            readonly property int color: board.cells.length > index ? board.cells[index] : 2
            readonly property bool moving: board.movingTo === index
            x: board.px(sx) - board.radius
            y: board.py(sy) - board.radius
            width: 2 * board.radius
            height: 2 * board.radius

            Rectangle {  // the last move's squares
                anchors.centerIn: parent
                width: parent.width * 1.3
                height: width
                radius: width / 2
                color: "transparent"
                border.color: "#e0a030"
                border.width: Math.max(2, board.unit / 25)
                visible: board.lastMove.indexOf(square.index) >= 0
            }
            Rectangle {  // a piece, or what a moving piece is about to capture
                anchors.fill: parent
                radius: width / 2
                readonly property int shown: square.moving ? board.capturedColor : square.color
                visible: shown === 0 || shown === 1
                color: shown === 0 ? "#202020" : "#fafafa"
                border.color: board.game.selected === square.index ? "#2a7de1" : "#505050"
                border.width: board.game.selected === square.index ? Math.max(3, board.unit / 12) : 1
            }
            Rectangle {  // where the selected piece can go
                anchors.centerIn: parent
                width: parent.width * 0.35
                height: width
                radius: width / 2
                color: "#2a7de1"
                opacity: 0.7
                visible: board.targets.indexOf(square.index) >= 0
            }
            MouseArea {
                anchors.fill: parent
                onClicked: board.game.clickSquare(square.sx, square.sy)
            }
        }
    }

    Rectangle {  // the moving piece
        visible: board.movingTo >= 0
        readonly property point at: board.pointAt(board.progress)
        readonly property int piece: board.movingTo >= 0 && board.cells.length > board.movingTo ? board.cells[board.movingTo] : 2
        x: at.x - board.radius
        y: at.y - board.radius
        width: 2 * board.radius
        height: width
        radius: width / 2
        color: piece === 0 ? "#202020" : "#fafafa"
        border.color: "#505050"
        z: 1
    }
}
