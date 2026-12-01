#pragma once

#include "SimulatorProfile.h"

#include <QProcess>
#include <QWidget>

class AddonsPage;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class ScenarioBrowser;
class QTreeWidget;
class QTreeWidgetItem;

class Launchpad : public QWidget {
public:
    Launchpad(const QString &profilePath, const QStringList &locations, bool project = false,
              const QStringList &fallbackLocations = {});
    void openJoystickSetup();
    void openAbout();

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void refreshRuntimes(const QString &preferred, bool explicitProfile = false);
    void activateRuntime();
    void manageLocations();
    void useProfile(SimulatorProfile selected);
    void refreshScenarios(const QString &selectedPath = {});
    void addScenarios(const QString &root, QTreeWidgetItem *savedFolder = nullptr);
    void filterScenarios();
    void showSelection();
    SimulatorProfile selectedProfile() const;
    void copyScenario();
    void launchScenario();
    void showWindow();

    QStringList runtimeLocations;
    QStringList fallbackLocations;
    bool projectLauncher;
    QComboBox *runtimeBox;
    AddonsPage *addons;
    SimulatorProfile profile;
    QProcess simulator;
    QTreeWidget *scenarios;
    ScenarioBrowser *description;
    QLineEdit *search;
    QCheckBox *paused;
    QPushButton *flightSettings;
    QPushButton *launch;
    QPushButton *copy;
    QPushButton *openLog;
    QLabel *title;
    QLabel *location;
    QLabel *status;
    QString launchLog;
};
