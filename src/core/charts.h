#pragma once
#include <QtWidgets>
#include <QtNetwork>
#include <functional>
#include "library.h"
#include "online.h"

// ============================================================================
//  ImageCache: downloads cover / artist / avatar pictures (disk cached)
// ============================================================================
class ImageCache : public QObject
{
    Q_OBJECT
public:
    explicit ImageCache(QObject* parent = nullptr) : QObject(parent)
    {
        m_nam = new QNetworkAccessManager(this);
        auto* cache = new QNetworkDiskCache(this);
        cache->setCacheDirectory(Yt::cacheDir(QStringLiteral("HomeShelf")));
        cache->setMaximumCacheSize(150LL * 1024 * 1024);
        m_nam->setCache(cache);
    }

    void request(const QString& url)
    {
        if (url.isEmpty()) return;
        const auto it = m_done.constFind(url);
        if (it != m_done.constEnd()) {
            const QPixmap pm = it.value();
            QTimer::singleShot(0, this, [this, url, pm] { emit ready(url, pm); });
            return;
        }
        if (m_pending.contains(url)) return;
        m_pending.insert(url);
        QNetworkRequest req{ QUrl(url) };
        req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::PreferCache);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        req.setTransferTimeout(15000);
        QNetworkReply* rep = m_nam->get(req);
        connect(rep, &QNetworkReply::finished, this, [this, rep, url] {
            rep->deleteLater();
            m_pending.remove(url);
            QImage img;
            if (rep->error() == QNetworkReply::NoError) img.loadFromData(rep->readAll());
            if (img.isNull()) return;
            if (img.width() > 360 || img.height() > 360)
                img = img.scaled(360, 360, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            const QPixmap pm = QPixmap::fromImage(img);
            m_done.insert(url, pm);
            emit ready(url, pm);
        });
    }

signals:
    void ready(const QString& url, const QPixmap& pm);

private:
    QNetworkAccessManager* m_nam = nullptr;
    QSet<QString>          m_pending;
    QHash<QString, QPixmap> m_done;
};

// ============================================================================
//  ChartService: trending songs / popular artists / albums (Deezer's public chart API,
//  no key needed). Songs are returned as "pending" tracks: Waxwing finds the matching
//  YouTube audio when you press play, exactly like imported Spotify playlists.
// ============================================================================
struct ChartItem {
    QString id, title, sub, image;
};

inline Track trackFromDeezer(const QJsonObject& o, const QString& albumFallback = QString(),
                             const QString& coverFallback = QString())
{
    Track t;
    QString title = jstr(o, "title_short");
    if (title.trimmed().isEmpty()) title = jstr(o, "title");
    t.title = title.trimmed();
    t.artist = jstr(jobj(o, "artist"), "name").trimmed();
    const QJsonObject al = jobj(o, "album");
    t.album = jstr(al, "title");
    if (t.album.isEmpty()) t.album = albumFallback;
    QString cover = jstr(al, "cover_big");
    if (cover.isEmpty()) cover = jstr(al, "cover_medium");
    if (cover.isEmpty()) cover = coverFallback;
    t.thumbUrl = cover;
    t.durationMs = qint64(jnum(o, "duration") * 1000.0);
    t.query = (t.artist + QLatin1Char(' ') + t.title).trimmed();
    t.locked = true;
    return t;
}

class ChartService : public QObject
{
    Q_OBJECT
public:
    explicit ChartService(QObject* parent = nullptr) : QObject(parent) {}

