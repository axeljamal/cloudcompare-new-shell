import QtQuick

// Top-centre view chips
Item {
    id: root

    width: row.implicitWidth + 6
    height: 42

    Rectangle {
        anchors.fill: parent
        radius: 12
        color: shell.colors.panel
        border.width: 1
        border.color: shell.colors.line
    }

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 2

        Chip { act: shell.action("actionSetViewTop"); label: qsTr("Top") }
        Chip { act: shell.action("actionSetViewFront"); label: qsTr("Front") }
        Chip { act: shell.action("actionSetViewLeft"); label: qsTr("Side") }
        Chip { act: shell.action("actionSetViewIso1"); label: qsTr("3D") }
        Item { width: 9; height: 36; Rectangle { anchors.centerIn: parent; width: 1; height: 20; color: shell.colors.line } }
        Chip { act: shell.action("actionSetOrthoView"); label: qsTr("Flat") }
        Chip { act: shell.action("actionSetCenteredPerspectiveView"); label: qsTr("Perspective") }
        Item { width: 9; height: 36; Rectangle { anchors.centerIn: parent; width: 1; height: 20; color: shell.colors.line } }
        Chip { act: shell.action("actionGlobalZoom"); label: qsTr("Fit to view") }
    }
}
