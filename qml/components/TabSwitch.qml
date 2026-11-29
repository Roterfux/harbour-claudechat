import QtQuick 2.2
import Sailfish.Silica 1.0

// Two-way switch "Claude | Code" under the page header.
Row {
    id: tabs
    property int current: 0
    property var labels: []
    property var badges: []   // true: dot on that tab (something new there)

    x: Theme.horizontalPageMargin
    width: parent.width - 2 * Theme.horizontalPageMargin
    height: Theme.itemSizeSmall

    Repeater {
        model: tabs.labels
        BackgroundItem {
            width: tabs.width / tabs.labels.length
            height: tabs.height
            highlighted: down || tabs.current === index
            onClicked: tabs.current = index

            Label {
                id: tabLabel
                anchors.centerIn: parent
                text: modelData
                font.bold: tabs.current === index
                color: tabs.current === index ? Theme.highlightColor : Theme.primaryColor
            }
            Rectangle {
                visible: !!tabs.badges[index] && tabs.current !== index
                width: Theme.paddingMedium
                height: width
                radius: width / 2
                color: Theme.highlightColor
                anchors { left: tabLabel.right; leftMargin: Theme.paddingSmall; verticalCenter: tabLabel.verticalCenter }
            }
            Rectangle {
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                height: Theme.paddingSmall / 2
                color: Theme.highlightColor
                visible: tabs.current === index
            }
        }
    }
}
