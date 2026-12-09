import QtQuick

// Text chip bound to one classic action
Item {
    id: chip

    property QtObject act: null
    property string label: ""
    property string hint: act ? act.text : ""
    readonly property bool usable: act !== null && act.enabled

    width: text.implicitWidth + 24
    height: 36
    opacity: usable ? 1 : 0.4
    activeFocusOnTab: true

    Accessible.role: Accessible.Button
    Accessible.name: hint
    Accessible.onPressAction: if (usable) act.trigger()
    Keys.onReturnPressed: if (usable) act.trigger()
    Keys.onSpacePressed: if (usable) act.trigger()

    Rectangle {
        anchors.fill: parent
        radius: 9
        color: mouse.containsMouse && chip.usable ? shell.colors.field : "transparent"
        border.width: chip.activeFocus ? 2 : 0
        border.color: shell.colors.accent
    }

    Text {
        id: text
        anchors.centerIn: parent
        text: chip.label
        color: shell.colors.text
        font.pixelSize: 13
        renderType: Text.NativeRendering
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        onClicked: {
            shell.hideTip()
            if (chip.usable)
                chip.act.trigger()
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
        onTriggered: shell.tip(chip.hint + (chip.act && chip.act.shortcut.length ? "   " + chip.act.shortcut : ""))
    }
}
