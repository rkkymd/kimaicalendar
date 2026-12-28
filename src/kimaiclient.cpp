#include "kimaiclient.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QSettings>
#include <QUrlQuery>

namespace {
constexpr int kPageSize = 200;
constexpr int kMaxPages = 20;
} // namespace

KimaiClient::KimaiClient(QObject *parent)
    : QObject(parent)
{
    QSettings s; // secret is intentionally not stored
    m_baseUrl = s.value("baseUrl").toString();
    m_user = s.value("user").toString();
    m_useBearer = s.value("useBearer", true)
                      .toBool(); // Kimai 2.71.0: legacy X-AUTH-* rejected, Bearer verified
    m_refreshSeconds = s.value("refreshSeconds", 60).toInt();
    // Development convenience; env overrides stored values.
    if (qEnvironmentVariableIsSet("KIMAI_URL"))
        m_baseUrl = qEnvironmentVariable("KIMAI_URL");
    if (qEnvironmentVariableIsSet("KIMAI_USER"))
        m_user = qEnvironmentVariable("KIMAI_USER");
    if (qEnvironmentVariableIsSet("KIMAI_SECRET"))
        m_secret = qEnvironmentVariable("KIMAI_SECRET");
    if (qEnvironmentVariableIsSet("KIMAI_BEARER"))
        m_useBearer = qEnvironmentVariable("KIMAI_BEARER") == "1";
    m_allowWrites = qEnvironmentVariable("KIMAI_ALLOW_WRITE") == "1";
    m_nam.setRedirectPolicy(QNetworkRequest::ManualRedirectPolicy); // don't leak auth headers
}

void KimaiClient::saveSettings() const
{
    QSettings s;
    s.setValue("baseUrl", m_baseUrl);
    s.setValue("user", m_user);
    s.setValue("useBearer", m_useBearer);
    s.setValue("refreshSeconds", m_refreshSeconds);
}

QNetworkRequest KimaiClient::makeRequest(const QString &pathAndQuery) const
{
    QString base = m_baseUrl;
    while (base.endsWith('/'))
        base.chop(1);
    QNetworkRequest req(QUrl(base + pathAndQuery));
    req.setRawHeader("Accept", "application/json");
    req.setTransferTimeout(15000);
    if (m_useBearer) {
        req.setRawHeader("Authorization", "Bearer " + m_secret.toUtf8());
    } else {
        req.setRawHeader("X-AUTH-USER", m_user.toUtf8());
        req.setRawHeader("X-AUTH-TOKEN", m_secret.toUtf8());
    }
    return req;
}

void KimaiClient::setStatus(const QString &s)
{
    m_status = s;
    emit statusChanged();
}

static QString describeError(QNetworkReply *r)
{
    return QObject::tr("Error: %1 (HTTP %2)")
        .arg(r->errorString())
        .arg(r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt());
}

void KimaiClient::testConnection()
{
    setStatus(tr("Connecting..."));
    QNetworkReply *reply = m_nam.get(makeRequest("/api/version"));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            setStatus(describeError(reply));
            return;
        }
        const QString ver =
            QJsonDocument::fromJson(reply->readAll()).object()["version"].toString();
        setStatus(tr("Connected: Kimai %1").arg(ver));
    });
}

void KimaiClient::loadTimesheets(const QDateTime &from, const QDateTime &to)
{
    if (m_baseUrl.isEmpty()) {
        setStatus(tr("Not configured"));
        return;
    }
    ++m_seq; // invalidate in-flight replies before aborting
    if (m_activeReply)
        m_activeReply->abort(); // superseded by a newer range
    m_pending.clear();
    m_loading = true;
    emit loadingChanged();
    emit busyChanged();
    fetchPage(m_seq, from, to, 1);
}

void KimaiClient::fetchPage(int seq, const QDateTime &from, const QDateTime &to, int page)
{
    QUrlQuery q;
    q.addQueryItem("begin", from.toString("yyyy-MM-ddTHH:mm:ss"));
    q.addQueryItem("end", to.toString("yyyy-MM-ddTHH:mm:ss"));
    q.addQueryItem("full", "true");
    q.addQueryItem("size", QString::number(kPageSize));
    q.addQueryItem("page", QString::number(page));
    QNetworkReply *reply = m_nam.get(
        makeRequest("/api/timesheets?" + q.toString(QUrl::FullyEncoded)));
    m_activeReply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, seq, from, to, page] {
        reply->deleteLater();
        if (seq != m_seq)
            return; // stale
        auto finish = [this] {
            m_loading = false;
            emit loadingChanged();
            emit busyChanged();
        };
        if (reply->error() != QNetworkReply::NoError) {
            setStatus(describeError(reply));
            finish();
            return;
        }
        for (const QJsonValue &v : QJsonDocument::fromJson(reply->readAll()).array())
            m_pending.append(TimesheetEntry::fromJson(v.toObject()));
        const int pages = reply->rawHeader("X-Total-Pages").toInt();
        if (page < pages && page < kMaxPages) {
            fetchPage(seq, from, to, page + 1);
            return;
        }
        m_model.setEntries(std::move(m_pending));
        m_pending.clear();
        setStatus(tr("Loaded %1 entries").arg(m_model.rowCount()));
        finish();
    });
}

bool KimaiClient::guardWrite(WriteOperation op, int id)
{
    if (opAllowed(op))
        return true;
    const QString msg = !m_allowWrites ? tr("Read-only mode: writing to Kimai is disabled")
                                       : tr("This kind of change is not enabled");
    setStatus(msg);
    emit updateFailed(id, msg);
    return false;
}

void KimaiClient::updateTimesheet(int id, const QDateTime &begin, const QDateTime &end)
{
    auto fail = [&](const QString &msg) {
        setStatus(msg);
        emit updateFailed(id, msg);
    };
    if (!guardWrite(OpUpdate, id))
        return;
    if (m_updating.contains(id)) {
        fail(tr("Previous update still in progress"));
        return;
    }
    if (!begin.isValid() || !end.isValid() || end <= begin) {
        fail(tr("Invalid time range"));
        return;
    }
    QDateTime oldBegin, oldEnd;
    if (!m_model.timesOf(id, oldBegin, oldEnd)) {
        fail(tr("Entry not editable (running or unknown)"));
        return;
    }

    m_model.setTimes(id, begin, end); // optimistic
    m_updating.insert(id);
    emit busyChanged();

    // Only begin/end are sent (local time, Kimai's HTML5 datetime format).
    const QJsonObject body{{"begin", begin.toString("yyyy-MM-ddTHH:mm:ss")},
                           {"end", end.toString("yyyy-MM-ddTHH:mm:ss")}};
    QNetworkRequest req = makeRequest(QString("/api/timesheets/%1").arg(id));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    QNetworkReply *reply = m_nam.sendCustomRequest(
        req, "PATCH", QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, id, oldBegin, oldEnd] {
        reply->deleteLater();
        m_updating.remove(id);
        emit busyChanged();
        if (reply->error() != QNetworkReply::NoError) {
            m_model.setTimes(id, oldBegin, oldEnd); // roll back
            const QString msg = tr("Update failed, reverted: %1").arg(describeError(reply));
            setStatus(msg);
            emit updateFailed(id, msg);
            return;
        }
        // Trust the server's stored values.
        const TimesheetEntry saved = TimesheetEntry::fromJson(
            QJsonDocument::fromJson(reply->readAll()).object());
        if (saved.begin.isValid() && saved.end.isValid())
            m_model.setTimes(id, saved.begin, saved.end);
        setStatus(tr("Saved #%1").arg(id));
    });
}
