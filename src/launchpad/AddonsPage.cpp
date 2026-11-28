#include "AddonsPage.h"
#include "SimulatorProfile.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSysInfo>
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
const QString geminiArchive = QStringLiteral("Gemini-VIII-Linux-OpenGL-x86_64.tar.zst");
const QString docking = QStringLiteral("Gemini VIII - Native Flight/13 docking.scn");
const QString lunarOrbit = QStringLiteral("Apollo 11 - Native Linux Saves/04 - Lunar orbit.scn");

QString nasspRoot(const SimulatorProfile &profile)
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

bool supportsGemini()
{
#ifdef Q_OS_LINUX
    return QSysInfo::currentCpuArchitecture() == "x86_64";
#else
    return false;
#endif
}

const QByteArray &geminiManifest()
{
    static const auto data = [] {
        QFile file(":/launchpad/install/gemini_release.json");
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
    }();
    return data;
}

QString geminiRoot(const SimulatorProfile &profile, QString &layout)
{
    layout.clear();
    // This engine predates the --graphics option supplied by explicit backend profiles.
    if (!supportsGemini() || !profile.native || !profile.graphics.isEmpty())
        return {};
    const QFileInfo exe(profile.executable);
    const auto engine = exe.absoluteDir();
    auto dir = engine;
    if (!dir.cdUp()) return {};
    const bool bundle = engine.dirName() == "engine";
    if ((!bundle && engine.dirName() != "runtime")
        || (exe.fileName() != "orbiter-production" && !(bundle && exe.fileName() == "run-orbiter"))
        || profile.assets != dir.filePath(bundle ? "resources" : "assets")
        || profile.modules != engine.filePath("NativeModules"))
        return {};
    static const auto hashes = QJsonDocument::fromJson(geminiManifest()).object().value("engine").toObject();
    if (hashes.isEmpty()) return {};
    for (auto it = hashes.begin(); it != hashes.end(); ++it) {
        QFile binary(engine.filePath(it.key()));
        QCryptographicHash hash(QCryptographicHash::Sha256);
        if (!QFileInfo(binary).isFile() || !binary.open(QIODevice::ReadOnly) || !hash.addData(&binary)
            || hash.result().toHex() != it.value().toString().toLatin1())
            return {};
    }
    layout = bundle ? "bundle" : "stock";
    return dir.absolutePath();
}

QString findPackage(const QString &root, const QString &key, const QStringList &names)
{
    const auto saved = QSettings().value(key).toString();
    if (QFileInfo(saved).isFile())
        return saved;
    auto dirs = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, "orbiter/addons",
                                          QStandardPaths::LocateDirectory);
    if (!root.isEmpty())
        dirs << root << QFileInfo(root).absolutePath();
    dirs << QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    for (const auto &dir : dirs) {
        for (const auto &name : names) {
            const auto path = QDir(dir).filePath(name);
            if (!dir.isEmpty() && QFileInfo(path).isFile())
                return path;
        }
    }
    return {};
}
}

