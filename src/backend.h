#pragma once

#include <QObject>
#include <QTimer>

class QFileSystemWatcher;
class QProcess;

// What Pult shows and does: reads the wayvnc settings, follows the config file,
// starts and stops the server, reports whether it is running, and manages the
// Tailscale path used from outside the home network.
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

    Q_PROPERTY(bool gameMode READ gameMode WRITE setGameMode NOTIFY gameModeChanged)
    Q_PROPERTY(bool restartNeeded READ restartNeeded NOTIFY restartNeededChanged)

    Q_PROPERTY(bool tailscaleInstalled READ tailscaleInstalled NOTIFY tailscaleChanged)
    Q_PROPERTY(bool tailscaleConnected READ tailscaleConnected NOTIFY tailscaleChanged)
    Q_PROPERTY(bool tailscaleBusy READ tailscaleBusy NOTIFY tailscaleChanged)
    Q_PROPERTY(QString tailscaleAddress READ tailscaleAddress NOTIFY tailscaleChanged)
    Q_PROPERTY(QString tailscaleLoginUrl READ tailscaleLoginUrl NOTIFY tailscaleChanged)
    Q_PROPERTY(QString tailscaleError READ tailscaleError NOTIFY tailscaleChanged)

public:
    explicit Backend(QObject *parent = nullptr);
    // Tests pass a temporary config, binaries and settings file of their own.
    Backend(const QString &configPath, const QString &wayvnc, const QString &tailscale = {},
            const QString &settingsPath = {}, QObject *parent = nullptr);

    bool running() const { return m_running; }
    bool installed() const { return m_installed; }
    bool configured() const { return m_configured; }
    bool startFailed() const { return m_startFailed; }
    QString address() const { return m_address; }
    int port() const { return m_port; }
    QString username() const { return m_username; }
    QString password() const { return m_password; }

    bool gameMode() const { return m_gameMode; }
    void setGameMode(bool on);
    bool restartNeeded() const;
    Q_INVOKABLE void restart();

    bool tailscaleInstalled() const { return m_tailscaleInstalled; }
    bool tailscaleConnected() const { return m_tailscaleConnected; }
    bool tailscaleBusy() const { return m_tailscaleBusy; }
    QString tailscaleAddress() const { return m_tailscaleAddress; }
    QString tailscaleLoginUrl() const { return m_tailscaleLoginUrl; }
    QString tailscaleError() const { return m_tailscaleError; }

    Q_INVOKABLE void toggle();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void copyAddress();
    Q_INVOKABLE void copyPassword();
    Q_INVOKABLE void copyTailscale();
    // Polling is only allowed while the window is in front.
    Q_INVOKABLE void setActive(bool active);
    // Installs Tailscale if needed, starts its daemon, and runs `tailscale up`
    // through pkexec. The login link, if one is printed, is shown in the window.
    Q_INVOKABLE void enableTailscale();
    Q_INVOKABLE void refreshTailscale();

signals:
    void runningChanged();
    void configChanged();
    void startFailedChanged();
    void addressChanged();
    void gameModeChanged();
    void restartNeededChanged();
    void tailscaleChanged();
    void copied();

private:
    void loadConfig();
    void loadSettings();
    void updateAddress();
    void checkRunning();
    void refreshLocal();
    void start();
    void launch();
    void stop();
    void setRunning(bool running);
    void setStartFailed(bool failed);
    void runTailscaleSetup();
    void setTailscaleBusy(bool busy);
    void setTailscaleError(const QString &error);

    QString m_configPath;
    QString m_wayvnc;
    QString m_tailscale;
    QString m_settingsPath;
    bool m_installed = false;
    bool m_configured = false;
    bool m_running = false;
    bool m_startFailed = false;
    bool m_starting = false;
    bool m_gameMode = false;
    bool m_runningGameMode = false;
    QString m_address;
    QString m_username;
    QString m_password;
    int m_port = 5900;

    bool m_tailscaleInstalled = false;
    bool m_tailscaleConnected = false;
    bool m_tailscaleBusy = false;
    QString m_tailscaleAddress;
    QString m_tailscaleLoginUrl;
    QString m_tailscaleError;
    QString m_tailscaleOutput;

    QProcess *m_check = nullptr;
    QProcess *m_tailscaleCheck = nullptr;
    QProcess *m_tailscaleSetup = nullptr;
    QTimer m_poll;
    QFileSystemWatcher *m_watcher = nullptr;
};
