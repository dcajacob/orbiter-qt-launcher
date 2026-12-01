#include "RuntimeLibrary.h"
#include "Launchpad.h"

#include <QApplication>
#include <QComboBox>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeWidget>

static bool writeFile(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

class LibraryTest : public QObject {
    Q_OBJECT
private slots:
    void bundledResources();
    void selectRuntimeAndLaunchScenario();
    void searchPrecedence();
#ifdef Q_OS_LINUX
    void installedUserState();
#endif
};

void LibraryTest::bundledResources()
{
    for (const auto *path : {":/launchpad/banner.bmp", ":/launchpad/Icon64.bmp",
            ":/launchpad/about/credit.htm", ":/launchpad/about/Disclaimer.txt",
            ":/launchpad/scenarios/Default/Challenges/Challenge2/Index.htm",
            ":/launchpad/scenarios/Default/Challenges/Challenge2/orbit.jpg"}) {
        QFile file(path);
        QVERIFY2(file.open(QIODevice::ReadOnly) && file.size() > 0, path);
    }
}

void LibraryTest::selectRuntimeAndLaunchScenario()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QDir root(temp.path());
#ifdef Q_OS_LINUX
    qputenv("XDG_DATA_HOME", root.filePath("personal").toUtf8());
#endif
    const QString marker = root.filePath("session.json");
    const QStringList folders{"OpenGL", "Vulkan", "D3D9", "Alternate OpenGL", "Mission bundle"};
    QStringList profiles;
    for (const auto &name : folders) {
        const QDir dir(root.filePath(name));
        QVERIFY(dir.mkpath("assets/Scenarios"));
        QString engine = name == "Mission bundle" ? "run-orbiter" : "orbiter-production";
#ifdef Q_OS_WIN
        engine += ".exe";
#endif
        QVERIFY(QFile::copy(QCoreApplication::applicationFilePath(), dir.filePath(engine)));
        const QString scene = "assets/Scenarios/" + name + ".scn";
        QVERIFY(writeFile(dir.filePath(scene), "BEGIN_DESC\nTest flight\nEND_DESC\n"));
        QVERIFY(writeFile(dir.filePath("Orbiter.cfg"), {}));
        QVERIFY(writeFile(dir.filePath("Other.cfg"), {}));
        QJsonObject json{{"mode", "native"}, {"assets", "assets"}, {"modules","."}, {"planets","."},
            {"data","."}, {"executable", engine}, {"config", "Orbiter.cfg"}, {"saves", "user/saves"},
            {"scenarioConfigs", QJsonObject{{scene, "Other.cfg"}}},
            {"environment", QJsonObject{{"ORBITER_TEST_CAPTURE", marker}}}};
        if (name == "Vulkan" || name == "D3D9")
            json.insert("graphics", name.toLower());
        profiles << dir.filePath("orbiter-profile.json");
        QVERIFY(writeFile(profiles.last(), QJsonDocument(json).toJson()));
    }
    QVERIFY(root.mkpath("module-only/Modules"));
    QVERIFY(writeFile(root.filePath("module-only/module.json"), R"({"name":"SpaceX"})"));
    QVERIFY(writeFile(root.filePath("fly-runway33"), "#!/bin/sh\n"));
    QVERIFY(root.mkpath("Partial"));
    QVERIFY(writeFile(root.filePath("Partial/vulkan.json"), R"({"mode":"native","executable":"missing"})"));
    QCOMPARE(findOrbiterRuntimes({profiles.last(), root.filePath("module-only"), root.filePath("Partial")}).size(), 0);
    QCOMPARE(findOrbiterRuntimes(profiles + QStringList{root.path()}).size(), 3);
    rememberProjectRuntime(profiles.last()); // migrate a selection from the older chooser
    Launchpad window({}, profiles, true);
    window.show();
    auto *box = window.findChild<QComboBox *>("runtimeSelector");
    auto *tree = window.findChild<QTreeWidget *>("scenarioTree");
    auto *launch = window.findChild<QPushButton *>("launchButton");
    QVERIFY(box && tree && launch);
    auto *tabs = window.findChild<QTabWidget *>("launchpadTabs");
    auto *install = window.findChild<QPushButton *>("installNassp");
    auto *apollo = window.findChild<QPushButton *>("launchApollo");
    QVERIFY(tabs && install && apollo);
    QCOMPARE(tabs->tabText(1), QString("Add-ons"));
    tabs->setCurrentIndex(1);
    for (int i = 0; i < 3; ++i) {
        box->setCurrentIndex(i);
        QVERIFY(box->isVisible());
        QVERIFY(!install->isEnabled()); // An OpenGL label alone is insufficient.
        QVERIFY(!apollo->isVisible());
        QVERIFY(!launch->isVisible());
    }
    auto *addons = window.findChild<QListWidget *>("addonList");
    QVERIFY(addons);
    QCOMPARE(addons->count(), 7);
    QCOMPARE(addons->item(1)->text(), QString("Gemini VIII"));
    addons->setCurrentRow(1);
    auto *gemini = window.findChild<QPushButton *>("installGemini");
    auto *docking = window.findChild<QPushButton *>("launchGemini");
    QVERIFY(gemini && docking);
    for (int i = 0; i < 3; ++i) {
        box->setCurrentIndex(i);
        QVERIFY(!docking->isVisible());
        QVERIFY(gemini->text().contains("OpenGL runtime"));
    }
    QCOMPARE(addons->item(2)->text(), QString("Project Mercury X"));
    addons->setCurrentRow(2);
    auto *mercury = window.findChild<QPushButton *>("installMercury");
    auto *friendship = window.findChild<QPushButton *>("launchMercury");
    QVERIFY(mercury && friendship);
    for (int i = 0; i < 3; ++i) {
        box->setCurrentIndex(i);
        QVERIFY(!friendship->isVisible());
        QVERIFY(mercury->text().contains("OpenGL runtime"));
        QCOMPARE(box->count(), 3);
    }
    QCOMPARE(addons->item(3)->text(), QString("Crew Dragon"));
    addons->setCurrentRow(3);
    auto *dragon = window.findChild<QPushButton *>("installCrewDragon");
    auto *demo2 = window.findChild<QPushButton *>("launchCrewDragon");
    QVERIFY(dragon && demo2);
    for (int i = 0; i < box->count(); ++i) {
        box->setCurrentIndex(i);
        QVERIFY(!demo2->isVisible());
        QVERIFY(dragon->text().contains("OpenGL runtime"));
        QCOMPARE(box->count(), 3);
    }
    QCOMPARE(addons->item(4)->text(), QString("Falcon 9"));
    addons->setCurrentRow(4);
    auto *falcon = window.findChild<QPushButton *>("installFalcon9");
    auto *og2 = window.findChild<QPushButton *>("launchFalcon9");
    QVERIFY(falcon && og2);
    QCOMPARE(og2->text(), QString("Launch Falcon 9 — OG2 parking orbit"));
    for (int i = 0; i < box->count(); ++i) {
        box->setCurrentIndex(i);
        QVERIFY(!og2->isVisible());
        QVERIFY(falcon->text().contains("OpenGL runtime"));
        QCOMPARE(box->count(), 3);
    }
    QCOMPARE(addons->item(5)->text(), QString("Falcon Heavy"));
    addons->setCurrentRow(5);
    auto *heavy = window.findChild<QPushButton *>("installFalconHeavy");
    auto *roadster = window.findChild<QPushButton *>("launchFalconHeavy");
    QVERIFY(heavy && roadster);
    QCOMPARE(roadster->text(), QString("Launch Falcon Heavy — Roadster"));
    for (int i = 0; i < box->count(); ++i) {
        box->setCurrentIndex(i);
        QVERIFY(!roadster->isVisible());
        QVERIFY(heavy->text().contains("OpenGL runtime"));
        QCOMPARE(box->count(), 3);
    }
    QCOMPARE(addons->item(6)->text(), QString("Starship"));
    addons->setCurrentRow(6);
    auto *starship = window.findChild<QPushButton *>("installStarship");
    auto *bocaChica = window.findChild<QPushButton *>("launchStarship");
    QVERIFY(starship && bocaChica);
    QCOMPARE(bocaChica->text(), QString("Launch Starship — Boca Chica"));
    for (int i = 0; i < box->count(); ++i) {
        box->setCurrentIndex(i);
        QVERIFY(!bocaChica->isVisible());
        QVERIFY(starship->text().contains("OpenGL runtime"));
        QCOMPARE(box->count(), 3);
    }
    addons->setCurrentRow(0);
    QVERIFY(!install->isEnabled());
    QVERIFY(!apollo->isVisible());
    box->setCurrentIndex(0);
    tabs->setCurrentIndex(0);
    QCOMPARE(box->count(), 3);
    QCOMPARE(box->currentData().toString(), profiles.first());
    for (int i = 0; i < 3; ++i) {
        box->setCurrentIndex(i);
        QCOMPARE(box->currentText(), folders[i]);
        QVERIFY(tree->currentItem());
        QCOMPARE(tree->currentItem()->text(0), folders[i]);
        QVERIFY(launch->isEnabled());
        QTest::mouseClick(launch, Qt::LeftButton);
        QTRY_VERIFY(QFileInfo::exists(marker) && launch->isEnabled() && window.isVisible());
        QFile result(marker);
        QVERIFY(result.open(QIODevice::ReadOnly));
        const auto record = QJsonDocument::fromJson(result.readAll()).object();
        result.close();
        auto args = record.value("arguments").toVariant().toStringList();
        QDir dir(root.filePath(folders[i]));
        QCOMPARE(QFileInfo(record.value("executable").toString()).absolutePath(), dir.path());
        QCOMPARE(record.value("cwd").toString(), dir.filePath("user"));
        QCOMPARE(args.value(args.indexOf("--scenario") + 1), dir.filePath("assets/Scenarios/" + folders[i] + ".scn"));
        QCOMPARE(args.value(args.indexOf("--config") + 1), dir.filePath("Other.cfg"));
        QCOMPARE(args.value(args.indexOf("--save") + 1), dir.filePath("user/saves/Quicksave.scn"));
        if (i == 0)
            QVERIFY(!args.contains("--graphics"));
        else
            QCOMPARE(args.value(args.indexOf("--graphics") + 1), folders[i].toLower());
        QVERIFY(QFile::remove(marker));
    }
    Launchpad reopened({}, profiles, true);
    QCOMPARE(reopened.findChild<QComboBox *>("runtimeSelector")->currentText(), "D3D9");
    // A bundled mission adapter still loads its own scenarios on explicit startup.
    Launchpad bundled(profiles.last(), profiles);
    auto *bundledBox = bundled.findChild<QComboBox *>("runtimeSelector");
    QCOMPARE(bundledBox->count(), 3);
    QCOMPARE(bundledBox->currentText(), "OpenGL");
    QCOMPARE(bundled.findChild<QTreeWidget *>("scenarioTree")->currentItem()->text(0), "Mission bundle");
    QCOMPARE(lastProjectRuntime(), profiles[2]);
    QVERIFY(QFile::remove(profiles[1]));
    box->setCurrentIndex(1);
    QVERIFY(!launch->isEnabled());
    QCOMPARE(tree->topLevelItemCount(), 0);
}

