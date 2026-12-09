#include "backend.h"

#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QGuiApplication>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkInterface>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>

namespace {

QString defaultConfigPath() {
    return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + "/wayvnc/config";
}

QString defaultSettingsPath() {
    return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + "/pult/settings.ini";
}

QString lastLine(const QString &text) {
    const QStringList lines = text.split('\n', Qt::SkipEmptyParts);
    return lines.isEmpty() ? QString() : lines.constLast().trimmed();
}

QString tailscaleIpv4(const QJsonObject &status) {
    const QJsonArray addresses = status.value("Self").toObject().value("TailscaleIPs").toArray();
    for (const QJsonValue &value : addresses)
        if (!value.toString().contains(':'))
            return value.toString();
    return {};
}

} // namespace

Backend::Backend(QObject *parent)
    : Backend(defaultConfigPath(), QStandardPaths::findExecutable("wayvnc"),
              QStandardPaths::findExecutable("tailscale"), {}, parent) {}

Backend::Backend(const QString &configPath, const QString &wayvnc, const QString &tailscale,
                 const QString &settingsPath, QObject *parent)
    : QObject(parent), m_configPath(configPath), m_wayvnc(wayvnc), m_tailscale(tailscale),
      m_settingsPath(settingsPath.isEmpty() ? defaultSettingsPath() : settingsPath) {
    m_installed = !m_wayvnc.isEmpty() && QFileInfo(m_wayvnc).isExecutable();
    m_tailscaleInstalled = !m_tailscale.isEmpty() && QFileInfo(m_tailscale).isExecutable();

    loadSettings();
    m_runningGameMode = m_gameMode;
    loadConfig();
    updateAddress();

    // An editor or the setup script may replace the file, which drops the watch.
    m_watcher = new QFileSystemWatcher(this);
    if (QFileInfo::exists(m_configPath))
        m_watcher->addPath(m_configPath);
    connect(m_watcher, &QFileSystemWatcher::fileChanged, this, [this] {
        if (QFileInfo::exists(m_configPath) && !m_watcher->files().contains(m_configPath))
            m_watcher->addPath(m_configPath);
        loadConfig();
    });

    m_poll.setInterval(2000);
    connect(&m_poll, &QTimer::timeout, this, &Backend::refreshLocal);

    refreshLocal();
    refreshTailscale();
}

void Backend::toggle() {
    if (m_running)
        stop();
    else
        start();
}

void Backend::start() {
    if (m_running || !m_installed || !m_configured) {
        if (!m_installed || !m_configured)
            setStartFailed(true);
        return;
    }
    launch();
}

void Backend::launch() {
    if (!m_installed || !m_configured) {
        setStartFailed(true);
        return;
    }

    setStartFailed(false);
    m_starting = true;

    QStringList arguments{"-r"};
    if (m_gameMode)
        arguments << "-f" << "60" << "-g";

    m_runningGameMode = m_gameMode;
    if (!QProcess::startDetached(m_wayvnc, arguments, QDir::homePath())) {
        m_starting = false;
        setStartFailed(true);
        return;
    }
    emit restartNeededChanged();
    // Give wayvnc a moment to bind its port, then see whether it survived.
    QTimer::singleShot(900, this, &Backend::refreshLocal);
}

void Backend::stop() {
    setStartFailed(false);
    auto *process = new QProcess(this);
    connect(process, &QProcess::finished, this, [this, process] {
        process->deleteLater();
        QTimer::singleShot(200, this, &Backend::refreshLocal);
    });
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        process->deleteLater();
        setStartFailed(true);
    });
    process->start("pkill", {"-x", "wayvnc"});
}

void Backend::restart() {
    if (!m_running) {
        start();
        return;
    }
    stop();
    QTimer::singleShot(450, this, &Backend::launch);
}

void Backend::setGameMode(bool on) {
    if (on == m_gameMode)
        return;
    m_gameMode = on;
    QSettings(m_settingsPath, QSettings::IniFormat).setValue("gameMode", on);
    emit gameModeChanged();
    emit restartNeededChanged();
}

bool Backend::restartNeeded() const {
    return m_running && m_runningGameMode != m_gameMode;
}

void Backend::refresh() {
    refreshLocal();
    refreshTailscale();
}

void Backend::refreshLocal() {
    updateAddress();
    checkRunning();
}

