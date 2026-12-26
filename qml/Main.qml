import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import KimaiCalendar

ApplicationWindow {
    id: win
    width: 1100; height: 760; visible: true
    title: qsTr("Kimai Calendar")

    KimaiClient { id: kimai }

    property int viewMode: 1            // 0 = day, 1 = week, 2 = month
    property date anchorDate: new Date()

    function startOfDay(d) { return new Date(d.getFullYear(), d.getMonth(), d.getDate()) }
    readonly property date rangeStart: {
        const d = startOfDay(anchorDate)
        if (viewMode === 0) return d
        if (viewMode === 1) return new Date(d.getFullYear(), d.getMonth(), d.getDate() - (d.getDay() + 6) % 7)
        return new Date(d.getFullYear(), d.getMonth(), 1)
    }
    readonly property date rangeEnd: {   // exclusive
        const s = rangeStart
        if (viewMode === 0) return new Date(s.getFullYear(), s.getMonth(), s.getDate() + 1)
        if (viewMode === 1) return new Date(s.getFullYear(), s.getMonth(), s.getDate() + 7)
        return new Date(s.getFullYear(), s.getMonth() + 1, 1)
    }
    // Month view shows leading/trailing days of neighbouring months, so fetch the whole grid.
    function fetchRange() {
        if (viewMode !== 2) return [rangeStart, rangeEnd]
        const off = (rangeStart.getDay() + 6) % 7
        const gs = new Date(rangeStart.getFullYear(), rangeStart.getMonth(), 1 - off)
        return [gs, new Date(gs.getFullYear(), gs.getMonth(), gs.getDate() + 42)]
    }
    function reload() { reloadTimer.restart() }   // coalesce bursts of range/view changes
    Timer {
        id: reloadTimer; interval: 0
        onTriggered: { const r = win.fetchRange(); kimai.loadTimesheets(r[0], r[1]) }
    }
    function step(dir) {
        const d = anchorDate
        if (viewMode === 0) anchorDate = new Date(d.getFullYear(), d.getMonth(), d.getDate() + dir)
        else if (viewMode === 1) anchorDate = new Date(d.getFullYear(), d.getMonth(), d.getDate() + 7 * dir)
        else anchorDate = new Date(d.getFullYear(), d.getMonth() + dir, 1)
    }
    onRangeStartChanged: reload()
    onViewModeChanged: reload()
    // Periodic reload; skipped while loading/saving or mid-drag so the view never changes under the pointer.
    readonly property bool interacting: gridLoader.item && gridLoader.item.dragging === true
    Timer {
        interval: Math.max(1, kimai.refreshSeconds) * 1000
        running: kimai.refreshSeconds > 0 && kimai.baseUrl !== ""
        repeat: true
        onTriggered: if (!kimai.busy && !win.interacting && !detailPopup.visible) win.reload()
    }
    Component.onCompleted: if (kimai.baseUrl !== "") reload(); else settings.open()

    header: ToolBar {
        RowLayout {
            anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 8
            ToolButton { text: "◀"; onClicked: win.step(-1) }
            ToolButton { text: qsTr("Today"); onClicked: win.anchorDate = new Date() }
            ToolButton { text: "▶"; onClicked: win.step(1) }
            Label {
                font.bold: true; Layout.leftMargin: 8
                text: win.viewMode === 2 ? Qt.locale().toString(win.rangeStart, "yyyy/MM")
                      : Qt.locale().toString(win.rangeStart, "yyyy/MM/dd") + (win.viewMode === 1
                        ? " – " + Qt.locale().toString(new Date(win.rangeEnd.getTime() - 1), "MM/dd") : "")
            }
            Item { Layout.fillWidth: true }
            ComboBox {
                id: projectBox
                implicitWidth: 200
                model: [qsTr("All projects")].concat(kimai.timesheets.projects)
                // Keep the selection in sync when the project list changes after a reload.
                currentIndex: Math.max(0, model.indexOf(kimai.timesheets.projectFilter))
                onActivated: (i) => kimai.timesheets.projectFilter = i === 0 ? "" : model[i]
            }
            Repeater {
                model: [qsTr("Day"), qsTr("Week"), qsTr("Month")]
                ToolButton { text: modelData; checkable: true; checked: win.viewMode === index
                             onClicked: win.viewMode = index }
            }
            ToolButton { text: "⟳"; onClicked: win.reload() }
            ToolButton { text: "⚙"; onClicked: settings.open() }
        }
    }

    footer: ToolBar {
        RowLayout {
            anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 8
            Label { Layout.fillWidth: true; elide: Text.ElideRight
                    text: (kimai.loading ? qsTr("Loading… ") : "") + kimai.status }
            Label {
                font.bold: true
                color: kimai.canUpdate ? "#b00020" : "#2e7d32"
                text: kimai.canUpdate ? qsTr("✎ WRITE ENABLED") : qsTr("🔒 Read-only")
            }
        }
    }

    Loader {
        id: gridLoader
        anchors.fill: parent
        sourceComponent: win.viewMode === 2 ? monthComp : gridComp
    }
    Component {
        id: gridComp
        CalendarView { client: kimai; onEntryActivated: (id, title, subtitle, description, b, e, running) => {
                           detailPopup.info = { id, title, subtitle, description, b, e, running }; detailPopup.open() }; firstDay: win.rangeStart; numDays: win.viewMode === 0 ? 1 : 7; model: kimai.timesheets }
    }
    Component {
        id: monthComp
        MonthView { monthStart: win.rangeStart; model: kimai.timesheets }
    }

    // Read-only details (double-click an entry)
    Dialog {
        id: detailPopup
        property var info: ({})
        anchors.centerIn: parent; modal: true; standardButtons: Dialog.Close
        title: info.title || ""
        ColumnLayout {
            spacing: 6
            Label { text: detailPopup.info.subtitle || ""; font.bold: true }
            Label {
                text: detailPopup.info.b ? Qt.locale().toString(detailPopup.info.b, "yyyy/MM/dd HH:mm") + " – "
                      + (detailPopup.info.running ? qsTr("running") : Qt.locale().toString(detailPopup.info.e, "yyyy/MM/dd HH:mm")) : ""
            }
            Label { text: "#" + detailPopup.info.id; opacity: 0.6; font.pixelSize: 11 }
            Label { Layout.maximumWidth: 360; wrapMode: Text.WordWrap; text: detailPopup.info.description || qsTr("(no description)") }
        }
    }

    SettingsDialog { id: settings; client: kimai; onSettingsApplied: win.reload() }
}