AddonsPage::AddonsPage(QWidget *parent) : QWidget(parent)
{
    auto *layout = new QHBoxLayout(this);
    list = new QListWidget;
    list->setObjectName("addonList");
    list->setAccessibleName(tr("Available add-ons"));
    list->addItem(tr("Project Apollo (NASSP)"));
    list->addItem(tr("Gemini VIII"));
    list->setCurrentRow(0);
    layout->addWidget(list, 1);
    auto *detail = new QVBoxLayout;
    layout->addLayout(detail, 2);
    heading = new QLabel;
    heading->setObjectName("scenarioTitle");
    detail->addWidget(heading);
    summary = new QLabel;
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

    newRuntime = QDir(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation))
        .filePath("orbiter/runtimes/opengl-gemini-20261123");
    connect(list, &QListWidget::currentRowChanged, this, [this] { setRuntime(runtime); });
    connect(&installer, &QProcess::readyReadStandardOutput, this, [this] {
        const auto output = QString::fromUtf8(installer.readAllStandardOutput()).trimmed();
        if (isGemini() && !output.isEmpty())
            message->setText(output.section('\n', -1));
    });
    connect(browse, &QPushButton::clicked, this, &AddonsPage::choosePackage);
    connect(install, &QPushButton::clicked, this, &AddonsPage::installPackage);
    connect(launch, &QPushButton::clicked, this, [this] { emit launchRequested(scenario); });
    connect(&installer, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) return;
        updateActions();
        emit busyChanged(false);
        message->setText(tr("Could not start Python 3. %1").arg(installer.errorString()));
    });
    connect(&installer, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        emit busyChanged(false);
        if (code == 0 && status == QProcess::NormalExit) {
            if (!package.isEmpty())
                QSettings().setValue(packageSetting(), package);
            if (settingUp)
                emit runtimeRequested(QDir(newRuntime).filePath("Launchpad profile.json"));
            else
                emit installed();
            message->setText(isGemini()
                ? tr("Gemini VIII is installed. Choose the docking flight here or another mission save in Scenarios.")
                : tr("NASSP is installed. For Apollo instruments, enable ApolloRTCCMFD and ProjectApolloMFD in Flight settings → Modules."));
        } else {
            const auto error = QString::fromUtf8(installer.readAllStandardError()).trimmed();
            message->setText(error.isEmpty() ? tr("Installation was interrupted. You can retry.") : error);
        }
        updateActions();
    });
}

bool AddonsPage::isGemini() const
{
    return list->currentRow() == 1;
}

QString AddonsPage::packageSetting() const
{
    return isGemini() ? "addons/geminiPackage" : "addons/nasspPackage";
}

void AddonsPage::setRuntime(const SimulatorProfile &profile)
{
    runtime = profile;
    const bool gemini = isGemini();
    root = gemini ? geminiRoot(runtime, geminiLayout) : nasspRoot(runtime);
    scenario = root.isEmpty() ? QString() : QDir(runtime.scenarioRoot).filePath(gemini ? docking : lunarOrbit);
    const auto names = gemini ? QStringList{geminiArchive, geminiArchive + ".part01"} : QStringList{packageName};
    package = findPackage(root, packageSetting(), names);
    heading->setText(gemini ? tr("Gemini VIII") : tr("Project Apollo (NASSP 9)"));
    summary->setText(gemini ? tr("Fly the Titan ascent, rendezvous and dock with Agena, or resume through Pacific recovery.")
                            : tr("Apollo spacecraft, cockpit instruments and mission scenarios."));
    progress->setAccessibleName(gemini ? tr("Installing Gemini VIII") : tr("Installing NASSP"));
    message->clear();
    if (!root.isEmpty())
        availability->setText(tr("Installation: %1").arg(QDir::toNativeSeparators(root)));
    else if (!gemini)
        availability->setText(tr("Choose the matching unified Ubuntu 26.04 x86-64 OpenGL installation in Runtime to install this preview."));
    else if (!supportsGemini())
        availability->setText(tr("The Gemini VIII release requires Linux x86-64 with OpenGL."));
    else
        availability->setText(tr("Gemini VIII needs its compatible Linux OpenGL engine. Use a separate installation at %1.")
                              .arg(QDir::toNativeSeparators(newRuntime)));
    updateActions();
    if (!launch->isHidden())
        message->setText(gemini ? tr("Gemini VIII is available in this installation.") : tr("Apollo 11 is available in this installation."));
    else if (gemini && supportsGemini() && package.isEmpty()
             && !(root.isEmpty() && QFileInfo::exists(QDir(newRuntime).filePath("Launchpad profile.json"))))
        message->setText(tr("Install downloads the 3.7 GB Gemini VIII release. You can also choose a downloaded archive or its first part."));
    else if (!gemini && !root.isEmpty() && package.isEmpty())
        message->setText(tr("Choose the NASSP 9 preview package (%1) to install.").arg(packageName));
}

