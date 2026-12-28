#include "timesheetmodel.h"
#include <algorithm>

static QDateTime parseKimaiDate(const QJsonValue &v)
{
    if (!v.isString())
        return {};
    return QDateTime::fromString(v.toString(), Qt::ISODate).toLocalTime();
}

TimesheetEntry TimesheetEntry::fromJson(const QJsonObject &o)
{
    TimesheetEntry e;
    e.id = o["id"].toInt();
    e.begin = parseKimaiDate(o["begin"]);
    e.end = parseKimaiDate(o["end"]);
    e.description = o["description"].toString();
    // With full=true activity/project are objects; otherwise bare ids.
    const QJsonValue act = o["activity"], prj = o["project"];
    e.title = act.isObject() ? act.toObject()["name"].toString()
                             : QObject::tr("Activity #%1").arg(act.toInt());
    int projectId = 0;
    if (prj.isObject()) {
        const QJsonObject p = prj.toObject();
        projectId = p["id"].toInt();
        e.subtitle = p["name"].toString();
        const QString cust = p["customer"].toObject()["name"].toString();
        if (!cust.isEmpty())
            e.subtitle += " / " + cust;
        if (p["color"].isString())
            e.color = QColor(p["color"].toString());
    } else {
        projectId = prj.toInt();
    }
    if (!e.color.isValid()) // stable fallback colour per project
        e.color = QColor::fromHsl((projectId * 67) % 360, 140, 130);
    return e;
}

void TimesheetModel::layoutOverlaps(QList<TimesheetEntry> &v)
{
    std::sort(v.begin(), v.end(), [](const TimesheetEntry &a, const TimesheetEntry &b) {
        return a.begin != b.begin ? a.begin < b.begin : a.effectiveEnd() > b.effectiveEnd();
    });
    QList<QDateTime> colEnd; // end time of last entry in each column of the cluster
    qsizetype clusterStart = 0;
    QDateTime clusterEnd;
    auto closeCluster = [&](qsizetype upTo) {
        for (qsizetype i = clusterStart; i < upTo; ++i)
            v[i].cols = colEnd.size();
    };
    for (qsizetype i = 0; i < v.size(); ++i) {
        if (i > clusterStart && v[i].begin >= clusterEnd) { // new cluster
            closeCluster(i);
            colEnd.clear();
            clusterStart = i;
            clusterEnd = {};
        }
        int c = 0;
        while (c < colEnd.size() && colEnd[c] > v[i].begin)
            ++c;
        if (c == colEnd.size())
            colEnd.append(QDateTime());
        const QDateTime end = v[i].effectiveEnd();
        colEnd[c] = end;
        v[i].col = c;
        clusterEnd = clusterEnd.isValid() ? std::max(clusterEnd, end) : end;
    }
    closeCluster(v.size());
}

void TimesheetModel::setEntries(QList<TimesheetEntry> entries)
{
    m_all = std::move(entries);
    QStringList projects;
    for (const TimesheetEntry &e : std::as_const(m_all))
        if (!e.subtitle.isEmpty() && !projects.contains(e.subtitle))
            projects << e.subtitle;
    projects.sort(Qt::CaseInsensitive);
    if (projects != m_projects) {
        m_projects = projects;
        emit projectsChanged();
    }
    rebuild();
}

void TimesheetModel::rebuild()
{
    QList<TimesheetEntry> visible;
    for (const TimesheetEntry &e : std::as_const(m_all))
        if (m_filter.isEmpty() || e.subtitle == m_filter)
            visible.append(e);
    layoutOverlaps(visible);
    beginResetModel();
    m_entries = std::move(visible);
    endResetModel();
    ++m_revision;
    emit revisionChanged();
}

void TimesheetModel::setProjectFilter(const QString &f)
{
    if (f == m_filter)
        return;
    m_filter = f;
    emit projectFilterChanged();
    rebuild();
}

bool TimesheetModel::timesOf(int id, QDateTime &begin, QDateTime &end) const
{
    for (const TimesheetEntry &e : m_all)
        if (e.id == id) {
            if (e.running())
                return false;
            begin = e.begin;
            end = e.end;
            return true;
        }
    return false;
}

void TimesheetModel::setTimes(int id, const QDateTime &begin, const QDateTime &end)
{
    for (TimesheetEntry &e : m_all)
        if (e.id == id) {
            e.begin = begin;
            e.end = end;
            rebuild();
            return;
        }
}

QVariant TimesheetModel::data(const QModelIndex &idx, int role) const
{
    if (!idx.isValid() || idx.row() >= m_entries.size())
        return {};
    const TimesheetEntry &e = m_entries[idx.row()];
    switch (role) {
    case IdRole:
        return e.id;
    case BeginRole:
        return e.begin;
    case EndRole:
        return e.effectiveEnd();
    case TitleRole:
        return e.title;
    case SubtitleRole:
        return e.subtitle;
    case DescriptionRole:
        return e.description;
    case ColorRole:
        return e.color;
    case RunningRole:
        return e.running();
    case ColRole:
        return e.col;
    case ColsRole:
        return e.cols;
    }
    return {};
}

QHash<int, QByteArray> TimesheetModel::roleNames() const
{
    return {{IdRole, "entryId"},
            {BeginRole, "begin"},
            {EndRole, "end"},
            {TitleRole, "title"},
            {SubtitleRole, "subtitle"},
            {DescriptionRole, "description"},
            {ColorRole, "eventColor"},
            {RunningRole, "running"},
            {ColRole, "col"},
            {ColsRole, "cols"}};
}

static bool overlapsDay(const TimesheetEntry &e, const QDate &day)
{
    const QDateTime ds(day, QTime(0, 0)), de = ds.addDays(1);
    return e.begin < de && e.effectiveEnd() > ds;
}

int TimesheetModel::countOnDay(const QDate &day) const
{
    return std::count_if(m_entries.cbegin(), m_entries.cend(), [&](const TimesheetEntry &e) {
        return overlapsDay(e, day);
    });
}

QStringList TimesheetModel::titlesOnDay(const QDate &day, int max) const
{
    QStringList out;
    for (const TimesheetEntry &e : m_entries)
        if (out.size() < max && overlapsDay(e, day))
            out << e.begin.toString("HH:mm") + " " + e.title;
    return out;
}
