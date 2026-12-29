#pragma once
#include "platform/input.h"
#include "core/profile.h"
#include <QtCore>
#include <QSystemTrayIcon>
#include <QMenu>
class Controller : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap cfg READ cfg NOTIFY changed)
    Q_PROPERTY(QStringList profiles READ profiles NOTIFY changed)
    Q_PROPERTY(QString profile READ profile NOTIFY changed)
    Q_PROPERTY(QString deviceName READ deviceName NOTIFY changed)
    Q_PROPERTY(QVariantList history READ history NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY live)
    Q_PROPERTY(int state READ state NOTIFY live)
    Q_PROPERTY(int remaining READ remaining NOTIFY live)
    Q_PROPERTY(bool allowed READ permission NOTIFY live)
    Q_PROPERTY(bool needsPosting READ needsPosting NOTIFY live)
    Q_PROPERTY(QString appLocation READ appLocation CONSTANT)
    Q_PROPERTY(QString timing READ timing NOTIFY live)
    Q_PROPERTY(bool reduce READ reduce CONSTANT)
    Q_PROPERTY(bool canHide READ canHide CONSTANT)
    Q_PROPERTY(bool hotkeys READ hotkeys NOTIFY changed)
    std::unique_ptr<Input> input = Input::create();
    QMenu menu;
    QSystemTrayIcon tray;
    QAction *power, *drag, *label;
    QString file, selected = "Everyday";
    QVariantMap records;
    steady::Settings activeSettings;
    QTimer poll;
    QElapsedTimer deadline;
    int seconds = 0;
    bool exercising = false;
    Input::Access accessState = Input::Access::needsAccessibility;
    bool bound = false, testing;
    steady::Filter preview;
    std::vector<steady::Sample> samples;
    int measuredHz100 = 0;
    Input::Metrics stats{};
    void refresh();
    bool save();
    void bind();
    steady::Settings settings() const;
    void updateTray();
    void load();
    bool persist();
    void put(const QString &key, const QVariant &value);

  public:
    Controller(bool testing, QString storage);
    ~Controller();
    static QVariantMap defaults();
    QVariantMap cfg() const;
    QString deviceName() const {
        return cfg().value("device") == "trackpad" ? "Trackpad" : "Mouse";
    }
    QStringList profiles() const { return records.keys(); }
    QString profile() const { return selected; }
    QVariantList history() const { return cfg()["results"].toList(); }
    bool permission() const { return accessState == Input::Access::ready; }
    bool needsPosting() const { return accessState == Input::Access::needsPosting; }
    QString appLocation() const {
        QDir dir(QCoreApplication::applicationDirPath());
#ifdef Q_OS_MACOS
        dir.cdUp();
        dir.cdUp();
#endif
        return QDir::toNativeSeparators(dir.absolutePath());
    }
    Q_INVOKABLE void revealApplication() {
        if (!testing)
            Input::revealApplication();
    }
    Q_INVOKABLE void checkAccess() { refresh(); }
    int remaining() const { return seconds; }
    int state() const { return stats.state; }
    bool canHide() const { return testing || QSystemTrayIcon::isSystemTrayAvailable(); }
    bool hotkeys() const { return bound; }
    bool reduce() const { return Input::reducedMotion(); }
    QString status() const;
    QString timing() const;
    Q_INVOKABLE void set(QString key, QVariant value);
    Q_INVOKABLE void selectDevice(QString device);
    Q_INVOKABLE double nowMs() const {
        using namespace std::chrono;
        return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
    }
    Q_INVOKABLE void choose(QString name);
    Q_INVOKABLE void duplicate(QString name);
    Q_INVOKABLE void removeProfile();
    Q_INVOKABLE void reset();
    Q_INVOKABLE void request() {
        if (!testing)
            Input::request();
    }
    Q_INVOKABLE void enable(bool trial = false);
    Q_INVOKABLE void pause();
    Q_INVOKABLE void arm();
    Q_INVOKABLE void toggle();
    Q_INVOKABLE void session(bool value) {
        exercising = value;
        if (value)
            pause();
    }
    Q_INVOKABLE void resetFilter() { preview.reset(); }
    Q_INVOKABLE QVariantList apply(double x, double y, double seconds, int percent,
                                   int algorithm = -1, double hz = 6);
    Q_INVOKABLE void clearSamples() {
        samples.clear();
        measuredHz100 = 0;
        preview.reset();
    }
    Q_INVOKABLE void sample(double x, double y, double t);
    Q_INVOKABLE QVariantMap fit(double miss, double deviation, double slip);
    Q_INVOKABLE void finish(QVariantMap result);
    Q_INVOKABLE void saveTrial(QVariantMap result);
  signals:
    void changed();
    void live();
    void message(QString text);
    void showWindow();
    void needsAccess(bool trial);
};