void Backend::checkRunning() {
    if (m_check)
        return;

    m_check = new QProcess(this);
    connect(m_check, &QProcess::finished, this, [this](int code) {
        const QByteArray out = m_check->readAllStandardOutput();
        m_check->deleteLater();
        m_check = nullptr;
        setRunning(code == 0 && !out.trimmed().isEmpty());
        if (m_starting) {
            m_starting = false;
            if (!m_running)
                setStartFailed(true);
        }
    });
    connect(m_check, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        m_check->deleteLater();
        m_check = nullptr;
        setRunning(false);
        if (m_starting) {
            m_starting = false;
            setStartFailed(true);
        }
    });
    m_check->start("pgrep", {"-x", "wayvnc"});
}

void Backend::setActive(bool active) {
    if (active) {
        refreshLocal();
        refreshTailscale();
        m_poll.start();
    } else {
        m_poll.stop();
    }
}

void Backend::copyAddress() {
    QGuiApplication::clipboard()->setText(m_address);
    emit copied();
}

void Backend::copyPassword() {
    QGuiApplication::clipboard()->setText(m_password);
    emit copied();
}

void Backend::copyTailscale() {
    QGuiApplication::clipboard()->setText(m_tailscaleAddress);
    emit copied();
}

void Backend::loadSettings() {
    m_gameMode = QSettings(m_settingsPath, QSettings::IniFormat).value("gameMode", false).toBool();
}

void Backend::loadConfig() {
    QString username;
    QString password;
    int port = 5900;

    QFile file(m_configPath);
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        while (!file.atEnd()) {
            const QString line = QString::fromUtf8(file.readLine()).trimmed();
            if (line.isEmpty() || line.startsWith('#'))
                continue;
            const qsizetype equals = line.indexOf('=');
            if (equals < 0)
                continue;
            const QString key = line.left(equals).trimmed();
            QString value = line.mid(equals + 1).trimmed();
            if (value.size() >= 2
                && ((value.startsWith('"') && value.endsWith('"')) || (value.startsWith('\'') && value.endsWith('\''))))
                value = value.mid(1, value.size() - 2);

            if (key == "username") {
                username = value;
            } else if (key == "password") {
                password = value;
            } else if (key == "port") {
                bool ok = false;
                const int parsed = value.toInt(&ok);
                if (ok && parsed > 0 && parsed < 65536)
                    port = parsed;
            }
        }
    }

    const bool configured = !password.isEmpty();
    if (username == m_username && password == m_password && port == m_port && configured == m_configured)
        return;

    m_username = username;
    m_password = password;
    m_port = port;
    m_configured = configured;
    updateAddress();
    emit configChanged();
    refreshTailscale();
}

void Backend::updateAddress() {
    QString host = "127.0.0.1";
    int best = 99;
    const QStringList ignored{"warp", "tailscale", "tun", "tap", "docker", "veth", "br-", "virbr", "zt"};

    for (const QNetworkInterface &interface : QNetworkInterface::allInterfaces()) {
        if (!(interface.flags() & QNetworkInterface::IsUp) || (interface.flags() & QNetworkInterface::IsLoopBack))
            continue;
        bool skip = false;
        for (const QString &prefix : ignored)
            if (interface.name().startsWith(prefix))
                skip = true;
        if (skip)
            continue;

        for (const QNetworkAddressEntry &entry : interface.addressEntries()) {
            const QHostAddress ip = entry.ip();
            if (ip.protocol() != QAbstractSocket::IPv4Protocol)
                continue;

            int score = 0;
            if (!interface.name().startsWith("wl") && !interface.name().startsWith("en")
                && !interface.name().startsWith("eth"))
                score += 2;
            if (!ip.isInSubnet(QHostAddress("10.0.0.0"), 8) && !ip.isInSubnet(QHostAddress("172.16.0.0"), 12)
                && !ip.isInSubnet(QHostAddress("192.168.0.0"), 16))
                score += 2;
            if (score < best) {
                best = score;
                host = ip.toString();
            }
        }
    }

    const QString address = host + ':' + QString::number(m_port);
    if (address != m_address) {
        m_address = address;
        emit addressChanged();
    }
}

