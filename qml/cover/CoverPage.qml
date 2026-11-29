import QtQuick 2.2
import Sailfish.Silica 1.0

// Cover: what Claude is doing (writing an answer, a Code session working),
// else the open chat. Action: new chat.
CoverBackground {
    property bool working: chats.sending || code.anyWorking

    BusyIndicator {
        anchors { top: parent.top; horizontalCenter: parent.horizontalCenter; topMargin: Theme.paddingLarge }
        size: BusyIndicatorSize.Small
        running: working
    }
    Image {
        anchors.centerIn: parent
        source: "/usr/share/icons/hicolor/172x172/apps/harbour-claudechat.png"
        width: parent.width * 0.6
        height: width
        opacity: 0.4
    }
    Label {
        anchors { bottom: parent.bottom; left: parent.left; right: parent.right; margins: Theme.paddingLarge }
        text: chats.sending ? qsTr("Claude is writing...")
                            : code.anyWorking ? qsTr("Code session working...")
                            : (chats.title !== "" ? chats.title : qsTr("Claude Chat"))
        wrapMode: Text.Wrap
        maximumLineCount: 3
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
        font.pixelSize: Theme.fontSizeSmall
    }

    CoverActionList {
        enabled: account.loggedIn
        CoverAction {
            iconSource: "image://theme/icon-cover-new"
            onTriggered: app.newChat()
        }
    }
}
