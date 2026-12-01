#include "PlanetTextures.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>

#ifdef Q_OS_UNIX
#include <cerrno>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace {
constexpr char modeKey[] = "simulator/planetTextures/mode";
constexpr char pathKey[] = "simulator/planetTextures/path";

QString cleanedPath(const QString &path)
{
    if (path.isEmpty())
        return {};
    const QFileInfo info(path);
    const QString canonical = info.canonicalFilePath();
    return canonical.isEmpty() ? QDir::cleanPath(info.absoluteFilePath()) : canonical;
}

HiResPlanetsSummary scanTexturesRoot(const QString &texturesRoot)
{
    HiResPlanetsSummary summary;
    const QDir root(texturesRoot);
    if (!root.exists())
        return summary;
    summary.texturesRoot = root.absolutePath();
    QSet<QString> bodySet;
    for (const auto &bodyEntry : root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
        if (bodyEntry.isSymLink())
            continue;
        const QDir bodyDir(bodyEntry.absoluteFilePath());
        QDir archiveDir;
        for (const auto &subEntry : bodyDir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            if (!subEntry.isSymLink() && subEntry.fileName().compare("Archive", Qt::CaseInsensitive) == 0) {
                archiveDir = QDir(subEntry.absoluteFilePath());
                break;
            }
        }
        if (!archiveDir.exists())
            continue;
        bool bodyHasTree = false;
        for (const auto &treeEntry : archiveDir.entryInfoList({"*.tree", "*.TREE"}, QDir::Files | QDir::NoDotAndDotDot)) {
            if (!treeEntry.isSymLink() && treeEntry.size() > 0) {
                ++summary.fileCount;
                summary.totalBytes += treeEntry.size();
                bodyHasTree = true;
            }
        }
        if (bodyHasTree)
            bodySet.insert(bodyEntry.fileName());
    }
    summary.bodies = bodySet.values();
    summary.bodies.sort(Qt::CaseInsensitive);
    return summary;
}

struct OverlayEntry {
    QString relativePath;
    QString sourcePath;
};

void collectOverlayFiles(const QString &texturesRoot, QMap<QString, OverlayEntry> &entries,
                         QMap<QString, QString> &dirCasing)
{
    const QDir base(texturesRoot);
    if (!base.exists())
        return;
    QDirIterator it(base.absolutePath(), QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        const QFileInfo info = it.fileInfo();
        if (info.isSymLink())
            continue;
        const QString rel = base.relativeFilePath(info.absoluteFilePath());
        const QStringList parts = rel.split('/', Qt::SkipEmptyParts);
        if (parts.isEmpty())
            continue;
        QStringList normalizedParts;
        QString lowerDir;
        for (int i = 0; i + 1 < parts.size(); ++i) {
            lowerDir = lowerDir.isEmpty() ? parts[i].toLower() : lowerDir + '/' + parts[i].toLower();
            auto dirIt = dirCasing.constFind(lowerDir);
            if (dirIt == dirCasing.constEnd())
                dirIt = dirCasing.insert(lowerDir, parts[i]);
            normalizedParts.append(*dirIt);
        }
        normalizedParts.append(parts.last());
        const QString normalizedRel = normalizedParts.join('/');
        const QString lowerRel = normalizedRel.toLower();
        if (!entries.contains(lowerRel))
            entries.insert(lowerRel, {normalizedRel, info.absoluteFilePath()});
    }
}