    void loadHome()
    {
        getJson(QStringLiteral("https://api.deezer.com/chart/0/tracks?limit=50"),
                [this](const QJsonObject& o, const QString& err) {
            if (!err.isEmpty()) { emit failed(err); return; }
            QVector<Track> v;
            const QJsonArray a = jarr(o, "data");
            for (const QJsonValue& x : a) {
                const Track t = trackFromDeezer(x.toObject());
                if (!t.title.isEmpty()) v.push_back(t);
            }
            emit tracksReady(v);
        });
        getJson(QStringLiteral("https://api.deezer.com/chart/0/artists?limit=30"),
                [this](const QJsonObject& o, const QString& err) {
            if (!err.isEmpty()) { emit failed(err); return; }
            QVector<ChartItem> v;
            const QJsonArray a = jarr(o, "data");
            for (const QJsonValue& x : a) {
                const QJsonObject it = x.toObject();
                ChartItem c;
                c.id = QString::number(qint64(jnum(it, "id")));
                c.title = jstr(it, "name");
                c.sub = QStringLiteral("Artist");
                c.image = jstr(it, "picture_big");
                if (c.image.isEmpty()) c.image = jstr(it, "picture_medium");
                if (!c.title.isEmpty() && c.id != QLatin1String("0")) v.push_back(c);
            }
            emit artistsReady(v);
        });
        getJson(QStringLiteral("https://api.deezer.com/chart/0/albums?limit=30"),
                [this](const QJsonObject& o, const QString& err) {
            if (!err.isEmpty()) { emit failed(err); return; }
            QVector<ChartItem> v;
            const QJsonArray a = jarr(o, "data");
            for (const QJsonValue& x : a) {
                const QJsonObject it = x.toObject();
                ChartItem c;
                c.id = QString::number(qint64(jnum(it, "id")));
                c.title = jstr(it, "title");
                c.sub = jstr(jobj(it, "artist"), "name");
                c.image = jstr(it, "cover_big");
                if (c.image.isEmpty()) c.image = jstr(it, "cover_medium");
                if (!c.title.isEmpty() && c.id != QLatin1String("0")) v.push_back(c);
            }
            emit albumsReady(v);
        });
    }

    void loadArtistTop(int token, const QString& id)
    {
        getJson(QStringLiteral("https://api.deezer.com/artist/%1/top?limit=50").arg(id),
                [this, token](const QJsonObject& o, const QString& err) {
            if (!err.isEmpty()) { emit collectionFailed(token, err); return; }
            QVector<Track> v;
            const QJsonArray a = jarr(o, "data");
            for (const QJsonValue& x : a) {
                const Track t = trackFromDeezer(x.toObject());
                if (!t.title.isEmpty()) v.push_back(t);
            }
            emit collectionReady(token, v);
        });
    }

    void loadAlbum(int token, const QString& id, const QString& albumTitle, const QString& cover)
    {
        getJson(QStringLiteral("https://api.deezer.com/album/%1/tracks?limit=100").arg(id),
                [this, token, albumTitle, cover](const QJsonObject& o, const QString& err) {
            if (!err.isEmpty()) { emit collectionFailed(token, err); return; }
            QVector<Track> v;
            const QJsonArray a = jarr(o, "data");
            for (const QJsonValue& x : a) {
                const Track t = trackFromDeezer(x.toObject(), albumTitle, cover);   // album tracks carry no album info
                if (!t.title.isEmpty()) v.push_back(t);
            }
            emit collectionReady(token, v);
        });
    }

signals:
    void tracksReady(const QVector<Track>& tracks);
    void artistsReady(const QVector<ChartItem>& items);
    void albumsReady(const QVector<ChartItem>& items);
    void failed(const QString& message);
    void collectionReady(int token, const QVector<Track>& tracks);
    void collectionFailed(int token, const QString& message);

private:
    using JsonCb = std::function<void(const QJsonObject& o, const QString& err)>;

    void getJson(const QString& url, const JsonCb& cb)
    {
        QNetworkRequest req{ QUrl(url) };
        req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Waxwing/2.0"));
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        req.setTransferTimeout(15000);
        QNetworkReply* rep = m_nam.get(req);
        connect(rep, &QNetworkReply::finished, this, [rep, cb] {
            rep->deleteLater();
            if (rep->error() != QNetworkReply::NoError) { cb(QJsonObject(), rep->errorString()); return; }
            const QJsonObject o = QJsonDocument::fromJson(rep->readAll()).object();
            if (o.contains(QLatin1String("error"))) {
                QString m = jstr(jobj(o, "error"), "message");
                if (m.isEmpty()) m = QStringLiteral("The chart service returned an error");
                cb(o, m);
                return;
            }
            cb(o, QString());
        });
    }

    QNetworkAccessManager m_nam;
};
