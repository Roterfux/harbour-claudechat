import QtQuick 2.2
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0
import "../components"

// One Claude Code session: messages (tool calls on request), refreshed
// every few seconds while open; send a message into the session.
Page {
    id: page
    allowedOrientations: Orientation.All

    property int generation: -1
    Component.onCompleted: generation = code.generation
    Component.onDestruction: code.release(generation)
    onStatusChanged: if (status === PageStatus.Active) list.toEnd()

    LoadingOverlay {
        active: !list.ready
        text: code.loadedEvents > 0 ? qsTr("Loading session... %1 events").arg(code.loadedEvents)
                                    : qsTr("Loading session...")
        z: 5
    }
    LoadingBar {
        anchors.top: parent.top
        running: account.busy && list.revealed
        z: 10
    }

    ChatList {
        id: list
        anchors { top: parent.top; left: parent.left; right: parent.right; bottom: composer.top }
        model: code.messages
        ready: !code.loading

        header: PageHeader {
            title: code.title !== "" ? code.title : qsTr("Code session")
            description: code.status === "running" ? qsTr("working...")
                       : code.status === "requires_action" ? qsTr("needs your input")
                       : code.status === "failed" ? qsTr("failed")
                       : ""
        }

        PullDownMenu {
            busy: account.busy
            MenuItem {
                text: qsTr("Attach text file")
                onClicked: pageStack.push(filePicker)
            }
            MenuItem {
                text: settings.showTools ? qsTr("Hide tool calls") : qsTr("Show tool calls")
                onClicked: settings.showTools = !settings.showTools
            }
            MenuItem {
                text: qsTr("Open in browser")
                onClicked: Qt.openUrlExternally("https://claude.ai/code/" + code.sessionId)
            }
            MenuItem {
                text: qsTr("Reload")
                onClicked: code.reload()
            }
        }

        delegate: Loader {
            width: list.width
            property string itemText: model.text
            property bool itemFromUser: model.fromUser
            sourceComponent: model.kind === "tool" ? toolComponent : messageComponent
        }

        footer: Column {
            width: list.width
            WorkingIndicator {
                running: code.working
                text: qsTr("Claude is working...")
            }
            Label {
                visible: code.error !== ""
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.Wrap
                color: Theme.highlightColor
                font.pixelSize: Theme.fontSizeSmall
                text: code.error
            }
            Item { width: 1; height: Theme.paddingLarge }
        }

        ViewPlaceholder {
            enabled: list.count === 0 && !code.loading
            text: qsTr("No messages")
        }
    }

    Component {
        id: messageComponent
        MessageBubble {
            fromUser: itemFromUser
            text: itemText
        }
    }
    Component {
        id: toolComponent
        ToolLine {
            text: itemText
        }
    }

    // Code sessions take text only: a text file goes into the message as a
    // code block.
    Component {
        id: filePicker
        ContentPickerPage {
            title: qsTr("Attach text file")
            onSelectedContentPropertiesChanged: {
                var block = code.fileAsCodeBlock(selectedContentProperties.filePath)
                if (block !== "")
                    composer.text = (composer.text.trim() === "" ? "" : composer.text.trim() + "\n\n") + block
            }
        }
    }

    Composer {
        id: composer
        anchors.bottom: parent.bottom
        placeholder: qsTr("Message the session")
        working: false
        enabledInput: code.sessionId !== ""
        onSend: { code.send(text); list.toEnd() }
        onAttach: pageStack.push(filePicker)
    }
}
