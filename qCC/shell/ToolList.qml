import QtQuick

// Left card, Tools / Plugins tabs: every command, grouped by menu
Item {
    id: root

    Rectangle {
        id: box
        x: 8
        y: 4
        width: parent.width - 16
        height: 32
        radius: 8
        color: shell.colors.field
        border.width: input.activeFocus ? 2 : 0
        border.color: shell.colors.accent

        TextInput {
            id: input
            anchors.fill: parent
            anchors.leftMargin: 10
            anchors.rightMargin: 10
            verticalAlignment: TextInput.AlignVCenter
            color: shell.colors.text
            selectionColor: shell.colors.accent
            selectedTextColor: "#FFFFFF"
            font.pixelSize: 13
            renderType: Text.NativeRendering
            clip: true
            Accessible.role: Accessible.EditableText
            Accessible.name: qsTr("Filter")
            onTextChanged: listModel.query = text

            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: input.text.length === 0
                text: qsTr("Filter")
                color: shell.colors.muted
                font.pixelSize: 13
                renderType: Text.NativeRendering
            }
        }
    }

    ListView {
        id: list
        x: 4
        y: 44
        width: parent.width - 8
        height: parent.height - 48
        clip: true
        model: listModel
        boundsBehavior: Flickable.StopAtBounds

        section.property: "group"
        section.delegate: Item {
            required property string section
            width: list.width
            height: 30
            Text {
                x: 10
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 5
                text: parent.section
                color: shell.colors.muted
                font.pixelSize: 12
                font.weight: Font.DemiBold
                renderType: Text.NativeRendering
            }
        }

        delegate: Item {
            id: rowItem

            required property int index
            required property string title
            required property string path
            required property string shortcut
            required property bool usable
            required property bool ticked

            width: list.width
            height: 32
            opacity: usable ? 1 : 0.42

            Accessible.role: Accessible.Button
            Accessible.name: title
            Accessible.onPressAction: listModel.run(index)

            Rectangle {
                anchors.fill: parent
                radius: 7
                color: mouse.containsMouse && rowItem.usable ? shell.colors.field : "transparent"
            }
            Text {
                x: 10
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - 20 - keys.implicitWidth - 8
                elide: Text.ElideRight
                text: rowItem.title + (rowItem.ticked ? "  ✓" : "")
                color: shell.colors.text
                font.pixelSize: 13
                renderType: Text.NativeRendering
            }
            Text {
                id: keys
                anchors.right: parent.right
                anchors.rightMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                text: rowItem.shortcut
                color: shell.colors.muted
                font.pixelSize: 11
                renderType: Text.NativeRendering
            }
            MouseArea {
                id: mouse
                anchors.fill: parent
                hoverEnabled: true
                onClicked: listModel.run(rowItem.index)
                onContainsMouseChanged: {
                    if (containsMouse && rowItem.path.length) {
                        tipTimer.restart()
                    } else {
                        tipTimer.stop()
                        shell.hideTip()
                    }
                }
            }
            Timer {
                id: tipTimer
                interval: 700
                onTriggered: shell.tip(rowItem.path)
            }
        }

        Text {
            anchors.centerIn: parent
            visible: list.count === 0
            text: qsTr("Nothing here")
            color: shell.colors.muted
            font.pixelSize: 13
            renderType: Text.NativeRendering
        }
    }
}
