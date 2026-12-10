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
            // keyboard: Down goes from the filter into the list
            Keys.onDownPressed: { list.forceActiveFocus(); if (list.currentIndex < 0 && list.count > 0) list.currentIndex = 0 }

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

        // keyboard: the list is a tab stop; Up / Down move the row, Return or Space runs it
        activeFocusOnTab: true
        keyNavigationEnabled: true
        highlightMoveDuration: 0
        currentIndex: -1
        onActiveFocusChanged: if (activeFocus && currentIndex < 0 && count > 0) currentIndex = 0
        Keys.onReturnPressed: if (currentIndex >= 0) listModel.run(currentIndex)
        Keys.onEnterPressed: if (currentIndex >= 0) listModel.run(currentIndex)
        Keys.onSpacePressed: if (currentIndex >= 0) listModel.run(currentIndex)
        Keys.onUpPressed: (event) => { if (currentIndex <= 0) { input.forceActiveFocus() } else { event.accepted = false } }
        Accessible.role: Accessible.List
        Accessible.name: qsTr("Commands")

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
            required property string reason

            // a greyed-out command says what it needs (pointer over it, or a click on it)
            readonly property bool explains: !usable && reason.length > 0
            readonly property string tipText: explains ? reason : path

            width: list.width
            height: 32
            opacity: usable ? 1 : 0.42

            Accessible.role: Accessible.Button
            Accessible.name: title
            Accessible.description: explains ? qsTr("Not available") + ": " + reason : ""
            Accessible.onPressAction: listModel.run(index)

            Rectangle {
                anchors.fill: parent
                radius: 7
                color: mouse.containsMouse && rowItem.usable ? shell.colors.field : "transparent"
                // focus ring (2 px) on the row the keyboard is on
                border.width: rowItem.ListView.isCurrentItem && list.activeFocus ? 2 : 0
                border.color: shell.colors.focus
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
                onClicked: {
                    list.currentIndex = rowItem.index
                    if (rowItem.explains) {
                        shell.tip(rowItem.reason)
                    } else {
                        listModel.run(rowItem.index)
                    }
                }
                onContainsMouseChanged: {
                    if (containsMouse && rowItem.tipText.length) {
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
                onTriggered: shell.tip(rowItem.tipText)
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
