import QtQuick 2.2
import Sailfish.Silica 1.0

ApplicationWindow {
    id: app

    initialPage: account.hasKey ? Qt.resolvedUrl("pages/StartPage.qml")
                                : Qt.resolvedUrl("pages/LoginPage.qml")
    cover: Qt.resolvedUrl("cover/CoverPage.qml")
    allowedOrientations: defaultAllowedOrientations

    // Back to the start page, then open something on top (cover action,
    // notification tap).
    function toStart() {
        while (pageStack.depth > 1)
            pageStack.pop(null, PageStackAction.Immediate)
    }
    function newChat() {
        toStart()
        chats.newChat()
        pageStack.push(Qt.resolvedUrl("pages/ChatPage.qml"), {}, PageStackAction.Immediate)
        activate()
    }
    function openChat(id) {
        activate()
        if (!account.hasKey) return
        toStart()
        chats.open(id)
        pageStack.push(Qt.resolvedUrl("pages/ChatPage.qml"), {}, PageStackAction.Immediate)
    }
    function openSession(id) {
        activate()
        if (!account.hasKey) return
        toStart()
        code.open(id)
        pageStack.push(Qt.resolvedUrl("pages/CodePage.qml"), {}, PageStackAction.Immediate)
    }

    Connections {
        target: appService
        onOpenChatRequested: app.openChat(uuid)
        onOpenSessionRequested: app.openSession(sessionUuid)
        onActivateRequested: app.activate()
    }

    // Key expired or wrong: ask for a new one.
    Connections {
        target: account
        onSessionInvalid: {
            if (pageStack.currentPage && pageStack.currentPage.objectName === "loginPage")
                return
            pageStack.clear()
            pageStack.push(Qt.resolvedUrl("pages/LoginPage.qml"), { expired: true }, PageStackAction.Immediate)
        }
    }

    // Notifications: Claude answered while the app is in the background; a
    // Code session stopped working (unless it is open on screen).
    Connections {
        target: chats
        onAnswerFinished: {
            if (!settings.notifyChats || Qt.application.state === Qt.ApplicationActive)
                return
            notifier.notify(title !== "" ? qsTr("Claude answered: %1").arg(title) : qsTr("Claude answered"),
                            text, "openChat", uuid)
        }
    }
    Connections {
        target: code
        onSessionFinished: {
            if (!settings.notifyCode)
                return
            if (Qt.application.state === Qt.ApplicationActive && code.sessionId === sessionUuid)
                return
            var what = status === "idle" || status === "completed" ? qsTr("finished")
                     : status === "requires_action" ? qsTr("needs your input")
                     : status === "failed" || status === "error" ? qsTr("failed")
                     : status
            notifier.notify(qsTr("Code session %1").arg(what), title !== "" ? title : sessionUuid,
                            "openSession", sessionUuid)
        }
    }
}
