import QtQuick 2.2
import Sailfish.Silica 1.0

// One tool call of a Code session ("Bash: make"), small and dimmed.
Item {
    property string text: ""

    width: ListView.view ? ListView.view.width : parent.width
    height: line.height + Theme.paddingSmall

    Label {
        id: line
        x: 2 * Theme.horizontalPageMargin
        width: parent.width - 3 * Theme.horizontalPageMargin
        text: "⚙ " + parent.text
        font.family: "monospace"
        font.pixelSize: Math.round(Theme.fontSizeSmall * settings.textScale)
        color: Theme.secondaryColor
        elide: Text.ElideRight
    }
}
