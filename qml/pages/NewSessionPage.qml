import QtQuick 2.2
import Sailfish.Silica 1.0

// New Claude Code session: pick a repository (from earlier sessions, whose
// environment is reused) and write the first message. Stays open until the
// session exists (errors stay visible), then turns into that session.
Page {
    id: page
    allowedOrientations: Orientation.All
    property var repos: code.repositories()
    property string repoUrl: repos.length > 0 ? repos[0].url : ""
    property bool starting: false

    Connections {
        target: code
        onSessionCreated: {
            page.starting = false
            code.open(sessionUuid)
            pageStack.replace(Qt.resolvedUrl("CodePage.qml"))
        }
        onErrorChanged: if (code.error !== "") page.starting = false
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: col.height

        Column {
            id: col
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader { title: qsTr("New Code session") }

            ComboBox {
                width: parent.width
                label: qsTr("Repository")
                visible: page.repos.length > 0
                menu: ContextMenu {
                    Repeater {
                        model: page.repos
                        MenuItem {
                            text: modelData.repo
                            onClicked: page.repoUrl = modelData.url
                        }
                    }
                }
            }
            Label {
                visible: page.repos.length === 0
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.Wrap
                color: Theme.highlightColor
                text: qsTr("No repository found. Start one session on claude.ai/code first; "
                         + "new sessions reuse its repository and environment.")
            }

            TextArea {
                id: prompt
                width: parent.width
                label: qsTr("First message")
                placeholderText: qsTr("What should Claude do?")
                focus: true
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: page.starting ? qsTr("Starting...") : qsTr("Start session")
                enabled: !page.starting && page.repoUrl !== "" && prompt.text.trim() !== ""
                onClicked: {
                    page.starting = true
                    code.createSession(page.repoUrl, prompt.text)
                }
            }

            Label {
                visible: code.error !== "" && !page.starting
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.Wrap
                color: Theme.highlightColor
                font.pixelSize: Theme.fontSizeSmall
                text: code.error
            }
        }
        VerticalScrollDecorator {}
    }
}
