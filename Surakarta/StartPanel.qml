import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Setting up a game: local (board size, seconds per move, no-capture limit, and another player or
// the AI as the opponent) or online (the server and how we present ourselves). Online games use the
// protocol's 6 x 6, 3 s and 40 moves.
Pane {
    id: panel
    required property GameController game
    padding: 20
    background: Rectangle {
        color: panel.palette.window
        border.color: panel.palette.mid
        radius: 6
    }

    ColumnLayout {
        spacing: 10
        TabBar {
            id: tabs
            objectName: "tabs"
            onCurrentIndexChanged: problem.text = ""  // that tab's problem, not this one's
            Layout.fillWidth: true
            TabButton { text: "Local game" }
            TabButton { text: "Online game" }
        }
        StackLayout {
            currentIndex: tabs.currentIndex
            GridLayout {
                columns: 2
                Label { text: "Board size" }
                SpinBox { id: size; objectName: "size"; from: 6; to: 26; stepSize: 2; value: 6 }
                Label { text: "Seconds per move" }
                SpinBox { id: seconds; objectName: "seconds"; from: 1; to: 600; value: 3 }
                Label { text: "No-capture limit" }
                SpinBox { id: rounds; objectName: "rounds"; from: 1; to: 1000; value: 40 }
                Label { text: "Opponent" }
                ComboBox {
                    id: opponent
                    objectName: "opponent"
                    textRole: "text"
                    valueRole: "side"
                    model: [{ text: "Another player", side: "" }, { text: "AI, playing White", side: "WHITE" }, { text: "AI, playing Black", side: "BLACK" }]
                }
            }
            GridLayout {
                columns: 2
                Label { text: "Server" }
                TextField { id: host; objectName: "host"; text: "127.0.0.1" }
                Label { text: "Port" }
                TextField { id: port; objectName: "port"; text: "10086"; inputMethodHints: Qt.ImhDigitsOnly }
                Label { text: "User name" }
                TextField { id: name; objectName: "name"; text: "Team_7" }
                Label { text: "Colour" }
                ComboBox {
                    id: color
                    objectName: "color"
                    textRole: "text"
                    valueRole: "color"
                    model: [{ text: "Server decides", color: "" }, { text: "BLACK", color: "BLACK" }, { text: "WHITE", color: "WHITE" }]
                }
                Label { text: "Room" }
                TextField { id: room; objectName: "room"; text: "1" }
            }
        }
        Label {
            id: problem
            objectName: "problem"
            color: "#c0392b"
            visible: text !== ""
            wrapMode: Text.Wrap  // within the panel's width, however long
            Layout.fillWidth: true
            Layout.preferredWidth: 1
        }
        Button {
            objectName: "startButton"
            text: tabs.currentIndex === 0 ? "Start" : "Connect"
            Layout.alignment: Qt.AlignRight
            onClicked: problem.text = tabs.currentIndex === 0
                       ? panel.game.startLocal(size.value, seconds.value, rounds.value, opponent.currentValue)
                       : panel.game.startOnline(host.text, parseInt(port.text) || 0, name.text, color.currentValue, room.text)
        }
    }
}
