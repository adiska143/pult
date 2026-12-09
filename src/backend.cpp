#include "backend.h"

#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QGuiApplication>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QProcess>
#include <QStandardPaths>

namespace {

QString defaultConfigPath() {
    return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + "/wayvnc/config";
}

} // namespace

Backend::Backend(QObject *parent)
    : Backend(defaultConfigPath(), QStandardPaths::findExecutable("wayvnc"), parent) {}

Backend::Backend(const QString &configPath, const QString &wayvnc, QObject *parent)
    : QObject(parent), m_configPath(configPath), m_wayvnc(wayvnc) {
    m_installed = !m_wayvnc.isEmpty() && QFileInfo(m_wayvnc).isExecutable();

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
    connect(&m_poll, &QTimer::timeout, this, &Backend::refresh);

    refresh();
}

void Backend::toggle() {
    if (m_running) {
        setStartFailed(false);
        auto *process = new QProcess(this);
        connect(process, &QProcess::finished, this, [this, process] {
            process->deleteLater();
            QTimer::singleShot(200, this, &Backend::refresh);
        });
        connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
            if (error != QProcess::FailedToStart)
                return;
            process->deleteLater();
            setStartFailed(true);
        });
        process->start("pkill", {"-x", "wayvnc"});
        return;
    }

    if (!m_installed || !m_configured) {
        setStartFailed(true);
        return;
    }

    setStartFailed(false);
    m_starting = true;
    if (!QProcess::startDetached(m_wayvnc, {"-r"}, QDir::homePath())) {
        m_starting = false;
        setStartFailed(true);
        return;
    }
    // Give wayvnc a moment to bind its port, then see whether it survived.
    QTimer::singleShot(900, this, &Backend::refresh);
}

void Backend::refresh() {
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
        refresh();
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

void Backend::setRunning(bool running) {
    if (running == m_running)
        return;
    m_running = running;
    emit runningChanged();
}

void Backend::setStartFailed(bool failed) {
    if (failed == m_startFailed)
        return;
    m_startFailed = failed;
    emit startFailedChanged();
}
