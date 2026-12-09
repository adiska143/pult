#pragma once

#include <QObject>
#include <QTimer>

class QFileSystemWatcher;
class QProcess;

// What Pult shows and does: reads the wayvnc settings, follows the config file,
// starts and stops the server, and reports whether it is running.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(bool installed READ installed CONSTANT)
    Q_PROPERTY(bool configured READ configured NOTIFY configChanged)
    Q_PROPERTY(bool startFailed READ startFailed NOTIFY startFailedChanged)
    Q_PROPERTY(QString address READ address NOTIFY addressChanged)
    Q_PROPERTY(int port READ port NOTIFY configChanged)
    Q_PROPERTY(QString username READ username NOTIFY configChanged)
    Q_PROPERTY(QString password READ password NOTIFY configChanged)

public:
    explicit Backend(QObject *parent = nullptr);
    // Tests pass a temporary config and a binary of their own.
    Backend(const QString &configPath, const QString &wayvnc, QObject *parent = nullptr);

    bool running() const { return m_running; }
    bool installed() const { return m_installed; }
    bool configured() const { return m_configured; }
    bool startFailed() const { return m_startFailed; }
    QString address() const { return m_address; }
    int port() const { return m_port; }
    QString username() const { return m_username; }
    QString password() const { return m_password; }

    Q_INVOKABLE void toggle();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void copyAddress();
    Q_INVOKABLE void copyPassword();
    // Polling is only allowed while the window is in front.
    Q_INVOKABLE void setActive(bool active);

signals:
    void runningChanged();
    void configChanged();
    void startFailedChanged();
    void addressChanged();
    void copied();

private:
    void loadConfig();
    void updateAddress();
    void checkRunning();
    void setRunning(bool running);
    void setStartFailed(bool failed);

    QString m_configPath;
    QString m_wayvnc;
    bool m_installed = false;
    bool m_configured = false;
    bool m_running = false;
    bool m_startFailed = false;
    bool m_starting = false;
    QString m_address;
    QString m_username;
    QString m_password;
    int m_port = 5900;
    QProcess *m_check = nullptr;
    QTimer m_poll;
    QFileSystemWatcher *m_watcher = nullptr;
};
