import QtQuick 2.2
import Sailfish.Silica 1.0

// Message list of a chat or Code session. Sticks to the end (newest
// message): every new message, streamed text or late layout keeps it there.
// Scrolling up lets go; scrolling back to the end sticks again.
// "ready": content complete; until then the list is hidden (no visible
// jumping while rich text lays out), then shown at the end with a fade.
SilicaListView {
    id: view
    property bool ready: true
    property bool stick: true
    property bool revealed: false

    function toEnd() {
        stick = true
        jump.restart()
        settle.restart()
    }

    clip: true
    opacity: revealed ? 1 : 0
    Behavior on opacity { FadeAnimation {} }

    onReadyChanged: {
        if (ready) {
            reveal.restart()
        } else {
            reveal.stop()
            revealed = false
        }
    }
    Component.onCompleted: if (ready) reveal.restart()

    onMovementStarted: stick = false
    onMovementEnded: stick = atYEnd
    onContentHeightChanged: if (stick) jump.restart()
    onCountChanged: if (stick) jump.restart()
    onHeightChanged: if (stick) jump.restart()   // keyboard opened/closed

    Timer {
        id: jump
        interval: 30
        onTriggered: view.positionViewAtEnd()
    }
    // Rich text sometimes grows a little later: once more after it settled.
    Timer {
        id: settle
        interval: 800
        onTriggered: if (view.stick) view.positionViewAtEnd()
    }
    Timer {
        id: reveal
        interval: 150   // let rich text lay out first
        onTriggered: {
            view.positionViewAtEnd()
            view.revealed = true
            view.toEnd()
        }
    }

    Connections {
        target: Qt.application
        onStateChanged: if (Qt.application.state === Qt.ApplicationActive) view.toEnd()
    }

    VerticalScrollDecorator {}
}
