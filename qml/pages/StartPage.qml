import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"
import "../js/util.js" as Util

// Start page: claude.ai chats ("Claude") or Claude Code sessions ("Code"),
// newest first. Dot: new answer / session done since you last looked.
Page {
    id: page
    allowedOrientations: Orientation.All
    property bool codeMode: settings.startTab === 1
    property bool searching: false

    function openChat(uuid) {
        if (uuid !== "") chats.open(uuid)
        else chats.newChat()
        pageStack.push(Qt.resolvedUrl("ChatPage.qml"))
    }
    function openSession(id) {
        code.open(id)
        pageStack.push(Qt.resolvedUrl("CodePage.qml"))
    }
    function refresh() {
        if (!account.loggedIn) account.connectAccount()
        else if (codeMode) code.refresh()
        else chats.refresh()
        account.refreshUsage()
    }

    onCodeModeChanged: {
        if (codeMode) { searching = false; code.refresh() }
    }
    onSearchingChanged: if (!searching) chats.filter = ""

    // Anything new on the other tab (dot on the tab).
    function hasUnseen(model, skipWorking) {
        for (var i = 0; i < model.count; ++i) {
            var it = model.get(i)
            if (it.unseen && !(skipWorking && it.status === "running")) return true
        }
        return false
    }
    property int rev: 0   // bumped when rows change, re-evaluates the dots
    property bool chatsNew: { rev; chats.conversations.count; return hasUnseen(chats.conversations, false) }
    property bool codeNew: { rev; code.sessions.count; return hasUnseen(code.sessions, true) }
    Connections {
        target: chats.conversations
        onDataChanged: page.rev++
    }
    Connections {
        target: code.sessions
        onDataChanged: page.rev++
    }

    SilicaListView {
        id: list
        anchors.fill: parent
        model: page.codeMode ? code.sessions : chats.conversations

        header: Column {
            width: list.width
            PageHeader {
                title: page.codeMode ? qsTr("Code") : qsTr("Claude")
                description: account.usageSummary
            }
            TabSwitch {
                labels: [ qsTr("Claude"), qsTr("Code") ]
                badges: [ page.chatsNew, page.codeNew ]
                current: settings.startTab
                onCurrentChanged: settings.startTab = current
            }
            SearchField {
                id: search
                width: parent.width
                visible: page.searching && !page.codeMode
                height: visible ? implicitHeight : 0
                placeholderText: qsTr("Search chats")
                text: chats.filter
                onTextChanged: chats.filter = text
                EnterKey.iconSource: "image://theme/icon-m-enter-close"
                EnterKey.onClicked: focus = false
                onVisibleChanged: if (visible) forceActiveFocus()
            }
            Item { width: 1; height: Theme.paddingMedium }
        }

        PullDownMenu {
            busy: account.busy
            MenuItem {
                text: qsTr("Settings")
                onClicked: pageStack.push(Qt.resolvedUrl("SettingsPage.qml"))
            }
            MenuItem {
                text: qsTr("Usage")
                enabled: account.loggedIn
                onClicked: pageStack.push(Qt.resolvedUrl("UsagePage.qml"))
            }
            MenuItem {
                text: page.searching ? qsTr("Hide search") : qsTr("Search")
                visible: !page.codeMode
                onClicked: page.searching = !page.searching
            }
            MenuItem {
                text: qsTr("Refresh")
                onClicked: page.refresh()
            }
            MenuItem {
                text: page.codeMode ? qsTr("New session") : qsTr("New chat")
                enabled: account.loggedIn && (!page.codeMode || code.hasRepositories)
                onClicked: {
                    if (page.codeMode) pageStack.push(Qt.resolvedUrl("NewSessionPage.qml"))
                    else page.openChat("")
                }
            }
        }

        delegate: ListRow {
            id: row
            property bool isWorking: page.codeMode && model.status === "running"
            title: page.codeMode ? (model.title !== "" ? model.title : qsTr("Untitled session"))
                                 : (model.name !== "" ? model.name : qsTr("Untitled chat"))
            marked: model.unseen && !isWorking
            working: isWorking
            subtitle: Util.subtitle(marked ? (page.codeMode ? qsTr("done") : qsTr("new")) : "",
                                    page.codeMode ? Util.statusText(model.status) : "",
                                    model.updatedAt)
            onClicked: page.codeMode ? page.openSession(model.id) : page.openChat(model.uuid)
            menu: page.codeMode ? null : chatMenu

            Component {
                id: chatMenu
                ContextMenu {
                    MenuItem {
                        text: qsTr("Delete")
                        onClicked: {
                            var uuid = model.uuid
                            row.remorseAction(qsTr("Deleting"), function() { chats.remove(uuid) })
                        }
                    }
                }
            }
        }

        ViewPlaceholder {
            property string err: page.codeMode ? code.error : (chats.error !== "" ? chats.error : account.error)
            enabled: list.count === 0 && !account.busy
            text: err !== "" ? err
                             : (!account.loggedIn ? qsTr("Not connected")
                                                  : (page.codeMode ? qsTr("No Code sessions")
                                                                   : (chats.filter !== "" ? qsTr("No matching chats")
                                                                                          : qsTr("No chats yet"))))
            hintText: !account.loggedIn ? qsTr("Pull down to retry")
                                        : (page.codeMode ? (code.hasRepositories ? qsTr("Pull down for a new session")
                                                                                 : qsTr("Start a first session on claude.ai/code"))
                                                         : qsTr("Pull down to start a new chat"))
        }

        VerticalScrollDecorator {}
    }

    LoadingBar {
        anchors.top: parent.top
        running: account.busy
        z: 10
    }
}
