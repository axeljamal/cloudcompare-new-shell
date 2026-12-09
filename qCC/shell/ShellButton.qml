import QtQuick

// Icon button bound to one classic action (see ccShell::action)
Item {
    id: button

    property QtObject act: null
    property string icon: ""
    property string label: act ? act.text : ""
    readonly property bool usable: act !== null && act.enabled
    readonly property bool on: act !== null && act.checked

    width: 44
    height: 44
    opacity: usable ? 1 : 0.4
    activeFocusOnTab: true

    Accessible.role: Accessible.Button
    Accessible.name: label
    Accessible.onPressAction: if (usable) act.trigger()
    Keys.onReturnPressed: if (usable) act.trigger()
    Keys.onSpacePressed: if (usable) act.trigger()

    Rectangle {
        anchors.fill: parent
        radius: 10
        color: button.on ? shell.colors.accent : (mouse.containsMouse && button.usable ? shell.colors.field : "transparent")
        border.width: button.activeFocus ? 2 : 0
        border.color: shell.colors.accent
    }

    Image {
        anchors.centerIn: parent
        width: 20
        height: 20
        sourceSize: Qt.size(40, 40)
        source: "image://shell/" + button.icon + "/" + (button.on ? "FFFFFF" : shell.colors.text.substring(1))
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        onClicked: {
            shell.hideTip()
            if (button.usable)
                button.act.trigger()
        }
        onContainsMouseChanged: {
            if (containsMouse) {
                tipTimer.restart()
            } else {
                tipTimer.stop()
                shell.hideTip()
            }
        }
    }

    Timer {
        id: tipTimer
        interval: 450
        onTriggered: shell.tip(button.label + (button.act && button.act.shortcut.length ? "   " + button.act.shortcut : ""))
    }
}