#ifdef Q_OS_LINUX
void LibraryTest::installedUserState()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QDir install(temp.path());
    qputenv("XDG_DATA_HOME", install.filePath("personal").toUtf8());
    QVERIFY(writeFile(install.filePath("stock-data-receipt.json"), "{}"));
    QVERIFY(install.mkpath("user"));
    QVERIFY(writeFile(install.filePath("user/Orbiter.cfg"), "original"));
    const QString path = install.filePath("Launchpad profile.json");
    QVERIFY(writeFile(path, R"({"mode":"native","config":"user/Orbiter.cfg","saves":"user/Scenarios"})"));
    const auto first = SimulatorProfile::load(path);
    QVERIFY(first.config.startsWith(install.filePath("personal/orbiter/installations/")));
    QVERIFY(QFileInfo(first.saveRoot).isDir());
    QVERIFY(writeFile(first.config, "personal"));
    QCOMPARE(SimulatorProfile::load(path).config, first.config);
    QFile input(first.config);
    QVERIFY(input.open(QIODevice::ReadOnly));
    QCOMPARE(input.readAll(), "personal");
}
#endif

void LibraryTest::searchPrecedence()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QDir root(temp.path());
#ifdef Q_OS_LINUX
    qputenv("XDG_DATA_HOME", root.filePath("personal").toUtf8());
