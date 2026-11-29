import QtQuick 2.2
import Sailfish.Silica 1.0

// One-time setup: paste the claude.ai "sessionKey" cookie. It is stored and
// used for every request; no login screen afterwards.
Dialog {
    id: dialog
    objectName: "loginPage"
    property bool expired: false
    property string value: field.text.trim()

    allowedOrientations: Orientation.All
    canAccept: value.length > 20
    acceptDestination: Qt.resolvedUrl("StartPage.qml")
    acceptDestinationAction: PageStackAction.Replace
    onAccepted: account.setSessionKey(value)

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: col.height

        Column {
            id: col
            width: parent.width
            spacing: Theme.paddingMedium

            DialogHeader {
                title: qsTr("Connect claude.ai")
                acceptText: qsTr("Connect")
            }
            Label {
                visible: dialog.expired || account.error !== ""
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.Wrap
                color: Theme.highlightColor
                text: account.error !== "" ? account.error : qsTr("The session has expired. Paste a new key.")
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryHighlightColor
                text: qsTr("1. Log in to claude.ai in a desktop browser.\n"
                         + "2. Open the developer tools (F12): Storage (Firefox) or Application (Chrome) "
                         + "> Cookies > https://claude.ai.\n"
                         + "3. Copy the value of \"sessionKey\" (starts with sk-ant-sid) and paste it here.\n\n"
                         + "The app stays logged in until the key expires. Treat the key like a password.")
            }
            TextArea {
                id: field
                width: parent.width
                label: qsTr("sessionKey")
                placeholderText: label
                inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
            }
        }
        VerticalScrollDecorator {}
    }
}
