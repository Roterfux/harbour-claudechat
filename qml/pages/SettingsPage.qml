import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"

// Text size (with live preview), notifications, account, about.
Page {
    id: page
    allowedOrientations: Orientation.All

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: col.height + Theme.paddingLarge

        Column {
            id: col
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader { title: qsTr("Settings") }

            SectionHeader { text: qsTr("Text size") }

            Slider {
                id: sizeSlider
                width: parent.width
                minimumValue: 60
                maximumValue: 140
                stepSize: 5
                value: Math.round(settings.textScale * 100)
                valueText: value + " %"
                label: qsTr("Message text")
                onReleased: settings.textScale = value / 100
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Default (85 %)")
                onClicked: { settings.textScale = 0.85; sizeSlider.value = 85 }
            }

            MessageBubble {
                width: col.width
                fromUser: true
                text: qsTr("How big is this text?")
            }
            MessageBubble {
                width: col.width
                fromUser: false
                text: qsTr("This is how **answers** look, with `inline code` and a list:\n\n- first point\n- second point")
            }

            SectionHeader { text: qsTr("Notifications") }

            TextSwitch {
                text: qsTr("Claude answered")
                description: qsTr("When the app is in the background")
                checked: settings.notifyChats
                onClicked: settings.notifyChats = checked
            }
            TextSwitch {
                text: qsTr("Code session stopped working")
                description: qsTr("Finished, needs input or failed; checked every 30 s while the app runs")
                checked: settings.notifyCode
                onClicked: settings.notifyCode = checked
            }

            SectionHeader { text: qsTr("Messages") }

            TextSwitch {
                text: qsTr("Show details")
                description: qsTr("Thinking, tool calls, their results and technical notes as small rows. "
                                 + "Off: only text, files, plans and to-dos.")
                checked: settings.showDetails
                onClicked: settings.showDetails = checked
            }

            SectionHeader { text: qsTr("Account") }

            DetailItem {
                label: qsTr("Organization")
                value: account.loggedIn ? account.name : qsTr("not connected")
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Log out")
                onClicked: remorse.execute(qsTr("Logging out"), function() {
                    account.logout()
                    pageStack.clear()
                    pageStack.push(Qt.resolvedUrl("LoginPage.qml"), {}, PageStackAction.Immediate)
                })
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryHighlightColor
                text: qsTr("Removes the stored session key and the chats saved on this phone.")
            }

            SectionHeader { text: qsTr("About") }

            DetailItem {
                label: qsTr("Version")
                value: Qt.application.version
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryColor
                text: qsTr("Unofficial client for claude.ai. Uses the private web API, which can change at any time.")
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Source code")
                onClicked: Qt.openUrlExternally("https://github.com/Roterfux/harbour-claudechat")
            }
        }
        VerticalScrollDecorator {}
    }

    RemorsePopup { id: remorse }
}
