#pragma once
#include <QDateTime>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QtQml/qqmlregistration.h>
#include "timesheetmodel.h"

// Kimai REST API client. Writes (PATCH of begin/end only) are refused unless allowWrites is set.
// Auth: legacy X-AUTH-USER/X-AUTH-TOKEN or Bearer.
class KimaiClient : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString baseUrl MEMBER m_baseUrl NOTIFY configChanged)
    Q_PROPERTY(QString user MEMBER m_user NOTIFY configChanged)
    Q_PROPERTY(QString secret MEMBER m_secret NOTIFY configChanged) // never persisted
    Q_PROPERTY(bool useBearer MEMBER m_useBearer NOTIFY configChanged)
    // Session-only safety switch; never persisted. Default off (env KIMAI_ALLOW_WRITE=1 for dev).
    Q_PROPERTY(bool allowWrites MEMBER m_allowWrites NOTIFY allowWritesChanged)
    // Which operations the user switched on this session (bitmask of WriteOperation).
    Q_PROPERTY(int enabledOps MEMBER m_enabledOps NOTIFY allowWritesChanged)
    Q_PROPERTY(bool canUpdate READ canUpdate NOTIFY allowWritesChanged)
    Q_PROPERTY(bool canCreate READ canCreate NOTIFY allowWritesChanged)
    Q_PROPERTY(bool canDelete READ canDelete NOTIFY allowWritesChanged)
    Q_PROPERTY(int refreshSeconds MEMBER m_refreshSeconds NOTIFY configChanged) // 0 = off
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)                          // loading or saving
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(TimesheetModel *timesheets READ timesheets CONSTANT)

public:
    // Kinds of write operations. Each must be (1) implemented, (2) listed in kImplementedOps and
    // (3) switched on by the user before it can run -- see guardWrite(). Only OpUpdate exists today.
    enum WriteOperation { OpUpdate = 1, OpCreate = 2, OpDelete = 4 };
    Q_ENUM(WriteOperation)
    static constexpr int kImplementedOps = OpUpdate;

    explicit KimaiClient(QObject *parent = nullptr);
    QString status() const { return m_status; }
    bool loading() const { return m_loading; }
    bool busy() const { return m_loading || !m_updating.isEmpty(); }
    bool canUpdate() const { return opAllowed(OpUpdate); }
    bool canCreate() const { return opAllowed(OpCreate); }
    bool canDelete() const { return opAllowed(OpDelete); }
    TimesheetModel *timesheets() { return &m_model; }

    Q_INVOKABLE void testConnection();
    // Loads timesheets overlapping [from, to). Replaces the model on success.
    Q_INVOKABLE void loadTimesheets(const QDateTime &from, const QDateTime &to);
    Q_INVOKABLE void saveSettings() const;
    // Moves/resizes a stopped timesheet. Optimistic: the model changes immediately and is
    // rolled back (updateFailed) if the server rejects the PATCH.
    Q_INVOKABLE void updateTimesheet(int id, const QDateTime &begin, const QDateTime &end);
    Q_INVOKABLE void notify(const QString &message) { setStatus(message); }

signals:
    void configChanged();
    void statusChanged();
    void loadingChanged();
    void allowWritesChanged();
    void busyChanged();
    void updateFailed(int id, const QString &message);

private:
    QNetworkRequest makeRequest(const QString &pathAndQuery) const;
    void setStatus(const QString &s);
    bool opAllowed(WriteOperation op) const
    {
        return m_allowWrites && (m_enabledOps & op & kImplementedOps);
    }
    // Single choke point for every write: refuses unless the master switch AND the operation are on.
    bool guardWrite(WriteOperation op, int id);
    void fetchPage(int seq, const QDateTime &from, const QDateTime &to, int page);

    QNetworkAccessManager m_nam;
    TimesheetModel m_model;
    QString m_baseUrl, m_user, m_secret, m_status;
    bool m_useBearer = false, m_loading = false, m_allowWrites = false;
    int m_enabledOps = OpUpdate, m_refreshSeconds = 60;
    QSet<int> m_updating;
    int m_seq = 0;
    QList<TimesheetEntry> m_pending;
    QPointer<QNetworkReply> m_activeReply;
};
