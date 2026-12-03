import QtQuick 2.2
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0
import "../components"

// One claude.ai chat: messages, Claude's answer streaming in, input bar.
Page {
    id: page
    allowedOrientations: Orientation.All
    property string notice: ""     // result of "Save chat data"

    Connections {
        target: chats
        onSendingChanged: list.toEnd()
        onConversationChanged: { page.notice = ""; list.toEnd() }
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
                text: qsTr("Save chat data")
                visible: chats.conversationId !== ""
                onClicked: page.notice = chats.saveChatData()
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
            // The answer while it streams in, shown like a finished one:
            // text, thinking (collapsed), tool calls, results, file buttons.
            Repeater {
                model: chats.streamRows
                delegate: MessageRow {
                    width: list.width
                    kind: model.kind
                    text: model.text
                    title: model.title
                    detail: model.detail
                    links: model.links
                }
            }
            WorkingIndicator {
                running: chats.sending
                text: chats.streamStatus !== "" ? chats.streamStatus
                                                : (chats.streamText === "" ? qsTr("Claude is thinking...")
                                                                           : qsTr("Claude is writing..."))
            }
            Label {
                visible: page.notice !== ""
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.WrapAnywhere
                color: Theme.secondaryHighlightColor
                font.pixelSize: Theme.fontSizeExtraSmall
                text: page.notice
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
