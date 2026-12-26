import QtQuick
import QtQuick.Controls
import KimaiCalendar

// Day / week time grid. `firstDay` is local midnight of the first column.
Item {
    id: root
    property date firstDay
    property int numDays: 7
    property var model
    property var client                       // KimaiClient (updates + write switch)
    property int snapMinutes: 15
    signal entryActivated(int id, string title, string subtitle, string description, var begin, var end, bool running)
    readonly property Item content: scroll.contentItem

    // --- drag state (Thunderbird-like: ghost follows the pointer, commit on release, Esc cancels) ---
    property bool dragging: false
    property int dragId: -1
    property string dragMode: ""
    property var dragOrigBegin: new Date(0)
    property var dragOrigEnd: new Date(0)
    property var ghostBegin: new Date(0)
    property var ghostEnd: new Date(0)
    property int dragCol0: 0
    property real dragY0: 0

    function colIndexAt(x) { return Math.max(0, Math.min(numDays - 1, Math.floor((x - axisWidth) / colWidth))) }
    function midnightOf(t) { return new Date(t.getFullYear(), t.getMonth(), t.getDate()) }
    // t's calendar day shifted by `days`, plus `minutes` after that day's midnight (may overflow).
    function atMinutes(t, days, minutes) { return new Date(t.getFullYear(), t.getMonth(), t.getDate() + days, 0, minutes) }

    function beginDrag(id, b, e, mode, x, y) {
        dragId = id; dragMode = mode; dragOrigBegin = b; dragOrigEnd = e
        ghostBegin = b; ghostEnd = e; dragCol0 = colIndexAt(x); dragY0 = y
        dragging = true
    }
    function updateDrag(x, y, noSnap) {
        if (!dragging) return
        const snap = noSnap ? 1 : snapMinutes
        const dy = (y - dragY0) / hourHeight * 60
        const q = m => Math.round(m / snap) * snap
        const minInDay = t => t.getHours() * 60 + t.getMinutes() + t.getSeconds() / 60
        const minLen = Math.max(snap, 1) * 60000
        if (dragMode === "move") {
            const b = atMinutes(dragOrigBegin, colIndexAt(x) - dragCol0, q(minInDay(dragOrigBegin) + dy))
            ghostBegin = b
            ghostEnd = new Date(b.getTime() + (dragOrigEnd.getTime() - dragOrigBegin.getTime()))
        } else if (dragMode === "top") {
            const b = atMinutes(dragOrigBegin, 0, q(minInDay(dragOrigBegin) + dy))
            ghostBegin = new Date(Math.min(b.getTime(), dragOrigEnd.getTime() - minLen))
            ghostEnd = dragOrigEnd
        } else if (dragMode === "bottom") {
            const e = atMinutes(dragOrigEnd, 0, q(minInDay(dragOrigEnd) + dy))
            ghostBegin = dragOrigBegin
            ghostEnd = new Date(Math.max(e.getTime(), dragOrigBegin.getTime() + minLen))
        }
    }
    function endDrag(commit) {
        if (!dragging) return
        dragging = false
        if (commit && (ghostBegin.getTime() !== dragOrigBegin.getTime() || ghostEnd.getTime() !== dragOrigEnd.getTime()))
            client.updateTimesheet(dragId, ghostBegin, ghostEnd)
    }
    property real hourHeight: 48
    readonly property real axisWidth: 52
    readonly property real headerHeight: 32
    readonly property real colWidth: (width - axisWidth - scroll.ScrollBar.vertical.width) / numDays

    function dayAt(i) { return new Date(firstDay.getFullYear(), firstDay.getMonth(), firstDay.getDate() + i) }
    function sameDay(a, b) { return a.getFullYear() === b.getFullYear() && a.getMonth() === b.getMonth() && a.getDate() === b.getDate() }
    function minutesOfDay(d) { return d.getHours() * 60 + d.getMinutes() + d.getSeconds() / 60 }

    SystemPalette { id: pal }
    Rectangle { anchors.fill: parent; color: pal.base }

    // Day header
    Row {
        id: header
        x: root.axisWidth; height: root.headerHeight
        Repeater {
            model: root.numDays
            Rectangle {
                width: root.colWidth; height: root.headerHeight
                color: root.sameDay(root.dayAt(index), new Date()) ? Qt.lighter(pal.highlight, 1.9) : pal.window
                border.color: pal.mid
                Label {
                    anchors.centerIn: parent
                    text: Qt.locale().toString(root.dayAt(index), "ddd d")
                    font.bold: root.sameDay(root.dayAt(index), new Date())
                }
            }
        }
    }

    Flickable {
        id: scroll
        anchors { top: header.bottom; left: parent.left; right: parent.right; bottom: parent.bottom }
        contentHeight: 24 * root.hourHeight
        contentWidth: width
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        Component.onCompleted: contentY = Math.max(0, 7.5 * root.hourHeight)   // start near 07:30

        // Hour lines + labels
        Repeater {
            model: 24
            Item {
                y: index * root.hourHeight; width: scroll.width; height: root.hourHeight
                Rectangle { x: root.axisWidth; width: parent.width - root.axisWidth; height: 1; color: pal.midlight }
                Label {
                    x: 0; width: root.axisWidth - 6; y: -height / 2 + (index === 0 ? height / 2 : 0)
                    horizontalAlignment: Text.AlignRight
                    text: index + ":00"; font.pixelSize: 11; color: pal.placeholderText
                }
            }
        }

        // Day columns
        Repeater {
            model: root.numDays
            Item {
                id: dayCol
                readonly property date day: root.dayAt(index)
                readonly property real dayStartMs: day.getTime()
                readonly property real dayEndMs: root.dayAt(index + 1).getTime()
                x: root.axisWidth + index * root.colWidth
                width: root.colWidth; height: scroll.contentHeight

                Rectangle { width: 1; height: parent.height; color: pal.mid }

                Repeater {
                    model: root.model
                    delegate: EventItem {
                        view: root
                        dayStartMs: dayCol.dayStartMs
                        dayEndMs: dayCol.dayEndMs
                        dayWidth: dayCol.width
                        hourHeight: root.hourHeight
                    }
                }
            }
        }

        // Drag ghost (one segment per visible day, so multi-day results render correctly)
        Repeater {
            model: root.numDays
            Rectangle {
                readonly property real ds: root.dayAt(index).getTime()
                readonly property real de: root.dayAt(index + 1).getTime()
                readonly property real vs: Math.max(root.ghostBegin.getTime(), ds)
                readonly property real ve: Math.min(root.ghostEnd.getTime(), de)
                z: 10
                visible: root.dragging && root.ghostBegin.getTime() < de && root.ghostEnd.getTime() > ds
                x: root.axisWidth + index * root.colWidth + 2
                width: root.colWidth - 4
                y: (vs - ds) / 3600000 * root.hourHeight
                height: Math.max(14, (ve - vs) / 3600000 * root.hourHeight)
                radius: 4
                color: Qt.rgba(0.2, 0.4, 0.9, 0.30)
                border.color: "#1e4fd8"; border.width: 2
                Label {
                    x: 6; y: 2; font.pixelSize: 11; font.bold: true; color: "#102a70"
                    visible: root.ghostBegin.getTime() >= parent.ds || index === 0
                    text: Qt.locale().toString(root.ghostBegin, "HH:mm") + "–" + Qt.locale().toString(root.ghostEnd, "HH:mm")
                }
            }
        }

        // Current-time line
        Rectangle {
            id: nowLine
            property real nowMin: root.minutesOfDay(new Date())
            readonly property int todayIdx: { for (let i = 0; i < root.numDays; ++i) if (root.sameDay(root.dayAt(i), new Date())) return i; return -1 }
            visible: todayIdx >= 0
            x: root.axisWidth + Math.max(0, todayIdx) * root.colWidth
            width: root.colWidth; height: 2; color: "#e53935"
            y: nowMin / 60 * root.hourHeight
            Timer { interval: 30000; running: true; repeat: true; onTriggered: nowLine.nowMin = root.minutesOfDay(new Date()) }
        }
    }
}
