import QtQuick 2.2
import Sailfish.Silica 1.0

// Delegate of a message list: bubble for your and Claude's text, small
// detail row for everything else (tools, results, thinking, notes).
Loader {
    id: entry
    property string kind: ""
    property string text: ""
    property string title: ""
    property string detail: ""
    property var links: []

    width: ListView.view ? ListView.view.width : (parent ? parent.width : 0)
    sourceComponent: kind === "user" || kind === "assistant" ? bubbleComponent
                     : kind === "file" ? fileComponent : detailComponent

    Component {
        id: bubbleComponent
        MessageBubble {
            fromUser: entry.kind === "user"
            text: entry.text
            links: entry.links
        }
    }
    Component {
        id: fileComponent
        FileButton {
            name: entry.title
            source: entry.detail
            content: entry.text
        }
    }
    Component {
        id: detailComponent
        DetailRow {
            kind: entry.kind
            title: entry.title
            detail: entry.detail
            links: entry.links
        }
    }
}
