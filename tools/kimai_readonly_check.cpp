// Read-only Kimai connectivity check. Issues at most 3 GET requests, once each.
// No write methods exist in this program. No redirects are followed.
// Env: KIMAI_URL, KIMAI_USER (legacy auth), KIMAI_SECRET (else prompted), KIMAI_BEARER=1 (Bearer auth)
#include <functional>
#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTextStream>
#include <QTimer>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

static QString readSecret()
{
    QTextStream err(stderr), in(stdin);
    err << "API password/token (hidden): " << Qt::flush;
#ifdef Q_OS_WIN
    const HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
    DWORD oldMode = 0;
    const bool tty = GetConsoleMode(h, &oldMode);
    if (tty)
        SetConsoleMode(h, oldMode & ~ENABLE_ECHO_INPUT);
    const QString s = in.readLine();
    if (tty)
        SetConsoleMode(h, oldMode);
#else
    termios oldt{};
    const bool tty = tcgetattr(STDIN_FILENO, &oldt) == 0;
    if (tty) {
        termios t = oldt;
        t.c_lflag &= ~ECHO;
        tcsetattr(STDIN_FILENO, TCSANOW, &t);
    }
    const QString s = in.readLine();
    if (tty)
        tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
#endif
    err << "\n";
    return s;
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QTextStream out(stdout), err(stderr);

    QString base = qEnvironmentVariable("KIMAI_URL");
    const bool bearer = qEnvironmentVariable("KIMAI_BEARER") == "1";
    const QString user = qEnvironmentVariable("KIMAI_USER");
    if (base.isEmpty() || (!bearer && user.isEmpty())) {
        err << "Set KIMAI_URL and KIMAI_USER (or KIMAI_BEARER=1). Secret via KIMAI_SECRET or "
               "prompt.\n";
        return 2;
    }
    while (base.endsWith('/'))
        base.chop(1);
    if (base.startsWith("http://") && !QUrl(base).host().startsWith("127."))
        err << "WARNING: plain http - credentials are sent unencrypted.\n";
    QString secret = qEnvironmentVariable("KIMAI_SECRET");
    if (secret.isEmpty())
        secret = readSecret();

    QNetworkAccessManager nam;
    nam.setRedirectPolicy(QNetworkRequest::ManualRedirectPolicy);

    // Fixed allow-list of read-only endpoints, run sequentially, stop on first failure.
    const QStringList paths = {"/api/version", "/api/users/me", "/api/timesheets?size=1"};
    int idx = 0, rc = 0;

    std::function<void()> next = [&] {
        if (idx >= paths.size()) {
            app.quit();
            return;
        }
        const QString path = paths[idx];
        QNetworkRequest req(QUrl(base + path));
        req.setRawHeader("Accept", "application/json");
        req.setTransferTimeout(10000);
        if (bearer)
            req.setRawHeader("Authorization", "Bearer " + secret.toUtf8());
        else {
            req.setRawHeader("X-AUTH-USER", user.toUtf8());
            req.setRawHeader("X-AUTH-TOKEN", secret.toUtf8());
        }
        QNetworkReply *r = nam.get(req);
        QObject::connect(r, &QNetworkReply::finished, &app, [&, r, path] {
            r->deleteLater();
            const int code = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const QString p = path.section('?', 0, 0);
            if (r->error() != QNetworkReply::NoError || code != 200) {
                out << "FAIL " << p << " : HTTP " << code << " (" << r->errorString() << ")\n";
                rc = 1;
                app.quit();
                return;
            }
            const QByteArray body = r->readAll();
            if (idx == 0)
                out << "OK   " << p << " : Kimai "
                    << QJsonDocument::fromJson(body).object()["version"].toString() << "\n";
            else if (idx == 1)
                out << "OK   " << p << " : authenticated\n";
            else
                out << "OK   " << p << " : total entries visible = "
                    << QString::fromUtf8(r->rawHeader("X-Total-Count")) << "\n";
            ++idx;
            next();
        });
    };
    QTimer::singleShot(0, &app, next);
    app.exec();
    secret.fill(QChar(0));
    return rc;
}