#endif
    const auto clearSettings = [] {
        QSettings library(QSettings::defaultFormat(), QSettings::UserScope,
                          QCoreApplication::organizationName(), "Orbiter Project Launcher");
        library.remove("library/locations");
        library.remove("library/selected");
        QSettings("OrbiterLauncherTest", "Orbiter Launchpad").remove("simulator/profile");
    };
    clearSettings();
    struct Cleanup {
        decltype(clearSettings) fn;
        ~Cleanup() { fn(); }
    } cleanup{clearSettings};

    const auto createRuntimeSet = [&](const QString &label) -> QStringList {
        const QDir dir(root.filePath(label));
        const bool ok = dir.mkpath("assets/Scenarios");
        Q_ASSERT(ok);
        QString engine = "orbiter-production";
#ifdef Q_OS_WIN
        engine += ".exe";
#endif
        const bool copied = QFile::copy(QCoreApplication::applicationFilePath(), dir.filePath(engine));
        Q_ASSERT(copied);
        const bool wroteCfg = writeFile(dir.filePath("Orbiter.cfg"), {});
        const bool wroteScn = writeFile(dir.filePath("assets/Scenarios/Test.scn"), "BEGIN_DESC\nTest\nEND_DESC\n");
        Q_ASSERT(wroteCfg && wroteScn);

        QStringList result;
        const QList<QPair<QString, QString>> defs{
            {"opengl", "linux-profile.json"},
            {"vulkan", "vulkan.json"},
            {"d3d9", "d3d9.json"},
        };
        for (const auto &[graphics, file] : defs) {
            QJsonObject json{{"mode", "native"}, {"graphics", graphics}, {"assets", "assets"},
                             {"modules", "."}, {"planets", "."}, {"data", "."},
                             {"executable", engine}, {"config", "Orbiter.cfg"}, {"saves", "user/saves"}};
            const QString profilePath = dir.filePath(file);
            const bool wroteJson = writeFile(profilePath, QJsonDocument(json).toJson());
            Q_ASSERT(wroteJson);
            result << QFileInfo(profilePath).canonicalFilePath();
        }
        return result;
    };

    const QStringList oldProfiles = createRuntimeSet("old");
    const QStringList registeredProfiles = createRuntimeSet("registered");
    const QStringList searchProfiles = createRuntimeSet("search");
    const QString oldDir = root.filePath("old");
    const QString registeredDir = root.filePath("registered");
    const QString searchDir = root.filePath("search");
    const QString oldOpenGL = oldProfiles.at(0);

    QSettings("OrbiterLauncherTest", "Orbiter Launchpad").setValue("simulator/profile", oldOpenGL);
    rememberProjectRuntime(oldOpenGL);
    rememberLocation(registeredDir);

    {
        Launchpad win({}, {}, true, {oldDir});
        auto *box = win.findChild<QComboBox *>("runtimeSelector");
        QVERIFY(box);
        QCOMPARE(box->count(), 3);
        for (int i = 0; i < 3; ++i)
            QCOMPARE(box->itemData(i).toString(), registeredProfiles.at(i));
        QCOMPARE(box->currentText(), QString("OpenGL"));
        QCOMPARE(box->currentData().toString(), registeredProfiles.at(0));
    }

    rememberProjectRuntime(oldProfiles.at(2));
    {
        Launchpad searchWin({}, {searchDir}, true, {oldDir});
        auto *box = searchWin.findChild<QComboBox *>("runtimeSelector");
        QVERIFY(box);
        QCOMPARE(box->count(), 3);
        for (int i = 0; i < 3; ++i)
            QCOMPARE(box->itemData(i).toString(), searchProfiles.at(i));
        QCOMPARE(box->currentText(), QString("D3D9"));
        QCOMPARE(box->currentData().toString(), searchProfiles.at(2));
    }

    {
        Launchpad explicitWin(oldOpenGL, {searchDir}, false, {oldDir});
        auto *box = explicitWin.findChild<QComboBox *>("runtimeSelector");
        QVERIFY(box);
        QCOMPARE(box->count(), 3);
        QCOMPARE(box->currentText(), QString("OpenGL"));
        QCOMPARE(box->currentData().toString(), oldOpenGL);
        QCOMPARE(box->itemData(1).toString(), searchProfiles.at(1));
        QCOMPARE(box->itemData(2).toString(), searchProfiles.at(2));
    }
}

int main(int argc, char **argv)
{
    if (qEnvironmentVariableIsSet("ORBITER_TEST_CAPTURE")) {
        QCoreApplication app(argc, argv);
        QJsonObject record{{"arguments", QJsonArray::fromStringList(app.arguments())},
            {"executable", app.applicationFilePath()}, {"cwd", QDir::currentPath()}};
        return writeFile(qEnvironmentVariable("ORBITER_TEST_CAPTURE"), QJsonDocument(record).toJson()) ? 0 : 1;
    }
    QApplication app(argc, argv);
    QTemporaryDir settings;
    if (!settings.isValid())
        return 1;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
    app.setOrganizationName("OrbiterLauncherTest");
    app.setApplicationName("Orbiter Launchpad");
    LibraryTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "RuntimeLibrary.Test.moc"
