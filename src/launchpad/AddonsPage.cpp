#include "AddonsPage.h"
#include "SimulatorProfile.h"

#include <QCryptographicHash>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QProgressBar>
#include <QSettings>
#include <QStandardPaths>
#include <QVBoxLayout>

namespace {
const QString packageName = QStringLiteral("NASSP-9-linux-x86_64-ubuntu26.04.pyz");
const QString lunarOrbit = QStringLiteral("Apollo 11 - Native Linux Saves/04 - Lunar orbit.scn");

QString compatibleRoot(const SimulatorProfile &profile)
{
#ifdef Q_OS_LINUX
    if (!profile.native || (!profile.graphics.isEmpty() && profile.graphics != "opengl"))
        return {};
    // Personal profiles may live elsewhere. The simulator and its module tree
    // identify the stock installation that the add-on will actually modify.
    QDir dir = QFileInfo(profile.executable).absoluteDir();
    if (!dir.cdUp() || profile.executable != dir.filePath("runtime/orbiter-production")
        || profile.assets != dir.filePath("assets") || profile.modules != dir.filePath("runtime/NativeModules")
        || profile.data != dir.filePath("data") || !dir.exists("stock-data-receipt.json")
        || !dir.exists("Launchpad profile.json"))
        return {};
    QFile receipt(dir.filePath("runtime/runtime.json"));
    if (receipt.open(QIODevice::ReadOnly) && receipt.size() < 1024 * 1024 &&
        QCryptographicHash::hash(receipt.readAll(), QCryptographicHash::Sha256).toHex()
            == "2cb50998d88fd898904f9652ccd4080296d90c3456e245d78fedc68e76661920")
        return dir.absolutePath();
#else
    Q_UNUSED(profile);
#endif
    return {};
}

QString findPackage(const QString &root)
{
    const auto saved = QSettings().value("addons/nasspPackage").toString();
    if (QFileInfo(saved).isFile())
        return saved;
    auto dirs = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, "orbiter/addons",
                                          QStandardPaths::LocateDirectory);
    dirs << root << QFileInfo(root).absolutePath()
         << QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    for (const auto &dir : dirs) {
        const auto path = QDir(dir).filePath(packageName);
        if (!dir.isEmpty() && QFileInfo(path).isFile())
            return path;
    }
    return {};
}
}

AddonsPage::AddonsPage(QWidget *parent) : QWidget(parent)
{
    auto *layout = new QHBoxLayout(this);
    auto *list = new QListWidget;
    list->setObjectName("addonList");
    list->setAccessibleName(tr("Available add-ons"));
    list->addItem(tr("Project Apollo (NASSP)"));
    list->setCurrentRow(0);
    layout->addWidget(list, 1);
    auto *detail = new QVBoxLayout;
    layout->addLayout(detail, 2);
    auto *heading = new QLabel(tr("Project Apollo (NASSP 9)"));
    heading->setObjectName("scenarioTitle");
    detail->addWidget(heading);
    auto *summary = new QLabel(tr("Apollo spacecraft, cockpit instruments and mission scenarios."));
    summary->setWordWrap(true);
    detail->addWidget(summary);
    availability = new QLabel;
    availability->setObjectName("addonAvailability");
    availability->setTextFormat(Qt::PlainText);
    availability->setWordWrap(true);
    detail->addWidget(availability);
    message = new QLabel;
    message->setObjectName("addonStatus");
    message->setTextFormat(Qt::PlainText);
    message->setWordWrap(true);
    message->setTextInteractionFlags(Qt::TextSelectableByMouse);
    detail->addWidget(message);
    progress = new QProgressBar;
    progress->setRange(0, 0);
    progress->setAccessibleName(tr("Installing NASSP"));
    detail->addWidget(progress);
    detail->addStretch();
    browse = new QPushButton(tr("Choose package…"));
    install = new QPushButton(tr("Install NASSP"));
    install->setObjectName("installNassp");
    launch = new QPushButton(tr("Launch Apollo 11 — Lunar orbit"));
    launch->setObjectName("launchApollo");
    auto *actions = new QHBoxLayout;
    actions->addWidget(browse);
    actions->addWidget(install);
    actions->addStretch();
    detail->addLayout(actions);
    detail->addWidget(launch, 0, Qt::AlignLeft);

    connect(browse, &QPushButton::clicked, this, &AddonsPage::choosePackage);
    connect(install, &QPushButton::clicked, this, &AddonsPage::installPackage);
    connect(launch, &QPushButton::clicked, this, [this] { emit launchRequested(scenario); });
    connect(&installer, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) return;
        updateActions();
        emit busyChanged(false);
        message->setText(tr("Could not start Python 3.12 or later. %1").arg(installer.errorString()));
    });
    connect(&installer, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        emit busyChanged(false);
        if (code == 0 && status == QProcess::NormalExit) {
            QSettings().setValue("addons/nasspPackage", package);
            emit installed();
            message->setText(tr("NASSP is installed. For Apollo instruments, enable ApolloRTCCMFD and ProjectApolloMFD in Flight settings → Modules."));
        } else {
            const auto error = QString::fromUtf8(installer.readAllStandardError()).trimmed();
            message->setText(error.isEmpty() ? tr("Installation was interrupted. You can retry.") : error);
        }
        updateActions();
    });
}

