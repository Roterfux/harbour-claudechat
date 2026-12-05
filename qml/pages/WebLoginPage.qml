import QtQuick 2.2
import Sailfish.Silica 1.0
import Sailfish.WebView 1.0

// Login on the real claude.ai page inside the app (email + code). The web
// view stores the claude.ai cookies in the app's own profile; as soon as the
// "sessionKey" is there, the app takes it and the page closes.
WebViewPage {
    id: page
    objectName: "loginPage"
    allowedOrientations: Orientation.All
    property bool done: false

    function check() {
        if (done) return
        var key = account.findWebKey()
        if (key === "") return
        done = true
        account.setSessionKey(key)
        pageStack.replaceAbove(null, Qt.resolvedUrl("StartPage.qml"))
    }

    Timer {
        interval: 2000
        repeat: true
        running: !page.done
        onTriggered: page.check()
    }

    WebView {
        id: web
        anchors.fill: parent
        url: "https://claude.ai/login"
        onLoadingChanged: if (!loading) page.check()
    }

    Rectangle {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: hint.height + 2 * Theme.paddingMedium
        color: Theme.rgba(Theme.overlayBackgroundColor, 0.85)
        visible: !page.done
        Label {
            id: hint
            anchors.centerIn: parent
            width: parent.width - 2 * Theme.horizontalPageMargin
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            font.pixelSize: Theme.fontSizeExtraSmall
            color: Theme.highlightColor
            text: web.loading ? qsTr("Loading claude.ai...")
                              : qsTr("Log in with your email. The app continues by itself once you are logged in.")
        }
    }
}
