import QtQuick 2.2
import Sailfish.Silica 1.0

// A file of any kind (made by Claude, artifact, upload, file link, file
// written in a Code session) as a button: tap saves it to
// ~/Downloads/Claude in the app (no browser) and opens it; tap again opens
// the saved file. Long press: copy where it comes from.
ListItem {
    id: button
    property string name: ""
    property string source: ""         // see Downloads::fetch
    property string content: ""        // text of an "inline:" file
    property string state_: ""         // "", "loading", "done", "error"
    property string localFile: ""
    property string error: ""

    width: ListView.view ? ListView.view.width : parent.width
    contentHeight: card.height + Theme.paddingSmall
    onClicked: {
        if (state_ === "done") Qt.openUrlExternally("file://" + localFile)
        else if (state_ !== "loading") downloads.fetch(source, name, content, chats.conversationId)
    }
    Connections {
        target: downloads
        onChanged: {
            if (source !== button.source) return
            if (running) { button.state_ = "loading"; return }
            if (error !== "") { button.state_ = "error"; button.error = error; return }
            button.state_ = "done"
            button.localFile = localFile
            Qt.openUrlExternally("file://" + localFile)
        }
    }
    menu: Component {
        ContextMenu {
            MenuItem {
                text: qsTr("Copy")
                onClicked: Clipboard.text = button.source.substring(button.source.indexOf(":") + 1)
            }
        }
    }

    Rectangle {
        id: card
        x: 2 * Theme.horizontalPageMargin
        y: Theme.paddingSmall / 2
        width: button.width - 3 * Theme.horizontalPageMargin
        height: Math.max(icon.height, texts.height) + 2 * Theme.paddingMedium
        radius: Theme.paddingSmall
        color: Theme.rgba(Theme.highlightBackgroundColor, button.highlighted ? 0.4 : 0.15)
        border.width: 1
        border.color: Theme.rgba(Theme.highlightColor, 0.5)

        Image {
            id: icon
            x: Theme.paddingMedium
            anchors.verticalCenter: parent.verticalCenter
            source: (button.state_ === "done" ? "image://theme/icon-m-file-document"
                                              : "image://theme/icon-m-cloud-download") + "?" + Theme.highlightColor
            visible: button.state_ !== "loading"
        }
        BusyIndicator {
            anchors.centerIn: icon
            size: BusyIndicatorSize.Small
            running: button.state_ === "loading"
        }
        Column {
            id: texts
            anchors {
                left: icon.right; leftMargin: Theme.paddingMedium
                right: parent.right; rightMargin: Theme.paddingMedium
                verticalCenter: parent.verticalCenter
            }
            Label {
                width: parent.width
                text: button.name
                font.pixelSize: Math.round(Theme.fontSizeSmall * settings.textScale)
                color: Theme.highlightColor
                truncationMode: TruncationMode.Fade
            }
            Label {
                width: parent.width
                text: button.state_ === "loading" ? qsTr("downloading...")
                      : button.state_ === "done" ? qsTr("saved, tap to open")
                      : button.state_ === "error" ? button.error
                      : qsTr("Download")
                font.pixelSize: Math.round(Theme.fontSizeExtraSmall * settings.textScale)
                color: Theme.secondaryHighlightColor
                wrapMode: Text.Wrap
            }
        }
    }
}
