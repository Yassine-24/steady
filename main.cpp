#include "controller.h"
#include "rendering.h"
#include <QApplication>
#include <QFileOpenEvent>
#include <QLocalServer>
#include <QLocalSocket>
#include <QMessageBox>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <cstdio>

namespace {
// A second launch may only ask to show the window. No commands, profile
// contents, or input events are ever read from the local socket.
QString endpoint(qint64 pid, bool test) {
    return QString(test ? "steady-test-%1" : "steady-open-%1").arg(pid);
}
bool requestWindow(qint64 pid, bool test) {
    QLocalSocket client;
    client.connectToServer(endpoint(pid, test));
    return client.waitForConnected(500);
}
class Reopen final : public QObject {
    Controller &controller;

  public:
    explicit Reopen(Controller &owner) : controller(owner) {}
    bool eventFilter(QObject *receiver, QEvent *e) override {
        if (receiver != qApp || e->type() != QEvent::FileOpen)
            return false;
        emit controller.showWindow();
        return true;
    }
};
} // namespace

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    configureRendering();
    app.setApplicationName("Steady");
    app.setApplicationVersion("0.2.0");
    app.setOrganizationName("Steady");
    app.setWindowIcon(QIcon(":/assets/logo.svg"));
    app.setQuitOnLastWindowClosed(!QSystemTrayIcon::isSystemTrayAvailable());
    QQuickStyle::setStyle("Basic");
    const auto args = app.arguments();
    const bool windowCheck = args.contains("--window-check");
    bool test = windowCheck || args.contains("--check") || args.contains("--gallery");
    QTemporaryDir temp;
    auto dir =
        test ? temp.path() : QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dir.isEmpty() || !QDir().mkpath(dir)) {
        if (!test)
            QMessageBox::critical(nullptr, "Steady couldn't open",
                                  "Check that you can write to your app data folder.");
        return 1;
    }
    QLockFile guard(dir + "/instance.lock");
    guard.setStaleLockTime(0);
    if (!test && !guard.tryLock(100)) {
        if (guard.error() == QLockFile::LockFailedError) {
            qint64 pid = 0;
            QString host, name;
            if (guard.getLockInfo(&pid, &host, &name) && pid > 0 && requestWindow(pid, false))
                return 0;
            QMessageBox::information(nullptr, "Steady is already running",
                                     "Choose Open Steady from the waveform menu. To switch to this "
                                     "copy, choose Quit Steady there first, then reopen this app.");
        } else {
            QMessageBox::critical(nullptr, "Steady couldn't open",
                                  "Check that you can write to your app data folder.");
        }
        return 1;
    }
    QLocalServer reopen;
    reopen.setSocketOptions(QLocalServer::UserAccessOption);
    if ((!test || windowCheck) && !reopen.listen(endpoint(app.applicationPid(), windowCheck))) {
        qWarning() << "Unable to listen for a second launch:" << reopen.errorString();
        if (windowCheck)
            return 1;
    }
    if (windowCheck)
        app.setQuitOnLastWindowClosed(false);
    // Keep the original preview's data intact, including on downgrade.
    const auto profilePath = dir + "/profiles-v2.json";
    if (!test && !QFile::exists(profilePath) && QFile::exists(dir + "/profiles.json") &&
        !QFile::copy(dir + "/profiles.json", profilePath)) {
        QMessageBox::critical(nullptr, "Steady couldn't import your settings",
                              "Your original profiles are unchanged. Check your storage and app "
                              "data folder permissions, then reopen Steady.");
        return 1;
    }
    Controller controller(test, profilePath);
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("bridge", &controller);
    bool errors = false;
    QObject::connect(&engine, &QQmlEngine::warnings, &app, [&](const auto &) { errors = true; });
    engine.load(QUrl("qrc:/ui/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    Reopen fileOpen(controller);
    if (!test || windowCheck) {
        app.installEventFilter(&fileOpen);
        auto reveal = [&] {
            while (auto *client = reopen.nextPendingConnection()) {
                client->close();
                client->deleteLater();
                emit controller.showWindow();
            }
        };
        QObject::connect(&reopen, &QLocalServer::newConnection, &controller, reveal);
        reveal();
    }
#ifdef Q_OS_MACOS
    // Finder and the Dock can reactivate the existing process without
    // creating a second one. Keep menu-bar actions from reopening it.
    if (!test)
        QObject::connect(
            &app, &QApplication::applicationStateChanged, window,
            [window, &controller](Qt::ApplicationState state) {
                if (state == Qt::ApplicationActive && !QApplication::activePopupWidget() &&
                    (!window->isVisible() || window->windowState() == Qt::WindowMinimized))
                    emit controller.showWindow();
            });
#endif
    // The menu bar can outlive the window for hours. Let the render loop drop
    // its scene and GPU buffers once the surface has gone away.
    window->setPersistentSceneGraph(false);
    window->setPersistentGraphics(false);
    QObject::connect(window, &QWindow::visibleChanged, window, [window](bool visible) {
        if (!visible)
            window->releaseResources();
    });
    if (QGuiApplication::platformName() == "cocoa")
        Input::appearance(reinterpret_cast<void *>(window->winId()));
    QObject::connect(&app, &QApplication::aboutToQuit, &controller, &Controller::pause);
    bool framePresented = false;
    if (windowCheck) {
        // A disposable session to check the menu bar workflow without touching system input.
        QObject::connect(
            window, &QQuickWindow::frameSwapped, &app, [&] { framePresented = true; },
            Qt::QueuedConnection);
        auto timer = new QTimer(&app);
        QObject::connect(timer, &QTimer::timeout, &app, [&, phase = 0]() mutable {
            if (phase == 0 || phase == 2 || phase == 4) {
                if (!window->isVisible() || !framePresented)
                    errors = true;
            } else if (window->isVisible()) {
                errors = true;
            }
            const char *labels[] = {"overview", "closed", "lab", "closed again", "restored"};
            std::printf("phase: %s\n", labels[phase]);
            std::fflush(stdout);
            QTimer::singleShot(800, &app, [&, step = phase] {
                if (step == 4) {
                    if (errors)
                        app.exit(2);
                    else {
                        QTimer::singleShot(600, &app, [] { QCoreApplication::exit(3); });
                        QCoreApplication::quit();
                    }
                } else if (step % 2 == 0) {
                    window->close();
                } else {
                    window->setProperty("page", step == 1 ? 4 : 0);
                    framePresented = false;
                    if (step == 1) {
                        QFileOpenEvent open(QString{});
                        QCoreApplication::sendEvent(&app, &open);
                    } else if (!requestWindow(app.applicationPid(), true)) {
                        app.exit(2);
                    }
                }
            });
            ++phase;
        });
        timer->start(2200);
    } else if (test) {
        const bool gallery = args.contains("--gallery");
        if (args.contains("--light"))
            controller.set("theme", 1);
        if (args.contains("--dark"))
            controller.set("theme", 2);
        if (args.contains("--large"))
            controller.set("large", true);
        if (args.contains("--trackpad"))
            controller.selectDevice("trackpad");
        if (args.contains("--small"))
            window->resize(window->minimumSize());
        auto timer = new QTimer(&app);
        QObject::connect(timer, &QTimer::timeout, &app, [&, gallery, i = 0]() mutable {
            if (gallery &&
                !window->grabWindow().save(QString("%1/view-%2.png").arg(args.last()).arg(i)))
                errors = true;
            if (++i == 8) {
                app.exit(errors ? 2 : 0);
                return;
            }
            window->setProperty("page", i);
        });
        timer->start(gallery ? 450 : 140);
    }
    return app.exec();
}
