import QtQuick
import QtQuick.Controls

// One timesheet block inside one day column. Drag the body to move, the top/bottom edge to resize.
Rectangle {
    id: ev
    required property int entryId
    required property var begin
    required property var end
    required property string title
    required property string subtitle
    required property string description
    required property color eventColor
    required property bool running
    required property int col
    required property int cols

    property var view                 // CalendarView
    property real dayStartMs
    property real dayEndMs
    property real dayWidth
    property real hourHeight
    readonly property bool beingDragged: view.dragging && view.dragId === entryId

    readonly property real visStartMs: Math.max(begin.getTime(), dayStartMs)
    readonly property real visEndMs: Math.min(end.getTime(), dayEndMs)
    visible: begin.getTime() < dayEndMs && end.getTime() > dayStartMs
    x: 2 + col * (dayWidth - 4) / cols
    width: (dayWidth - 4) / cols - 2
    y: (visStartMs - dayStartMs) / 3600000 * hourHeight
    height: Math.max(14, (visEndMs - visStartMs) / 3600000 * hourHeight - 1)
    radius: 4
    color: Qt.lighter(eventColor, 1.6)
    border.color: eventColor; border.width: 1
    opacity: beingDragged ? 0.4 : 1
    clip: true

    Rectangle { width: 4; height: parent.height; color: ev.eventColor; radius: 2 }
    Column {
        x: 8; y: 2; width: parent.width - 10
        Label {
            width: parent.width; elide: Text.ElideRight; font.pixelSize: 12; font.bold: true; color: "#202020"
            text: ev.title + (ev.running ? "  ▶" : "")
        }
        Label {
            width: parent.width; elide: Text.ElideRight; font.pixelSize: 11; color: "#404040"
            visible: ev.height > 30; text: ev.subtitle
        }
        Label {
            width: parent.width; elide: Text.ElideRight; font.pixelSize: 11; color: "#404040"
            visible: ev.height > 46
            text: Qt.locale().toString(ev.begin, "HH:mm") + "–" + Qt.locale().toString(ev.end, "HH:mm")
        }
    }

    MouseArea {
        id: ma
        anchors.fill: parent
        hoverEnabled: true
        preventStealing: true
        acceptedButtons: Qt.LeftButton
        focus: true

        property string mode: ""
        readonly property real grip: Math.min(6, ev.height / 3)
        // Edges are only draggable where they are the real start/end of the entry.
        readonly property bool canTop: ev.begin.getTime() >= ev.dayStartMs
        readonly property bool canBottom: ev.end.getTime() <= ev.dayEndMs
        function zoneAt(y) {
            if (canTop && y < grip) return "top"
            if (canBottom && y > height - grip) return "bottom"
            return "move"
        }
        cursorShape: {
            if (!ev.view.client.canUpdate || ev.running) return Qt.ArrowCursor
            if (!containsMouse) return Qt.ArrowCursor
            if (mode === "move") return Qt.ClosedHandCursor
            return zoneAt(mouseY) === "move" ? Qt.OpenHandCursor : Qt.SizeVerCursor
        }

        onPressed: (mouse) => {
            if (ev.running) { ev.view.client.notify(qsTr("A running timer cannot be moved")); return }
            if (!ev.view.client.canUpdate) { ev.view.client.notify(qsTr("Read-only mode (enable writing in settings)")); return }
            mode = zoneAt(mouse.y)
            const p = mapToItem(ev.view.content, mouse.x, mouse.y)
            ev.view.beginDrag(ev.entryId, ev.begin, ev.end, mode, p.x, p.y)
            forceActiveFocus()
        }
        onPositionChanged: (mouse) => {
            if (mode === "") return
            const p = mapToItem(ev.view.content, mouse.x, mouse.y)
            ev.view.updateDrag(p.x, p.y, mouse.modifiers & Qt.ShiftModifier)
        }
        onDoubleClicked: ev.view.entryActivated(ev.entryId, ev.title, ev.subtitle, ev.description,
                                                ev.begin, ev.end, ev.running)
        onReleased: { if (mode !== "") { mode = ""; ev.view.endDrag(true) } }
        onCanceled: { if (mode !== "") { mode = ""; ev.view.endDrag(false) } }
        Keys.onEscapePressed: { if (mode !== "") { mode = ""; ev.view.endDrag(false) } }
    }

    HoverHandler { id: hover }
    ToolTip.visible: hover.hovered && !ev.view.dragging
    ToolTip.delay: 600
    ToolTip.text: ev.title + "\n" + ev.subtitle + "\n"
                  + Qt.locale().toString(ev.begin, "MM/dd HH:mm") + " – "
                  + (ev.running ? qsTr("running") : Qt.locale().toString(ev.end, "MM/dd HH:mm"))
                  + (ev.description ? "\n" + ev.description : "")
}