void AddonsPage::setRuntime(const SimulatorProfile &profile)
{
    root = compatibleRoot(profile);
    scenario = root.isEmpty() ? QString() : QDir(profile.scenarioRoot).filePath(lunarOrbit);
    package = root.isEmpty() ? QString() : findPackage(root);
    availability->setText(root.isEmpty()
        ? tr("Choose the matching unified Ubuntu 26.04 x86-64 OpenGL installation in Runtime to install this preview.")
        : tr("Installation: %1").arg(QDir::toNativeSeparators(root)));
    updateActions();
    message->clear();
    if (!launch->isHidden())
        message->setText(tr("Apollo 11 is available in this installation."));
    else if (!root.isEmpty() && package.isEmpty())
        message->setText(tr("Choose the NASSP 9 preview package (%1) to install.").arg(packageName));
}

void AddonsPage::updateActions()
{
    const QDir modules(QDir(root).filePath("runtime/NativeModules"));
    const bool available = !root.isEmpty() && QFileInfo(scenario).isFile()
        && modules.exists("Vessel/ProjectApollo/Saturn5.so") && modules.exists("Vessel/ProjectApollo/LEM.so")
        && modules.exists("Plugin/ApolloRTCCMFD.so") && modules.exists("Plugin/ProjectApolloMFD.so");
    progress->setVisible(busy());
    launch->setVisible(available);
    launch->setEnabled(available && !busy());
    browse->setVisible(!root.isEmpty());
    browse->setEnabled(!busy());
    browse->setToolTip(package);
    install->setEnabled(!root.isEmpty() && !busy());
    install->setText(available ? tr("Verify or repair NASSP") : tr("Install NASSP"));
}

void AddonsPage::choosePackage()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Choose NASSP 9 package"),
        package.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) : package,
        tr("NASSP installer (*.pyz)"));
    if (!path.isEmpty()) {
        package = path;
        message->setText(tr("Selected package: %1").arg(QDir::toNativeSeparators(path)));
        updateActions();
    }
}

void AddonsPage::installPackage()
{
    if (root.isEmpty() || busy()) return;
    if (!QFileInfo(package).isFile()) {
        package.clear();
        choosePackage();
        if (package.isEmpty()) return;
    }
    QFile helper(":/launchpad/install/install_nassp.py");
    if (!helper.open(QIODevice::ReadOnly)) {
        message->setText(tr("Could not open the NASSP installer helper."));
        return;
    }
    installer.setProgram("python3");
    installer.setArguments({"-I", "-c", QString::fromUtf8(helper.readAll()), package, root});
    message->setText(tr("Checking the package and installing NASSP…"));
    installer.start();
    updateActions();
    emit busyChanged(true);
}
