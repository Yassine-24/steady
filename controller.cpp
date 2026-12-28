#include "controller.h"
#include <QApplication>
#include <QPainter>
using namespace steady;
QVariantMap Controller::defaults() {
    return {{"strength", 55},  {"horizontal", 100}, {"vertical", 100}, {"precision", false},
            {"protect", true}, {"repeats", false},  {"repeatMs", 85},  {"radius", 5},
            {"algorithm", 0},  {"pauseKey", "S"},   {"dragKey", "D"},  {"results", QVariantList{}},
            {"reduce", false}, {"large", false},    {"theme", 0}};
}
Controller::Controller(bool test, QString storage) : file(storage), testing(test) {
    load();
    label = menu.addAction("Steady");
    label->setEnabled(false);
    menu.addAction("Open Steady", this, &Controller::showWindow);
    menu.addSeparator();
    power = menu.addAction("Enable assistance", this, &Controller::toggle);
    drag = menu.addAction("Drag next item", this, &Controller::arm);
    menu.addSeparator();
    menu.addAction("Quit Steady", qApp, &QApplication::quit);
    QPixmap icon(44, 44);
    icon.fill(Qt::transparent);
    {
        QPainter p(&icon);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(Qt::black, 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(
            QPolygonF{{3, 23}, {11, 23}, {17, 8}, {25, 36}, {31, 19}, {35, 23}, {41, 23}});
    }
    icon.setDevicePixelRatio(2);
    QIcon glyph(icon);
    glyph.setIsMask(true);
    tray.setIcon(glyph);
    tray.setContextMenu(&menu);
    connect(&tray, &QSystemTrayIcon::activated, this, [this](auto reason) {
        if (reason == QSystemTrayIcon::DoubleClick)
            emit showWindow();
    });
    if (!test && QSystemTrayIcon::isSystemTrayAvailable())
        tray.show();
    connect(&poll, &QTimer::timeout, this, &Controller::refresh);
    poll.start(250);
    bind();
    refresh();
    updateTray();
}
Controller::~Controller() { input->stop(); }
void Controller::load() {
    QFile f(file);
    auto data = f.open(QFile::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).toVariant().toMap()
                                        : QVariantMap{};
    if (data["version"].toInt() == 1) {
        auto list = data["profiles"].toMap();
        for (auto i = list.cbegin(); i != list.cend(); ++i) {
            auto row = defaults(), src = i.value().toMap();
            if (src.isEmpty() || i.key().trimmed().isEmpty() || i.key().size() > 26)
                continue;
            for (auto k = row.begin(); k != row.end(); ++k) {
                if (!src.contains(k.key()))
                    continue;
                auto v = src[k.key()];
                if (k.value().typeId() == QMetaType::Int) {
                    int n = v.toInt();
                    if (n >= 0 && n <= 200)
                        k.value() = n;
                } else if (k.value().typeId() == v.typeId())
                    k.value() = v;
            }
            if (row["algorithm"].toInt() > 2 || row["theme"].toInt() > 2)
                continue;
            records[i.key()] = row;
        }
        selected = data["selected"].toString();
    }
    if (!records.contains("Everyday"))
        records["Everyday"] = defaults();
    if (!records.contains(selected))
        selected = "Everyday";
}
void Controller::persist() {
    QDir().mkpath(QFileInfo(file).absolutePath());
    QSaveFile f(file);
    QByteArray data =
        QJsonDocument::fromVariant(
            QVariantMap{{"version", 1}, {"selected", selected}, {"profiles", records}})
            .toJson();
    if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size() || !f.commit())
        emit message("Couldn’t save changes. Check your storage.");
}
Settings Controller::settings() const {
    auto m = cfg();
    Settings s;
    s.strength = m["strength"].toInt() * .01;
    s.horizontal = std::clamp(m["horizontal"].toInt(), 0, 100) * .01;
    s.vertical = std::clamp(m["vertical"].toInt(), 0, 100) * .01;
    s.precision = m["precision"].toBool();
    s.protect = m["protect"].toBool();
    s.repeats = m["repeats"].toBool();
    s.repeatMs = std::clamp(m["repeatMs"].toInt(), 30, 200);
    s.lockRadius = std::clamp(m["radius"].toInt(), 1, 12);
    s.algorithm = m["algorithm"].toInt();
    return s;
}
void Controller::bind() {
    if (testing) {
        bound = true;
        return;
    }
    auto m = cfg();
    bound = input->shortcuts(m["pauseKey"].toString().leftJustified(1).at(0).toLatin1(),
                             m["dragKey"].toString().leftJustified(1).at(0).toLatin1(),
                             [this](bool drag) {
                                 if (drag)
                                     arm();
                                 else
                                     toggle();
                             });
}
void Controller::save() {
    persist();
    input->configure(settings());
    emit changed();
    updateTray();
}
void Controller::set(QString key, QVariant value) {
    auto m = cfg();
    if (!m.contains(key) || m[key] == value)
        return;
    if (key.endsWith("Key")) {
        if (value == m[key == "dragKey" ? "pauseKey" : "dragKey"]) {
            emit message("Choose a different letter for each shortcut.");
            emit changed();
            return;
        }
        auto old = m;
        m[key] = value;
        records[selected] = m;
        bind();
        if (!bound) {
            records[selected] = old;
            bind();
            emit message("Shortcut unavailable. Choose another letter.");
        }
    } else {
        m[key] = value;
        records[selected] = m;
    }
    save();
}
void Controller::choose(QString name) {
    if (!records.contains(name))
        return;
    pause();
    selected = name;
    bind();
    save();
    emit message("Profile selected. Assistance is paused.");
}
void Controller::duplicate(QString name) {
    name = name.trimmed().left(26);
    if (name.isEmpty() || records.keys().contains(name, Qt::CaseInsensitive)) {
        emit message("Choose a new profile name.");
        return;
    }
    auto m = cfg();
    m["results"] = QVariantList{};
    records[name] = m;
    choose(name);
}
void Controller::removeProfile() {
    if (selected != "Everyday") {
        records.remove(selected);
        choose("Everyday");
    }
}
void Controller::reset() {
    pause();
    records[selected] = defaults();
    bind();
    save();
    emit message("Profile reset. Assistance is paused.");
}
QString Controller::status() const {
    switch (state()) {
    case 1:
        return seconds ? "Trial active" : "Active";
    case 2:
        return "Ready to drag";
    case 3:
        return "Dragging";
    default:
        return "Paused";
    }
}
QString Controller::timing() const {
    if (!stats.events)
        return "No events measured yet";
    auto bucket = [](quint64 us) {
        return us > 1000 ? QStringLiteral("≥1 ms") : QStringLiteral("<%1 µs").arg(us);
    };
    return QStringLiteral(
               "%1 events   ·   %2 ms peak   ·   %3 over limit\nMedian %4   ·   95th percentile %5")
        .arg(stats.events)
        .arg(stats.worstNs / 1e6, 0, 'f', 3)
        .arg(stats.breaches)
        .arg(bucket(stats.medianUs), bucket(stats.p95Us));
}
void Controller::updateTray() {
#ifdef Q_OS_MACOS
    const QString modifiers = QStringLiteral("    ⌃⌥");
#else
    const QString modifiers = QStringLiteral("    Ctrl + Alt + ");
#endif
    label->setText(status() + "  ·  " + selected);
    power->setText((state() ? "Pause" : "Enable assistance") + modifiers +
                   cfg()["pauseKey"].toString());
    drag->setEnabled(state() > 0 && !seconds);
    drag->setText((state() > 1 ? "Cancel drag" : "Drag next item") + modifiers +
                  cfg()["dragKey"].toString());
    tray.setToolTip("Steady • " + status());
}
void Controller::refresh() {
    int before = state(), oldSeconds = seconds;
    const auto old = accessState;
    if (!testing)
        accessState = Input::access();
    if (before) {
        stats = input->metrics();
        if (state() == 5) {
            pause();
            emit message("Trial finished. Normal pointer control restored.");
            return;
        }
        if (!permission() || state() == 4 || !state()) {
            pause();
            QString notice = "Assistance stopped. Check permissions and resume when ready.";
            emit message(notice);
            tray.showMessage("Steady paused", notice);
            return;
        }
        if (seconds) {
            seconds = Session::trialSeconds - int(deadline.elapsed() / 1000);
            if (seconds <= 0) {
                pause();
                emit message("Trial finished. Normal pointer control restored.");
                return;
            }
        }
    }
    if (before != state())
        updateTray();
    if (old != accessState || state() || before != state() || oldSeconds != seconds)
        emit live();
}
void Controller::enable(bool trial) {
    if (testing)
        return;
    if (exercising) {
        emit message("Finish the exercise before enabling assistance.");
        return;
    }
    refresh();
    if (!permission()) {
        emit showWindow();
        emit needsAccess();
        return;
    }
    if (!bound) {
        emit showWindow();
        emit message("Set available shortcuts in Settings first.");
        return;
    }
    if (!input->start(settings(), trial)) {
        emit showWindow();
#ifdef Q_OS_MACOS
        emit message("Couldn’t start. Check Accessibility access and reopen Steady.");
#else
        emit message(
            "Couldn’t start pointer assistance. Reopen Steady in a standard desktop session.");
#endif
        return;
    }
    seconds = trial ? Session::trialSeconds : 0;
    deadline.restart();
    stats = input->metrics();
    updateTray();
    emit live();
}
void Controller::pause() {
    input->stop();
    stats = input->metrics();
    stats.state = 0;
    seconds = 0;
    updateTray();
    emit live();
}
void Controller::toggle() {
    if (state())
        pause();
    else
        enable(false);
}
void Controller::arm() {
    if (seconds) {
        emit message("The trial only adjusts movement. Enable assistance to use drag.");
        return;
    }
    if (state())
        input->arm();
    else
        emit message("Enable assistance first.");
}
QVariantList Controller::apply(double x, double y, double seconds, int percent, int algorithm,
                               double hz) {
    auto s = settings();
    s.frequency = hz;
    s.strength = percent * .01;
    if (algorithm >= 0)
        s.algorithm = algorithm;
    auto start = std::chrono::steady_clock::now();
    auto p = preview.process({x, y}, seconds, s);
    return {p.x, p.y,
            std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start)
                .count()};
}
void Controller::sample(double x, double y, double t) {
    if (samples.size() < 4000)
        samples.push_back({{x, y}, t});
}
QVariantMap Controller::fit(double miss, double deviation, double slip) {
    auto a = evaluate(samples, miss, deviation, slip);
    return {{"a", qRound(a.steady * 100)},
            {"b", qRound(a.responsive * 100)},
            {"hz", a.hz},
            {"rms", a.rms},
            {"radius", qRound(a.radius)}};
}
void Controller::saveTrial(QVariantMap r) {
    auto m = cfg();
    auto rows = history();
    r["when"] = QDateTime::currentDateTime().toString("MMM d, h:mm ap");
    rows.prepend(r);
    while (rows.size() > 20)
        rows.removeLast();
    m["results"] = rows;
    records[selected] = m;
    save();
}
void Controller::finish(QVariantMap r) {
    auto m = cfg();
    m["strength"] = r["strength"].toInt();
    if (r["full"].toBool())
        m["radius"] = r["radius"].toInt();
    records[selected] = m;
    saveTrial(r);
    clearSamples();
    emit message("Saved to " + selected + ".");
}
