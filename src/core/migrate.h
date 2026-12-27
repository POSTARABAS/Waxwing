#pragma once
#include <QtCore>

// ============================================================================
//  The app used to be called "Pulsify" and stored everything under
//  PulsePlayer/Pulse. On the first run under the new name, copy it all across:
//  library, settings, Google sign-in, playlists, theme backgrounds and yt-dlp.
//  Copies only, so the old version keeps working if it is still installed.
// ============================================================================
namespace Migrate {

inline bool copyTree(const QString& from, const QString& to)
{
    const QFileInfo fi(from);
    if (!fi.exists()) return false;
    if (fi.isFile()) {
        QDir().mkpath(QFileInfo(to).absolutePath());
        return QFile::exists(to) || QFile::copy(from, to);
    }
    bool ok = true;
    const QDir dir(from);
    for (const QString& name : dir.entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot))
        ok = copyTree(dir.filePath(name), to + QLatin1Char('/') + name) && ok;
    return ok;
}

// Must run after the application and organization names are set, and before anything reads settings.
inline void fromPreviousName()
{
    QSettings now;
    now.setFallbacksEnabled(false);
    if (now.contains(QStringLiteral("migration/done"))) return;

    const QString newDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    // Ask Qt where the old name kept its files (the layout differs between platforms).
    const QString org = QCoreApplication::organizationName(), app = QCoreApplication::applicationName();
    QCoreApplication::setOrganizationName(QStringLiteral("PulsePlayer"));
    QCoreApplication::setApplicationName(QStringLiteral("Pulse"));
    const QString oldDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QCoreApplication::setOrganizationName(org);
    QCoreApplication::setApplicationName(app);

    bool ok = true;
    const QPair<QString, QString> files[] = {
        { QStringLiteral("/pulse-data.json"), QStringLiteral("/waxwing-data.json") },
        { QStringLiteral("/home-cache.json"), QStringLiteral("/home-cache.json") },
        { QStringLiteral("/backgrounds"),     QStringLiteral("/backgrounds") },
        { QStringLiteral("/bin"),             QStringLiteral("/bin") },
    };
    for (const auto& f : files)
        if (QFileInfo::exists(oldDir + f.first)) ok = copyTree(oldDir + f.first, newDir + f.second) && ok;

    QSettings old(QStringLiteral("PulsePlayer"), QStringLiteral("Pulse"));
    old.setFallbacksEnabled(false);
    // stored paths that pointed into the old data folder follow the copied files
    auto moved = [&](const QString& p) {
        return p.startsWith(oldDir + QLatin1Char('/')) ? newDir + p.mid(oldDir.size()) : p;
    };
    for (const QString& key : old.allKeys()) {
        if (now.contains(key)) continue;            // never overwrite anything set under the new name
        QVariant v = old.value(key);
        if (key == QLatin1String("theme/image") || key == QLatin1String("ytdlpPath") || key == QLatin1String("yt/path")) {
            v = moved(v.toString());
        } else if (key == QLatin1String("theme/custom")) {
            QByteArray js = v.toByteArray();
            js.replace((oldDir + QLatin1Char('/')).toUtf8(), (newDir + QLatin1Char('/')).toUtf8());
            v = js;
        }
        now.setValue(key, v);
    }
    if (ok) now.setValue(QStringLiteral("migration/done"), true);     // a failed copy is retried next launch
    now.sync();
}

} // namespace Migrate
