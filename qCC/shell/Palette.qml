import QtQuick

// Command search: type a tool's name, press Return to run it
Item {
    id: root

    width: 580
    height: 408

    Connections {
        target: shell
        function onPaletteOpened() {
            input.text = ""
            list.currentIndex = 0
            input.forceActiveFocus()
        }
    }

    Rectangle {
        anchors.fill: parent
        radius: 14
        color: shell.colors.panel
        border.width: 1
        border.color: shell.colors.line
    }

    Image {
        x: 18
        y: 18
        width: 18
        height: 18
        sourceSize: Qt.size(36, 36)
        source: "image://shell/search/" + shell.colors.muted.substring(1)
    }

    TextInput {
        id: input
        x: 48
        y: 8
        width: parent.width - 64
        height: 38
        verticalAlignment: TextInput.AlignVCenter
        color: shell.colors.text
        selectionColor: shell.colors.accent
        selectedTextColor: "#FFFFFF"
        font.pixelSize: 15
        renderType: Text.NativeRendering
        clip: true

        Accessible.role: Accessible.EditableText
        Accessible.name: qsTr("Search all tools")

        onTextChanged: {
            shell.commands.query = text
            list.currentIndex = 0
        }
        Keys.onDownPressed: list.incrementCurrentIndex()
        Keys.onUpPressed: list.decrementCurrentIndex()
        Keys.onReturnPressed: shell.runCommand(list.currentIndex)
        Keys.onEnterPressed: shell.runCommand(list.currentIndex)
        Keys.onEscapePressed: shell.closePalette()

        Text {
            anchors.verticalCenter: parent.verticalCenter
            visible: input.text.length === 0
            text: qsTr("Search all tools")
            color: shell.colors.muted
            font.pixelSize: 15
            renderType: Text.NativeRendering
        }
    }

    Rectangle {
        x: 0
        y: 54
        width: parent.width
        height: 1
        color: shell.colors.line
    }

    ListView {
        id: list
        x: 8
        y: 62
        width: parent.width - 16
        height: parent.height - 70
        clip: true
        model: shell.commands
        boundsBehavior: Flickable.StopAtBounds
        highlightMoveDuration: 0

        delegate: Item {
            id: rowItem

            required property int index
            required property string title
            required property string path
            required property string shortcut
            required property bool usable
            required property bool ticked
            required property string reason

            // a greyed-out command says what it needs, in place of where it lives
            readonly property bool explains: !usable && reason.length > 0

            width: list.width
            height: 44

            Accessible.role: Accessible.ListItem
            Accessible.name: title + ", " + (explains ? qsTr("not available") + ": " + reason : path)

            Rectangle {
                anchors.fill: parent
                radius: 8
                color: rowItem.ListView.isCurrentItem ? shell.colors.sel : "transparent"
            }
            Text {
                x: 12
                y: 6
                width: parent.width - 130
                elide: Text.ElideRight
                text: rowItem.title + (rowItem.ticked ? "  ✓" : "")
                color: shell.colors.text
                opacity: rowItem.usable ? 1 : 0.45
                font.pixelSize: 13
                renderType: Text.NativeRendering
            }
            Text {
                x: 12
                y: 24
                width: parent.width - 130
                elide: Text.ElideRight
                text: rowItem.explains ? rowItem.reason : rowItem.path
                color: shell.colors.muted
                opacity: rowItem.usable || rowItem.explains ? 1 : 0.45
                font.pixelSize: 11
                renderType: Text.NativeRendering
            }
            Text {
                anchors.right: parent.right
                anchors.rightMargin: 12
                anchors.verticalCenter: parent.verticalCenter
                text: rowItem.shortcut
                color: shell.colors.muted
                opacity: rowItem.usable ? 1 : 0.45
                font.pixelSize: 12
                renderType: Text.NativeRendering
            }
            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                onPositionChanged: list.currentIndex = rowItem.index
                onClicked: shell.runCommand(rowItem.index)
            }
        }

        Text {
            anchors.centerIn: parent
            visible: list.count === 0
            text: qsTr("No tool matches that name")
            color: shell.colors.muted
            font.pixelSize: 13
            renderType: Text.NativeRendering
        }
    }
}
