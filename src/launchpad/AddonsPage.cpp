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
#include <QList>
#include <QListWidget>
#include <QPushButton>
#include <QProgressBar>
#include <QSettings>
#include <QStandardPaths>
#include <QVBoxLayout>

#include <algorithm>

struct MissionRelease {
    QString title;
    QString summary;
    QString scenario;
    QString launchLabel;
    QStringList modules;
    QString packageSetting;
    QStringList packages;
    QString directory;
    QString setupLabel;
    QString installButton;
    QString launchButton;
    QByteArray catalog;
    bool folderPackage;
    bool installsPlanetTiles = false;
    QStringList requiredAssets{};
};

namespace {
constexpr int packageFolderRequired = 3; // install_bundle.py: PackageFolderRequired.exit_code

QByteArray readCatalog(const QString &name)
{
    QFile file(":/launchpad/install/" + name);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
}

QByteArray readSpaceXCatalog(const QString &mission)
{
    auto catalog = QJsonDocument::fromJson(readCatalog("spacex_player.json")).object();
    const auto payload = QJsonDocument::fromJson(readCatalog(mission)).object();
    if (catalog.isEmpty() || payload.isEmpty())
        return {};
    for (auto it = payload.begin(); it != payload.end(); ++it)
        catalog.insert(it.key(), it.value());
    return QJsonDocument(catalog).toJson(QJsonDocument::Compact);
}

const MissionRelease *selectedRelease(int row)
{
    static const MissionRelease gemini{
        QObject::tr("Gemini VIII"), QObject::tr("Fly the Titan ascent, rendezvous and dock with Agena, or resume through Pacific recovery."),
        "Gemini VIII - Native Flight/13 docking.scn", QObject::tr("Launch Gemini VIII — Docking"),
        {"Vessel/Gemini_Titan.so", "Vessel/GATV.so"}, "addons/geminiPackage",
        {"Gemini-VIII-Linux-OpenGL-x86_64.tar.zst", "Gemini-VIII-Linux-OpenGL-x86_64.tar.zst.part01"},
        "opengl-gemini-20261123", QObject::tr("Install Gemini with OpenGL runtime"), "installGemini", "launchGemini", readCatalog("gemini_release.json"), false
    };
    static const MissionRelease mercury{
        QObject::tr("Project Mercury X"), QObject::tr("Fly Friendship 7 from Cape Canaveral or choose another Mercury mission in Scenarios."),
        "Project Mercury/Historical launch scenarios/3. Launch of Friendship 7.scn", QObject::tr("Launch Friendship 7"),
        {"Vessel/ProjectMercury/ProjectMercuryAtlas.so", "Vessel/ProjectMercury/Mercury_LC14.so"}, "addons/mercuryPackage",
        {"ProjectMercuryX-native-linux-opengl-x86_64"}, "opengl-mercury-20261121", QObject::tr("Install Mercury with OpenGL runtime"), "installMercury", "launchMercury",
        readCatalog("mercury_release.json"), true
    };
    static const MissionRelease dragon{
        QObject::tr("Crew Dragon"), QObject::tr("Fly Demo-2 at the International Space Station or choose an Inspiration4, recovery, or Polaris checkpoint."),
        "SpaceX Verified Flights/Crew Dragon/03 DM2 docked to ISS.scn", QObject::tr("Launch Demo-2 — Docked at ISS"),
        {"Vessel/DM2/dm2_capsule.so", "Vessel/GoSearcher/go_searcher.so", "Plugin/CrewDragonMFD.so"}, "addons/crewDragonPackage",
        {"CrewDragon-linux-opengl-x86_64", "Orbiter-SpaceX"}, "opengl-crew-dragon-20261127",
        QObject::tr("Install Crew Dragon with OpenGL runtime"), "installCrewDragon", "launchCrewDragon",
        readSpaceXCatalog("crew_dragon_release.json"), true, true
    };
    static const MissionRelease falcon9{
        QObject::tr("Falcon 9"), QObject::tr("Resume the OG2 mission in parking orbit and press J once to deploy each satellite."),
        "SpaceX Verified Flights/Falcon 9/02 OG2 parking orbit.scn", QObject::tr("Launch Falcon 9 — OG2 parking orbit"),
        {"Vessel/Falcon9R_V12/f9_v12.so", "Vessel/Falcon9R_V12/og2.so", "Vessel/Falcon9R_V12/f9_v12_stg1.so",
         "Vessel/Falcon9R_V12/landpad.so", "Vessel/Falcon9R_V12/slc40r.so", "Vessel/Falcon9R_V12/f9_v12_fair_nopara.so"},
        "addons/falcon9Package", {"Falcon9-linux-opengl-x86_64", "Orbiter-SpaceX"}, "opengl-falcon9-20261127",
        QObject::tr("Install Falcon 9 with OpenGL runtime"), "installFalcon9", "launchFalcon9",
        readSpaceXCatalog("falcon9_release.json"), true, true
    };
    static const MissionRelease heavy{
        QObject::tr("Falcon Heavy"), QObject::tr("Fly the Roadster demonstration from LC-39A. Press V to start the ascent autopilot."),
        "SpaceX Showcase/Falcon Heavy - Roadster.scn", QObject::tr("Launch Falcon Heavy — Roadster"),
        {"Vessel/FalconHeavy/f9h.so", "Vessel/FalconHeavy/lc39a_strongback_h.so", "Vessel/FalconHeavy/landpad.so",
         "Vessel/FalconHeavy/barge.so", "Vessel/FalconHeavy/f9h_stg1_port.so", "Vessel/FalconHeavy/f9h_stg1_starboard.so",
         "Vessel/FalconHeavy/f9h_stg1_centre.so"},
        "addons/falconHeavyPackage", {"FalconHeavy-linux-opengl-x86_64", "Orbiter-SpaceX"}, "opengl-falcon-heavy-20261127",
        QObject::tr("Install Falcon Heavy with OpenGL runtime"), "installFalconHeavy", "launchFalconHeavy",
        readSpaceXCatalog("falcon_heavy_release.json"), true, true,
        {"Config/Vessels/tesla_roadster/f9h.cfg", "Config/Vessels/tesla_roadster/tesla_roadster.cfg",
         "Meshes/tesla_roadster/tesla_roadster.msh", "Meshes/tesla_roadster/roadster_adaptor.msh"}
    };
    static const MissionRelease starship{
        QObject::tr("Starship"), QObject::tr("Fly Flight Test 1 from Boca Chica. Press V to start the ascent autopilot."),
        "SpaceX Showcase/Starship - Boca Chica.scn", QObject::tr("Launch Starship — Boca Chica"),
        {"Vessel/spacex_starship/starship.so", "Vessel/spacex_starship/booster.so", "Vessel/spacex_starship/bc_tower.so",
         "Vessel/spacex_starship/bc_pad.so", "Vessel/spacex_starship/landingpad.so"},
        "addons/starshipPackage", {"Starship-linux-opengl-x86_64", "Orbiter-SpaceX"}, "opengl-starship-20261127",
        QObject::tr("Install Starship with OpenGL runtime"), "installStarship", "launchStarship",
        readSpaceXCatalog("starship_release.json"), true, true,
        {"Config/Earth/Base/BocaChica.cfg", "Config/Earth/Base/BocaChica_LZ2.cfg",
         "Config/Vessels/spacex_starship/spacex_starship.cfg", "Config/Vessels/spacex_starship/bc_tower.cfg",
         "Config/Vessels/spacex_starship/bc_pad.cfg", "Config/Vessels/spacex_starship/landingpad.cfg",
         "Meshes/spacex_starship/ss_upper.msh", "Meshes/spacex_starship/ss_booster.msh",
         "Meshes/spacex_starship/bc_tower.msh", "Meshes/spacex_starship/bc_pad.msh"}
    };
    static const QList<const MissionRelease *> missions{nullptr, &gemini, &mercury, &dragon, &falcon9, &heavy, &starship};
    return missions.value(row);
}

const QString packageName = QStringLiteral("NASSP-9-linux-x86_64-ubuntu26.04.pyz");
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

bool supportsLinuxRelease()
{
#ifdef Q_OS_LINUX
    return QSysInfo::currentCpuArchitecture() == "x86_64";
#else
    return false;
#endif
}

QString releaseRoot(const SimulatorProfile &profile, const MissionRelease &release, QString &layout)
{
    layout.clear();
    // This engine predates the --graphics option supplied by explicit backend profiles.
    if (!supportsLinuxRelease() || !profile.native || !profile.graphics.isEmpty())
        return {};
    const QFileInfo exe(profile.executable);
    const auto engine = exe.absoluteDir();
    auto dir = engine;
    if (!dir.cdUp()) return {};
    const bool bundle = engine.dirName() == "engine";
    if ((!bundle && engine.dirName() != "runtime")
        || (exe.fileName() != "orbiter-production" && !(bundle && exe.fileName() == "run-orbiter"))
        || profile.assets != dir.filePath(bundle ? "resources" : "assets")
        || (release.installsPlanetTiles && profile.planets != dir.filePath(bundle ? "planet-archives" : "planets"))
        || profile.modules != engine.filePath("NativeModules"))
        return {};
    const auto hashes = QJsonDocument::fromJson(release.catalog).object().value("engine").toObject();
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

QString findPackage(const QString &root, const QString &key, const QStringList &names, bool folder)
{
    const auto usable = [folder](const QString &path) {
        return folder ? QFileInfo(path).isDir() && QFileInfo(QDir(path).filePath("orbiter-profile.json")).isFile()
                      : QFileInfo(path).isFile();
    };
    const auto saved = QSettings().value(key).toString();
    if (!saved.isEmpty() && usable(saved))
        return saved;
    auto dirs = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, "orbiter/addons",
                                          QStandardPaths::LocateDirectory);
    if (!root.isEmpty())
        dirs << root << QFileInfo(root).absolutePath();
    dirs << QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (folder) dirs << QDir::home().filePath("Games");
    for (const auto &dir : dirs) {
        for (const auto &name : names) {
            const auto path = QDir(dir).filePath(name);
            if (!dir.isEmpty() && usable(path))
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
    for (int row = 1; const auto *mission = selectedRelease(row); ++row)
        list->addItem(mission->title);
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

    connect(list, &QListWidget::currentRowChanged, this, [this] { setRuntime(runtime); });
    connect(&installer, &QProcess::readyReadStandardOutput, this, [this] {
        const auto output = QString::fromUtf8(installer.readAllStandardOutput()).trimmed();
        if (release && !output.isEmpty())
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
            message->setText(release
                ? tr("%1 is installed. Launch the selected flight here or choose another in Scenarios.").arg(release->title)
                : tr("NASSP is installed. For Apollo instruments, enable ApolloRTCCMFD and ProjectApolloMFD in Flight settings → Modules."));
        } else {
            const auto error = QString::fromUtf8(installer.readAllStandardError()).trimmed();
            message->setText(error.isEmpty() ? tr("Installation was interrupted. You can retry.") : error);
        }
        updateActions();
        if (status == QProcess::NormalExit && code == packageFolderRequired && mayRequestRepairFolder) {
            mayRequestRepairFolder = false;
            if (choosePackage())
                startInstaller();
        }
    });
}

QString AddonsPage::packageSetting() const
{
    return release ? release->packageSetting : QStringLiteral("addons/nasspPackage");
}

void AddonsPage::setRuntime(const SimulatorProfile &profile)
{
    runtime = profile;
    release = selectedRelease(list->currentRow());
    root = release ? releaseRoot(runtime, *release, releaseLayout) : nasspRoot(runtime);
    newRuntime = release ? QDir(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation))
                               .filePath("orbiter/runtimes/" + release->directory) : QString();
    scenario = root.isEmpty() ? QString() : QDir(runtime.scenarioRoot).filePath(release ? release->scenario : lunarOrbit);
    package = findPackage(root, packageSetting(), release ? release->packages : QStringList{packageName},
                          release && release->folderPackage);
    heading->setText(release ? release->title : tr("Project Apollo (NASSP 9)"));
    summary->setText(release ? release->summary : tr("Apollo spacecraft, cockpit instruments and mission scenarios."));
    progress->setAccessibleName(release ? tr("Installing %1").arg(release->title) : tr("Installing NASSP"));
    message->clear();
    if (!root.isEmpty())
        availability->setText(tr("Installation: %1").arg(QDir::toNativeSeparators(root)));
    else if (!release)
        availability->setText(tr("Choose the matching unified Ubuntu 26.04 x86-64 OpenGL installation in Runtime to install this preview."));
    else if (!supportsLinuxRelease())
        availability->setText(tr("%1 requires Linux x86-64 with OpenGL.").arg(release->title));
    else
        availability->setText(tr("%1 needs its compatible Linux OpenGL engine. Use a separate installation at %2.")
                              .arg(release->title, QDir::toNativeSeparators(newRuntime)));
    updateActions();
    if (!launch->isHidden())
        message->setText(release ? tr("%1 is available in this installation.").arg(release->title) : tr("Apollo 11 is available in this installation."));
    else if (release && supportsLinuxRelease() && package.isEmpty()
             && !(root.isEmpty() && QFileInfo::exists(QDir(newRuntime).filePath("Launchpad profile.json"))))
        message->setText(release->folderPackage ? tr("Choose the qualified native %1 package folder to install.").arg(release->title)
                         : tr("Install downloads the 3.7 GB Gemini VIII release. You can also choose a downloaded archive or its first part."));
    else if (!release && !root.isEmpty() && package.isEmpty())
        message->setText(tr("Choose the NASSP 9 preview package (%1) to install.").arg(packageName));
}

void AddonsPage::updateActions()
{
    const auto required = release ? release->modules : QStringList{
        "Vessel/ProjectApollo/Saturn5.so", "Vessel/ProjectApollo/LEM.so", "Plugin/ApolloRTCCMFD.so", "Plugin/ProjectApolloMFD.so"};
    const auto hasFiles = [](const QDir &directory, const QStringList &paths) {
        return std::all_of(paths.cbegin(), paths.cend(), [&](const QString &path) {
            return QFileInfo(directory.filePath(path)).isFile();
        });
    };
    const bool available = !root.isEmpty() && QFileInfo(scenario).isFile() && hasFiles(QDir(runtime.modules), required)
        && (!release || hasFiles(QDir(runtime.assets), release->requiredAssets));
    const bool canInstall = release ? supportsLinuxRelease() : !root.isEmpty();
    list->setEnabled(!busy());
    progress->setVisible(busy());
    launch->setVisible(available);
    launch->setEnabled(available && !busy());
    launch->setText(release ? release->launchLabel : tr("Launch Apollo 11 — Lunar orbit"));
    launch->setObjectName(release ? release->launchButton : "launchApollo");
    browse->setText(release && release->folderPackage ? tr("Choose package folder…") : tr("Choose package…"));
    browse->setVisible(canInstall);
    browse->setEnabled(!busy());
    browse->setToolTip(package);
    install->setObjectName(release ? release->installButton : "installNassp");
    install->setEnabled(canInstall && !busy());
    if (!release)
        install->setText(available ? tr("Verify or repair NASSP") : tr("Install NASSP"));
    else if (root.isEmpty())
        install->setText(QFileInfo::exists(QDir(newRuntime).filePath("Launchpad profile.json"))
            ? tr("Use compatible OpenGL runtime") : release->setupLabel);
    else
        install->setText(available ? tr("Verify or repair %1").arg(release->title) : tr("Install %1").arg(release->title));
}

bool AddonsPage::choosePackage()
{
    const auto start = package.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) : package;
    const auto path = release && release->folderPackage
        ? QFileDialog::getExistingDirectory(this, tr("Choose the native %1 package folder").arg(release->title), start)
        : QFileDialog::getOpenFileName(this, release ? tr("Choose Gemini VIII release") : tr("Choose NASSP 9 package"),
              start, release ? tr("Gemini release (*.tar.zst *.tar.zst.part01)") : tr("NASSP installer (*.pyz)"));
    if (path.isEmpty()) return false;
    package = path;
    message->setText(tr("Selected package: %1").arg(QDir::toNativeSeparators(path)));
    updateActions();
    return true;
}

