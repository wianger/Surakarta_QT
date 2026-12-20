pragma ComponentBehavior: Bound

import QtQuick

// The board: grid, loops with their corner arcs, coordinates, pieces, the selection with its
// targets and the move animation. It scales with its size; squares are numbered y * n + x as in
// GameController.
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
    readonly property color paper: "#efe6d2"           // the board's own colours, whatever the theme
    readonly property int labelStep: Math.ceil(13 / unit)  // every label while they fit, else fewer
    // Read once for all squares when the game changes, not once per square.
    readonly property var cells: game.cells
    readonly property var targets: game.targets

    // The move being animated: a piece of colour `movingPiece` travels along `route` (square units)
    // to square `movingTo`, while `capturedColor` (or -1) stays on that square until it arrives.
    property var route: []
    property int movingTo: -1
    property int movingPiece: -1
    property int capturedColor: -1
    property real progress: 1
    // Moves played during the animation, in order, each shown once the one before has arrived;
    // until then the board shows their squares as before them (`waiting`: square -> colour or -1).
    property var queue: []
    property var waiting: ({})
    readonly property bool animating: travel.running
    /// The move being animated has arrived.
    signal settled()

    // Screen position of square coordinates; turned half a turn when our side is Black, so that
    // our pieces are at the bottom. The lines and arcs look the same either way.
    function px(x) { return ox + (game.flipped ? n - 1 - x : x) * unit }
    function py(y) { return oy + (game.flipped ? n - 1 - y : y) * unit }
    function rx(x) { return ox + x * unit }
    function ry(y) { return oy + y * unit }
    function pointAt(t) {
        if (route.length === 0)
            return Qt.point(0, 0)
        const f = t * (route.length - 1), i = Math.min(Math.floor(f), route.length - 2), r = f - i
        const a = route[i], b = route[i + 1]
        return Qt.point(px(a.x + (b.x - a.x) * r), py(a.y + (b.y - a.y) * r))
    }

    function show(m) {
        route = m.route
        movingTo = m.to
        movingPiece = m.piece
        capturedColor = m.captured
        travel.duration = m.duration
        progress = 0
        travel.start()
    }
    function wait(list) {
        queue = list
        const w = {}
        for (let k = list.length - 1; k >= 0; k--) {  // the earliest move's squares last: as before it
            w[list[k].to] = list[k].captured
            w[list[k].from] = list[k].piece
        }
        waiting = w
    }

    Connections {
        target: board.game
        function onMoved(to, route, captured, duration, piece) {
            const m = { to: to, route: route, captured: captured, duration: duration, piece: piece,
                        from: Math.round(route[0].y) * board.n + Math.round(route[0].x) }
            if (travel.running)
                board.wait(board.queue.concat([m]))
            else
                board.show(m)
        }
        function onCleared() {
            travel.stop()
            board.wait([])
            board.movingTo = -1
            board.progress = 1
        }
    }
    NumberAnimation {
        id: travel
        target: board
        property: "progress"
        to: 1
        easing.type: Easing.Linear  // an even speed: the route's points are evenly spaced
        onFinished: {
            if (board.queue.length > 0) {
                const next = board.queue[0]
                board.wait(board.queue.slice(1))
                board.show(next)
                return
            }
            board.movingTo = -1
            board.settled()
        }
    }

    Rectangle {  // the board itself, under its arcs
        x: (board.width - board.side) / 2 - 4
        y: (board.height - board.side) / 2 - 4
        width: board.side + 8
        height: board.side + 8
        radius: 8
        color: board.paper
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
                ctx.moveTo(board.rx(k), board.ry(0)); ctx.lineTo(board.rx(k), board.ry(board.n - 1))
                ctx.moveTo(board.rx(0), board.ry(k)); ctx.lineTo(board.rx(board.n - 1), board.ry(k))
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
                    ctx.arc(board.rx(c[0]), board.ry(c[1]), ring * board.unit, c[3] * Math.PI, c[2] * Math.PI, false)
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

    // Coordinates as in the protocol: letters for x, numbers for y from Black's side; legible on
    // every size, on a patch of the board's colour so that the arcs do not run through them.
    component Coordinate: Text {
        required property int index
        visible: index % board.labelStep === 0
        font.pixelSize: Math.max(9, board.unit * 0.22)
        color: "#555555"
        Rectangle {
            z: -1
            anchors.fill: parent
            anchors.margins: -1
            color: board.paper
        }
    }
    Repeater {
        model: board.n
        Coordinate {
            objectName: "column"
            text: String.fromCharCode(65 + index)
            x: board.px(index) - width / 2
            y: board.oy - board.radius * 1.4 - height
        }
    }
    Repeater {
        model: board.n
        Coordinate {
            objectName: "row"
            text: index + 1
            x: board.ox - board.radius * 1.4 - width
            y: board.py(index) - height / 2
        }
    }

    Repeater {
        id: squares
        model: board.n * board.n
        Item {
            id: square
            objectName: "square"
            required property int index
            readonly property int sx: index % board.n
            readonly property int sy: Math.floor(index / board.n)
            readonly property int color: board.cells.length > index ? board.cells[index] : 2
            readonly property bool moving: board.movingTo === index
            x: board.px(sx) - board.radius
            y: board.py(sy) - board.radius
            width: 2 * board.radius
            height: 2 * board.radius

            Rectangle {  // a piece, or what a moving piece is about to capture
                anchors.fill: parent
                radius: width / 2
                readonly property int shown: square.moving ? board.capturedColor
                                           : board.waiting[square.index] !== undefined ? board.waiting[square.index] : square.color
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
                enabled: board.queue.length === 0  // not while a move waits: the board shows an earlier position
                onClicked: board.game.clickSquare(square.sx, square.sy)
            }
        }
    }

    Rectangle {  // the moving piece
        visible: board.movingTo >= 0
        readonly property point at: board.pointAt(board.progress)
        x: at.x - board.radius
        y: at.y - board.radius
        width: 2 * board.radius
        height: width
        radius: width / 2
        color: board.movingPiece === 0 ? "#202020" : "#fafafa"
        border.color: "#505050"
        z: 1
    }
}
