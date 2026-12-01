#pragma once

#include <QString>
#include <QStringList>

struct HiResPlanetsSummary {
    QString texturesRoot;
    QStringList bodies;
    qint64 totalBytes = 0;
    int fileCount = 0;
};

QString defaultHiResPlanetsDir();
QString hiResPlanetsDir();
void setHiResPlanetsDir(const QString &path);
bool useHiResPlanets();
void setUseHiResPlanets(bool enabled);

HiResPlanetsSummary inspectHiResPlanets(const QString &dir);
QString prepareHiResPlanetOverlay(const QString &stockPlanetsDir, const QString &hiResDir, QString *error = nullptr);