void pruneStaleOverlayEntries(const QString &overlayTexturesRoot, const QSet<QString> &expectedFiles)
{
    QDirIterator it(overlayTexturesRoot, QDir::Files | QDir::System | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    const QDir base(overlayTexturesRoot);
    QStringList toRemove;
    while (it.hasNext()) {
        it.next();
        const QFileInfo info = it.fileInfo();
        const QString rel = base.relativeFilePath(info.absoluteFilePath());
        if (info.isSymLink() || !expectedFiles.contains(rel))
            toRemove.append(info.absoluteFilePath());
    }
    for (const auto &file : toRemove)
        QFile::remove(file);

    QStringList dirs;
    QDirIterator dirIt(overlayTexturesRoot, QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (dirIt.hasNext())
        dirs.append(dirIt.next());
    std::sort(dirs.begin(), dirs.end(), [](const QString &a, const QString &b) {
        return a.size() > b.size();
    });
    for (const auto &dir : dirs)
        QDir().rmdir(dir);
}

bool linkOrCopyFile(const QString &sourcePath, const QString &targetPath, QString *error)
{
    const QFileInfo targetInfo(targetPath);
    if (!QDir().mkpath(targetInfo.absolutePath())) {
        if (error)
            *error = QObject::tr("Could not create planet texture directory: %1").arg(targetInfo.absolutePath());
        return false;
    }
#ifdef Q_OS_UNIX
    const QByteArray srcBytes = QFile::encodeName(sourcePath);
    const QByteArray dstBytes = QFile::encodeName(targetPath);
    struct stat srcStat{}, dstStat{};
    if (::stat(srcBytes.constData(), &srcStat) != 0) {
        if (error)
            *error = QObject::tr("Could not stat planet texture %1: %2").arg(sourcePath, QString::fromLocal8Bit(std::strerror(errno)));
        return false;
    }
    if (::lstat(dstBytes.constData(), &dstStat) == 0) {
        if (S_ISREG(dstStat.st_mode) && dstStat.st_dev == srcStat.st_dev && dstStat.st_ino == srcStat.st_ino)
            return true;
        if (S_ISDIR(dstStat.st_mode))
            QDir(targetPath).removeRecursively();
        else
            ::unlink(dstBytes.constData());
    }
    if (::link(srcBytes.constData(), dstBytes.constData()) == 0)
        return true;
    if (errno != EXDEV) {
        if (error)
            *error = QObject::tr("Could not link planet texture %1 to %2: %3")
                         .arg(sourcePath, targetPath, QString::fromLocal8Bit(std::strerror(errno)));
        return false;
    }
#else
    const QFileInfo srcInfo(sourcePath);
    if (targetInfo.exists() && !targetInfo.isSymLink() && targetInfo.isFile()
        && targetInfo.size() == srcInfo.size() && targetInfo.lastModified() == srcInfo.lastModified()) {
        return true;
    }
    if (targetInfo.exists()) {
        if (targetInfo.isDir())
            QDir(targetPath).removeRecursively();
        else
            QFile::remove(targetPath);
    }
#endif
    QFile file(sourcePath);
    if (!file.copy(targetPath)) {
        if (error)
            *error = QObject::tr("Could not copy planet texture %1 to %2: %3").arg(sourcePath, targetPath, file.errorString());
        return false;
    }
    return true;
}
} // namespace

QString defaultHiResPlanetsDir()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation))
        .filePath(QStringLiteral("orbiter/planets-hires"));
}

QString hiResPlanetsDir()
{
    const QString configured = QSettings().value(pathKey).toString().trimmed();
    return configured.isEmpty() ? defaultHiResPlanetsDir() : configured;
}

void setHiResPlanetsDir(const QString &path)
{
    QSettings settings;
    const QString clean = cleanedPath(path);
    const QString cleanDefault = cleanedPath(defaultHiResPlanetsDir());
    if (clean.isEmpty() || clean == cleanDefault)
        settings.remove(pathKey);
    else
        settings.setValue(pathKey, clean);
}

bool useHiResPlanets()
{
    return QSettings().value(modeKey, QStringLiteral("standard")).toString()
               .compare(QStringLiteral("hires"), Qt::CaseInsensitive) == 0;
}

void setUseHiResPlanets(bool enabled)
{
    QSettings().setValue(modeKey, enabled ? QStringLiteral("hires") : QStringLiteral("standard"));
}

HiResPlanetsSummary inspectHiResPlanets(const QString &dir)
{
    if (dir.isEmpty())
        return {};
    const QDir root(dir);
    if (!root.exists())
        return {};
    for (const auto &sub : root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (!sub.isSymLink() && sub.fileName().compare(QStringLiteral("Textures"), Qt::CaseInsensitive) == 0) {
            const auto nested = scanTexturesRoot(sub.absoluteFilePath());
            if (nested.fileCount > 0)
                return nested;
        }
    }
    return scanTexturesRoot(root.absolutePath());
}

QString prepareHiResPlanetOverlay(const QString &stockPlanetsDir, const QString &hiResDir, QString *error)
{
    if (error)
        error->clear();
    const auto summary = inspectHiResPlanets(hiResDir);
    if (summary.fileCount == 0)
        return stockPlanetsDir;

    const QString stockCanonical = cleanedPath(stockPlanetsDir);
    const QString hiResCanonical = cleanedPath(summary.texturesRoot);
    const QByteArray keyInput = (stockCanonical + '\n' + hiResCanonical).toUtf8();
    const QString key = QString::fromLatin1(
        QCryptographicHash::hash(keyInput, QCryptographicHash::Sha256).toHex().left(16));
    const QString overlayRoot = QDir(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation))
                                    .filePath(QStringLiteral("orbiter/planets-overlay/") + key);
    const QString overlayTextures = QDir(overlayRoot).filePath(QStringLiteral("Textures"));
    if (!QDir().mkpath(overlayTextures)) {
        if (error)
            *error = QObject::tr("Could not create planet overlay directory: %1").arg(overlayTextures);
        return {};
    }

    QMap<QString, OverlayEntry> entries;
    QMap<QString, QString> dirCasing;
    collectOverlayFiles(summary.texturesRoot, entries, dirCasing);
    collectOverlayFiles(QDir(stockCanonical).filePath(QStringLiteral("Textures")), entries, dirCasing);

    QSet<QString> expectedFiles;
    for (const auto &entry : std::as_const(entries))
        expectedFiles.insert(entry.relativePath);
    pruneStaleOverlayEntries(overlayTextures, expectedFiles);

    const QDir dstBase(overlayTextures);
    for (const auto &entry : std::as_const(entries)) {
        if (!linkOrCopyFile(entry.sourcePath, dstBase.filePath(entry.relativePath), error))
            return {};
    }
    return overlayRoot;
}
