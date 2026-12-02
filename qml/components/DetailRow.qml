import QtQuick 2.2
import Sailfish.Silica 1.0
import "../js/markdown.js" as Markdown

// Small row for what is not a chat bubble: tool call, tool result, thinking,
// technical text. One line; tap opens the full text and all links (tap a
// link to open it). Long press: copy.
// File of any kind ("file": made by Claude, artifact, upload, file link,
// file written in a Code session): tap saves it to ~/Downloads/Claude and
// opens it; tap again after that opens the saved file.
// Thinking is always collapsed: "Thought process · 812 words ▾", tap shows
// the full text in italics.
ListItem {
    id: row
    property string kind: ""
    property string content: ""        // file: text of an "inline:" file
    property string title: ""
    property string detail: ""
    property var links: []
    property bool expanded: false
    property bool thinking: kind === "thinking"
    property bool isFile: kind === "file"
    property string fileState: ""      // "", "loading", "done", "error"
    property string localFile: ""
    property string fileError: ""
    function words(t) { var m = t.match(/\S+/g); return m ? m.length : 0 }

    width: ListView.view ? ListView.view.width : parent.width
    contentHeight: col.height + Theme.paddingSmall
    onClicked: {
        if (!isFile) {
            expanded = !expanded
        } else if (fileState === "done") {
            Qt.openUrlExternally("file://" + localFile)
        } else if (fileState !== "loading") {
            downloads.fetch(detail, title, content, chats.conversationId)
        }
    }
    Connections {
        target: row.isFile ? downloads : null
        onChanged: {
            if (source !== row.detail) return
            if (running) { row.fileState = "loading"; return }
            if (error !== "") { row.fileState = "error"; row.fileError = error; return }
            row.fileState = "done"
            row.localFile = localFile
            Qt.openUrlExternally("file://" + localFile)
        }
    }

    function glyph() {
        if (kind === "tool") return "⚙"
        if (kind === "result") return "↳"
        if (kind === "thinking") return "…"
        if (kind === "file") return "↓"
        return "ℹ"
    }
    function linkHtml(l) {
        var t = Markdown.escapeHtml(l.title || l.url)
        var u = Markdown.escapeHtml(l.url)
        return "<a href=\"" + u + "\">" + t + "</a>" + (l.title && l.title !== l.url ? "<br><small>" + u + "</small>" : "")
    }

    menu: Component {
        ContextMenu {
            MenuItem {
                text: qsTr("Copy")
                onClicked: Clipboard.text = row.detail !== "" ? row.detail : row.title
            }
        }
    }

    Column {
        id: col
        x: 2 * Theme.horizontalPageMargin
        y: Theme.paddingSmall / 2
        width: row.width - 3 * Theme.horizontalPageMargin
        spacing: Theme.paddingSmall

        Label {
            width: parent.width
            text: row.isFile ? row.glyph() + " " + row.title + "  · "
                               + (row.fileState === "loading" ? qsTr("downloading...")
                                  : row.fileState === "done" ? qsTr("saved, tap to open")
                                  : row.fileState === "error" ? row.fileError
                                  : qsTr("tap to download"))
                             : row.glyph() + " " + row.title
                  + (row.thinking ? "  \u00b7 " + qsTr("%1 words").arg(row.words(row.detail)) : "")
                  + (row.links.length > 0 ? "  · " + qsTr("%1 link(s)").arg(row.links.length) : "")
                  + ((row.detail !== "" || row.links.length > 0) ? (row.expanded ? "  ▴" : "  ▾") : "")
            font.family: row.kind === "tool" ? "monospace" : Theme.fontFamily
            font.italic: row.thinking
            font.pixelSize: Math.round(Theme.fontSizeExtraSmall * settings.textScale)
            color: row.isFile ? (row.fileState === "error" ? Theme.secondaryHighlightColor : Theme.highlightColor)
                              : (row.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor)
            truncationMode: TruncationMode.Fade
            maximumLineCount: row.expanded ? 3 : 1
            wrapMode: row.expanded ? Text.Wrap : Text.NoWrap
        }
        Label {
            visible: row.expanded && row.detail !== ""
            width: parent.width
            text: row.detail
            textFormat: Text.PlainText
            wrapMode: row.thinking ? Text.Wrap : Text.WrapAnywhere
            font.family: row.thinking ? Theme.fontFamily : "monospace"
            font.italic: row.thinking
            font.pixelSize: Math.round((row.thinking ? Theme.fontSizeExtraSmall : Theme.fontSizeTiny) * settings.textScale)
            color: Theme.secondaryColor
        }
        Repeater {
            model: row.expanded ? row.links : []
            Label {
                width: col.width
                text: row.linkHtml(modelData)
                textFormat: Text.RichText
                wrapMode: Text.WrapAnywhere
                font.pixelSize: Math.round(Theme.fontSizeExtraSmall * settings.textScale)
                color: Theme.highlightColor
                linkColor: Theme.highlightColor
                onLinkActivated: Qt.openUrlExternally(link)
            }
        }
    }
}
