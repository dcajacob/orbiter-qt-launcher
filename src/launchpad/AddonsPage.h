#pragma once

#include "SimulatorProfile.h"
#include <QProcess>
#include <QWidget>

struct MissionRelease;
class QListWidget;
class QLabel;
class QPushButton;
class QProgressBar;

class AddonsPage : public QWidget {
    Q_OBJECT
public:
    explicit AddonsPage(QWidget *parent = nullptr);
    void setRuntime(const SimulatorProfile &profile);
    bool busy() const { return installer.state() != QProcess::NotRunning; }

signals:
    void busyChanged(bool busy);
    void installed();
    void runtimeRequested(const QString &profile);
    void launchRequested(const QString &scenario);

private:
    void updateActions();
    bool choosePackage();
    void installPackage();
    void startInstaller();
    QString packageSetting() const;

    QProcess installer;
    SimulatorProfile runtime;
    QListWidget *list;
    QLabel *heading;
    QLabel *summary;
    QString root;
    const MissionRelease *release = nullptr;
    QString releaseLayout;
    QString newRuntime;
    bool settingUp = false;
    bool mayRequestRepairFolder = false;
    QString package;
    QString scenario;
    QLabel *availability;
    QLabel *message;
    QProgressBar *progress;
    QPushButton *install;
    QPushButton *browse;
    QPushButton *launch;
};