void AddonsPage::updateActions()
{
    const bool gemini = isGemini();
    const QDir modules(runtime.modules);
    const bool available = !root.isEmpty() && QFileInfo(scenario).isFile() && (gemini
        ? modules.exists("Vessel/Gemini_Titan.so") && modules.exists("Vessel/GATV.so")
        : modules.exists("Vessel/ProjectApollo/Saturn5.so") && modules.exists("Vessel/ProjectApollo/LEM.so")
          && modules.exists("Plugin/ApolloRTCCMFD.so") && modules.exists("Plugin/ProjectApolloMFD.so"));
    const bool canInstall = gemini ? supportsGemini() : !root.isEmpty();
    list->setEnabled(!busy());
    progress->setVisible(busy());
    launch->setVisible(available);
    launch->setEnabled(available && !busy());
    launch->setText(gemini ? tr("Launch Gemini VIII — Docking") : tr("Launch Apollo 11 — Lunar orbit"));
    launch->setObjectName(gemini ? "launchGemini" : "launchApollo");
    browse->setVisible(canInstall);
    browse->setEnabled(!busy());
    browse->setToolTip(package);
    install->setObjectName(gemini ? "installGemini" : "installNassp");
    install->setEnabled(canInstall && !busy());
    if (!gemini)
        install->setText(available ? tr("Verify or repair NASSP") : tr("Install NASSP"));
    else if (root.isEmpty())
        install->setText(QFileInfo::exists(QDir(newRuntime).filePath("Launchpad profile.json"))
            ? tr("Use compatible OpenGL runtime") : tr("Install Gemini with OpenGL runtime"));
    else
        install->setText(available ? tr("Verify or repair Gemini VIII") : tr("Install Gemini VIII"));
}

void AddonsPage::choosePackage()
{
    const QString path = QFileDialog::getOpenFileName(this, isGemini() ? tr("Choose Gemini VIII release") : tr("Choose NASSP 9 package"),
        package.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) : package,
        isGemini() ? tr("Gemini release (*.tar.zst *.tar.zst.part01)") : tr("NASSP installer (*.pyz)"));
    if (!path.isEmpty()) {
        package = path;
        message->setText(tr("Selected package: %1").arg(QDir::toNativeSeparators(path)));
        updateActions();
    }
}

void AddonsPage::installPackage()
{
    if (!install->isEnabled() || busy()) return;
    const bool gemini = isGemini();
    settingUp = gemini && root.isEmpty();
    const auto managedProfile = QDir(newRuntime).filePath("Launchpad profile.json");
    if (settingUp && QFileInfo::exists(managedProfile)) {
        try {
            QString layout;
            if (geminiRoot(SimulatorProfile::load(managedProfile), layout) == newRuntime)
                emit runtimeRequested(managedProfile);
            else
                message->setText(tr("The engine at %1 differs from the Gemini VIII release.").arg(newRuntime));
        } catch (const std::exception &error) {
            message->setText(QString::fromUtf8(error.what()));
        }
        return;
    }
    if (!gemini && !QFileInfo(package).isFile()) {
        package.clear();
        choosePackage();
        if (package.isEmpty()) return;
    }
    QFile helper(gemini ? ":/launchpad/install/install_gemini.py" : ":/launchpad/install/install_nassp.py");
    if (!helper.open(QIODevice::ReadOnly)) {
        message->setText(tr("Could not open the add-on installer helper."));
        return;
    }
    QStringList args{"-I", "-c", QString::fromUtf8(helper.readAll())};
    QByteArray files;
    if (gemini) {
        args << (settingUp ? "setup" : geminiLayout) << (settingUp ? newRuntime : root);
        if (!package.isEmpty()) args << package;
        files = geminiManifest();
        if (files.isEmpty()) {
            message->setText(tr("Could not read the Gemini file catalog."));
            return;
        }
    } else {
        args << package << root;
    }
    message->setText(gemini ? tr("Checking the Gemini VIII release…") : tr("Checking the package and installing NASSP…"));
    installer.start("python3", args);
    if (gemini)
        installer.write(files);
    installer.closeWriteChannel();
    updateActions();
    emit busyChanged(true);
}
