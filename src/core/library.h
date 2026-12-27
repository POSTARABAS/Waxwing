#pragma once
#include <QApplication>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QMediaMetaData>
#include <QQueue>
#include <QtWidgets>
#include "../ui/theme.h"
#include "online.h"

// Id ranges: library files < 1,000,000 <= online (YouTube) tracks < 2,000,000 <= files that are only in playlists.
static constexpr int OnlineIdBase = 1000000;
static constexpr int ExtraIdBase  = 2000000;

// Mime type used when dragging a song onto a playlist in the sidebar.
inline constexpr const char* kTrackMime = "application/x-waxwing-track";

enum TrackRole {
    IdRole = Qt::UserRole + 1,
    ArtistRole,
    AlbumRole,
    DurationRole,
    CoverRole,
    SearchRole,
    PendingRole     // true if track is a pending match (query but no videoId yet)
};

struct MetaResult {
    int     id = -1;
    QString title, artist, album;
    qint64  durationMs = 0;
    QImage  cover;
};

struct Track {
    int     id = 0;
    QString path, title, artist, album;
    qint64  durationMs = 0;
    QPixmap cover, thumb;
    QColor  tint;               // invalid until cover art is known
    bool    online = false;     // true = YouTube stream (no local file)
    QString videoId, thumbUrl;
    // Dir2 additions
    QString webUrl;             // for non-YouTube online sources
    QString query;              // "Artist Title" search query for unmatched imports
    bool    locked = false;     // metadata is authoritative (CSV/Deezer imports)

    bool pending() const { return online && videoId.isEmpty() && !query.isEmpty(); }
    QString key()  const { return online ? (QStringLiteral("yt:") + videoId) : path; }
    qint64  addedMs = 0;          // only set for rows of a playlist page
};

// ============================================================================
//  MetaLoader: reads tags + cover art one file at a time via a hidden QMediaPlayer
// ============================================================================
class MetaLoader : public QObject
{
    Q_OBJECT
public:
    explicit MetaLoader(QObject* parent = nullptr) : QObject(parent)
    {
        m_player = new QMediaPlayer(this);
        // Qt's GStreamer backend (Linux) reads no tags at all unless an output is attached.
        auto* silent = new QAudioOutput(this);
        silent->setMuted(true);
        m_player->setAudioOutput(silent);
        m_timeout.setSingleShot(true);
        m_timeout.setInterval(4000);
        connect(&m_timeout, &QTimer::timeout, this, [this] { finish(); });

        connect(m_player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus s) {
            if (!m_busy) return;
            if (s == QMediaPlayer::LoadedMedia) {
                const int id = m_cur.first;
                QTimer::singleShot(40, this, [this, id] { if (m_busy && m_cur.first == id) finish(); });
            } else if (s == QMediaPlayer::InvalidMedia) {
                finish();
            }
        });
        connect(m_player, &QMediaPlayer::errorOccurred, this, [this] { if (m_busy) finish(); });
    }

    void enqueue(int id, const QString& path)
    {
        m_queue.enqueue(qMakePair(id, path));
        if (!m_busy) QTimer::singleShot(0, this, &MetaLoader::next);
    }

signals:
    void loaded(const MetaResult& r);

private:
    void next()
    {
        if (m_busy || m_queue.isEmpty()) return;
        m_cur = m_queue.dequeue();
        m_busy = true;
        m_timeout.start();
        m_player->setSource(QUrl::fromLocalFile(m_cur.second));
    }

    void finish()
    {
        if (!m_busy) return;
        m_timeout.stop();

        MetaResult r;
        r.id = m_cur.first;
        const QMediaMetaData md = m_player->metaData();
        r.title  = md.stringValue(QMediaMetaData::Title);
        r.artist = md.stringValue(QMediaMetaData::ContributingArtist);
        if (r.artist.isEmpty()) r.artist = md.stringValue(QMediaMetaData::AlbumArtist);
        if (r.artist.isEmpty()) r.artist = md.stringValue(QMediaMetaData::Author);
        r.album = md.stringValue(QMediaMetaData::AlbumTitle);
        r.durationMs = m_player->duration();
        r.cover = md.value(QMediaMetaData::CoverArtImage).value<QImage>();
#if QT_VERSION < QT_VERSION_CHECK(6, 5, 0)
        // newer Qt folds the thumbnail into CoverArtImage and deprecates this key
        if (r.cover.isNull())
            r.cover = md.value(QMediaMetaData::ThumbnailImage).value<QImage>();
#endif

        m_busy = false;
        m_player->setSource(QUrl());
        emit loaded(r);
        QTimer::singleShot(0, this, &MetaLoader::next);
    }

    QMediaPlayer* m_player = nullptr;
    QTimer        m_timeout;
    QQueue<QPair<int, QString>> m_queue;
    QPair<int, QString> m_cur;
    bool          m_busy = false;
};

