#include <QJsonDocument>
#include <QtTest>
#include "timesheetmodel.h"

class TstTimesheetModel : public QObject
{
    Q_OBJECT
    static TimesheetEntry mk(int id, const char *b, const char *e)
    {
        TimesheetEntry t;
        t.id = id;
        t.begin = QDateTime::fromString(b, Qt::ISODate);
        t.end = e ? QDateTime::fromString(e, Qt::ISODate) : QDateTime();
        return t;
    }
private slots:
    void overlapColumns()
    {
        QList<TimesheetEntry> v{mk(1, "2026-12-07T09:00:00", "2026-12-07T11:00:00"),
                                mk(2, "2026-12-07T10:00:00", "2026-12-07T11:00:00"),
                                mk(3, "2026-12-07T10:30:00", "2026-12-07T12:00:00"),
                                mk(4, "2026-12-07T13:00:00", "2026-12-07T14:00:00")};
        TimesheetModel::layoutOverlaps(v);
        QCOMPARE(v[0].cols, 3);
        QCOMPARE(v[0].col, 0);
        QCOMPARE(v[1].cols, 3);
        QCOMPARE(v[1].col, 1);
        QCOMPARE(v[2].cols, 3);
        QCOMPARE(v[2].col, 2);
        QCOMPARE(v[3].cols, 1);
        QCOMPARE(v[3].col, 0); // separate cluster
    }
    void touchingEntriesDoNotOverlap()
    {
        QList<TimesheetEntry> v{mk(1, "2026-12-07T09:00:00", "2026-12-07T10:00:00"),
                                mk(2, "2026-12-07T10:00:00", "2026-12-07T11:00:00")};
        TimesheetModel::layoutOverlaps(v);
        QCOMPARE(v[0].cols, 1);
        QCOMPARE(v[1].cols, 1);
    }
    void parsesKimaiJson()
    {
        const auto doc = QJsonDocument::fromJson(
            "{\"id\":7,\"begin\":\"2026-12-07T09:00:00+0900\","
            "\"end\":\"2026-12-07T10:30:00+0900\",\"activity\":{\"id\":1,\"name\":\"Dev\"},"
            "\"project\":{\"id\":2,\"name\":\"P\",\"color\":\"#112233\",\"customer\":{\"name\":"
            "\"C\"}}}");
        const TimesheetEntry e = TimesheetEntry::fromJson(doc.object());
        QCOMPARE(e.id, 7);
        QCOMPARE(e.title, QString("Dev"));
        QCOMPARE(e.subtitle, QString("P / C"));
        QCOMPARE(e.color, QColor("#112233"));
        QCOMPARE(e.begin.toUTC(), QDateTime(QDate(2026, 12, 7), QTime(0, 0), QTimeZone::UTC));
        QCOMPARE(e.begin.secsTo(e.end), 90 * 60);
        QVERIFY(!e.running());
    }
    void runningEntryHasNoEnd()
    {
        const auto doc = QJsonDocument::fromJson(
            "{\"id\":1,\"begin\":\"2026-12-07T09:00:00+0900\",\"end\":null}");
        QVERIFY(TimesheetEntry::fromJson(doc.object()).running());
    }
    void projectFilterRelayoutsVisibleEntries()
    {
        TimesheetEntry a = mk(1, "2026-12-07T09:00:00", "2026-12-07T11:00:00");
        a.subtitle = "A";
        TimesheetEntry b = mk(2, "2026-12-07T10:00:00", "2026-12-07T11:00:00");
        b.subtitle = "B";
        TimesheetModel m;
        m.setEntries({a, b});
        QCOMPARE(m.projects(), QStringList({"A", "B"}));
        QCOMPARE(m.rowCount(), 2);
        QCOMPARE(m.data(m.index(0), TimesheetModel::ColsRole).toInt(), 2);
        m.setProjectFilter("B");
        QCOMPARE(m.rowCount(), 1);
        QCOMPARE(m.data(m.index(0), TimesheetModel::ColsRole).toInt(), 1); // no longer overlapping
        QCOMPARE(m.projects().size(), 2);                                  // list stays complete
        QDateTime bg, en;
        QVERIFY(m.timesOf(1, bg, en)); // hidden entries still addressable
    }
    void setTimesAndLookup()
    {
        TimesheetModel m;
        m.setEntries({mk(1, "2026-12-07T09:00:00", "2026-12-07T10:00:00"),
                      mk(2, "2026-12-07T09:30:00", nullptr)});
        QDateTime b, e;
        QVERIFY(m.timesOf(1, b, e));
        QVERIFY(!m.timesOf(2, b, e)); // running entries are not editable
        QVERIFY(!m.timesOf(99, b, e));
        m.setTimes(1,
                   QDateTime::fromString("2026-12-08T09:00:00", Qt::ISODate),
                   QDateTime::fromString("2026-12-08T10:00:00", Qt::ISODate));
        QVERIFY(m.timesOf(1, b, e));
        QCOMPARE(b.date(), QDate(2026, 12, 8));
    }
};
QTEST_APPLESS_MAIN(TstTimesheetModel)
#include "tst_timesheetmodel.moc"
