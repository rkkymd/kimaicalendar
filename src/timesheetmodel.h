#pragma once
#include <QAbstractListModel>
#include <QColor>
#include <QDate>
#include <QDateTime>
#include <QJsonObject>
#include <QtQml/qqmlregistration.h>

struct TimesheetEntry
{
    int id = 0;
    QDateTime begin;
    QDateTime end;    // invalid => timer still running
    QString title;    // activity
    QString subtitle; // project / customer
    QString description;
    QColor color;
    int col = 0, cols = 1; // overlap layout (computed by the model)

    bool running() const { return !end.isValid(); }
    QDateTime effectiveEnd() const { return running() ? QDateTime::currentDateTime() : end; }
    static TimesheetEntry fromJson(const QJsonObject &o);
};

class TimesheetModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("owned by KimaiClient")
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)
    Q_PROPERTY(QStringList projects READ projects NOTIFY projectsChanged)
    // Empty = show all. Matches TimesheetEntry::subtitle ("Project / Customer").
    Q_PROPERTY(
        QString projectFilter READ projectFilter WRITE setProjectFilter NOTIFY projectFilterChanged)
public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        BeginRole,
        EndRole,
        TitleRole,
        SubtitleRole,
        DescriptionRole,
        ColorRole,
        RunningRole,
        ColRole,
        ColsRole
    };
    explicit TimesheetModel(QObject *parent = nullptr)
        : QAbstractListModel(parent)
    {}

    int rowCount(const QModelIndex &p = {}) const override
    {
        return p.isValid() ? 0 : m_entries.size();
    }
    QVariant data(const QModelIndex &idx, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int revision() const { return m_revision; }
    QStringList projects() const { return m_projects; }
    QString projectFilter() const { return m_filter; }
    void setProjectFilter(const QString &f);
    void setEntries(QList<TimesheetEntry> entries);
    // Looks up a stopped (not running) entry; returns false if unknown or running.
    bool timesOf(int id, QDateTime &begin, QDateTime &end) const;
    // Changes begin/end of one entry and re-lays-out overlaps.
    void setTimes(int id, const QDateTime &begin, const QDateTime &end);

    Q_INVOKABLE int countOnDay(const QDate &day) const;
    Q_INVOKABLE QStringList titlesOnDay(const QDate &day, int max) const;

    // Assigns side-by-side columns to overlapping entries. Public for unit tests.
    static void layoutOverlaps(QList<TimesheetEntry> &entries);

signals:
    void revisionChanged();
    void projectsChanged();
    void projectFilterChanged();

private:
    void rebuild();

    QList<TimesheetEntry> m_all;     // everything loaded
    QList<TimesheetEntry> m_entries; // filtered + laid out (what views see)
    QStringList m_projects;
    QString m_filter;
    int m_revision = 0;
};