// ============================================================================
//  TrackModel
// ============================================================================
constexpr int kAddedRole = Qt::UserRole + 40;

class TrackModel : public QAbstractListModel
{
    Q_OBJECT
public:
    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex& parent = QModelIndex()) const override
    {
        return parent.isValid() ? 0 : int(m_tracks.size());
    }

    QVariant data(const QModelIndex& ix, int role) const override
    {
        if (!ix.isValid() || ix.row() < 0 || ix.row() >= m_tracks.size()) return {};
        const Track& t = m_tracks[ix.row()];
        switch (role) {
        case Qt::DisplayRole: return t.title;
        case IdRole:          return t.id;
        case ArtistRole:      return t.artist;
        case AlbumRole:       return t.album;
        case DurationRole:    return t.durationMs;
        case CoverRole:       return t.thumb;
        case SearchRole:      return t.title + QLatin1Char(' ') + t.artist + QLatin1Char(' ') + t.album;
        case PendingRole:     return t.pending();
        case kAddedRole:      return t.addedMs;
        }
        return {};
    }

    // Returns ids of newly added tracks (duplicates are skipped).
    QVector<int> append(const QStringList& paths)
    {
        QVector<int> ids;
        QVector<Track> add;
        for (const QString& p : paths) {
            const QString abs = QFileInfo(p).absoluteFilePath();
            if (m_paths.contains(abs)) continue;
            m_paths.insert(abs);
            Track t;
            t.id = m_nextId++;
            m_pathToId.insert(abs, t.id);
            t.path = abs;
            t.title = QFileInfo(abs).completeBaseName();
            t.artist = QStringLiteral("Unknown artist");
            add.push_back(t);
            ids.push_back(t.id);
        }
        if (add.isEmpty()) return ids;
        beginInsertRows(QModelIndex(), int(m_tracks.size()), int(m_tracks.size() + add.size() - 1));
        m_tracks += add;
        endInsertRows();
        emit libraryChanged();
        return ids;
    }

    void remove(int id)
    {
        const int row = rowOf(id);
        if (row < 0) return;
        beginRemoveRows(QModelIndex(), row, row);
        m_paths.remove(m_tracks[row].path);
        m_pathToId.remove(m_tracks[row].path);
        m_tracks.removeAt(row);
        endRemoveRows();
        emit libraryChanged();
    }

    // Library id of a file path, or -1.
    int idForPath(const QString& path) const
    {
        return m_pathToId.value(QFileInfo(path).absoluteFilePath(), -1);
    }

    // Merges non-empty fields of a MetaResult into a track.
    static void mergeMeta(Track& t, const MetaResult& r)
    {
        if (!r.title.trimmed().isEmpty())  t.title  = r.title.trimmed();
        if (!r.artist.trimmed().isEmpty()) t.artist = r.artist.trimmed();
        if (!r.album.trimmed().isEmpty())  t.album  = r.album.trimmed();
        if (r.durationMs > 0) t.durationMs = r.durationMs;
        if (!r.cover.isNull()) {
            const QImage big = (r.cover.width() > 640 || r.cover.height() > 640)
                ? r.cover.scaled(640, 640, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                : r.cover;
            t.cover = QPixmap::fromImage(big);
            t.thumb = QPixmap::fromImage(r.cover.scaled(96, 96, Qt::KeepAspectRatioByExpanding,
                                                        Qt::SmoothTransformation));
            t.tint = Theme::tintFrom(r.cover);
        }
    }

    void applyMeta(const MetaResult& r)
    {
        const int row = rowOf(r.id);
        if (row < 0) return;
        mergeMeta(m_tracks[row], r);
        emit dataChanged(index(row), index(row));
        emit libraryChanged();
    }

    // ---- online results (separate model instance from the offline library)
    void setIdBase(int base) { m_nextId = base; }

    void clear()
    {
        if (m_tracks.isEmpty()) return;
        beginResetModel();
        m_tracks.clear();
        m_paths.clear();
        m_pathToId.clear();
        m_ids.clear();
        endResetModel();
        emit libraryChanged();
    }

    // Appends search results (duplicates by video id are skipped); returns new ids.
    QVector<int> appendOnline(const QVector<OnlineItem>& items)
    {
        QVector<int> ids;
        QVector<Track> add;
        for (const OnlineItem& it : items) {
            const QString key = QStringLiteral("yt:") + it.id;
            if (m_paths.contains(key)) continue;
            m_paths.insert(key);
            Track t;
            t.id = m_nextId++;
            t.online = true;
            t.videoId = it.id;
            t.path = QStringLiteral("https://www.youtube.com/watch?v=") + it.id;
            t.title = it.title;
            t.artist = it.artist;
            t.album = it.album;
            t.durationMs = it.durationMs;
            t.thumbUrl = it.thumbUrl;
            add.push_back(t);
            ids.push_back(t.id);
        }
        if (add.isEmpty()) return ids;
        beginInsertRows(QModelIndex(), int(m_tracks.size()), int(m_tracks.size() + add.size() - 1));
        m_tracks += add;
        endInsertRows();
        emit libraryChanged();
        return ids;
    }

    // Appends tracks that already carry their own (shared) ids. Duplicate ids are skipped.
    QVector<int> appendTracks(const QVector<Track>& ts)
    {
        QVector<int> ids;
        QVector<Track> add;
        for (const Track& t : ts) {
            if (t.id <= 0 || m_ids.contains(t.id)) continue;
            m_ids.insert(t.id);
            add.push_back(t);
            ids.push_back(t.id);
        }
        if (add.isEmpty()) return ids;
        beginInsertRows(QModelIndex(), int(m_tracks.size()), int(m_tracks.size() + add.size() - 1));
        m_tracks += add;
        endInsertRows();
        emit libraryChanged();
        return ids;
    }

    // Moves a row so that it ends up at index `to` (used to reorder a playlist in place).
    bool moveRow(int from, int to)
    {
        if (from == to || from < 0 || to < 0 || from >= m_tracks.size() || to >= m_tracks.size()) return false;
        if (!beginMoveRows(QModelIndex(), from, from, QModelIndex(), to > from ? to + 1 : to)) return false;
        m_tracks.move(from, to);
        endMoveRows();
        emit libraryChanged();
        return true;
    }

    void removeAtRow(int row)
    {
        if (row < 0 || row >= m_tracks.size()) return;
        beginRemoveRows(QModelIndex(), row, row);
        m_ids.remove(m_tracks[row].id);
        m_tracks.removeAt(row);
        endRemoveRows();
        emit libraryChanged();
    }

    const Track& at(int row) const { return m_tracks[row]; }

    QVector<int> ids() const
    {
        QVector<int> v;
        v.reserve(m_tracks.size());
        for (const Track& t : m_tracks) v.push_back(t.id);
        return v;
    }

    void setDuration(int id, qint64 ms)
    {
        const int row = rowOf(id);
        if (row < 0 || ms <= 0 || m_tracks[row].durationMs == ms) return;
        m_tracks[row].durationMs = ms;
        emit dataChanged(index(row), index(row));
        emit libraryChanged();
    }

    const Track* byId(int id) const
    {
        for (const Track& t : m_tracks) if (t.id == id) return &t;
        return nullptr;
    }

    int rowOf(int id) const
    {
        for (int i = 0; i < m_tracks.size(); ++i) if (m_tracks[i].id == id) return i;
        return -1;
    }

    QStringList paths() const
    {
        QStringList l;
        for (const Track& t : m_tracks) l << t.path;
        return l;
    }

    qint64 totalDuration() const
    {
        qint64 s = 0;
        for (const Track& t : m_tracks) s += t.durationMs;
        return s;
    }

signals:
    void libraryChanged();

private:
    QVector<Track> m_tracks;
    QSet<QString>  m_paths;
    QHash<QString, int> m_pathToId;
    QSet<int>      m_ids;
    int            m_nextId = 1;
};

// Shows only the first N rows of its source (used for the compact "Songs" list in search results).
class HeadProxy : public QSortFilterProxyModel
{
public:
    using QSortFilterProxyModel::QSortFilterProxyModel;
    void setLimit(int n)
    {
        m_limit = n;
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
        beginFilterChange();
        endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
        invalidateFilter();
#endif
    }

protected:
    bool filterAcceptsRow(int row, const QModelIndex&) const override { return row < m_limit; }

private:
    int m_limit = 4;
};
