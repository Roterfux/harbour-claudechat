import QtQuick 2.2
import Sailfish.Silica 1.0

// App settings: text size (with live preview), account, about.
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
                value: Math.round(claude.textScale * 100)
                valueText: value + " %"
                label: qsTr("Message text")
                onReleased: claude.textScale = value / 100
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Default (85 %)")
                onClicked: { claude.textScale = 0.85; sizeSlider.value = 85 }
            }

            SectionHeader { text: qsTr("Preview") }

            MessageItem {
                fromUser: true
                width: col.width
                text: qsTr("How big is this text?")
            }
            MessageItem {
                fromUser: false
                width: col.width
                text: qsTr("This is how **answers** look, with `inline code` and a list:\n\n- first point\n- second point")
            }

            SectionHeader { text: qsTr("Account") }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Log out")
                onClicked: remorse.execute(qsTr("Logging out"), function() {
                    code.closeSession()
                    claude.logout()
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
            Item { width: 1; height: Theme.paddingLarge }
        }
        VerticalScrollDecorator {}
    }

    RemorsePopup { id: remorse }
}
