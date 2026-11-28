#pragma once

#include <QProcess>
#include <QWidget>

struct SimulatorProfile;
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
    void launchRequested(const QString &scenario);

private:
    void updateActions();
    void choosePackage();
    void installPackage();

    QProcess installer;
    QString root;
    QString package;
    QString scenario;
    QLabel *availability;
    QLabel *message;
    QProgressBar *progress;
    QPushButton *install;
    QPushButton *browse;
    QPushButton *launch;
};
