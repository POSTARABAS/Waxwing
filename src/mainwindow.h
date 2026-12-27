#pragma once
#include <QtWidgets>
#include <QtNetwork>
#include <QAudioOutput>
#include <QMediaPlayer>
#include <functional>
#include <memory>
#include <unordered_map>

#include "core/charts.h"
#include "core/discord.h"
#include "core/google.h"
#include "core/library.h"
#include "core/lyrics.h"
#include "core/online.h"
#include "core/playlists.h"
#include "core/playqueue.h"
#include "core/relay.h"

#include "ui/deck.h"
#include "ui/dialogs.h"
#include "ui/drawers.h"
#include "ui/pages.h"
#include "ui/settings.h"
#include "ui/sleevestrip.h"
#include "ui/stage.h"

// ============================================================================
//  MainWindow: playback, the library, playlists, search and the Home feed.
//  The widgets live in ui/; this file fills them and wires them together.
// ============================================================================

namespace Waxwing {

inline const QSet<QString>& audioExts()
{
    static const QSet<QString> e = { "mp3", "flac", "wav", "ogg", "m4a", "aac", "opus", "wma" };
    return e;
}

// Expands files/folders (recursively) into a flat list of audio files.
inline QStringList collectAudio(const QStringList& inputs)
{
    QStringList out;
    for (const QString& in : inputs) {
        const QFileInfo fi(in);
        if (fi.isDir()) {
            QDirIterator it(in, QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                const QString f = it.next();
                if (audioExts().contains(QFileInfo(f).suffix().toLower())) out << f;
            }
        } else if (fi.isFile() && audioExts().contains(fi.suffix().toLower())) {
            out << fi.absoluteFilePath();
        }
    }
    out.sort(Qt::CaseInsensitive);
    return out;
}

// The shelves on the Home page. Each one is a YouTube search; edit freely.
struct DiscoverDef { const char* title; const char* query; };
inline constexpr DiscoverDef kDiscover[] = {
    { "Trending now",         "top hits this week official audio" },
    { "Chill vibes",          "chill songs to relax" },
    { "Workout energy",       "workout motivation songs" },
    { "Throwback hits",       "2000s hits" },
    { "Late night drive",     "late night drive songs" },
    { "Acoustic & unplugged", "acoustic songs" },
};
inline constexpr int kDiscoverCount = int(sizeof(kDiscover) / sizeof(kDiscover[0]));

inline QString songCount(int n)
{
    return n == 1 ? QStringLiteral("1 song") : QStringLiteral("%1 songs").arg(n);
}
inline QString durationWords(qint64 ms)
{
    if (ms <= 0) return QString();
    const qint64 mins = ms / 60000;
    return mins >= 60 ? QStringLiteral("%1 hr %2 min").arg(mins / 60).arg(mins % 60)
                      : QStringLiteral("%1 min").arg(qMax<qint64>(1, mins));
}

// The "drop your music here" veil shown while files are dragged over the window.
class DropVeil : public QWidget
{
public:
    explicit DropVeil(QWidget* host) : QWidget(host)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        hide();
        connect(&m_t, &Tween::changed, this, [this] {
            update();
            if (m_t.value() <= 0.001 && m_t.target() == 0.0) hide();
        });
    }
    void setShown(bool on)
    {
        if (on) {
            setGeometry(parentWidget()->rect());
            show();
            raise();
            if (m_t.target() < 0.5) m_t.to(1.0, 260);
        } else if (m_t.target() > 0.5) {
            m_t.to(0.0, 200);
        }
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        const qreal t = qBound(0.0, m_t.value(), 1.0);
        p.setOpacity(t);
        QColor veil = Theme::bg();
        veil.setAlpha(238);
        p.fillRect(rect(), veil);
        const qreal inset = 24 - 8 * t;
        p.setPen(QPen(Theme::accent(), 3, Qt::DashLine, Qt::RoundCap));
        p.setBrush(Theme::accentA(20));
        p.drawRoundedRect(QRectF(rect()).adjusted(inset, inset, -inset, -inset), 26, 26);
        drawRecord(&p, QPointF(width() / 2.0, height() / 2.0 - 50 - 20 * (1 - t)), 60, QPixmap(), 140 * t);
        p.setPen(Theme::fg());
        p.setFont(Theme::display(30, QFont::ExtraBold));
        p.drawText(QRectF(0, height() / 2.0 + 30, width(), 44), Qt::AlignCenter, QStringLiteral("Drop to add your music"));
        p.setPen(Theme::subtext());
        p.setFont(Theme::font(14));
        p.drawText(QRectF(0, height() / 2.0 + 76, width(), 24), Qt::AlignCenter, QStringLiteral("Files and folders both work"));
    }

private:
    Tween m_t{this};
};

} // namespace Waxwing

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    MainWindow()
    {
        setWindowTitle(QStringLiteral("Waxwing"));
        resize(1280, 800);
        setMinimumSize(960, 620);
        setAcceptDrops(true);
        buildServices();
        buildPlayer();
        buildUi();
        wireUi();
        wireOnline();
        buildShortcuts();
        restore();
        refreshNowPlaying();
    }

    void openPaths(const QStringList& inputs)
    {
        const QStringList files = Waxwing::collectAudio(inputs);
        if (!files.isEmpty()) showTab(TabLibrary);
        addPaths(files);
    }

protected:
    void dragEnterEvent(QDragEnterEvent* e) override
    {
        if (!e->mimeData()->hasUrls()) return;
        e->acceptProposedAction();
        m_veil->setShown(true);
    }
    void dragLeaveEvent(QDragLeaveEvent*) override { m_veil->setShown(false); }
    void dropEvent(QDropEvent* e) override
    {
        m_veil->setShown(false);
        QStringList in;
        for (const QUrl& u : e->mimeData()->urls())
            if (u.isLocalFile()) in << u.toLocalFile();
        e->acceptProposedAction();
        openPaths(in);
    }
    void closeEvent(QCloseEvent* e) override
    {
        QSettings s;
        s.setValue("geometry", saveGeometry());
        s.setValue("volume", m_deck->volume->value() > 0.001 ? m_deck->volume->value() : m_preMute);
        if (m_rpc) m_rpc->shutdown();           // removes the "Listening to" status from Discord
        QMainWindow::closeEvent(e);
    }

