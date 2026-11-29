import QtQuick 2.2
import Sailfish.Silica 1.0

// Row of the chat/session list: dot for "new/done", title (bold when new),
// subtitle line, spinner while a Code session works.
ListItem {
    id: row
    property string title: ""
    property string subtitle: ""
    property bool marked: false
    property bool working: false

    contentHeight: Theme.itemSizeMedium

    Rectangle {
        visible: row.marked
        width: Theme.paddingMedium * 1.5
        height: width
        radius: width / 2
        color: Theme.highlightColor
        anchors { left: parent.left; leftMargin: Theme.paddingSmall; verticalCenter: parent.verticalCenter }
    }
    BusyIndicator {
        id: spinner
        anchors { right: parent.right; rightMargin: Theme.horizontalPageMargin; verticalCenter: parent.verticalCenter }
        size: BusyIndicatorSize.ExtraSmall
        running: row.working
        visible: running
    }
    Column {
        x: Theme.horizontalPageMargin
        width: parent.width - 2 * Theme.horizontalPageMargin - (spinner.visible ? spinner.width + Theme.paddingMedium : 0)
        anchors.verticalCenter: parent.verticalCenter
        Label {
            width: parent.width
            text: row.title
            font.bold: row.marked
            truncationMode: TruncationMode.Fade
            color: row.highlighted ? Theme.highlightColor : Theme.primaryColor
        }
        Label {
            width: parent.width
            text: row.subtitle
            font.pixelSize: Theme.fontSizeExtraSmall
            color: row.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
            truncationMode: TruncationMode.Fade
        }
    }
}
