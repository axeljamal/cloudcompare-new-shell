import QtQuick

// Bottom-centre tool bar: the everyday tools + the command search
Item {
    id: root

    width: row.implicitWidth + 12
    height: 56

    Rectangle {
        anchors.fill: parent
        radius: 16
        color: shell.colors.panel
        border.width: 1
        border.color: shell.colors.line
    }

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 2

        ShellButton { act: shell.action("actionOpen"); icon: "open" }
        ShellButton { act: shell.action("actionSave"); icon: "save" }
        Item { width: 9; height: 44; Rectangle { anchors.centerIn: parent; width: 1; height: 24; color: shell.colors.line } }
        ShellButton { act: shell.action("actionTranslateRotate"); icon: "move" }
        ShellButton { act: shell.action("actionSegment"); icon: "cut" }
        ShellButton { act: shell.action("actionCrossSection"); icon: "crop" }
        ShellButton { act: shell.action("actionPointPicking"); icon: "ruler" }
        Item { width: 9; height: 44; Rectangle { anchors.centerIn: parent; width: 1; height: 24; color: shell.colors.line } }
        ShellButton { act: shell.action("actionRegister"); icon: "align" }
        ShellButton { act: shell.action("actionCloudCloudDist"); icon: "compare" }
        Item { width: 9; height: 44; Rectangle { anchors.centerIn: parent; width: 1; height: 24; color: shell.colors.line } }

        Item {
            id: search
            width: 220
            height: 44
            activeFocusOnTab: true

            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Search all tools")
            Accessible.onPressAction: shell.openPalette()
            Keys.onReturnPressed: shell.openPalette()
            Keys.onSpacePressed: shell.openPalette()

            Rectangle {
                anchors.fill: parent
                radius: 10
                color: shell.colors.field
                border.width: search.activeFocus ? 2 : 0
                border.color: shell.colors.accent
            }
            Image {
                x: 12
                anchors.verticalCenter: parent.verticalCenter
                width: 16
                height: 16
                sourceSize: Qt.size(32, 32)
                source: "image://shell/search/" + shell.colors.muted.substring(1)
            }
            Text {
                x: 36
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Search all tools")
                color: shell.colors.muted
                font.pixelSize: 13
                renderType: Text.NativeRendering
            }
            Text {
                anchors.right: parent.right
                anchors.rightMargin: 12
                anchors.verticalCenter: parent.verticalCenter
                text: Qt.platform.os === "osx" ? "⌘K" : "Ctrl+K"
                color: shell.colors.muted
                font.pixelSize: 12
                renderType: Text.NativeRendering
            }
            MouseArea {
                anchors.fill: parent
                onClicked: shell.openPalette()
            }
        }
    }
}