private:
    enum Tab { TabHome = 0, TabLibrary = 1, TabPlaylist = 2, TabSettings = 3 };
    enum class BannerMode { None, Setup, Update, Busy };
    enum class Src { None, Library, Playlist, Other };               // where the current queue came from
    enum class MenuFrom { Library, Search, Playlist, Other };

    struct AddMenu {
        QAction* create = nullptr;
        QHash<QAction*, QString> lists;
    };

    // =====================================================================
    //  Construction
    // =====================================================================
    void buildServices()
    {
        m_model  = new TrackModel(this);      // offline library
        m_smodel = new TrackModel(this);      // search results
        m_pmodel = new TrackModel(this);      // the playlist that is open
        m_loader = new MetaLoader(this);
        m_google = new GoogleAccount(this);
        m_yt     = new YtDlp(this);
        m_thumbs = new ThumbLoader(this);
        m_lyricsService = new LyricsService(this);
        m_imgCache = new ImageCache(this);
        m_charts = new ChartService(this);
        // Discord Rich Presence. It re-syncs on every player event; the timer also corrects any drift
        // (for example when a stream stalls and buffers) and clears the status if nothing plays for a while.
        m_rpc = new DiscordRpc(this);

        m_proxy = new QSortFilterProxyModel(this);
        m_proxy->setSourceModel(m_model);
        m_proxy->setFilterRole(SearchRole);
        m_proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
        m_sproxy = new HeadProxy(this);
        m_sproxy->setSourceModel(m_smodel);
        m_sproxy->setLimit(4);

        for (int i = 0; i < Waxwing::kDiscoverCount; ++i) m_discItems.push_back({});
        m_q.setValidator([this](int id) { return trackById(id) != nullptr; });

        m_searchDebounce.setSingleShot(true);
        m_resultsTimer.setSingleShot(true);
        m_coverTimer.setSingleShot(true);
    }

    void buildPlayer()
    {
        // Stream relay must exist before the player so we can feed it relay URLs.
        m_relay = new StreamRelay(new QNetworkAccessManager(this), this);
        connect(m_relay, &StreamRelay::ready, this, [this](quint64 id, const QUrl& local) {
            if (id != m_relaySession) return;
            m_player->setSource(local);
            m_player->play();
            refreshNowPlaying();
        });
        connect(m_relay, &StreamRelay::failed, this, [this](quint64 id, const QString& why) {
            if (id != m_relaySession) return;
            const Track* t = trackById(m_currentId);
            if (t && t->online && !m_retried) { m_retried = true; resolveCurrent(); return; }
            setDeckStatus(QStringLiteral("Stream error: ") + why);
        });
        connect(m_relay, &StreamRelay::upstreamRejected, this, [this](quint64 id) {
            if (id != m_relaySession) return;
            const Track* t = trackById(m_currentId);
            if (t && t->online && !m_retried) { m_retried = true; resolveCurrent(); }
        });

        m_player = new QMediaPlayer(this);
        m_audio = new QAudioOutput(this);
        m_player->setAudioOutput(m_audio);

        m_rpcTimer.setInterval(5000);
        connect(&m_rpcTimer, &QTimer::timeout, this, [this] { rpcSync(); });
        m_rpcTimer.start();

        m_ui.setInterval(16);
        m_ui.setTimerType(Qt::PreciseTimer);
        connect(&m_ui, &QTimer::timeout, this, &MainWindow::tick);
    }

    void buildUi()
    {
        auto* central = new ThemedCentral(this);      // flat canvas, gradient or custom image behind the panels
        setCentralWidget(central);
        // Start with nothing highlighted, and let a click on empty space leave the search box.
        central->setFocusPolicy(Qt::StrongFocus);
        central->setFocus();
        auto* root = new QHBoxLayout(central);
        root->setContentsMargins(10, 10, 10, 10);
        root->setSpacing(10);

        m_deck = new Deck;
        root->addWidget(m_deck);

        m_right = new QWidget;
        auto* rv = new QVBoxLayout(m_right);
        rv->setContentsMargins(0, 0, 0, 0);
        rv->setSpacing(10);
        m_top = new TopBar;
        rv->addWidget(m_top);

        QStringList titles;
        for (const auto& d : Waxwing::kDiscover) titles << QString::fromUtf8(d.title);
        m_home = new HomePage(titles);
        m_home->songs->setModel(m_sproxy);
        m_lib = new LibraryPage;
        m_lib->view->setModel(m_proxy);
        m_pl = new PlaylistPage;
        m_pl->view->setModel(m_pmodel);
        m_settings = new SettingsPage(m_google, m_rpc);

        m_stack = new QStackedWidget;
        m_stack->addWidget(m_home);        // TabHome
        m_stack->addWidget(m_lib);         // TabLibrary
        m_stack->addWidget(m_pl);          // TabPlaylist
        m_stack->addWidget(m_settings);    // TabSettings

        m_queuePanel = new QueuePanel;
        m_info = new InfoPanel;
        m_drawers = new DrawerArea(m_stack, m_queuePanel, m_info);
        rv->addWidget(m_drawers, 1);

        m_strip = new SleeveStrip;
        rv->addWidget(m_strip);
        root->addWidget(m_right, 1);

        // created last so they sit on top
        m_stage = new Stage(m_right, central);
        m_toast = new Toast(central);
        m_veil = new Waxwing::DropVeil(central);
    }

    void wireUi()
    {
        connect(m_loader, &MetaLoader::loaded, this, [this](const MetaResult& r) { applyMetaEverywhere(r); });
        connect(m_model, &TrackModel::libraryChanged, this, &MainWindow::updateCount);
        connect(&m_coverTimer, &QTimer::timeout, this, &MainWindow::refreshPlaylistVisuals);
        connect(&m_resultsTimer, &QTimer::timeout, this, &MainWindow::refreshSearchPage);
        connect(&m_searchDebounce, &QTimer::timeout, this, [this] { runSearch(); });

        // ---- top bar
        m_top->tabs->onPick = [this](int i) {
            if (i == 0) showHome();
            else showTab(TabLibrary);
        };
        connect(m_top->search, &QLineEdit::returnPressed, this, [this] { runSearch(); });
        connect(m_top->search, &QLineEdit::textChanged, this, [this](const QString& t) {
            if (t.simplified().isEmpty()) {
                m_searchDebounce.stop();
                m_yt->cancelSearch();
                m_searchTok = 0;
                m_home->showView(0);
                setOnlineStatus(QString());
            } else {
                m_searchDebounce.start(650);
            }
        });
        connect(m_top->refresh, &QAbstractButton::clicked, this, [this] { showHome(); fetchHome(); });
        connect(m_top->themes, &QAbstractButton::clicked, this, [this] { openSettings(1); });
        connect(m_top->settings, &QAbstractButton::clicked, this, [this] { openSettings(0); });
        connect(m_top->avatar, &QAbstractButton::clicked, this, [this] { showAccountMenu(); });
        connect(m_google, &GoogleAccount::stateChanged, this, [this] { updateAvatar(); });
        connect(m_google, &GoogleAccount::avatarChanged, this, [this] { updateAvatar(); });
        updateAvatar();

        m_settings->onBack = [this] { closeSettings(); };
        m_home->chips->onPick = [this](int i) {
            m_chip = i;
            m_home->chips->setCurrent(i);
            applyHomeVisibility();
        };

        // ---- side drawers and the full screen view
        m_drawers->onChange = [this] {
            const auto open = m_drawers->current();
            m_deck->queue->setActive(open == DrawerArea::Queue);
            m_deck->info->setActive(open == DrawerArea::Info);
            refreshQueuePanel();
        };
        m_queuePanel->onJump = [this](bool queued, int i) {
            const int id = queued ? m_q.jumpQueued(i) : m_q.jumpUpcoming(i);
            if (id >= 0) playId(id);
        };
        m_queuePanel->onEdit = [this](const QVector<int>& queued, const QVector<int>& rest) {
            m_q.setUpcoming(queued, rest);
            refreshQueuePanel();
            updateInfoPanel(currentStream());
            prefetchNext();
        };
        m_stage->onStateChanged = [this] {
            m_deck->lyrics->setActive(m_stage->isOpen() && m_stage->lyricsMode());
            m_deck->expand->setActive(m_stage->isOpen());
        };
        connect(m_stage->lyrics->view, &LyricsView::seekRequested, this, [this](qint64 ms) { seekTo(ms); });
        m_stage->lyrics->onOffsetChanged = [this](int ms) {
            if (!m_lyricsKey.isEmpty()) QSettings().setValue(offsetSettingsKey(m_lyricsKey), ms);
        };
        connect(m_lyricsService, &LyricsService::ready, this, [this](const QString& key, const LyricsDoc& doc) {
            if (key != m_lyricsKey) return;                     // a song that is no longer the current one
            m_stage->lyrics->setDoc(doc, QSettings().value(offsetSettingsKey(key), 0).toInt());
            m_stage->lyrics->view->setPosition(m_player->position());
        });
        connect(m_lyricsService, &LyricsService::failed, this, [this](const QString& key, const QString& msg) {
            if (key == m_lyricsKey) m_stage->lyrics->showMessage(msg);
        });

        // ---- library list
        connect(m_lib->filter, &QLineEdit::textChanged, this, [this](const QString& t) {
            m_proxy->setFilterFixedString(t);
            updateCount();
        });
        connect(m_lib->view, &QAbstractItemView::clicked, this, [this](const QModelIndex& ix) {
            const int id = ix.data(IdRole).toInt();
            if (id == m_currentId) togglePlay();
            else playFrom(idsOf(m_proxy), id, Src::Library);
        });
        wireListMenu(m_lib->view, MenuFrom::Library);
        connect(m_lib->play, &QAbstractButton::clicked, this, [this] {
            if (m_src == Src::Library && m_currentId >= 0) { togglePlay(); return; }
            playLibrary();
        });
        connect(m_lib->shuffle, &QAbstractButton::clicked, this, [this] { setShuffle(!m_q.shuffle()); });
        connect(m_lib->addFiles, &QAbstractButton::clicked, this, &MainWindow::addFiles);
        connect(m_lib->addFolder, &QAbstractButton::clicked, this, &MainWindow::addFolder);

        // ---- search "Songs" list + top result
        connect(m_home->songs, &QAbstractItemView::clicked, this, [this](const QModelIndex& ix) {
            const int id = ix.data(IdRole).toInt();
            if (id == m_currentId) { if (!m_resolving) togglePlay(); }
            else playFrom(m_smodel->ids(), id, Src::Other);
        });
        wireListMenu(m_home->songs, MenuFrom::Search);
        auto topAct = [this] { playFromCard(m_home->top->trackId(), m_smodel->ids()); };
        connect(m_home->top, &MediaCard::activated, this, topAct);
        connect(m_home->top, &MediaCard::playClicked, this, topAct);
        connect(m_home->top, &MediaCard::contextRequested, this, [this](const QPoint& gp) {
            showTrackMenu(m_home->top->trackId(), gp, MenuFrom::Search);
        });

        // ---- playlist page
        m_pl->view->onPlay = [this](int id) {
            if (id == m_currentId && m_src == Src::Playlist && m_srcKey == m_openPl) { if (!m_resolving) togglePlay(); }
            else playFrom(m_pmodel->ids(), id, Src::Playlist, m_openPl);
        };
        m_pl->view->onMore = [this](int id, QPoint gp) { showTrackMenu(id, gp, MenuFrom::Playlist); };
        m_pl->view->onReorder = [this](int from, int to) { moveInOpenPlaylist(m_pmodel->at(from).id, to - from); };
        wireListMenu(m_pl->view, MenuFrom::Playlist);
        connect(m_pl->header->play, &QAbstractButton::clicked, this, [this] {
            if (m_src == Src::Playlist && m_srcKey == m_openPl && m_currentId >= 0) togglePlay();
            else playPlaylist(m_openPl);
        });
        connect(m_pl->header->shuffle, &QAbstractButton::clicked, this, [this] { setShuffle(!m_q.shuffle()); });
        connect(m_pl->header->moreBtn, &QAbstractButton::clicked, this, [this] {
            if (m_openPl.isEmpty()) return;
            QWidget* b = m_pl->header->moreBtn;
            showPlaylistMenu(m_openPl, b->mapToGlobal(QPoint(0, b->height() + 4)));
        });

        // ---- playlist shelf
        connect(m_strip->create, &QAbstractButton::clicked, this, [this] { createPlaylist(-1); });
        connect(m_strip->import, &QAbstractButton::clicked, this, [this] { openImportDialog(); });

        // ---- player column
        connect(m_deck->play, &QAbstractButton::clicked, this, &MainWindow::togglePlay);
        connect(m_deck->next, &QAbstractButton::clicked, this, [this] { playNext(false); });
        connect(m_deck->prev, &QAbstractButton::clicked, this, &MainWindow::playPrev);
        connect(m_deck->shuffle, &QAbstractButton::clicked, this, [this] { setShuffle(!m_q.shuffle()); });
        connect(m_deck->repeat, &QAbstractButton::clicked, this, [this] { cycleRepeat(); });
        m_deck->turntable->onClick = [this] { toggleStage(); };
        connect(m_deck->expand, &QAbstractButton::clicked, this, [this] { toggleStage(); });
        connect(m_deck->lyrics, &QAbstractButton::clicked, this, [this] { toggleLyrics(); });
        connect(m_deck->queue, &QAbstractButton::clicked, this, [this] { toggleDrawer(DrawerArea::Queue); });
        connect(m_deck->info, &QAbstractButton::clicked, this, [this] { toggleDrawer(DrawerArea::Info); });
        connect(m_deck->add, &QAbstractButton::clicked, this, [this] {
            if (m_currentId < 0) return;
            const int id = m_currentId;
            Menu menu(this);
            const AddMenu am = fillAddMenu(&menu);
            const QPoint gp = m_deck->add->mapToGlobal(QPoint(m_deck->add->width() / 2, 0));
            QAction* a = menu.exec(gp - QPoint(menu.sizeHint().width() / 2, menu.sizeHint().height() + 6));
            if (a) handleAddChoice(am, a, id);
        });
        connect(m_deck->seek, &SmoothSlider::moved, this, [this](qreal v) { setTimeLabel(qint64(v * currentDuration())); });
        connect(m_deck->seek, &SmoothSlider::released, this, [this](qreal v) { seekTo(qint64(v * currentDuration())); });
        connect(m_deck->volume, &SmoothSlider::moved, this, [this](qreal v) { applyVolume(v); });
        connect(m_deck->mute, &QAbstractButton::clicked, this, [this] {
            if (m_deck->volume->value() > 0.001) {
                m_preMute = m_deck->volume->value();
                m_deck->volume->setValue(0);
                applyVolume(0);
            } else {
                const qreal v = m_preMute > 0.001 ? m_preMute : 0.7;
                m_deck->volume->setValue(v);
                applyVolume(v);
            }
        });

        // ---- player callbacks
        connect(m_player, &QMediaPlayer::playbackStateChanged, this, &MainWindow::onState);
        connect(m_player, &QMediaPlayer::positionChanged, this, &MainWindow::onPosition);
        connect(m_player, &QMediaPlayer::durationChanged, this, &MainWindow::onDuration);
        connect(m_player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus s) {
            if (s == QMediaPlayer::EndOfMedia) onEnded();
        });
        connect(m_player, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString& msg) {
            const Track* t = trackById(m_currentId);
            // Stream URLs expire / get rejected: re-resolve once before giving up.
            if (t && t->online && !m_retried && !m_resolving) {
                m_retried = true;
                resolveCurrent();
                return;
            }
            if (skipUnplayable(msg.isEmpty() ? QStringLiteral("can't be played") : msg)) return;
            setDeckStatus(msg.isEmpty() ? QStringLiteral("Can't play this file") : msg);
            if (t && t->online) setOnlineStatus(QStringLiteral("Playback error: ") + msg, true);
        });

        // ---- Deezer charts (the "Trending songs" shelf)
        connect(m_charts, &ChartService::tracksReady, this, [this](const QVector<Track>& tracks) {
            m_chartSongs = tracks;
            populateChartShelf();
        });

        connect(&themeBus(), &ThemeBus::changed, this, [this] { update(); });
    }

    void wireListMenu(TrackView* view, MenuFrom from)
    {
        connect(view, &QWidget::customContextMenuRequested, this, [this, view, from](const QPoint& pt) {
            const QModelIndex ix = view->indexAt(pt);
            if (ix.isValid()) showTrackMenu(ix.data(IdRole).toInt(), view->viewport()->mapToGlobal(pt), from);
        });
    }

    void wireOnline()
    {
        connect(m_yt, &YtDlp::toolMessage, this, [this](const QString& m) { showBanner(BannerMode::Busy, m); });
        connect(m_yt, &YtDlp::toolFinished, this, [this](bool ok, const QString& msg) {
            if (ok) {
                showBanner(BannerMode::None);
                setOnlineStatus(QString());
                if (m_yt->available()) {
                    const Track* t = trackById(m_currentId);
                    if (t && t->online && m_player->playbackState() != QMediaPlayer::PlayingState) { m_retried = false; resolveCurrent(); }
                    fetchHome();
                    if (!m_top->search->text().trimmed().isEmpty() && m_smodel->rowCount() == 0) runSearch();
                }
            } else {
                setOnlineStatus(msg, true);
                showBanner(m_yt->available() ? BannerMode::Update : BannerMode::Setup);
                m_home->banner->text->setText(msg);
            }
        });
        connect(m_home->banner->primary, &QAbstractButton::clicked, this, [this] {
            if (m_bannerMode == BannerMode::Setup) {
                showBanner(BannerMode::Busy, QStringLiteral("Preparing download\u2026"));
                m_yt->install();
            } else if (m_bannerMode == BannerMode::Update) {
                showBanner(BannerMode::Busy, QStringLiteral("Updating yt-dlp\u2026"));
                m_yt->selfUpdate();
            }
        });
        connect(m_home->banner->secondary, &QAbstractButton::clicked, this, [this] {
            if (m_bannerMode == BannerMode::Setup) {
                const QString f = QFileDialog::getOpenFileName(this, QStringLiteral("Locate yt-dlp"));
                if (f.isEmpty()) return;
                m_yt->setCustomBinary(f);
                refreshToolState();
                if (m_yt->available()) { fetchHome(); if (!m_top->search->text().trimmed().isEmpty()) runSearch(); }
            } else {
                showBanner(BannerMode::None);
            }
        });

        // ---- search results (streamed in as yt-dlp prints them)
        connect(m_yt, &YtDlp::searchBatch, this, [this](quint64 tok, const QVector<OnlineItem>& items) {
            if (tok != m_searchTok) return;
            if (m_searchFirst) { m_searchFirst = false; m_smodel->clear(); }
            QVector<Track> ts;
            for (const OnlineItem& it : items) ts.push_back(trackFromItem(it));
            const QVector<int> ids = m_smodel->appendTracks(ts);
            m_home->songs->appearIds(ids);
            setOnlineStatus(QStringLiteral("Searching YouTube\u2026"));
            m_resultsTimer.start(90);
        });
        connect(m_yt, &YtDlp::searchDone, this, [this](quint64 tok, const QString& err) {
            if (tok != m_searchTok) return;
            m_top->refresh->setSpinning(!m_fetchMap.isEmpty());
            if (m_searchFirst) { m_searchFirst = false; m_smodel->clear(); }
            m_resultsTimer.start(0);
            if (!err.isEmpty()) {
                setOnlineStatus(QStringLiteral("Search failed: ") + err, true);
                showBanner(m_yt->available() ? BannerMode::Update : BannerMode::Setup);
                return;
            }
            const int n = m_smodel->rowCount();
            setOnlineStatus((n || !m_plResIds.isEmpty()) ? QString()
                                                         : QStringLiteral("No results for \u201c%1\u201d").arg(m_lastQuery));
        });

        // ---- thumbnails
        connect(m_thumbs, &ThumbLoader::loaded, this, [this](int id, const QImage& img) {
            const Track* t = knownTrack(id);
            if (!t || t->cover.width() >= img.width()) return;      // never downgrade a better cover
            MetaResult r;
            r.id = id;
            r.cover = img;
            applyMetaEverywhere(r);
        });

        // ---- Home shelves and chart song lookups
        connect(m_yt, &YtDlp::fetched, this, [this](quint64 tok, const QVector<OnlineItem>& items, const QString& err) {
            if (m_matches.contains(tok)) { finishMatch(tok, items, err); return; }
            const auto it = m_fetchMap.find(tok);
            if (it == m_fetchMap.end()) return;
            const int idx = it.value();
            m_fetchMap.erase(it);
            Shelf* sh = (idx >= 0) ? m_home->discover[idx] : m_home->more;
            if (!err.isEmpty()) {
                ++m_fetchFails;
                const bool hasOld = (idx >= 0) ? !m_discItems[idx].isEmpty() : !m_moreItems.isEmpty();
                if (!hasOld) sh->setCards({});
            } else if (!items.isEmpty()) {
                if (idx >= 0) m_discItems[idx] = items;
                else          m_moreItems = items;
                fillShelf(sh, items);
                m_cacheDirty = true;
            } else if (!sh->hasContent() || sh->isLoading()) {
                sh->setCards({});
            }
            if (m_fetchMap.isEmpty()) finishHomeFetch();
            applyHomeVisibility();
        });

        // ---- stream resolving
        connect(m_yt, &YtDlp::resolved, this, [this](quint64, const QString& videoId, const QString& url,
                                                     const OnlineItem& meta, const QString& err) {
            const Track* t = trackById(m_currentId);
            if (!t || !t->online || t->videoId != videoId || videoId != m_resolveVideo) return;   // stale
            m_resolving = false;
            if (!err.isEmpty() || url.isEmpty()) {
                setDeckStatus(QStringLiteral("Couldn't load: ") + err);
                setOnlineStatus(QStringLiteral("Couldn't load stream: ") + err, true);
                // Per-video problems (removed / region-locked) can't be fixed by updating yt-dlp.
                static const char* const perVideo[] = { "unavailable", "blocked in your country", "private video",
                    "removed", "copyright", "terminated", "members-only", "confirm your age" };
                bool mine = false;
                for (const char* k : perVideo) mine = mine || err.contains(QLatin1String(k), Qt::CaseInsensitive);
                if (!mine) showBanner(BannerMode::Update);
                else skipUnplayable(err);          // a removed / blocked video must not end the whole playlist
                return;
            }
            startStream(url, meta);
        });

        // ---- the next song's stream, resolved ahead of time
        connect(m_yt, &YtDlp::prefetched, this, [this](const QString& videoId, const QString& url,
                                                       const OnlineItem& meta, const QString& err) {
            if (!err.isEmpty() || url.isEmpty()) return;     // problems are reported when the song is actually reached
            if (m_prefetched.size() > 6) m_prefetched.clear();
            m_prefetched.insert(videoId, Prefetched{ url, meta, QDateTime::currentSecsSinceEpoch() });
        });
    }

    void buildShortcuts()
    {
        auto add = [this](const QKeySequence& k, std::function<void()> fn) {
            auto* s = new QShortcut(k, this);
            connect(s, &QShortcut::activated, this, [fn] { fn(); });
        };
        add(QKeySequence(Qt::Key_Space), [this] { togglePlay(); });
        add(QKeySequence(Qt::Key_Right), [this] { seekTo(m_player->position() + 5000); });
        add(QKeySequence(Qt::Key_Left),  [this] { seekTo(qMax<qint64>(0, m_player->position() - 5000)); });
        add(QKeySequence(Qt::Key_Escape), [this] {
            if (m_stage->isOpen()) m_stage->closeStage();
            else if (m_stack->currentIndex() == TabSettings) closeSettings();
            else m_drawers->close();
        });
        add(QKeySequence(Qt::CTRL | Qt::Key_O), [this] { addFiles(); });
        add(QKeySequence(Qt::CTRL | Qt::Key_N), [this] { createPlaylist(-1); });
        add(QKeySequence(Qt::CTRL | Qt::Key_I), [this] { openImportDialog(); });
        add(QKeySequence(Qt::CTRL | Qt::Key_T), [this] { openSettings(1); });
        add(QKeySequence(Qt::CTRL | Qt::Key_F), [this] {
            m_stage->closeStage();
            QLineEdit* e = (m_stack->currentIndex() == TabLibrary) ? m_lib->filter : m_top->search;
            if (e == m_top->search && m_stack->currentIndex() != TabHome) showTab(TabHome);
            e->setFocus();
            e->selectAll();
        });
        add(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_I), [this] { toggleDrawer(DrawerArea::Info); });
        add(QKeySequence(Qt::CTRL | Qt::Key_L), [this] { toggleLyrics(); });
    }

    void restore()
    {
        QSettings s;
        restoreGeometry(s.value("geometry").toByteArray());
        const qreal v = s.value("volume", 0.7).toReal();
        m_preMute = v;
        m_deck->volume->setValue(v);
        applyVolume(v);

        QStringList ok;
        for (const QString& p : s.value("paths").toStringList())
            if (QFileInfo::exists(p)) ok << p;
        addPaths(ok);
        updateCount();

        m_store.load();
        rebuildPlaylistList();

        const bool fresh = loadHomeCache();
        for (int i = 0; i < Waxwing::kDiscoverCount; ++i)
            if (!m_discItems[i].isEmpty()) fillShelf(m_home->discover[i], m_discItems[i]);
        if (!m_moreItems.isEmpty()) {
            m_home->more->setTitle(QStringLiteral("More like %1").arg(m_moreArtist));
            fillShelf(m_home->more, m_moreItems);
        }
        refreshHomePersonal();
        QTimer::singleShot(0, this, [this] {
            if (!m_yt->available()) return;
            const QString artist = topRecentArtist();
            const QString q = artist.isEmpty() ? QStringLiteral("top hits playlist") : artist + QStringLiteral(" playlist");
            m_yt->searchPlaylists(q, [this](const QVector<YtDlp::PlaylistHit>& hits) { fillYtPlaylists(m_home->ytPlaylists, hits); });
        });

        showTab(TabHome);                       // Home is always the first thing you see
        refreshToolState();
        if (m_yt->available() && !fresh) fetchHome();
        m_charts->loadHome();                   // Deezer chart data for "Trending songs"
        Yt::pruneAudioCache();
    }

    // =====================================================================
    //  Pages, drawers, full screen view
    // =====================================================================
    void showTab(int i)
    {
        i = qBound(0, i, 3);
        if (i != TabSettings) m_settings->leave();
        const int was = m_stack->currentIndex();
        if (i != was) PageFade::run(m_stack, [this, i] { m_stack->setCurrentIndex(i); }, i > was ? 1 : -1);
        m_top->tabs->setCurrent(i == TabHome ? 0 : (i == TabLibrary ? 1 : -1));
        m_top->settings->setActive(i == TabSettings);
        updatePlaylistSelection();
        if (i == TabHome) {
            refreshToolState();
            m_home->refreshGreeting();
            if (m_homeDirty) refreshHomePersonal();
        }
    }

    // Home button: back to the recommendations feed
    void showHome()
    {
        m_searchDebounce.stop();
        m_yt->cancelSearch();
        m_searchTok = 0;
        // Not signal-blocked: the field's own clear button listens to textChanged and would stay behind.
        if (!m_top->search->text().isEmpty()) m_top->search->clear();
        m_home->showView(0);
        setOnlineStatus(QString());
        m_home->feedScroll->scrollToTop();
        showTab(TabHome);
    }

    void openSettings(int tab)
    {
        m_stage->closeStage();
        if (m_stack->currentIndex() != TabSettings) m_backTab = m_stack->currentIndex();
        m_settings->open(tab);
        showTab(TabSettings);
    }
    void closeSettings() { if (m_stack->currentIndex() == TabSettings) showTab(m_backTab); }

    void toggleDrawer(DrawerArea::Which which)
    {
        if (m_stage->isOpen()) {            // coming from the full screen view: always show it
            m_stage->closeStage();
            m_drawers->open(which);
        } else {
            m_drawers->toggle(which);
        }
    }

    QPoint stageOrigin() const
    {
        return m_deck->turntable->mapTo(centralWidget(), m_deck->turntable->rect().center());
    }
    void toggleStage()
    {
        if (m_currentId < 0) return;
        if (m_stage->isOpen()) m_stage->closeStage();
        else m_stage->openStage(false, stageOrigin());
        m_toast->raise();
    }
    void toggleLyrics()
    {
        if (m_currentId < 0) return;
        if (!m_stage->isOpen()) m_stage->openStage(true, stageOrigin());
        else m_stage->setLyricsMode(!m_stage->lyricsMode());
        m_toast->raise();
    }

    QString contextName() const
    {
        if (m_src == Src::Playlist)
            if (const Playlist* pl = m_store.find(m_srcKey)) return pl->name;
        return m_src == Src::Library ? QStringLiteral("Your Library") : QStringLiteral("this list");
    }
    void refreshQueuePanel()
    {
        if (m_drawers->current() != DrawerArea::Queue) return;
        auto rows = [this](const QVector<int>& ids) {
            QVector<QueuePanel::Row> out;
            for (int id : ids) {
                if (out.size() >= 100) break;
                if (const Track* t = trackById(id)) out.push_back({ id, t->title, t->artist });
            }
            return out;
        };
        QVector<int> now;
        if (m_currentId >= 0) now << m_currentId;
        m_queuePanel->show_(rows(now), rows(m_q.queued()), rows(m_q.upcoming()), contextName());
    }

    // =====================================================================
    //  Search, Home shelves, yt-dlp state
    // =====================================================================
    void runSearch()
    {
        const QString q = m_top->search->text().simplified();
        if (q.isEmpty()) { showHome(); return; }
        if (m_stack->currentIndex() != TabHome) showTab(TabHome);
        m_searchDebounce.stop();
        m_lastQuery = q;
        m_home->setQuery(q);
        if (!m_yt->available()) {
            // YouTube search needs yt-dlp, but your own playlists can still be found without it
            showBanner(BannerMode::Setup);
            m_searchTok = 0;
            m_smodel->clear();
            refreshSearchPage();
            if (!m_plResIds.isEmpty()) { m_home->showView(1); m_home->resultScroll->scrollToTop(); }
            return;
        }
        showBanner(BannerMode::None);
        m_searchFirst = true;
        m_home->showView(1);
        m_home->resultScroll->scrollToTop();
        refreshSearchPlaylists();
        m_home->resultYt->setCards({});
        m_home->resultYt->hide();
        m_yt->searchPlaylists(q, [this, q](const QVector<YtDlp::PlaylistHit>& hits) {
            if (q != m_top->search->text().simplified()) return;   // the person has typed something else since
            fillYtPlaylists(m_home->resultYt, hits);
        });
        m_searchTok = m_yt->search(q, 30);
        m_top->refresh->setSpinning(true);
        setOnlineStatus(QStringLiteral("Searching YouTube\u2026"));
    }

    // Your own playlists whose name (or a song in them) matches the search text; name matches come first.
    QStringList matchingPlaylists(const QString& query) const
    {
        QStringList byName, bySong;
        const QStringList words = query.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (words.isEmpty()) return {};
        auto matches = [&words](const QString& hay) {
            for (const QString& w : words)
                if (!hay.contains(w, Qt::CaseInsensitive)) return false;
            return true;
        };
        for (const Playlist& pl : m_store.playlists()) {
            if (matches(pl.name)) { byName << pl.id; continue; }
            for (const PlaylistEntry& e : pl.entries)
                if (matches(e.title + QLatin1Char(' ') + e.artist)) { bySong << pl.id; break; }
        }
        return byName + bySong;
    }

    void refreshSearchPlaylists(bool force = false)
    {
        const QString q = m_top->search->text().simplified();
        const QStringList ids = q.isEmpty() ? QStringList() : matchingPlaylists(q);
        if (!force && ids == m_plResIds) return;        // streaming results call this often; don't rebuild needlessly
        QList<MediaCard*> cards;
        for (const QString& id : ids)
            if (const Playlist* pl = m_store.find(id)) cards.push_back(makePlaylistCard(*pl, MediaCard::Sleeve));
        m_plResIds = ids;
        m_home->resultPlaylists->setCards(cards);
        m_home->resultPlaylists->setVisible(!cards.isEmpty());
    }

    void fillYtPlaylists(Shelf* shelf, const QVector<YtDlp::PlaylistHit>& hits)
    {
        QList<MediaCard*> cards;
        for (const YtDlp::PlaylistHit& h : hits) {
            const QString source = QStringLiteral("yt:") + h.id;
            const Playlist* saved = m_store.findBySource(source);
            auto* c = new MediaCard(MediaCard::Sleeve, MediaCard::PlaylistCard);
            c->setPlaylistId(saved ? saved->id : source);
            c->setTexts(h.title, QStringLiteral("YouTube playlist"));
            connect(m_imgCache, &ImageCache::ready, c, [c, url = h.thumb](const QString& u, const QPixmap& pm) {
                if (u == url) c->setCovers({ pm });
            });
            m_imgCache->request(h.thumb);
            connect(c, &MediaCard::activated, this, [this, h] { openYtPlaylist(h, false); });
            connect(c, &MediaCard::playClicked, this, [this, h] { openYtPlaylist(h, true); });
            cards.push_back(c);
        }
        shelf->setCards(cards);
        shelf->setVisible(!cards.isEmpty());
        if (shelf == m_home->ytPlaylists) applyHomeVisibility();
    }

    // Saves a YouTube playlist to the library (once), then opens or plays it like any other.
    void openYtPlaylist(const YtDlp::PlaylistHit& h, bool play)
    {
        const QString source = QStringLiteral("yt:") + h.id;
        auto show = [this, source, play] {
            const Playlist* pl = m_store.findBySource(source);
            if (!pl) return;
            const QString id = pl->id;
            openPlaylist(id);
            if (play) playPlaylist(id);
        };
        if (m_store.findBySource(source)) { show(); return; }
        showToast(QStringLiteral("Loading %1\u2026").arg(h.title));
        QObject::disconnect(m_ytOpen);
        auto tok = std::make_shared<quint64>(0);
        m_ytOpen = connect(m_yt, &YtDlp::playlistImported, this,
                [this, tok, h, source, show](quint64 t, const QString&, const QVector<OnlineItem>& items, const QString& err) {
            if (t != *tok) return;
            QObject::disconnect(m_ytOpen);
            if (items.isEmpty()) { showToast(err); return; }
            showToast(importPlaylist(h.title, source, items));
            show();
        });
        *tok = m_yt->importPlaylist(h.id);
    }

    void refreshSearchPage()
    {
        refreshSearchPlaylists();
        const int n = m_smodel->rowCount();
        m_home->topWrap->setVisible(n > 0);
        m_home->songsWrap->setVisible(n > 0);
        m_home->songs->setFixedHeight(TrackDelegate::kRowHeight * qMin(4, n) + 4);
        if (n > 0) {
            const Track& t = m_smodel->at(0);
            m_home->top->setTrackId(t.id);
            m_home->top->setTexts(t.title, t.artist);
            m_home->top->setBadge(QStringLiteral("Song"));
            m_home->top->setCover(!t.cover.isNull() ? t.cover : t.thumb);
            const bool cur = (t.id == m_currentId);
            m_home->top->setCurrent(cur, cur && isPlaying());
        }
        const QVector<int> queue = m_smodel->ids();
        QVector<int> rest;
        for (int i = 4; i < queue.size(); ++i) rest.push_back(queue[i]);
        if (rest != m_moreIds) {
            m_moreIds = rest;
            QList<MediaCard*> cards;
            for (int id : rest)
                if (const Track* t = trackById(id)) cards.push_back(makeTrackCard(MediaCard::Sleeve, *t, queue));
            m_home->resultMore->setCards(cards);
        }
        m_home->resultMore->setVisible(!rest.isEmpty());
    }

    void setOnlineStatus(const QString& t, bool error = false)
    {
        setRole(m_home->status, error ? "error" : "sub");
        m_home->status->setText(t);
        m_home->status->setVisible(!t.isEmpty());
    }

    void refreshToolState()
    {
        if (m_yt->available()) { if (m_bannerMode == BannerMode::Setup) showBanner(BannerMode::None); }
        else showBanner(BannerMode::Setup);
    }

    void showBanner(BannerMode mode, const QString& busyText = QString())
    {
        m_bannerMode = mode;
        Banner* b = m_home->banner;
        const bool buttons = mode == BannerMode::Setup || mode == BannerMode::Update;
        switch (mode) {
        case BannerMode::Setup:
            b->text->setText(QStringLiteral("YouTube streaming needs yt-dlp, a free open-source tool. Waxwing can download it for you."));
            b->primary->setText(QStringLiteral("Install automatically"));
            b->secondary->setText(QStringLiteral("I have it\u2026"));
            break;
        case BannerMode::Update:
            b->text->setText(QStringLiteral("Something went wrong talking to YouTube. Updating yt-dlp usually fixes it."));
            b->primary->setText(QStringLiteral("Update yt-dlp"));
            b->secondary->setText(QStringLiteral("Dismiss"));
            break;
        case BannerMode::Busy:
            b->text->setText(busyText);
            break;
        case BannerMode::None:
            break;
        }
        b->primary->setVisible(buttons);
        b->secondary->setVisible(buttons);
        b->primary->updateGeometry();
        b->secondary->updateGeometry();
        b->slide(mode != BannerMode::None);
    }

    // ---- Home shelves: fetch, cache, fill
    static QString homeCachePath()
    {
        return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/home-cache.json");
    }

    // returns true when the cache is recent enough to skip refreshing
    bool loadHomeCache()
    {
        QFile f(homeCachePath());
        if (!f.open(QIODevice::ReadOnly)) return false;
        const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
        const qint64 when = qint64(root.value(QLatin1String("time")).toDouble());
        const QJsonObject shelves = root.value(QLatin1String("shelves")).toObject();
        for (int i = 0; i < Waxwing::kDiscoverCount; ++i) {
            QVector<OnlineItem> v;
            for (const QJsonValue& x : shelves.value(QString::fromUtf8(Waxwing::kDiscover[i].title)).toArray()) {
                const OnlineItem it = Yt::fromStored(x.toObject());
                if (it.valid()) v.push_back(it);
            }
            m_discItems[i] = v;
        }
        const QJsonObject more = root.value(QLatin1String("more")).toObject();
        m_moreArtist = more.value(QLatin1String("artist")).toString();
        m_moreItems.clear();
        for (const QJsonValue& x : more.value(QLatin1String("items")).toArray()) {
            const OnlineItem it = Yt::fromStored(x.toObject());
            if (it.valid()) m_moreItems.push_back(it);
        }
        return QDateTime::currentMSecsSinceEpoch() - when < qint64(8) * 3600 * 1000;
    }

    void saveHomeCache() const
    {
        QJsonObject shelves;
        for (int i = 0; i < Waxwing::kDiscoverCount; ++i) {
            QJsonArray a;
            for (const OnlineItem& it : m_discItems[i]) a.push_back(Yt::toJson(it));
            shelves.insert(QString::fromUtf8(Waxwing::kDiscover[i].title), a);
        }
        QJsonArray ma;
        for (const OnlineItem& it : m_moreItems) ma.push_back(Yt::toJson(it));
        QJsonObject more;
        more.insert(QStringLiteral("artist"), m_moreArtist);
        more.insert(QStringLiteral("items"), ma);
        QJsonObject root;
        root.insert(QStringLiteral("time"), double(QDateTime::currentMSecsSinceEpoch()));
        root.insert(QStringLiteral("shelves"), shelves);
        root.insert(QStringLiteral("more"), more);

        QDir().mkpath(QFileInfo(homeCachePath()).absolutePath());
        QSaveFile f(homeCachePath());
        if (!f.open(QIODevice::WriteOnly)) return;
        f.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
        f.commit();
    }

    void fetchHome()
    {
        if (!m_yt->available()) { showBanner(BannerMode::Setup); return; }
        m_yt->cancelFetches();
        m_fetchMap.clear();
        m_fetchFails = 0;
        m_cacheDirty = false;

        for (int i = 0; i < Waxwing::kDiscoverCount; ++i) {
            if (m_discItems[i].isEmpty()) m_home->discover[i]->setSkeleton(8);
            m_fetchMap.insert(m_yt->fetch(QString::fromUtf8(Waxwing::kDiscover[i].query), 30), i);
        }
        const QString artist = topRecentArtist();
        if (!artist.isEmpty()) {
            if (artist != m_moreArtist) { m_moreItems.clear(); m_moreArtist = artist; }
            m_home->more->setTitle(QStringLiteral("More like %1").arg(artist));
            if (m_moreItems.isEmpty()) m_home->more->setSkeleton(8);
            m_fetchMap.insert(m_yt->fetch(artist + QStringLiteral(" songs"), 30), -1);
        }
        m_fetchTotal = int(m_fetchMap.size());
        m_top->refresh->setEnabled(false);
        m_top->refresh->setSpinning(true);
        applyHomeVisibility();
    }

    void finishHomeFetch()
    {
        m_top->refresh->setEnabled(true);
        m_top->refresh->setSpinning(false);
        if (m_cacheDirty) saveHomeCache();
        m_cacheDirty = false;
        if (m_fetchTotal > 0 && m_fetchFails >= m_fetchTotal) {
            setOnlineStatus(QStringLiteral("Couldn't load recommendations. Check your connection, or update yt-dlp."), true);
            showBanner(BannerMode::Update);
        }
    }

    QString topRecentArtist() const
    {
        for (const PlaylistEntry& e : m_store.recent()) {
            const QString a = e.artist.trimmed();
            if (a.isEmpty() || a == QLatin1String("Unknown artist") || a == QLatin1String("YouTube")) continue;
            return a.section(QLatin1String(", "), 0, 0);
        }
        return QString();
    }

    // "Trending songs" from the Deezer chart. These are only names until one is played.
    void populateChartShelf()
    {
        if (m_chartSongs.isEmpty()) return;
        QVector<Track> ts;
        for (const Track& s : m_chartSongs) {
            if (ts.size() >= 24) break;
            Track t = s;
            t.id = m_nextOnlineId++;
            t.online = true;
            m_known.emplace(t.id, t);
            ts.push_back(t);
        }
        fillShelfWith(m_home->trending, ts);
        for (const Track& t : ts) {
            if (t.thumbUrl.isEmpty()) continue;
            m_thumbAsked.insert(t.id);
            m_thumbs->request(t.id, { t.thumbUrl }, 100);
        }
    }

    void fillShelf(Shelf* sh, const QVector<OnlineItem>& items)
    {
        QVector<Track> ts;
        for (const OnlineItem& it : items) {
            if (ts.size() >= 24) break;
            ts.push_back(trackFromItem(it));
        }
        fillShelfWith(sh, ts);
    }

    void fillShelfWith(Shelf* sh, const QVector<Track>& ts)
    {
        QVector<int> queue;
        for (const Track& t : ts) queue.push_back(t.id);
        QList<MediaCard*> cards;
        for (const Track& t : ts) cards.push_back(makeTrackCard(MediaCard::Sleeve, t, queue));
        sh->setCards(cards);
        applyHomeVisibility();
    }

    // Decides which Home sections show, based on the chip and on what has content.
    void applyHomeVisibility()
    {
        const bool all = (m_chip == 0);
        bool any = false;
        auto vis = [&any](QWidget* w, bool show) { w->setVisible(show); any = any || show; };
        const bool tiles = all && m_home->tiles->count() > 0;
        m_home->setTilesVisible(tiles);
        any = tiles;
        vis(m_home->playlists, (all || m_chip == 1) && m_home->playlists->hasContent());
        vis(m_home->recent, (all || m_chip == 2) && m_home->recent->hasContent());
        const bool disc = all || m_chip == 3;
        vis(m_home->more, disc && m_home->more->hasContent());
        vis(m_home->ytPlaylists, disc && m_home->ytPlaylists->hasContent());
        vis(m_home->trending, disc && m_home->trending->hasContent());
        for (Shelf* s : m_home->discover) vis(s, disc && s->hasContent());

        QString msg;
        if (m_chip == 1)             msg = QStringLiteral("No playlists yet. Use \"New\" in the shelf below to make one.");
        else if (m_chip == 2)        msg = QStringLiteral("Nothing played yet. Songs you play show up here.");
        else if (!m_yt->available()) msg = QStringLiteral("Set up YouTube streaming with the banner above to discover music here. Your library and playlists keep working offline.");
        else                         msg = QStringLiteral("Nothing to show yet. Search above, or press Refresh.");
        m_home->empty->setText(msg);
        m_home->empty->setVisible(!any);
    }

    // Playlists, recently played and the quick-access tiles (cheap; rebuilt when they change)
    void refreshHomePersonal()
    {
        m_homeDirty = false;

        QList<MediaCard*> pcs;
        int n = 0;
        for (const Playlist& pl : m_store.playlists()) {
            if (n++ >= 24) break;
            pcs.push_back(makePlaylistCard(pl, MediaCard::Sleeve));
        }
        m_home->playlists->setCards(pcs);

        const QVector<Track> rec = recentTracks(24);
        QVector<int> rq;
        for (const Track& t : rec) rq.push_back(t.id);
        QList<MediaCard*> rcs;
        for (const Track& t : rec) rcs.push_back(makeTrackCard(MediaCard::Sleeve, t, rq));
        m_home->recent->setCards(rcs);

        refreshTiles(rec);
        applyHomeVisibility();
    }

    void refreshTiles(const QVector<Track>& rec)
    {
        const QVector<Playlist>& pls = m_store.playlists();
        const int np = qMin<int>(4, int(pls.size()));
        QVector<Track> ts;
        QSet<int> used;
        for (const Track& t : rec) {
            if (np + ts.size() >= 8) break;
            ts.push_back(t);
            used.insert(t.id);
        }
        // brand-new install: borrow a few suggestions so the top of Home isn't empty
        if (np + ts.size() < 6 && !m_discItems.isEmpty()) {
            for (const OnlineItem& it : m_discItems[0]) {
                if (np + ts.size() >= 6) break;
                const Track t = trackFromItem(it);
                if (used.contains(t.id)) continue;
                used.insert(t.id);
                ts.push_back(t);
            }
        }
        QVector<int> q;
        for (const Track& t : ts) q.push_back(t.id);
        QList<MediaCard*> tiles;
        for (int i = 0; i < np; ++i) tiles.push_back(makePlaylistCard(pls[i], MediaCard::Tile));
        for (const Track& t : ts) tiles.push_back(makeTrackCard(MediaCard::Tile, t, q));
        m_home->tiles->setCards(tiles);
    }

    void markHomeDirty()
    {
        m_homeDirty = true;
        if (m_stack->currentIndex() == TabHome && m_home->views->currentIndex() == 0) refreshHomePersonal();
    }

    QVector<Track> recentTracks(int maxCount)
    {
        QVector<Track> out;
        const QVector<PlaylistEntry> rec = m_store.recent();
        for (const PlaylistEntry& e : rec) {
            if (out.size() >= maxCount) break;
            const Track* t = entryTrack(e);
            if (!t) continue;
            if (t->online) ensureThumb(t->id);
            out.push_back(*t);
        }
        return out;
    }

    // ---- card factories
    MediaCard* makeTrackCard(MediaCard::Layout layout, const Track& t, const QVector<int>& queue)
    {
        auto* c = new MediaCard(layout, MediaCard::TrackCard);
        c->setTrackId(t.id);
        c->setTexts(t.title, t.artist);
        c->setCover(!t.cover.isNull() ? t.cover : t.thumb);
        const bool cur = (t.id == m_currentId);
        c->setCurrent(cur, cur && isPlaying());
        const int id = t.id;
        auto act = [this, id, queue] { playFromCard(id, queue); };
        connect(c, &MediaCard::activated, this, act);
        connect(c, &MediaCard::playClicked, this, act);
        connect(c, &MediaCard::contextRequested, this, [this, id, queue](const QPoint& gp) {
            showTrackMenu(id, gp, MenuFrom::Other, queue);
        });
        return c;
    }

    MediaCard* makePlaylistCard(const Playlist& pl, MediaCard::Layout layout)
    {
        auto* c = new MediaCard(layout, MediaCard::PlaylistCard);
        c->setPlaylistId(pl.id);
        c->setTexts(pl.name, playlistSubtitle(pl));
        c->setCovers(playlistPixmaps(pl));
        const bool cur = (m_src == Src::Playlist && m_srcKey == pl.id && m_currentId >= 0);
        c->setCurrent(cur, cur && isPlaying());
        const QString id = pl.id;
        connect(c, &MediaCard::activated, this, [this, id] { openPlaylist(id); });
        connect(c, &MediaCard::playClicked, this, [this, id] {
            if (m_src == Src::Playlist && m_srcKey == id && m_currentId >= 0) togglePlay();
            else playPlaylist(id);
        });
        connect(c, &MediaCard::contextRequested, this, [this, id](const QPoint& gp) { showPlaylistMenu(id, gp); });
        return c;
    }

    void playFromCard(int id, const QVector<int>& queue)
    {
        if (id < 0) return;
        if (id == m_currentId) { if (!m_resolving) togglePlay(); return; }
        playFrom(queue, id, Src::Other);
    }

    void updateCardStates()
    {
        const bool playing = isPlaying();
        const QList<MediaCard*> cards = m_home->findChildren<MediaCard*>();
        for (MediaCard* c : cards) {
            if (c->kind() == MediaCard::TrackCard) {
                const bool cur = c->trackId() >= 0 && c->trackId() == m_currentId;
                c->setCurrent(cur, cur && playing);
            } else {
                const bool cur = m_currentId >= 0 && m_src == Src::Playlist && m_srcKey == c->playlistId();
                c->setCurrent(cur, cur && playing);
            }
        }
    }

    void refreshCardsFor(int id)
    {
        const Track* t = trackById(id);
        if (!t) return;
        const QList<MediaCard*> cards = m_home->findChildren<MediaCard*>();
        for (MediaCard* c : cards) {
            if (c->kind() != MediaCard::TrackCard || c->trackId() != id) continue;
            c->setTexts(t->title, t->artist);
            c->setCover(!t->cover.isNull() ? t->cover : t->thumb);
        }
    }

    // =====================================================================
    //  Track registry (online tracks + files that only live in playlists)
    // =====================================================================
    int onlineIdFor(const QString& vid)
    {
        const auto it = m_vidIds.constFind(vid);
        if (it != m_vidIds.constEnd()) return it.value();
        const int id = m_nextOnlineId++;
        m_vidIds.insert(vid, id);
        return id;
    }

    Track* knownTrack(int id)
    {
        const auto it = m_known.find(id);
        return it == m_known.end() ? nullptr : &it->second;
    }

    Track* ensureOnlineTrack(const QString& vid, const QString& title, const QString& artist,
                             const QString& album, qint64 dur)
    {
        const int id = onlineIdFor(vid);
        if (Track* t = knownTrack(id)) {
            if (t->durationMs <= 0 && dur > 0) t->durationMs = dur;
            return t;
        }
        Track t;
        t.id = id;
        t.online = true;
        t.videoId = vid;
        t.path = QStringLiteral("https://www.youtube.com/watch?v=") + vid;
        t.title = title.isEmpty() ? QStringLiteral("Unknown title") : title;
        t.artist = artist.isEmpty() ? QStringLiteral("YouTube") : artist;
        t.album = album;
        t.durationMs = dur;
        t.thumbUrl = Yt::thumbUrl(vid, "mqdefault");
        return &m_known.emplace(id, std::move(t)).first->second;
    }

    Track trackFromItem(const OnlineItem& it)
    {
        Track* t = ensureOnlineTrack(it.id, it.title, it.artist, it.album, it.durationMs);
        ensureThumb(t->id);
        return *t;
    }

    void ensureThumb(int id)
    {
        Track* t = knownTrack(id);
        if (!t || !t->online || !t->cover.isNull() || m_thumbAsked.contains(id)) return;
        m_thumbAsked.insert(id);
        m_thumbs->request(id, { t->thumbUrl }, 100);
    }

    // A chart song is only "artist + title" until somebody wants it: find it on YouTube, then carry on.
    // `then` runs only if the song was found.
    void withVideoId(int id, std::function<void()> then)
    {
        Track* t = knownTrack(id);
        if (!t || !t->pending()) { then(); return; }
        if (!m_yt->available()) {
            showBanner(BannerMode::Setup);
            showToast(QStringLiteral("Set up YouTube streaming to use this song"));
            return;
        }
        for (auto it = m_matches.begin(); it != m_matches.end(); ++it)
            if (it->id == id) { it->then.push_back(std::move(then)); return; }
        const quint64 tok = m_yt->match(t->query);
        m_matches.insert(tok, Match{ id, { std::move(then) } });
    }

    void finishMatch(quint64 tok, const QVector<OnlineItem>& items, const QString& err)
    {
        const Match m = m_matches.take(tok);
        Track* t = knownTrack(m.id);
        if (!t) return;
        if (!err.isEmpty() || items.isEmpty()) {
            const QString why = err.isEmpty() ? QStringLiteral("not found on YouTube") : err;
            if (m.id == m_currentId) {
                m_resolving = false;
                setDeckStatus(QStringLiteral("Couldn't load: ") + why);
                if (skipUnplayable(why)) return;
            }
            showToast(QStringLiteral("Couldn't find \u201c%1\u201d on YouTube").arg(t->title));
            return;
        }
        const OnlineItem& hit = items.first();
        t->videoId = hit.id;
        t->path = QStringLiteral("https://www.youtube.com/watch?v=") + hit.id;
        if (hit.durationMs > 0) t->durationMs = hit.durationMs;
        if (!m_vidIds.contains(hit.id)) m_vidIds.insert(hit.id, m.id);
        for (const auto& fn : m.then) fn();
    }

    const Track* localTrackForEntry(const PlaylistEntry& e)
    {
        const int lid = m_model->idForPath(e.path);
        if (lid > 0) return m_model->byId(lid);
        if (!QFileInfo::exists(e.path)) return nullptr;
        const QString abs = QFileInfo(e.path).absoluteFilePath();
        int id = m_extraIds.value(abs, -1);
        if (id < 0) {
            id = m_nextExtraId++;
            m_extraIds.insert(abs, id);
            Track t;
            t.id = id;
            t.path = abs;
            t.title = e.title.isEmpty() ? QFileInfo(abs).completeBaseName() : e.title;
            t.artist = e.artist.isEmpty() ? QStringLiteral("Unknown artist") : e.artist;
            t.album = e.album;
            t.durationMs = e.durationMs;
            m_known.emplace(id, std::move(t));
            m_loader->enqueue(id, abs);
        }
        return knownTrack(id);
    }

    const Track* entryTrack(const PlaylistEntry& e)
    {
        if (e.online) return ensureOnlineTrack(e.videoId, e.title, e.artist, e.album, e.durationMs);
        return localTrackForEntry(e);
    }

    static PlaylistEntry entryFromTrack(const Track& t)
    {
        PlaylistEntry e;
        e.online = t.online;
        if (t.online) e.videoId = t.videoId;
        else          e.path = t.path;
        e.title = t.title;
        e.artist = t.artist;
        e.album = t.album;
        e.durationMs = t.durationMs;
        return e;
    }

    // A track from the library, the registry, or the open playlist.
    const Track* trackById(int id) const
    {
        if (const Track* t = m_model->byId(id)) return t;
        const auto it = m_known.find(id);
        if (it != m_known.end()) return &it->second;
        if (const Track* t = m_pmodel->byId(id)) return t;
        return nullptr;
    }

    // Applies tags / artwork to every place that holds a copy of the track.
    void applyMetaEverywhere(const MetaResult& r)
    {
        m_model->applyMeta(r);
        if (Track* t = knownTrack(r.id)) TrackModel::mergeMeta(*t, r);
        m_smodel->applyMeta(r);
        m_pmodel->applyMeta(r);
        refreshCardsFor(r.id);
        if (m_home->top->trackId() == r.id) m_resultsTimer.start(90);
        if (!m_coverTimer.isActive()) m_coverTimer.start(150);
        if (r.id == m_currentId) refreshNowPlaying();
    }

    // =====================================================================
    //  Playlists
    // =====================================================================
    QString playlistSubtitle(const Playlist& pl) const { return Waxwing::songCount(int(pl.entries.size())); }

    QVector<QPixmap> playlistPixmaps(const Playlist& pl, int maxCount = 4)
    {
        QVector<QPixmap> v;
        int looked = 0;
        for (const PlaylistEntry& e : pl.entries) {
            if (v.size() >= maxCount || ++looked > 14) break;
            const Track* t = entryTrack(e);
            if (!t) continue;
            if (t->online) ensureThumb(t->id);
            const QPixmap& pm = !t->cover.isNull() ? t->cover : t->thumb;
            if (!pm.isNull()) v.push_back(pm);
        }
        return v;
    }

    void rebuildPlaylistList()
    {
        m_strip->clearSleeves();
        for (const Playlist& pl : m_store.playlists()) {
            auto* s = new PlaylistSleeve(pl.id);
            s->setInfo(pl.name, playlistSubtitle(pl));
            s->setCovers(playlistPixmaps(pl));
            const QString id = pl.id;
            connect(s, &QAbstractButton::clicked, this, [this, id] { openPlaylist(id); });
            connect(s, &PlaylistSleeve::contextRequested, this, [this, id](const QPoint& gp) { showPlaylistMenu(id, gp); });
            connect(s, &PlaylistSleeve::playRequested, this, [this, id] {
                if (m_src == Src::Playlist && m_srcKey == id && m_currentId >= 0) togglePlay();
                else playPlaylist(id);
            });
            connect(s, &PlaylistSleeve::trackDropped, this, [this, id](int trackId) { addTrackToPlaylist(id, trackId); });
            m_strip->addSleeve(s);
        }
        updatePlaylistSelection();
    }

    void revealSleeve(const QString& id)
    {
        for (PlaylistSleeve* s : m_strip->sleeves)
            if (s->playlistId() == id) m_strip->reveal(s);
    }

    void updatePlaylistSelection()
    {
        for (PlaylistSleeve* s : m_strip->sleeves) {
            s->setSelected(m_stack->currentIndex() == TabPlaylist && s->playlistId() == m_openPl);
            const bool from = m_currentId >= 0 && m_src == Src::Playlist && m_srcKey == s->playlistId();
            s->setPlayingFrom(from, from && isPlaying());
        }
    }

    // Names, counts and artwork only (no widgets are recreated).
    void refreshPlaylistVisuals()
    {
        for (PlaylistSleeve* s : m_strip->sleeves) {
            if (const Playlist* pl = m_store.find(s->playlistId())) {
                s->setInfo(pl->name, playlistSubtitle(*pl));
                s->setCovers(playlistPixmaps(*pl));
            }
        }
        const QList<MediaCard*> cards = m_home->findChildren<MediaCard*>();
        for (MediaCard* c : cards) {
            if (c->kind() != MediaCard::PlaylistCard) continue;
            if (const Playlist* pl = m_store.find(c->playlistId())) {
                c->setTexts(pl->name, playlistSubtitle(*pl));
                c->setCovers(playlistPixmaps(*pl));
            }
        }
        if (!m_openPl.isEmpty()) updatePlaylistHeader();
        if (m_home->views->currentIndex() == 1) refreshSearchPlaylists(true);   // renamed / deleted / changed
    }

    // id >= 0: also put that song in the new playlist (and stay where we are)
    void createPlaylist(int trackId)
    {
        QString name;
        if (!NameDialog::ask(this, QStringLiteral("Create playlist"), m_store.nextDefaultName(),
                             QStringLiteral("Create"), name)) return;
        const QString id = m_store.create(name);
        rebuildPlaylistList();
        revealSleeve(id);
        markHomeDirty();
        if (trackId >= 0) addTrackToPlaylist(id, trackId);
        else              openPlaylist(id);
    }

    void renamePlaylist(const QString& id)
    {
        const Playlist* pl = m_store.find(id);
        if (!pl) return;
        QString name;
        if (!NameDialog::ask(this, QStringLiteral("Rename playlist"), pl->name, QStringLiteral("Save"), name)) return;
        m_store.rename(id, name);
        refreshPlaylistVisuals();
        markHomeDirty();
    }

    void deletePlaylist(const QString& id)
    {
        const Playlist* pl = m_store.find(id);
        if (!pl) return;
        if (!ConfirmDialog::ask(this, QStringLiteral("Delete playlist"),
                                QStringLiteral("Delete \"%1\"? This can't be undone.").arg(pl->name),
                                QStringLiteral("Delete"))) return;
        m_store.remove(id);
        if (m_openPl == id) {
            m_openPl.clear();
            m_pmodel->clear();
            m_plEntryIdx.clear();
            if (m_stack->currentIndex() == TabPlaylist) showTab(TabHome);
        }
        rebuildPlaylistList();
        markHomeDirty();
        showToast(QStringLiteral("Playlist deleted"));
    }

    void openPlaylist(const QString& id)
    {
        const Playlist* pl = m_store.find(id);
        if (!pl) return;
        m_stage->closeStage();
        const bool swap = m_stack->currentIndex() == TabPlaylist && m_openPl != id;
        auto load = [this, id, pl] {
            m_openPl = id;
            loadPlaylistModel(*pl);
            updatePlaylistHeader();
            m_pl->reset();
        };
        if (swap) PageFade::run(m_stack, load);
        else      load();
        showTab(TabPlaylist);
    }

    void loadPlaylistModel(const Playlist& pl)
    {
        m_pmodel->clear();
        m_plEntryIdx.clear();
        QVector<Track> ts;
        for (int i = 0; i < pl.entries.size(); ++i) {
            const Track* t = entryTrack(pl.entries[i]);
            if (!t) continue;                       // file no longer exists: kept in the playlist, just not shown
            if (t->online) ensureThumb(t->id);
            ts.push_back(*t);
            ts.last().addedMs = pl.entries[i].addedMs;
            m_plEntryIdx.push_back(i);
        }
        const QVector<int> ids = m_pmodel->appendTracks(ts);
        m_pl->view->appearIds(ids);
        m_pl->view->setNowPlaying(m_currentId, isPlaying());
    }

    void updatePlaylistHeader()
    {
        const Playlist* pl = m_store.find(m_openPl);
        if (!pl) return;
        QString meta = Waxwing::songCount(int(pl->entries.size()));
        const QString dur = Waxwing::durationWords(m_pmodel->totalDuration());
        if (!dur.isEmpty()) meta += QStringLiteral(", ") + dur;
        m_pl->header->setTexts(pl->name, meta);
        m_pl->header->cover->setCovers(playlistPixmaps(*pl));
        m_pl->view->setEmptyText(m_pmodel->rowCount() == 0
            ? QStringLiteral("This playlist is empty.\nRight-click a song and choose \"Add to playlist\", or drag songs onto it in the shelf below.")
            : QString());
    }

    void addTrackToPlaylist(const QString& plId, int trackId)
    {
        const Track* t = trackById(trackId);
        const Playlist* pl = m_store.find(plId);
        if (!t || !pl) return;
        if (t->pending()) { withVideoId(trackId, [this, plId, trackId] { addTrackToPlaylist(plId, trackId); }); return; }
        const QString name = pl->name;
        if (!m_store.add(plId, entryFromTrack(*t))) {
            showToast(QStringLiteral("Already in %1").arg(name));
            return;
        }
        showToast(QStringLiteral("Added to %1").arg(name));
        syncQueueToPlaylist(plId);
        if (plId == m_openPl) {
            const Playlist* p2 = m_store.find(plId);
            if (p2 && !p2->entries.isEmpty()) {
                if (const Track* nt = entryTrack(p2->entries.last())) {
                    if (nt->online) ensureThumb(nt->id);
                    Track row = *nt;
                    row.addedMs = p2->entries.last().addedMs;
                    m_pmodel->appendTracks(QVector<Track>{ row });
                    m_plEntryIdx.push_back(int(p2->entries.size()) - 1);
                    m_pl->view->appearIds({ nt->id });
                }
            }
        }
        refreshPlaylistVisuals();
        markHomeDirty();
    }

    void removeFromOpenPlaylist(int trackId)
    {
        const int row = m_pmodel->rowOf(trackId);
        if (row < 0 || row >= m_plEntryIdx.size()) return;
        const int entryIdx = m_plEntryIdx[row];
        m_store.removeAt(m_openPl, entryIdx);
        m_pmodel->removeAtRow(row);
        m_plEntryIdx.removeAt(row);
        for (int& k : m_plEntryIdx) if (k > entryIdx) --k;
        syncQueueToPlaylist(m_openPl);
        updatePlaylistHeader();
        refreshPlaylistVisuals();
        markHomeDirty();
        showToast(QStringLiteral("Removed from playlist"));
    }

    void rebuildEntryIdx(const Playlist& pl)
    {
        m_plEntryIdx.clear();
        for (int i = 0; i < pl.entries.size(); ++i)
            if (entryTrack(pl.entries[i])) m_plEntryIdx.push_back(i);
    }

    void moveInOpenPlaylist(int trackId, int delta)
    {
        const int row = m_pmodel->rowOf(trackId);
        const int to = row + delta;
        if (row < 0 || to < 0 || row >= m_plEntryIdx.size() || to >= m_plEntryIdx.size()) return;
        if (!m_store.moveEntry(m_openPl, m_plEntryIdx[row], m_plEntryIdx[to])) return;
        m_pmodel->moveRow(row, to);
        for (int r = qMin(row, to); r <= qMax(row, to); ++r) {          // glide into place
            const int was = r == to ? row : (row < to ? r + 1 : r - 1);
            m_pl->view->slide(m_pmodel->at(r).id, qreal(was - r) * TrackDelegate::kRowHeight);
        }
        if (const Playlist* pl = m_store.find(m_openPl)) rebuildEntryIdx(*pl);
        syncQueueToPlaylist(m_openPl);
        refreshPlaylistVisuals();
        markHomeDirty();
    }

    // ---- importing from YouTube / YouTube Music
    void openImportDialog(bool forAccount = false)
    {
        ImportDialog dlg(m_google, m_yt, this);
        if (!forAccount) dlg.preferLinkTab();
        dlg.setHandler([this](const QString& name, const QString& source, const QVector<OnlineItem>& items) {
            return importPlaylist(name, source, items);
        });
        dlg.exec();
    }

    // Creates the playlist, or (re-import of the same one) only adds the songs that are new.
    QString importPlaylist(const QString& name, const QString& source, const QVector<OnlineItem>& items)
    {
        QVector<PlaylistEntry> es;
        es.reserve(items.size());
        for (const OnlineItem& it : items) {
            PlaylistEntry e;
            e.online = true;
            e.videoId = it.id;
            e.title = it.title;
            e.artist = it.artist;
            e.album = it.album;
            e.durationMs = it.durationMs;
            es.push_back(e);
        }
        QString msg, id;
        if (const Playlist* ex = m_store.findBySource(source)) {
            id = ex->id;
            const QString exName = ex->name;
            const int added = m_store.addMany(id, es);
            msg = added > 0 ? QStringLiteral("Updated \"%1\": %2 new %3").arg(exName).arg(added).arg(added == 1 ? "song" : "songs")
                            : QStringLiteral("\"%1\" is already up to date").arg(exName);
        } else {
            id = m_store.createFrom(name, source, es);
            msg = QStringLiteral("Imported \"%1\": %2").arg(name, Waxwing::songCount(int(es.size())));
        }
        rebuildPlaylistList();
        revealSleeve(id);
        if (m_openPl == id) {
            if (const Playlist* pl = m_store.find(id)) { loadPlaylistModel(*pl); updatePlaylistHeader(); }
        }
        syncQueueToPlaylist(id);
        markHomeDirty();
        return msg;
    }

    QVector<int> idsForPlaylist(const Playlist& pl)
    {
        QVector<int> v;
        for (const PlaylistEntry& e : pl.entries)
            if (const Track* t = entryTrack(e)) v.push_back(t->id);
        return v;
    }

    void playPlaylist(const QString& id)
    {
        const Playlist* pl = m_store.find(id);
        if (!pl) return;
        const QVector<int> v = idsForPlaylist(*pl);
        if (v.isEmpty()) { showToast(QStringLiteral("This playlist is empty")); return; }
        playFrom(v, pickStart(v), Src::Playlist, id);
    }

    // =====================================================================
    //  Menus
    // =====================================================================
    AddMenu fillAddMenu(QMenu* m)
    {
        AddMenu am;
        am.create = m->addAction(QStringLiteral("New playlist\u2026"));
        if (!m_store.playlists().isEmpty()) m->addSeparator();
        for (const Playlist& pl : m_store.playlists()) {
            QString n = pl.name;
            n.replace(QLatin1Char('&'), QStringLiteral("&&"));
            am.lists.insert(m->addAction(n), pl.id);
        }
        return am;
    }

    void handleAddChoice(const AddMenu& am, QAction* chosen, int trackId)
    {
        if (chosen == am.create) createPlaylist(trackId);
        else if (am.lists.contains(chosen)) addTrackToPlaylist(am.lists.value(chosen), trackId);
    }

    void showTrackMenu(int id, const QPoint& gp, MenuFrom from, const QVector<int>& ctxQueue = {})
    {
        const Track* t = trackById(id);
        if (!t) return;
        const bool online = t->online && !t->videoId.isEmpty();
        const QString link = t->path;

        Menu menu(this);
        QAction* play = menu.addAction(QStringLiteral("Play"));
        QAction* playNextA = menu.addAction(QStringLiteral("Play next"));
        QAction* addQ = menu.addAction(QStringLiteral("Add to queue"));
        menu.addSeparator();
        QMenu* sub = menu.submenu(QStringLiteral("Add to playlist"));
        const AddMenu am = fillAddMenu(sub);
        QAction *rmPl = nullptr, *rmLib = nullptr, *copy = nullptr, *open = nullptr, *up = nullptr, *down = nullptr;
        if (from == MenuFrom::Playlist || from == MenuFrom::Library || online) menu.addSeparator();
        if (from == MenuFrom::Playlist) {
            const int row = m_pmodel->rowOf(id);
            up = menu.addAction(QStringLiteral("Move up"));
            down = menu.addAction(QStringLiteral("Move down"));
            up->setEnabled(row > 0);
            down->setEnabled(row >= 0 && row < m_pmodel->rowCount() - 1);
            rmPl = menu.addAction(QStringLiteral("Remove from this playlist"));
        }
        if (from == MenuFrom::Library)  rmLib = menu.addAction(QStringLiteral("Remove from library"));
        if (online) {
            copy = menu.addAction(QStringLiteral("Copy YouTube link"));
            open = menu.addAction(QStringLiteral("Open in browser"));
        }

        QAction* a = menu.exec(gp);
        if (!a) return;
        if (a == play) {
            switch (from) {
            case MenuFrom::Library:  playFrom(idsOf(m_proxy), id, Src::Library); break;
            case MenuFrom::Search:   playFrom(m_smodel->ids(), id, Src::Other); break;
            case MenuFrom::Playlist: playFrom(m_pmodel->ids(), id, Src::Playlist, m_openPl); break;
            case MenuFrom::Other:
                if (ctxQueue.contains(id)) playFrom(ctxQueue, id, Src::Other);
                else                       playFrom(QVector<int>{ id }, id, Src::Other);
                break;
            }
        }
        else if (a == playNextA) queueTrack(id, true);
        else if (a == addQ)  queueTrack(id, false);
        else if (a == up)    moveInOpenPlaylist(id, -1);
        else if (a == down)  moveInOpenPlaylist(id, +1);
        else if (a == rmPl)  removeFromOpenPlaylist(id);
        else if (a == rmLib) removeId(id);
        else if (a == copy)  { QGuiApplication::clipboard()->setText(link); showToast(QStringLiteral("Link copied")); }
        else if (a == open)  QDesktopServices::openUrl(QUrl(link));
        else                 handleAddChoice(am, a, id);
    }

    void updateAvatar()
    {
        const bool in = m_google->signedIn();
        m_top->avatar->setProfile(m_google->avatar(), m_google->accountName(), in);
        m_top->avatar->setToolTip(in ? (m_google->accountName().isEmpty()
                                            ? QStringLiteral("Signed in to Google")
                                            : QStringLiteral("Signed in as %1").arg(m_google->accountName()))
                                     : QStringLiteral("Not signed in. Click to sign in with Google"));
    }

    void showAccountMenu()
    {
        Menu menu(this);
        QAction* imp = nullptr;
        QAction* out = nullptr;
        if (m_google->signedIn()) {
            QString who = m_google->accountName();
            who.replace(QLatin1Char('&'), QStringLiteral("&&"));
            QAction* h = menu.addAction(who.isEmpty() ? QStringLiteral("Signed in to Google")
                                                      : QStringLiteral("Signed in as %1").arg(who));
            h->setEnabled(false);
            menu.addSeparator();
            imp = menu.addAction(QStringLiteral("Import playlists\u2026"));
            out = menu.addAction(QStringLiteral("Sign out"));
        } else {
            imp = menu.addAction(QStringLiteral("Sign in with Google\u2026"));
        }
        menu.addSeparator();
        QAction* thm = menu.addAction(QStringLiteral("Themes\u2026"));
        QWidget* av = m_top->avatar;
        QAction* a = menu.exec(av->mapToGlobal(QPoint(av->width() - menu.sizeHint().width(), av->height() + 6)));
        if (!a) return;
        if (a == imp) openImportDialog(true);
        else if (a == thm) openSettings(1);
        else if (a == out) { m_google->signOut(); showToast(QStringLiteral("Signed out of Google")); }
    }

    void showPlaylistMenu(const QString& id, const QPoint& gp)
    {
        if (!m_store.find(id)) return;
        Menu menu(this);
        QAction* play = menu.addAction(QStringLiteral("Play"));
        QAction* open = menu.addAction(QStringLiteral("Open"));
        menu.addSeparator();
        QAction* ren = menu.addAction(QStringLiteral("Rename"));
        QAction* del = menu.addAction(QStringLiteral("Delete"));
        QAction* a = menu.exec(gp);
        if (!a) return;
        if (a == play) playPlaylist(id);
        else if (a == open) openPlaylist(id);
        else if (a == ren) renamePlaylist(id);
        else if (a == del) deletePlaylist(id);
    }

    void showToast(const QString& text) { if (!text.isEmpty()) m_toast->showMessage(text); }

    // =====================================================================
    //  Library
    // =====================================================================
    void addFiles()
    {
        QSettings s;
        const QStringList files = QFileDialog::getOpenFileNames(
            this, QStringLiteral("Add music"), s.value("lastDir").toString(),
            QStringLiteral("Audio files (*.mp3 *.flac *.wav *.ogg *.m4a *.aac *.opus *.wma);;All files (*)"));
        if (files.isEmpty()) return;
        s.setValue("lastDir", QFileInfo(files.first()).absolutePath());
        showTab(TabLibrary);
        addPaths(files);
    }

    void addFolder()
    {
        QSettings s;
        const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("Add folder"),
                                                              s.value("lastDir").toString());
        if (dir.isEmpty()) return;
        s.setValue("lastDir", dir);
        showTab(TabLibrary);
        addPaths(Waxwing::collectAudio({ dir }));
    }

    void addPaths(const QStringList& paths)
    {
        const QVector<int> ids = m_model->append(paths);
        if (ids.isEmpty()) return;
        for (int id : ids)
            if (const Track* t = m_model->byId(id)) m_loader->enqueue(id, t->path);
        m_lib->view->appearIds(ids);
        savePaths();
    }

    void removeId(int id)
    {
        const bool cur = (id == m_currentId);
        if (cur) {
            m_player->stop();
            m_player->setSource(QUrl());
            m_currentId = -1;
        }
        m_model->remove(id);
        savePaths();
        if (cur) refreshNowPlaying();
    }

    void savePaths() { QSettings().setValue("paths", m_model->paths()); }

    void updateCount()
    {
        const int total = m_model->rowCount();
        const int shown = m_proxy->rowCount();
        if (shown == total) {
            const QString dur = Waxwing::durationWords(m_model->totalDuration());
            m_lib->count->setText(Waxwing::songCount(total) + (dur.isEmpty() ? QString() : QStringLiteral(", ") + dur));
        } else {
            m_lib->count->setText(QStringLiteral("%1 of %2 songs").arg(shown).arg(total));
        }

        if (total == 0)
            m_lib->view->setEmptyText(QStringLiteral("Your library is empty.\nDrop music files here, or use \"Add files\"."));
        else if (shown == 0)
            m_lib->view->setEmptyText(QStringLiteral("No songs match your filter."));
        else
            m_lib->view->setEmptyText(QString());
    }

    static QVector<int> idsOf(const QAbstractItemModel* m)
    {
        QVector<int> v;
        v.reserve(m->rowCount());
        for (int r = 0; r < m->rowCount(); ++r) v.push_back(m->index(r, 0).data(IdRole).toInt());
        return v;
    }

    // =====================================================================
    //  Playback
    // =====================================================================
    bool isPlaying() const { return m_player->playbackState() == QMediaPlayer::PlayingState; }

    int pickStart(const QVector<int>& v) const
    {
        return m_q.shuffle() ? v[QRandomGenerator::global()->bounded(int(v.size()))] : v.first();
    }

    void playLibrary()
    {
        const QVector<int> v = idsOf(m_proxy);
        if (!v.isEmpty()) playFrom(v, pickStart(v), Src::Library);
    }

    // Starts a song and remembers the list it came from as the queue.
    void playFrom(const QVector<int>& queue, int id, Src src, const QString& key = QString())
    {
        m_src = src;
        m_srcKey = key;
        m_q.play(queue, id);
        playId(id);
    }

    // Keeps the running queue in step with a playlist that is being edited while it plays.
    void syncQueueToPlaylist(const QString& plId)
    {
        if (m_src != Src::Playlist || m_srcKey != plId) return;
        const Playlist* pl = m_store.find(plId);
        if (!pl) return;
        m_q.updateContext(idsForPlaylist(*pl));
        refreshQueuePanel();
        prefetchNext();
    }

    // "Play next" (front) / "Add to queue" (back). These play before the rest of the list continues.
    void queueTrack(int id, bool atFront)
    {
        if (!trackById(id)) return;
        if (m_currentId < 0) { playFrom(QVector<int>{ id }, id, Src::Other); return; }
        if (atFront) m_q.playNext(id); else m_q.addToQueue(id);
        refreshQueuePanel();
        updateInfoPanel(currentStream());
        showToast(atFront ? QStringLiteral("Playing next") : QStringLiteral("Added to queue"));
        prefetchNext();
    }

    void playId(int id)
    {
        const Track* t = trackById(id);
        if (!t) return;
        const bool online = t->online;
        const bool pending = t->pending();
        const QString videoId = t->videoId;
        const QString path = t->path;
        if (!pending) noteRecent(*t);

        m_currentId = id;
        m_lastPos = 0;
        m_posClock.restart();
        m_deck->seek->setValue(0);
        m_deck->turntable->setProgress(0);
        m_lastSec = -1;
        setTimeLabel(0);
        m_yt->cancelResolve();
        m_resolving = false;
        m_status.clear();
        refreshQueuePanel();

        if (pending) {                      // a chart song: find it first, then come back here
            m_player->stop();
            m_player->setSource(QUrl());
            m_resolving = true;
            m_status = QStringLiteral("Finding it on YouTube\u2026");
            refreshNowPlaying();
            withVideoId(id, [this, id] { if (m_currentId == id) playId(id); });
            if (!m_yt->available()) { m_resolving = false; setDeckStatus(QStringLiteral("YouTube streaming isn't set up")); }
            return;
        }

        if (online) {
            // Online: stop whatever is playing, then use the stream we already prefetched, or resolve a fresh one.
            m_player->stop();
            m_player->setSource(QUrl());
            m_retried = false;
            refreshNowPlaying();
            // Upgrade to a high-res square cover for the player and the full screen view.
            m_thumbs->request(id, { Yt::thumbUrl(videoId, "maxresdefault"),
                                    Yt::thumbUrl(videoId, "hq720"),
                                    Yt::thumbUrl(videoId, "mqdefault") }, 400);
            const auto hit = m_prefetched.constFind(videoId);
            if (hit != m_prefetched.constEnd()) {
                const Prefetched pf = hit.value();
                m_prefetched.remove(videoId);
                if (QDateTime::currentSecsSinceEpoch() - pf.when < kStreamTtlSec) {
                    startStream(pf.url, pf.meta);
                    return;
                }
            }
            resolveCurrent();
            return;
        }
        m_player->setSource(QUrl::fromLocalFile(path));
        m_player->play();
        refreshNowPlaying();
    }

    // Starts an already-resolved stream URL for the current (online) song.
    void startStream(const QString& url, const OnlineItem& meta)
    {
        m_status.clear();
        // richer metadata straight from the video page (artist / track / album when YouTube Music has them)
        MetaResult r;
        r.id = m_currentId;
        const Track* cur = trackById(m_currentId);
        const bool named = cur && !cur->query.isEmpty();
        if (!named && meta.title != QLatin1String("Unknown title"))   r.title = meta.title;
        if (!named && meta.artist != QLatin1String("YouTube"))        r.artist = meta.artist;
        r.album = meta.album;
        r.durationMs = meta.durationMs;
        applyMetaEverywhere(r);
        setOnlineStatus(QString());

        if (Track* t = knownTrack(m_currentId)) t->webUrl = meta.stream.webUrl;
        updateInfoPanel(meta.stream);

        // Route through the local relay so URL expiry and server throttling are handled transparently.
        // relay emits ready() -> player.setSource + play(); failures arrive through failed().
        m_relaySession = m_relay->open(url, meta.stream.headers);
    }

    // While one song plays, resolve the stream of the one after it so the gap between songs is short.
    void prefetchNext()
    {
        if (!m_yt->available()) return;
        const int id = m_q.peek();
        if (id < 0 || id == m_currentId) return;
        const Track* t = trackById(id);
        if (!t || !t->online) return;
        if (t->pending()) { withVideoId(id, [this] { prefetchNext(); }); return; }
        const auto it = m_prefetched.constFind(t->videoId);
        if (it != m_prefetched.constEnd() && QDateTime::currentSecsSinceEpoch() - it->when < kStreamTtlSec) return;
        m_yt->prefetch(t->videoId);
    }

    void noteRecent(const Track& t)
    {
        m_store.pushRecent(entryFromTrack(t));
        m_homeDirty = true;
    }

    void resolveCurrent()
    {
        const Track* t = trackById(m_currentId);
        if (!t || !t->online || t->pending()) return;
        if (!m_yt->available()) { refreshToolState(); showBanner(BannerMode::Setup); return; }
        m_resolving = true;
        m_resolveVideo = t->videoId;
        m_yt->resolve(t->videoId);
        setDeckStatus(QStringLiteral("Loading stream\u2026"));
    }

    // Shows a note where the artist name goes, until the next song or a successful load.
    void setDeckStatus(const QString& s)
    {
        m_status = s;
        const Track* t = trackById(m_currentId);
        m_deck->artist->setText(!s.isEmpty() ? s : (t ? t->artist : QString()));
    }

    void togglePlay()
    {
        if (m_currentId < 0) { startFromCurrentTab(); return; }
        if (m_resolving) return;
        if (isPlaying()) m_player->pause();
        else m_player->play();
    }

    // Space with nothing playing: start the list on screen.
    void startFromCurrentTab()
    {
        switch (m_stack->currentIndex()) {
        case TabLibrary:
            playLibrary();
            break;
        case TabPlaylist:
            playPlaylist(m_openPl);
            break;
        default: {
            const QVector<int> v = m_smodel->ids();
            if (m_home->views->currentIndex() == 1 && !v.isEmpty()) playFrom(v, v.first(), Src::Other);
            break;
        }
        }
    }

    void playNext(bool automatic)
    {
        const int id = m_q.next(automatic);
        if (id >= 0) playId(id);
    }

    // The current song can't be played (deleted video, missing file...): move on instead of stopping dead.
    bool skipUnplayable(const QString& why)
    {
        const Track* t = trackById(m_currentId);
        if (!t) return false;
        if (m_skipStreak >= 6) {
            m_skipStreak = 0;
            showToast(QStringLiteral("Stopped: several songs in a row couldn't be played"));
            return false;
        }
        const QString msg = QStringLiteral("Skipped \u201c%1\u201d: %2").arg(t->title, why);
        const int next = m_q.next(false);            // never retry the broken song, even on "repeat one"
        if (next < 0 || next == m_currentId) return false;
        ++m_skipStreak;
        showToast(msg);
        playId(next);
        return true;
    }

    void playPrev()
    {
        if (m_currentId < 0) return;
        if (m_player->position() > 3000) { seekTo(0); return; }
        const int id = m_q.previous();
        if (id == m_currentId) seekTo(0);
        else if (id >= 0) playId(id);
    }

    void onEnded()
    {
        if (m_q.repeat() == PlayQueue::One) {
            m_player->setPosition(0);
            m_player->play();
            m_lastPos = 0;
            m_posClock.restart();
            rpcSync();
            return;
        }
        playNext(true);
    }

    void seekTo(qint64 ms)
    {
        const qint64 dur = currentDuration();
        if (dur > 0) ms = qBound<qint64>(0, ms, dur);
        m_player->setPosition(ms);
        m_lastPos = ms;
        m_posClock.restart();
        m_lastSec = -1;
        setTimeLabel(ms);
        if (dur > 0) showProgress(qreal(ms) / dur);
        m_stage->lyrics->view->setPosition(ms);
        rpcSync();
    }

    void showProgress(qreal f)
    {
        if (m_deck->seek->dragging()) return;
        m_deck->seek->setValue(f);
        m_deck->turntable->setProgress(f);
    }

    qint64 currentDuration() const
    {
        qint64 d = m_player->duration();
        if (d <= 0)
            if (const Track* t = trackById(m_currentId)) d = t->durationMs;
        return d;
    }

    void setShuffle(bool on)
    {
        m_q.setShuffle(on);
        m_deck->shuffle->setActive(on);
        m_lib->shuffle->setActive(on);
        m_pl->header->shuffle->setActive(on);
        refreshQueuePanel();
        updateInfoPanel(currentStream());
        prefetchNext();
    }

    void cycleRepeat()
    {
        m_q.setRepeat(PlayQueue::Repeat((m_q.repeat() + 1) % 3));
        const auto r = m_q.repeat();
        m_deck->repeat->setActive(r != PlayQueue::Off);
        m_deck->repeat->setIco(r == PlayQueue::One ? Ico::RepeatOne : Ico::Repeat);
        m_deck->repeat->setToolTip(r == PlayQueue::Off ? QStringLiteral("Repeat: off")
                                 : r == PlayQueue::One ? QStringLiteral("Repeat: this song")
                                                       : QStringLiteral("Repeat: all"));
        showToast(m_deck->repeat->toolTip());
        refreshQueuePanel();
        updateInfoPanel(currentStream());
        prefetchNext();
    }

    void applyVolume(qreal v)
    {
        m_audio->setVolume(float(v * v));   // squared = more natural loudness curve
        m_deck->mute->setLevel(v);
    }

    // ---------------------------------------------------- player callbacks
    void updateHeroStates()
    {
        const bool pl = isPlaying();
        m_lib->play->setPlaying(pl && m_src == Src::Library);
        m_pl->header->play->setPlaying(pl && m_src == Src::Playlist && m_srcKey == m_openPl);
    }

    void markNowPlaying(bool playing)
    {
        m_lib->view->setNowPlaying(m_currentId, playing);
        m_home->songs->setNowPlaying(m_currentId, playing);
        m_pl->view->setNowPlaying(m_currentId, playing);
        updateHeroStates();
        updateCardStates();
        updatePlaylistSelection();
    }

    void onState(QMediaPlayer::PlaybackState st)
    {
        const bool pl = (st == QMediaPlayer::PlayingState);
        if (pl) { m_skipStreak = 0; prefetchNext(); }
        m_deck->play->setPlaying(pl);
        m_deck->turntable->setPlaying(pl);
        m_deck->seek->setAlive(pl);
        m_stage->setPlaying(pl);
        markNowPlaying(pl);
        m_lastPos = m_player->position();
        m_posClock.restart();
        if (pl) m_ui.start(); else m_ui.stop();
        rpcSync();
    }

    void onPosition(qint64 pos)
    {
        const bool playing = isPlaying();
        const qint64 predicted = m_lastPos + (playing ? m_posClock.elapsed() : 0);
        if (!playing || qAbs(predicted - pos) > 250) {
            m_lastPos = pos;
            m_posClock.restart();
        }
        if (!playing) {
            const qint64 dur = currentDuration();
            if (dur > 0) showProgress(qreal(pos) / dur);
            setTimeLabel(pos);
            m_stage->lyrics->view->setPosition(pos);
        }
    }

    void onDuration(qint64 d)
    {
        if (d <= 0) return;
        m_deck->timeR->setText(fmtTime(d));
        m_model->setDuration(m_currentId, d);
        m_smodel->setDuration(m_currentId, d);
        m_pmodel->setDuration(m_currentId, d);
        if (Track* t = knownTrack(m_currentId)) t->durationMs = d;
        rpcSync();
    }

    // Current song -> Discord. Safe to call as often as you like (identical states are ignored).
    void rpcSync()
    {
        const Track* t = (m_currentId >= 0) ? trackById(m_currentId) : nullptr;
        if (!t) { m_rpcIdle.invalidate(); m_rpc->setTrack(RpcTrack()); return; }

        const auto st = m_player->playbackState();
        const bool playing = (st == QMediaPlayer::PlayingState);
        const bool paused  = (st == QMediaPlayer::PausedState);
        if (playing || paused) {
            m_rpcIdle.invalidate();
        } else {
            // loading the next stream: keep showing the song, but give up if nothing starts for 30 s
            if (!m_rpcIdle.isValid()) m_rpcIdle.start();
            if (m_rpcIdle.elapsed() > 30000) { m_rpc->setTrack(RpcTrack()); return; }
        }

        const qint64 dur = currentDuration();
        qint64 pos = m_lastPos + (playing ? m_posClock.elapsed() : 0);
        pos = qMax<qint64>(0, pos);
        if (dur > 0) pos = qMin(pos, dur);

        RpcTrack r;
        r.valid = true;
        r.playing = playing;
        r.paused = paused;
        r.title = t->title;
        r.artist = t->artist;
        r.album = t->album;
        r.durationMs = dur;
        r.positionMs = pos;
        if (t->online) {
            r.fallbackImage = !t->thumbUrl.isEmpty() ? t->thumbUrl
                                                     : Yt::thumbUrl(t->videoId, "mqdefault");
        }
        m_rpc->setTrack(r);
    }

    // Smooth 60 fps progress: interpolate between the player's coarse updates.
    void tick()
    {
        const qint64 dur = currentDuration();
        if (dur <= 0) return;
        const qint64 pos = qMin<qint64>(dur, m_lastPos + m_posClock.elapsed());
        if (!m_deck->seek->dragging()) {
            showProgress(qreal(pos) / dur);
            setTimeLabel(pos);
        }
        if (m_stage->isVisible()) m_stage->lyrics->view->setPosition(pos);
    }

    void setTimeLabel(qint64 ms)
    {
        const int sec = int(ms / 1000);
        if (sec == m_lastSec) return;
        m_lastSec = sec;
        m_deck->timeL->setText(fmtTime(ms));
    }

    static QString offsetSettingsKey(const QString& lyricsKey)
    {
        return QStringLiteral("lyrics/offsets/")
               + QString::fromLatin1(QCryptographicHash::hash(lyricsKey.toUtf8(), QCryptographicHash::Sha1).toHex());
    }

    void tintPages(const QColor& tint)
    {
        m_deck->setTint(tint);
        m_home->setTint(tint);
        m_lib->setTint(tint);
        m_pl->setTint(tint);
    }

    void refreshNowPlaying()
    {
        const Track* t = trackById(m_currentId);
        const bool playing = isPlaying();
        if (!t) m_currentId = -1;
        markNowPlaying(playing);
        rpcSync();
        m_deck->add->setEnabled(t != nullptr);
        if (!t) {
            m_status.clear();
            m_deck->title->setText(QStringLiteral("Nothing playing"));
            m_deck->artist->setText(QStringLiteral("Pick a song to start"));
            m_deck->turntable->setRecord(QString(), QPixmap());
            m_deck->turntable->setProgress(0);
            m_deck->timeR->setText(QStringLiteral("0:00"));
            m_deck->timeL->setText(QStringLiteral("0:00"));
            m_deck->seek->setValue(0);
            tintPages(Theme::defaultTint());
            m_stage->closeStage();
            setWindowTitle(QStringLiteral("Waxwing"));
            m_info->setInfo(SongInfo());
            m_lyricsKey.clear();
            m_stage->lyrics->showMessage(QString());
            return;
        }
        const QColor tint = t->tint.isValid() ? t->tint : Theme::defaultTint();
        const QPixmap art = !t->cover.isNull() ? t->cover : t->thumb;
        m_deck->title->setText(t->title);
        m_deck->artist->setText(m_status.isEmpty() ? t->artist : m_status);
        m_deck->turntable->setRecord(QString::number(t->id), art);
        tintPages(tint);
        m_stage->setTrack(t->title, t->artist, art, tint,
                          m_src == Src::Other ? QString() : QStringLiteral("Playing from ") + contextName());
        if (t->durationMs > 0) m_deck->timeR->setText(fmtTime(t->durationMs));
        setWindowTitle(QStringLiteral("%1 - %2 - Waxwing").arg(t->title, t->artist));

        // keeps the stream details that were already looked up for this song
        updateInfoPanel(currentStream());

        // Lyrics: only look them up again when the song or its title / artist changed
        if (!t->pending()) {
            const QString key = (t->online ? t->videoId : t->path) + QLatin1Char('|') + t->artist + QLatin1Char('|') + t->title;
            if (key != m_lyricsKey) {
                m_lyricsKey = key;
                m_stage->lyrics->showMessage(QStringLiteral("Loading lyrics\u2026"));
                m_lyricsService->fetch(key, t->artist, t->title, t->album, t->durationMs);
            }
        }
    }

    StreamInfo currentStream() const { return m_curStreamId == m_currentId ? m_curStream : StreamInfo(); }

    void updateInfoPanel(const StreamInfo& stream)
    {
        const Track* t = trackById(m_currentId);
        if (!t) { m_info->setInfo(SongInfo()); return; }
        if (stream.known()) { m_curStream = stream; m_curStreamId = m_currentId; }

        SongInfo info;
        info.valid = true;
        info.online = t->online;
        info.title = t->title;
        info.artist = t->artist;
        info.album = t->album;
        info.videoId = t->videoId;
        info.path = t->path;
        info.durationMs = t->durationMs;
        info.cover = t->cover.isNull() ? t->thumb : t->cover;
        info.tint = t->tint;
        info.stream = stream;

        const int nextId = m_q.peek();
        if (const Track* nt = (nextId >= 0 && nextId != m_currentId) ? trackById(nextId) : nullptr) {
            info.hasNext = true;
            info.nextTitle = nt->title;
            info.nextArtist = nt->artist;
            info.nextCover = nt->cover.isNull() ? nt->thumb : nt->cover;
        }
        m_info->setInfo(info);
    }

    // =====================================================================
    //  Members
    // =====================================================================
    // widgets
    Deck*            m_deck = nullptr;
    QWidget*         m_right = nullptr;
    TopBar*          m_top = nullptr;
    QStackedWidget*  m_stack = nullptr;
    HomePage*        m_home = nullptr;
    LibraryPage*     m_lib = nullptr;
    PlaylistPage*    m_pl = nullptr;
    SettingsPage*    m_settings = nullptr;
    DrawerArea*      m_drawers = nullptr;
    QueuePanel*      m_queuePanel = nullptr;
    InfoPanel*       m_info = nullptr;
    SleeveStrip*     m_strip = nullptr;
    Stage*           m_stage = nullptr;
    Toast*           m_toast = nullptr;
    Waxwing::DropVeil* m_veil = nullptr;

    // services
    GoogleAccount*   m_google = nullptr;
    MetaLoader*      m_loader = nullptr;
    QMediaPlayer*    m_player = nullptr;
    QAudioOutput*    m_audio = nullptr;
    YtDlp*           m_yt = nullptr;
    ThumbLoader*     m_thumbs = nullptr;
    StreamRelay*     m_relay = nullptr;
    LyricsService*   m_lyricsService = nullptr;
    ImageCache*      m_imgCache = nullptr;
    ChartService*    m_charts = nullptr;
    DiscordRpc*      m_rpc = nullptr;

    // models: offline library, search results, the open playlist
    TrackModel*      m_model = nullptr;
    TrackModel*      m_smodel = nullptr;
    TrackModel*      m_pmodel = nullptr;
    QSortFilterProxyModel* m_proxy = nullptr;
    HeadProxy*       m_sproxy = nullptr;

    // playlists
    PlaylistStore    m_store;
    QString          m_openPl;
    QVector<int>     m_plEntryIdx;          // model row -> index into the stored playlist's entries

    // Home and search
    int              m_chip = 0;
    bool             m_homeDirty = true;
    QStringList      m_plResIds;
    QVector<int>     m_moreIds;
    QTimer           m_searchDebounce, m_resultsTimer, m_coverTimer;
    QString          m_lastQuery;
    quint64          m_searchTok = 0;
    bool             m_searchFirst = false;
    QHash<quint64, int> m_fetchMap;                 // fetch token -> discover index (-1 = "more like")
    QVector<QVector<OnlineItem>> m_discItems;
    QVector<OnlineItem> m_moreItems;
    QString          m_moreArtist;
    int              m_fetchFails = 0, m_fetchTotal = 0;
    bool             m_cacheDirty = false;
    BannerMode       m_bannerMode = BannerMode::None;
    QMetaObject::Connection m_ytOpen;
    QVector<Track>   m_chartSongs;
    struct Match { int id = -1; QList<std::function<void()>> then; };
    QHash<quint64, Match> m_matches;                // chart songs being found on YouTube

    // track registry: every online track / playlist-only file gets one stable id
    std::unordered_map<int, Track> m_known;
    QHash<QString, int> m_vidIds;
    QHash<QString, int> m_extraIds;
    QSet<int>        m_thumbAsked;
    int              m_nextOnlineId = OnlineIdBase;
    int              m_nextExtraId = ExtraIdBase;

    // playback state
    QTimer           m_ui;
    QElapsedTimer    m_posClock;
    qint64           m_lastPos = 0;
    int              m_lastSec = -1;
    int              m_currentId = -1;
    PlayQueue        m_q;                    // order, "add to queue", shuffle and repeat
    int              m_backTab = TabHome;
    qreal            m_preMute = 0.7;
    int              m_skipStreak = 0;       // unplayable songs skipped in a row
    Src              m_src = Src::None;
    QString          m_srcKey;
    QString          m_status;               // shown instead of the artist while loading / after an error
    bool             m_resolving = false;
    bool             m_retried = false;
    QString          m_resolveVideo;
    quint64          m_relaySession = 0;
    StreamInfo       m_curStream;
    int              m_curStreamId = -1;
    QString          m_lyricsKey;

    // streams resolved ahead of time (YouTube stream URLs stay valid for hours)
    struct Prefetched { QString url; OnlineItem meta; qint64 when = 0; };
    static constexpr qint64 kStreamTtlSec = 20 * 60;
    QHash<QString, Prefetched> m_prefetched;

    // Discord re-sync
    QTimer           m_rpcTimer;
    QElapsedTimer    m_rpcIdle;
};
