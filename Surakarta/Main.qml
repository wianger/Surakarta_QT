pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The window: the board on the left; on the right the game's state, its controls, the replay
// and the messages. Before a game, a start panel to set up a local or an online one.
ApplicationWindow {
    id: window
    width: 1100
    height: 760
    minimumWidth: 760
    minimumHeight: 520
    visible: true
    title: "Surakarta"
    property bool resultPending: false
    // The settlement waiting for the last move's animation, now: before a new game or a replay
    // takes the board, so that it is not lost with the animation.
    function settle() {
        if (resultPending) {
            resultPending = false
            resultDialog.open()
        }
    }

    GameController {
        id: controller
        objectName: "game"
        // The settlement waits for the last move's animation to arrive.
        onGameOver: (text) => {
            resultText.text = text
            if (board.animating)
                window.resultPending = true
            else
                resultDialog.open()
        }
        onNotice: (text) => { noticeText.text = text; noticeDialog.open() }
        onCleared: window.resultPending = false  // that game is gone
    }

    RowLayout {
        id: row
        anchors.fill: parent
        anchors.margins: 12
        spacing: 12

        Board {
            id: board
            onSettled: {
                if (window.resultPending) {
                    window.resultPending = false
                    resultDialog.open()
                }
            }
            objectName: "board"
            game: controller
            opacity: controller.mode === GameController.Idle ? 0 : 1  // no game yet: the start panel instead
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumWidth: 400
        }

        ColumnLayout {
            Layout.preferredWidth: 320
            Layout.maximumWidth: 320
            Layout.fillHeight: true
            spacing: 8

            Label {
                objectName: "status"
                text: controller.status
                font.pixelSize: 20
                font.bold: true
            }
            Label {
                text: controller.playing ? "Time left: " + controller.timeLeft + " s" : ""
                font.pixelSize: 16
            }
            Label {
                text: controller.thinking ? "The AI is thinking..." : ""
                color: "#666666"
            }
            RowLayout {
                visible: controller.mode === GameController.Local || controller.mode === GameController.Online
                Button {
                    objectName: "ai"
                    text: controller.aiOn ? "Stop AI" : "AI play"
                    enabled: controller.playing
                    onClicked: controller.setAi(!controller.aiOn)
                }
                Button {
                    objectName: "resign"
                    text: "Resign"
                    enabled: controller.playing
                    onClicked: controller.resign()
                }
                Button {
                    objectName: "again"
                    text: "Play again"
                    enabled: !controller.playing && controller.result !== ""
                    onClicked: {
                        window.settle()
                        controller.playAgain()
                    }
                }
            }
            RowLayout {
                Button {
                    objectName: "replay"
                    text: "Replay"
                    enabled: !controller.playing && controller.mode !== GameController.Replay
                    onClicked: {
                        window.settle()
                        controller.startReplay()
                    }
                }
                Button {
                    objectName: "leave"
                    text: "New game"
                    visible: controller.mode !== GameController.Idle
                    onClicked: controller.leave()
                }
            }
            RowLayout {
                visible: controller.mode === GameController.Replay
                Button {
                    objectName: "back"
                    text: "Back"
                    enabled: controller.replayStep > 0
                    onClicked: controller.replayGo(controller.replayStep - 1)
                }
                Button {
                    objectName: "next"
                    text: "Next"
                    enabled: controller.replayStep < controller.replayLength
                    onClicked: controller.replayGo(controller.replayStep + 1)
                }
            }
            Slider {  // drag to any move of the replay
                objectName: "replaySlider"
                visible: controller.mode === GameController.Replay
                Layout.fillWidth: true
                from: 0
                to: controller.replayLength
                stepSize: 1
                snapMode: Slider.SnapAlways
                value: controller.replayStep
                onMoved: controller.replayGo(Math.round(value))
            }
            Label {
                text: "Messages"
                font.bold: true
            }
            Frame {
                Layout.fillWidth: true
                Layout.fillHeight: true
                ListView {
                    id: messages
                    objectName: "messages"
                    anchors.fill: parent
                    clip: true
                    model: controller.messages
                    delegate: Label {
                        required property string display
                        text: display
                        width: messages.width
                        wrapMode: Text.WrapAnywhere
                        font.family: "monospace"
                        font.pixelSize: 12
                    }
                    // New messages scroll into view only while the end is in view: scrolled back
                    // to read, the view stays where it is.
                    property bool follow: true
                    property bool placing: false
                    onContentYChanged: if (!placing) follow = contentY + height >= originY + contentHeight - 2
                    onHeightChanged: if (follow) toEnd()  // a smaller window keeps the last line in view
                    function toEnd() {
                        placing = true
                        positionViewAtEnd()
                        placing = false
                    }
                    Connections {
                        target: controller.messages
                        function onRowsInserted() {
                            if (messages.follow)
                                messages.toEnd()
                        }
                    }
                }
            }
        }
    }

    StartPanel {  // over the board's place, clear of the messages
        objectName: "start"
        x: Math.max(row.x, row.x + board.x + (board.width - width) / 2)
        y: Math.max(0, row.y + board.y + (board.height - height) / 2)
        visible: controller.mode === GameController.Idle
        game: controller
    }

    Dialog {
        id: resultDialog
        objectName: "result"
        title: "Game over"
        anchors.centerIn: parent
        width: 360
        modal: true
        standardButtons: Dialog.Ok
        Label {
            id: resultText
            width: resultDialog.availableWidth
            wrapMode: Text.Wrap
        }
    }
    Dialog {
        id: noticeDialog
        objectName: "notice"
        title: "Surakarta"
        anchors.centerIn: parent
        width: 360
        modal: true
        standardButtons: Dialog.Ok
        Label {
            id: noticeText
            objectName: "noticeText"
            width: noticeDialog.availableWidth
            wrapMode: Text.Wrap
        }
    }

    // In a replay the arrow keys step through it, as Back and Next.
    Shortcut {
        sequence: "Left"
        enabled: controller.mode === GameController.Replay && controller.replayStep > 0
        onActivated: controller.replayGo(controller.replayStep - 1)
    }
    Shortcut {
        sequence: "Right"
        enabled: controller.mode === GameController.Replay && controller.replayStep < controller.replayLength
        onActivated: controller.replayGo(controller.replayStep + 1)
    }
}
