#include <QGuiApplication>
#include <QMouseEvent>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QTimer>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setOrganizationName("KimaiCalendar");
    app.setApplicationName("KimaiCalendar");

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        [] { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
    engine.loadFromModule("KimaiCalendar", "Main");
#ifdef KIMAI_DEV_HOOKS
    // Dev aids (env-gated, compiled only with -DKIMAI_DEV_HOOKS=ON):
    //  KIMAI_DRAG="x0,y0,x1,y1"  synthetic left-button drag at t=2s (KIMAI_DRAG_HOLD=1: no release)
    //  KIMAI_SCREENSHOT=<png>    save the window, then quit
    auto quickWindow = [&engine] {
        return qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
    };
    const QStringList drag = qEnvironmentVariable("KIMAI_DRAG").split(',');
    if (drag.size() == 4) {
        QTimer::singleShot(2000, &app, [=] {
            QQuickWindow *w = quickWindow();
            if (!w)
                return;
            const QPointF p0(drag[0].toDouble(), drag[1].toDouble()),
                p1(drag[2].toDouble(), drag[3].toDouble());
            auto send = [w](QEvent::Type t, QPointF p, Qt::MouseButton b, Qt::MouseButtons bs) {
                QMouseEvent e(t, p, w->mapToGlobal(p), b, bs, Qt::NoModifier);
                QCoreApplication::sendEvent(w, &e);
            };
            send(QEvent::MouseButtonPress, p0, Qt::LeftButton, Qt::LeftButton);
            for (int i = 1; i <= 10; ++i)
                send(QEvent::MouseMove, p0 + (p1 - p0) * i / 10.0, Qt::NoButton, Qt::LeftButton);
            if (qEnvironmentVariable("KIMAI_DRAG_HOLD") != "1")
                send(QEvent::MouseButtonRelease, p1, Qt::LeftButton, Qt::NoButton);
        });
    }
    if (const QString shot = qEnvironmentVariable("KIMAI_SCREENSHOT"); !shot.isEmpty()) {
        QTimer::singleShot(drag.size() == 4 ? 5000 : 2500, &app, [=] {
            if (QQuickWindow *w = quickWindow())
                w->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }
#endif
    return app.exec();
}
