import QtQuick 2.2
import Sailfish.Silica 1.0
import "../js/markdown.js" as Markdown

// Small row for what is not a chat bubble: tool call, tool result, thinking,
// technical text. One line; tap opens the full text and all links (tap a
// link to open it). Long press: copy.
// Thinking looks like in the Claude app: "Thought process" with a two-line
// preview, the full text in italics when opened.
ListItem {
    id: row
    property string kind: ""
    property string title: ""
    property string detail: ""
    property var links: []
    property bool expanded: false
    property bool thinking: kind === "thinking"

    width: ListView.view ? ListView.view.width : parent.width
    contentHeight: col.height + Theme.paddingSmall
    onClicked: expanded = !expanded

    function glyph() {
        if (kind === "tool") return "⚙"
        if (kind === "result") return "↳"
        if (kind === "thinking") return "…"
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
            text: row.glyph() + " " + row.title
                  + (row.links.length > 0 ? "  · " + qsTr("%1 link(s)").arg(row.links.length) : "")
                  + ((row.detail !== "" || row.links.length > 0) ? (row.expanded ? "  ▴" : "  ▾") : "")
            font.family: row.kind === "tool" ? "monospace" : Theme.fontFamily
            font.italic: row.thinking
            font.pixelSize: Math.round(Theme.fontSizeExtraSmall * settings.textScale)
            color: row.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
            truncationMode: TruncationMode.Fade
            maximumLineCount: row.expanded ? 3 : 1
            wrapMode: row.expanded ? Text.Wrap : Text.NoWrap
        }
        // Thinking, closed: the first two lines as a preview.
        Label {
            visible: row.thinking && !row.expanded && row.detail !== ""
            width: parent.width
            text: row.detail
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
            font.italic: true
            font.pixelSize: Math.round(Theme.fontSizeExtraSmall * settings.textScale)
            color: Theme.secondaryColor
            opacity: 0.8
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
