import QtQuick 2.2
import Sailfish.Silica 1.0
import "../js/util.js" as Util

// Plan usage limits: one bar per window (5-hour session, weekly, weekly per
// model) with the reset time.
Page {
    id: page
    allowedOrientations: Orientation.All

    Component.onCompleted: account.refreshUsage()

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: col.height + Theme.paddingLarge

        PullDownMenu {
            MenuItem {
                text: qsTr("Refresh")
                onClicked: account.refreshUsage()
            }
        }

        Column {
            id: col
            width: parent.width
            spacing: Theme.paddingLarge

            PageHeader {
                title: qsTr("Usage")
                description: account.name
            }

            Repeater {
                model: account.usage
                Column {
                    width: col.width
                    ProgressBar {
                        width: parent.width
                        minimumValue: 0
                        maximumValue: 100
                        value: Math.min(100, modelData.percent)
                        label: modelData.label
                        valueText: Math.round(modelData.percent) + " %"
                        highlighted: modelData.percent >= 80
                    }
                    Label {
                        x: Theme.horizontalPageMargin
                        width: parent.width - 2 * Theme.horizontalPageMargin
                        visible: text !== ""
                        text: Util.resetText(modelData.resetsAt)
                        font.pixelSize: Theme.fontSizeExtraSmall
                        color: Theme.secondaryColor
                        horizontalAlignment: Text.AlignHCenter
                    }
                }
            }

            Label {
                visible: account.usageError !== ""
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.Wrap
                color: Theme.highlightColor
                text: qsTr("Usage not available: %1").arg(account.usageError)
            }
        }
        VerticalScrollDecorator {}
    }
}
