import QtQuick
import QtQuick.Controls

// Month grid (weeks start Monday). `monthStart` = first day of the month.
Item {
    id: root
    property date monthStart
    property var model
    readonly property date gridStart: {
        const off = (monthStart.getDay() + 6) % 7
        return new Date(monthStart.getFullYear(), monthStart.getMonth(), 1 - off)
    }
    SystemPalette { id: pal }
    Rectangle { anchors.fill: parent; color: pal.base }

    Grid {
        anchors.fill: parent
        columns: 7
        Repeater {
            model: 42
            Rectangle {
                readonly property date day: new Date(root.gridStart.getFullYear(), root.gridStart.getMonth(), root.gridStart.getDate() + index)
                readonly property bool inMonth: day.getMonth() === root.monthStart.getMonth()
                readonly property bool isToday: day.toDateString() === new Date().toDateString()
                // Re-evaluates whenever the model is replaced (revision changes).
                readonly property var titles: { root.model.revision; return root.model.titlesOnDay(day, 4) }
                readonly property int total: { root.model.revision; return root.model.countOnDay(day) }
                width: root.width / 7; height: root.height / 6
                color: isToday ? Qt.lighter(pal.highlight, 1.9) : (inMonth ? pal.base : pal.window)
                border.color: pal.midlight
                Column {
                    anchors { fill: parent; margins: 3 }
                    Label { text: parent.parent.day.getDate(); font.bold: parent.parent.isToday
                            opacity: parent.parent.inMonth ? 1 : 0.5 }
                    Repeater {
                        model: parent.parent.titles
                        Label { width: parent.width; elide: Text.ElideRight; font.pixelSize: 11; text: modelData }
                    }
                    Label {
                        visible: parent.parent.total > 4; font.pixelSize: 11; opacity: 0.7
                        text: qsTr("+%1 more").arg(parent.parent.total - 4)
                    }
                }
            }
        }
    }
}
