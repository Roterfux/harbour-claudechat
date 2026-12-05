import QtQuick 2.2
import Sailfish.Silica 1.0

// Login: "Log in on claude.ai" (the real login page in the app, see
// WebLoginPage) or paste the claude.ai "sessionKey" cookie. The key is
// stored and used for every request.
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
                text: account.error !== "" ? account.error : qsTr("The session has expired. Please log in again.")
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Log in on claude.ai")
                onClicked: pageStack.push(Qt.resolvedUrl("WebLoginPage.qml"))
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryColor
                text: qsTr("Opens the claude.ai login in the app. Use the email login: Google sign-in "
                         + "may not work inside apps.")
            }
            SectionHeader { text: qsTr("Or paste the key") }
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
