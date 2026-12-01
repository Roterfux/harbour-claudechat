import QtQuick 2.2
import Sailfish.Silica 1.0
import "../js/markdown.js" as Markdown

// One message. Yours: indented to the right, highlighted, plain text with
// clickable links. Claude's: Markdown. Cited pages under "Sources" (tap to
// open the list). Long press: copy (the original Markdown).
ListItem {
    id: item
    property bool fromUser: false
    property string text: ""
    property var links: []
    property bool showLinks: false

    width: ListView.view ? ListView.view.width : parent.width
    contentHeight: bubble.height + Theme.paddingMedium

    menu: Component {
        ContextMenu {
            MenuItem {
                text: qsTr("Copy")
                onClicked: Clipboard.text = item.text
            }
        }
    }

    Rectangle {
        id: bubble
        clip: true   // wide tables and code never draw over other messages
        x: item.fromUser ? 3 * Theme.horizontalPageMargin : Theme.horizontalPageMargin
        y: Theme.paddingMedium / 2
        width: item.width - 4 * Theme.horizontalPageMargin
        height: label.height + 2 * Theme.paddingMedium + (sources.visible ? sources.height + Theme.paddingSmall : 0)
        radius: Theme.paddingMedium
        color: item.fromUser ? Theme.rgba(Theme.highlightBackgroundColor, 0.2)
                             : Theme.rgba(Theme.primaryColor, 0.05)

        Label {
            id: label
            x: Theme.paddingMedium
            y: Theme.paddingMedium
            width: parent.width - 2 * Theme.paddingMedium
            textFormat: Text.RichText
            text: item.fromUser ? Markdown.plainToHtml(item.text) : Markdown.toHtml(item.text, {
                codeBg: Theme.rgba(Theme.primaryColor, 0.1).toString(),
                codeColor: Theme.primaryColor.toString(),
                linkColor: Theme.highlightColor.toString(),
                quoteColor: Theme.secondaryColor.toString(),
                ruleColor: Theme.secondaryColor.toString()
            })
            wrapMode: Text.Wrap
            font.pixelSize: Math.round(Theme.fontSizeMedium * settings.textScale)
            color: item.fromUser ? Theme.highlightColor : Theme.primaryColor
            linkColor: Theme.highlightColor
            onLinkActivated: Qt.openUrlExternally(link)
        }

        // Pages the answer cites: "Sources (n)", tap for the list.
        Column {
            id: sources
            visible: item.links.length > 0
            x: Theme.paddingMedium
            anchors.top: label.bottom
            anchors.topMargin: Theme.paddingSmall
            width: parent.width - 2 * Theme.paddingMedium
            Label {
                width: parent.width
                text: qsTr("Sources (%1)").arg(item.links.length) + (item.showLinks ? "  \u25b4" : "  \u25be")
                font.pixelSize: Math.round(Theme.fontSizeExtraSmall * settings.textScale)
                color: Theme.secondaryHighlightColor
                MouseArea {
                    anchors.fill: parent
                    onClicked: item.showLinks = !item.showLinks
                }
            }
            Repeater {
                model: item.showLinks ? item.links : []
                Label {
                    width: sources.width
                    text: "<a href=\"" + Markdown.escapeHtml(modelData.url) + "\">"
                          + Markdown.escapeHtml(modelData.title || modelData.url) + "</a>"
                    textFormat: Text.RichText
                    wrapMode: Text.WrapAnywhere
                    font.pixelSize: Math.round(Theme.fontSizeExtraSmall * settings.textScale)
                    linkColor: Theme.highlightColor
                    onLinkActivated: Qt.openUrlExternally(link)
                }
            }
        }
    }
}
