import QtQuick 2.2
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0
import "../components"

// One claude.ai chat: messages, Claude's answer streaming in, input bar.
Page {
    id: page
    allowedOrientations: Orientation.All

    // Streamed text and thinking are redrawn at most ~6 times a second.
    property string shownStream: ""
    property string shownThinking: ""
    Timer {
        id: streamTimer
        interval: 150
        onTriggered: {
            page.shownStream = chats.streamText
            // Live thinking: the newest part, like the Claude app.
            var t = chats.streamThinking
            page.shownThinking = t.length > 200 ? "\u2026" + t.substring(t.length - 200) : t
        }
    }
    Connections {
        target: chats
        onStreamChanged: {
            if (chats.streamText === "" && chats.streamThinking === "") {
                streamTimer.stop(); page.shownStream = ""; page.shownThinking = ""
            } else if (!streamTimer.running) {
                streamTimer.start()
            }
        }
        onSendingChanged: list.toEnd()
        onConversationChanged: list.toEnd()
    }
    onStatusChanged: if (status === PageStatus.Active) list.toEnd()

    LoadingOverlay {
        active: !list.ready
        progress: chats.progress
        text: qsTr("Loading chat...")
        z: 5
    }
    LoadingBar {
        anchors.top: parent.top
        running: account.busy && !chats.sending && list.revealed
        z: 10
    }

    ChatList {
        id: list
        anchors { top: parent.top; left: parent.left; right: parent.right; bottom: composer.top }
        model: chats.messages
        ready: !chats.loading

        header: PageHeader {
            title: chats.title !== "" ? chats.title
                                      : (chats.conversationId !== "" ? qsTr("Chat") : qsTr("New chat"))
        }

        PullDownMenu {
            busy: account.busy || chats.sending
            MenuItem {
                text: qsTr("Attach file")
                enabled: account.loggedIn && !chats.sending
                onClicked: pageStack.push(filePicker)
            }
            MenuItem {
                text: qsTr("Open in browser")
                visible: chats.conversationId !== ""
                onClicked: Qt.openUrlExternally("https://claude.ai/chat/" + chats.conversationId)
            }
            MenuItem {
                text: qsTr("Reload")
                enabled: chats.conversationId !== "" && !chats.sending
                onClicked: chats.reload()
            }
            MenuItem {
                text: qsTr("New chat")
                onClicked: chats.newChat()
            }
        }

        delegate: MessageRow {
            kind: model.kind
            text: model.text
            title: model.title
            detail: model.detail
            links: model.links
        }

        footer: Column {
            width: list.width
            // Claude's thinking while it streams in, collapsed (tap: the newest
            // part). Done: "Thought process" row.
            BackgroundItem {
                id: liveThinking
                property bool open: false
                visible: chats.sending && page.shownThinking !== ""
                width: parent.width
                height: visible ? thinkCol.height + Theme.paddingSmall : 0
                onClicked: open = !open
                Connections {
                    target: chats
                    onSendingChanged: liveThinking.open = false
                }
                Column {
                    id: thinkCol
                    x: 2 * Theme.horizontalPageMargin
                    width: parent.width - 3 * Theme.horizontalPageMargin
                    Label {
                        width: parent.width
                        text: "\u2026 " + qsTr("Thought process") + (liveThinking.open ? "  \u25b4" : "  \u25be")
                        font.italic: true
                        font.pixelSize: Math.round(Theme.fontSizeExtraSmall * settings.textScale)
                        color: Theme.secondaryHighlightColor
                    }
                    Label {
                        visible: liveThinking.open
                        width: parent.width
                        text: page.shownThinking
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        font.italic: true
                        font.pixelSize: Math.round(Theme.fontSizeExtraSmall * settings.textScale)
                        color: Theme.secondaryColor
                    }
                }
            }
            MessageBubble {
                visible: chats.sending && page.shownStream !== ""
                fromUser: false
                text: page.shownStream
            }
            WorkingIndicator {
                running: chats.sending
                text: chats.streamStatus !== "" ? chats.streamStatus
                                                : (chats.streamText === "" ? qsTr("Claude is thinking...")
                                                                           : qsTr("Claude is writing..."))
            }
            Label {
                visible: chats.error !== ""
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.Wrap
                color: Theme.highlightColor
                font.pixelSize: Theme.fontSizeSmall
                text: chats.error
            }
            Item { width: 1; height: Theme.paddingLarge }
        }

        ViewPlaceholder {
            enabled: list.count === 0 && !chats.sending && !chats.loading
            text: qsTr("Ask Claude anything")
            hintText: qsTr("Attach text files, images or PDFs with +")
        }
    }

    Component {
        id: filePicker
        ContentPickerPage {
            title: qsTr("Attach file")
            onSelectedContentPropertiesChanged: chats.addAttachment(selectedContentProperties.filePath)
        }
    }

    Composer {
        id: composer
        anchors.bottom: parent.bottom
        placeholder: qsTr("Message Claude")
        working: chats.sending
        canSend: chats.attachmentsReady
        enabledInput: account.loggedIn
        attachments: chats.attachments
        onSend: { chats.send(text); list.toEnd() }
        onStop: chats.stop()
        onAttach: pageStack.push(filePicker)
        onRemoveAttachment: chats.removeAttachment(index)
    }
}