void AddonsPage::installPackage()
{
    if (!install->isEnabled() || busy()) return;
    settingUp = release && root.isEmpty();
    const auto managedProfile = QDir(newRuntime).filePath("Launchpad profile.json");
    if (settingUp && QFileInfo::exists(managedProfile)) {
        try {
            QString layout;
            if (releaseRoot(SimulatorProfile::load(managedProfile), *release, layout) == newRuntime)
                emit runtimeRequested(managedProfile);
            else
                message->setText(tr("The engine at %1 differs from the %2 package.").arg(newRuntime, release->title));
        } catch (const std::exception &error) {
            message->setText(QString::fromUtf8(error.what()));
        }
        return;
    }
    if ((!release && !QFileInfo(package).isFile())
        || (settingUp && release->folderPackage && package.isEmpty())) {
        package.clear();
        if (!choosePackage()) return;
    }
    mayRequestRepairFolder = release && release->folderPackage && !settingUp;
    startInstaller();
}

void AddonsPage::startInstaller()
{
    QFile helper(release ? ":/launchpad/install/install_bundle.py" : ":/launchpad/install/install_nassp.py");
    if (!helper.open(QIODevice::ReadOnly)) {
        message->setText(tr("Could not open the add-on installer helper."));
        return;
    }
    QStringList args{"-I", "-c", QString::fromUtf8(helper.readAll())};
    QByteArray files;
    if (release) {
        args << (settingUp ? "setup" : releaseLayout) << (settingUp ? newRuntime : root);
        if (!package.isEmpty()) args << package;
        files = release->catalog;
        if (files.isEmpty()) {
            message->setText(tr("Could not read the %1 file catalog.").arg(release->title));
            return;
        }
    } else {
        args << package << root;
    }
    message->setText(release ? tr("Checking the %1 package…").arg(release->title) : tr("Checking the package and installing NASSP…"));
    installer.start("python3", args);
    if (release)
        installer.write(files);
    installer.closeWriteChannel();
    updateActions();
    emit busyChanged(true);
}