void Backend::refreshTailscale() {
    if (m_tailscaleBusy || m_tailscaleCheck)
        return;

    const bool installed = !m_tailscale.isEmpty() && QFileInfo(m_tailscale).isExecutable();
    if (!installed) {
        const bool changed = m_tailscaleInstalled || m_tailscaleConnected || !m_tailscaleAddress.isEmpty();
        m_tailscaleInstalled = false;
        m_tailscaleConnected = false;
        m_tailscaleAddress.clear();
        if (changed)
            emit tailscaleChanged();
        return;
    }

    m_tailscaleCheck = new QProcess(this);
    connect(m_tailscaleCheck, &QProcess::finished, this, [this](int code) {
        const QByteArray output = m_tailscaleCheck->readAllStandardOutput();
        m_tailscaleCheck->deleteLater();
        m_tailscaleCheck = nullptr;

        bool connected = false;
        QString address;
        if (code == 0) {
            const QJsonObject status = QJsonDocument::fromJson(output).object();
            const QString ip = tailscaleIpv4(status);
            connected = status.value("BackendState").toString() == "Running" && !ip.isEmpty();
            if (connected)
                address = ip + ':' + QString::number(m_port);
        }

        const bool changed = m_tailscaleInstalled != true || m_tailscaleConnected != connected
            || m_tailscaleAddress != address;
        m_tailscaleInstalled = true;
        m_tailscaleConnected = connected;
        m_tailscaleAddress = address;
        if (changed)
            emit tailscaleChanged();
    });
    connect(m_tailscaleCheck, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        m_tailscaleCheck->deleteLater();
        m_tailscaleCheck = nullptr;
        m_tailscaleConnected = false;
        m_tailscaleAddress.clear();
        emit tailscaleChanged();
    });
    m_tailscaleCheck->start(m_tailscale, {"status", "--json"});
}

void Backend::enableTailscale() {
    if (m_tailscaleBusy || m_tailscaleSetup)
        return;

    setTailscaleError({});
    setTailscaleBusy(true);

    // One password prompt for the whole setup: install, start the daemon, log
    // in. `tailscale up` keeps running while the login page waits for the user.
    const QString script = "pacman -S --noconfirm --needed tailscale && systemctl enable --now tailscaled && tailscale up";
    const QString reason = "Pult needs Tailscale so this computer can be reached from anywhere";

    // Gives the polkit dialog a reason; the call is quiet and best effort.
    QProcess::startDetached("omarchy-shell",
                            {"-q", "omarchy.polkit", "expect", "sh -c " + script, reason});

    QTimer::singleShot(300, this, [this, script] {
        if (!m_tailscaleBusy)
            return;

        m_tailscaleSetup = new QProcess(this);
        m_tailscaleSetup->setProcessChannelMode(QProcess::MergedChannels);

        connect(m_tailscaleSetup, &QProcess::readyRead, this, [this] {
            const QString text = QString::fromUtf8(m_tailscaleSetup->readAll());
            m_tailscaleOutput += text;

            static const QRegularExpression login("https://login\\.tailscale\\.com/[^\\s\"']+");
            const auto match = login.match(text);
            if (match.hasMatch() && match.captured() != m_tailscaleLoginUrl) {
                m_tailscaleLoginUrl = match.captured();
                emit tailscaleChanged();
            }
        });
        connect(m_tailscaleSetup, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
            m_tailscaleSetup->deleteLater();
            m_tailscaleSetup = nullptr;

            if (code != 0 || status != QProcess::NormalExit) {
                const QString detail = lastLine(m_tailscaleOutput);
                setTailscaleError(detail.isEmpty() ? QStringLiteral("exit code %1").arg(code) : detail);
            }
            m_tailscaleOutput.clear();
            m_tailscale = QStandardPaths::findExecutable("tailscale");
            setTailscaleBusy(false);
            refreshTailscale();
        });
        connect(m_tailscaleSetup, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
            if (error != QProcess::FailedToStart)
                return;
            m_tailscaleSetup->deleteLater();
            m_tailscaleSetup = nullptr;
            setTailscaleError(QStringLiteral("pkexec could not be started"));
            setTailscaleBusy(false);
        });

        m_tailscaleSetup->start("pkexec", {"sh", "-c", script});
    });
}

void Backend::setTailscaleBusy(bool busy) {
    if (busy == m_tailscaleBusy)
        return;
    m_tailscaleBusy = busy;
    if (!busy)
        m_tailscaleLoginUrl.clear();
    emit tailscaleChanged();
}

void Backend::setTailscaleError(const QString &error) {
    if (error == m_tailscaleError)
        return;
    m_tailscaleError = error;
    emit tailscaleChanged();
}

void Backend::setRunning(bool running) {
    if (running == m_running)
        return;
    m_running = running;
    emit runningChanged();
    emit restartNeededChanged();
}

void Backend::setStartFailed(bool failed) {
    if (failed == m_startFailed)
        return;
    m_startFailed = failed;
    emit startFailedChanged();
}
