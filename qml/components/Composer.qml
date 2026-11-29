import QtQuick 2.2
import Sailfish.Silica 1.0

// Input bar: attach button, text field, send (or stop while Claude writes).
// Attached files are shown above as chips; tap the x to remove one.
Item {
    id: bar
    property alias text: field.text
    property string placeholder: ""
    property bool working: false         // send button becomes stop
    property bool canStop: true
    property bool canSend: true          // e.g. uploads done
    property bool enabledInput: true
    property var attachments: []         // [{ name, uploading, error }]

    signal send(string text)
    signal stop()
    signal attach()
    signal removeAttachment(int index)

    width: parent ? parent.width : 0
    height: chips.height + Math.max(field.height, sendButton.height) + Theme.paddingSmall

    Flow {
        id: chips
        anchors { left: parent.left; right: parent.right; top: parent.top
                  leftMargin: Theme.horizontalPageMargin; rightMargin: Theme.horizontalPageMargin }
        spacing: Theme.paddingSmall
        height: bar.attachments.length > 0 ? implicitHeight + Theme.paddingSmall : 0
        Repeater {
            model: bar.attachments
            Rectangle {
                height: chipRow.height
                width: chipRow.width + Theme.paddingMedium
                radius: height / 2
                color: Theme.rgba(modelData.error !== "" ? "red" : Theme.highlightBackgroundColor, 0.25)
                Row {
                    id: chipRow
                    anchors.centerIn: parent
                    Label {
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.name
                              + (modelData.uploading ? " …" : "")
                              + (modelData.error !== "" ? " (" + modelData.error + ")" : "")
                        font.pixelSize: Theme.fontSizeExtraSmall
                        truncationMode: TruncationMode.Fade
                        width: Math.min(implicitWidth, bar.width * 0.7)
                    }
                    IconButton {
                        width: Theme.iconSizeSmall + Theme.paddingSmall
                        height: width
                        icon.source: "image://theme/icon-s-clear-opaque-cross"
                        onClicked: bar.removeAttachment(index)
                    }
                }
            }
        }
    }

    IconButton {
        id: attachButton
        anchors { left: parent.left; bottom: parent.bottom; bottomMargin: Theme.paddingMedium }
        icon.source: "image://theme/icon-m-add"
        enabled: bar.enabledInput && !bar.working
        onClicked: bar.attach()
    }

    TextArea {
        id: field
        anchors { left: attachButton.right; right: sendButton.left; bottom: parent.bottom }
        placeholderText: bar.placeholder
        label: ""
        labelVisible: false
        enabled: bar.enabledInput
    }

    IconButton {
        id: sendButton
        property bool stopMode: bar.working && bar.canStop
        anchors { right: parent.right; rightMargin: Theme.paddingMedium
                  bottom: parent.bottom; bottomMargin: Theme.paddingMedium }
        icon.source: stopMode ? "image://theme/icon-m-clear" : "image://theme/icon-m-send"
        enabled: stopMode || (bar.enabledInput && !bar.working && bar.canSend
                              && (field.text.trim() !== "" || bar.attachments.length > 0))
        onClicked: {
            if (stopMode) {
                bar.stop()
            } else {
                bar.send(field.text)
                field.text = ""
            }
        }
    }
}
