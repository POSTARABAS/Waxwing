#pragma once
#include <QtWidgets>
#include <QtNetwork>
#include <functional>
#include <memory>
#include "../core/discord.h"
#include "../core/google.h"
#include "../core/lyrics.h"
#include "../core/online.h"
#include "controls.h"
#include "themeeditor.h"

// A combo box with a drawn chevron (style sheets can't draw one without an image file).
class DropDown : public QComboBox
{
protected:
    void paintEvent(QPaintEvent* e) override
    {
        QComboBox::paintEvent(e);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        drawIcon(p, QRectF(width() - 28, (height() - 16) / 2.0, 16, 16), Ico::Down, Theme::subtext());
    }
};

// ============================================================================
//  Settings, grouped by what they affect.
// ============================================================================
class Card : public QWidget
{
public:
    QVBoxLayout* body;
    Card(const QString& title, const QString& blurb, QWidget* parent = nullptr) : QWidget(parent)
    {
        body = new QVBoxLayout(this);
        body->setContentsMargins(20, 18, 20, 18);
        body->setSpacing(9);
        body->addWidget(roleLabel(title, "h2"));
        if (!blurb.isEmpty()) body->addWidget(roleLabel(blurb, "sub", true));
        body->addSpacing(2);
    }
    void heading(const QString& t)
    {
        body->addSpacing(8);
        body->addWidget(roleLabel(t, "h3"));
    }
    // a button row aligned to the left
    void row(std::initializer_list<QWidget*> ws)
    {
        auto* h = new QHBoxLayout;
        h->setSpacing(8);
        for (QWidget* w : ws) h->addWidget(w);
        h->addStretch(1);
        body->addLayout(h);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(Theme::fgA(12));
        p.drawRoundedRect(QRectF(rect()), 18, 18);
    }
};

class GeneralSettings : public QWidget
{
public:
    GeneralSettings(GoogleAccount* auth, DiscordRpc* rpc, QWidget* parent = nullptr)
        : QWidget(parent), m_auth(auth), m_rpc(rpc)
    {
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(0, 0, 0, 0);
        m_scroll = new SmoothScrollArea;
        auto* page = new QWidget;
        auto* v = new QVBoxLayout(page);
        v->setContentsMargins(4, 2, 14, 8);
        v->setSpacing(14);
        m_scroll->setBody(page);
        root->addWidget(m_scroll);

        buildStreaming(v);
        buildGoogle(v);
        buildLyrics(v);
        buildDiscord(v);
        v->addStretch(1);

        load();
        refresh();
        refreshGoogle();
    }

    void focusGoogle()
    {
        QTimer::singleShot(0, this, [this] {
            m_scroll->ensureWidgetVisible(m_gId, 0, 80);
            m_gId->setFocus();
        });
    }

private:
    static QLineEdit* field(const QString& placeholder, bool secret = false)
    {
        auto* e = new QLineEdit;
        e->setPlaceholderText(placeholder);
        if (secret) e->setEchoMode(QLineEdit::Password);
        return e;
    }
    static QLabel* help(const QString& html)
    {
        QLabel* l = roleLabel(html, "small", true);
        l->setTextFormat(Qt::RichText);
        l->setOpenExternalLinks(true);
        return l;
    }

    void buildStreaming(QVBoxLayout* v)
    {
        auto* c = new Card(QStringLiteral("YouTube streaming"), QStringLiteral(
            "Online playback uses yt-dlp to find and stream audio. YouTube changes often, so keep it updated "
            "if songs stop playing."));
        v->addWidget(c);

        c->heading(QStringLiteral("Engine"));
        m_backend = new DropDown;
        m_backend->addItem(QStringLiteral("yt-dlp"), QStringLiteral("ytdlp"));
        m_backend->addItem(QStringLiteral("NewPipe"), QStringLiteral("newpipe"));
        m_backend->setFixedWidth(220);
        c->row({ m_backend });
        m_backendNote = roleLabel(QString(), "small", true);
        c->body->addWidget(m_backendNote);

        c->heading(QStringLiteral("yt-dlp"));
        m_ytStatus = roleLabel(QString(), "sub", true);
        m_ytStatus->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_ytStatus->setTextFormat(Qt::RichText);
        c->body->addWidget(m_ytStatus);
        m_install = new Button(QStringLiteral("Download yt-dlp"), Button::Primary, Ico::Import);
        auto* browse = new Button(QStringLiteral("Choose file\u2026"), Button::Soft, Ico::File);
        c->row({ m_install, browse });
        m_progress = new QProgressBar;
        m_progress->setTextVisible(false);
        m_progress->setFixedHeight(6);
        m_progress->hide();
        c->body->addWidget(m_progress);
        m_note = roleLabel(QString(), "small", true);
        m_note->hide();
        c->body->addWidget(m_note);

        c->heading(QStringLiteral("JavaScript runtime"));
        m_jsStatus = help(QString());
        c->body->addWidget(m_jsStatus);
        auto* recheck = new Button(QStringLiteral("Check again"), Button::Soft, Ico::Refresh);
        c->row({ recheck });

        c->heading(QStringLiteral("Browser cookies"));
        m_cookies = new DropDown;
        m_cookies->addItem(QStringLiteral("None"), QString());
        for (const char* b : { "chrome", "firefox", "edge", "brave", "opera", "vivaldi", "safari" }) {
            QString label = QString::fromLatin1(b);
            label[0] = label[0].toUpper();
            m_cookies->addItem(label, QString::fromLatin1(b));
        }
        m_cookies->setFixedWidth(220);
        c->row({ m_cookies });
        c->body->addWidget(roleLabel(QStringLiteral(
            "Only needed if YouTube says \u201cSign in to confirm you\u2019re not a bot\u201d or a song is age-restricted."),
            "small", true));

        c->heading(QStringLiteral("Downloads"));
        m_preDl = new Toggle(QStringLiteral("Download each song before playing (slower start, most reliable)"));
        c->body->addWidget(m_preDl);
        auto* clear = new Button(QStringLiteral("Clear audio cache"), Button::Soft, Ico::Close);
        m_cacheNote = roleLabel(QString(), "small");
        c->row({ clear, m_cacheNote });

        connect(m_backend, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
            QSettings().setValue(QStringLiteral("yt/backend"), m_backend->currentData().toString());
            describeBackend();
        });
        connect(m_install, &QPushButton::clicked, this, [this] { installOrUpdate(); });
        connect(browse, &QPushButton::clicked, this, [this] { chooseFile(); });
        connect(recheck, &QPushButton::clicked, this, [this] { refresh(); });
        connect(clear, &QPushButton::clicked, this, [this] {
            Yt::clearAudioCache();
            m_cacheNote->setText(QStringLiteral("Audio cache cleared."));
        });
        connect(m_cookies, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
            QSettings().setValue(QStringLiteral("yt/cookies"), m_cookies->currentData().toString());
        });
        connect(m_preDl, &QAbstractButton::toggled, this, [](bool on) {
            QSettings().setValue(QStringLiteral("yt/predownload"), on);
        });
    }

    void buildGoogle(QVBoxLayout* v)
    {
        auto* c = new Card(QStringLiteral("Google account"), QStringLiteral(
            "Logging in lets Waxwing list your YouTube playlists (private ones and liked videos too) so you can import "
            "them in one click."));
        v->addWidget(c);
        m_gStatus = roleLabel(QString(), "h3", true);
        c->body->addWidget(m_gStatus);
        m_gId = field(QStringLiteral("OAuth client ID  (\u2026apps.googleusercontent.com)"));
        m_gSecret = field(QStringLiteral("OAuth client secret"), true);
        c->body->addWidget(m_gId);
        c->body->addWidget(m_gSecret);
        m_gBtn = new Button(QStringLiteral("Log in with Google"), Button::Primary);
        auto* how = new Button(QStringLiteral("How do I get these?"), Button::Ghost, Ico::Info);
        c->row({ m_gBtn, how });
        const QString link = QStringLiteral("<a href='https://console.cloud.google.com/");
        auto* steps = help(QStringLiteral(
            "Google needs an \u201cOAuth client\u201d that belongs to you. It takes about two minutes:<br>"
            "1. ") + link + QStringLiteral("projectcreate'>Create a Google Cloud project</a> (any name).<br>2. ")
            + link + QStringLiteral("apis/library/youtube.googleapis.com'>Enable the YouTube Data API v3</a>.<br>3. ")
            + link + QStringLiteral("apis/credentials/consent'>OAuth consent screen</a>: choose External, fill in the "
            "name and your email, and add your own Google account under <i>Test users</i>.<br>4. ")
            + link + QStringLiteral("apis/credentials'>Credentials</a>, then Create credentials, then OAuth client ID, "
            "type <b>Desktop app</b>. Paste the client ID and secret above.<br>"
            "Google will warn that the app is unverified. That is expected for your own client (Advanced, then continue). "
            "While the consent screen is in <i>Testing</i> mode Google signs you out every 7 days."));
        steps->hide();
        c->body->addWidget(steps);
        connect(how, &QPushButton::clicked, this, [steps] { steps->setVisible(!steps->isVisible()); });

        connect(m_gId, &QLineEdit::editingFinished, this, [this] { saveGoogleFields(); });
        connect(m_gSecret, &QLineEdit::editingFinished, this, [this] { saveGoogleFields(); });
        connect(m_gBtn, &QPushButton::clicked, this, [this] {
            if (m_auth->signedIn()) { m_auth->signOut(); return; }
            if (m_auth->signingIn()) { m_auth->cancelSignIn(); return; }
            saveGoogleFields();
            m_auth->signIn();
        });
        connect(m_auth, &GoogleAccount::stateChanged, this, [this] { refreshGoogle(); });
        connect(m_auth, &GoogleAccount::signInFailed, this, [this](const QString& msg) {
            setRole(m_gStatus, "error");
            m_gStatus->setText(msg);
        });
    }

    void buildLyrics(QVBoxLayout* v)
    {
        auto* c = new Card(QStringLiteral("Lyrics"), QStringLiteral("Lyrics text comes from Genius, timing from LRCLIB."));
        v->addWidget(c);
        m_genius = field(QStringLiteral("Genius API token (optional)"), true);
        c->body->addWidget(m_genius);
        c->body->addWidget(help(QStringLiteral(
            "Genius needs no login for this, but if its search ever stops answering, create a free client at "
            "<a href='https://genius.com/api-clients'>genius.com/api-clients</a> and paste its "
            "<i>Client Access Token</i> here.")));
        auto* clear = new Button(QStringLiteral("Clear lyrics cache"), Button::Soft, Ico::Close);
        auto* note = roleLabel(QString(), "small");
        c->row({ clear, note });
        connect(m_genius, &QLineEdit::editingFinished, this, [this] {
            QSettings().setValue(QStringLiteral("lyrics/geniusToken"), m_genius->text().trimmed());
        });
        connect(clear, &QPushButton::clicked, this, [note] {
            LyricsService::clearCache();
            note->setText(QStringLiteral("Lyrics cache cleared."));
        });
    }

    void buildDiscord(QVBoxLayout* v)
    {
        auto* c = new Card(QStringLiteral("Discord"), QStringLiteral(
            "Show friends the title, artist, progress and cover of what you're playing."));
        v->addWidget(c);
        m_dEnable = new Toggle(QStringLiteral("Show what I'm listening to on Discord"));
        c->body->addWidget(m_dEnable);
        m_dId = field(QStringLiteral("Discord Application ID"));
        c->body->addWidget(m_dId);
        m_dStatus = roleLabel(QString(), "small", true);
        c->body->addWidget(m_dStatus);
        c->body->addWidget(help(QStringLiteral(
            "Create a free application at <a href='https://discord.com/developers/applications'>"
            "discord.com/developers/applications</a>, name it <b>Waxwing</b> (Discord shows \"Listening to Waxwing\"), "
            "and paste its <i>Application ID</i> here. Discord must be running on this PC, with "
            "<i>Settings, Activity Privacy, Share my activity</i> turned on. "
            "Covers are looked up online by artist and title, so they also show for local files.")));
        if (m_rpc) {
            m_dStatus->setText(m_rpc->status());
            connect(m_rpc, &DiscordRpc::statusChanged, this, [this](const QString& text, bool) { m_dStatus->setText(text); });
        }
        connect(m_dEnable, &QAbstractButton::toggled, this, [this](bool) { if (!m_loading) saveDiscord(); });
        connect(m_dId, &QLineEdit::editingFinished, this, [this] { saveDiscord(); });
    }

    void load()
    {
        m_loading = true;
        QSettings s;
        {
            QSignalBlocker a(m_backend), b(m_cookies);
            m_backend->setCurrentIndex(YtDlp::useNewPipe() ? 1 : 0);
            const int ci = m_cookies->findData(s.value(QStringLiteral("yt/cookies")).toString());
            m_cookies->setCurrentIndex(ci < 0 ? 0 : ci);
        }
        describeBackend();
        m_preDl->setChecked(s.value(QStringLiteral("yt/predownload"), false).toBool());
        m_gId->setText(s.value(QStringLiteral("google/clientId")).toString());
        m_gSecret->setText(s.value(QStringLiteral("google/clientSecret")).toString());
        m_genius->setText(s.value(QStringLiteral("lyrics/geniusToken")).toString());
        m_dEnable->setChecked(s.value(QStringLiteral("discord/enabled"), true).toBool());
        m_dId->setText(s.value(QStringLiteral("discord/clientId"), DiscordRpc::defaultClientId()).toString());
        m_loading = false;
    }

    void describeBackend()
    {
        QString t;
        if (YtDlp::useNewPipe()) {
            if (YtDlp::newPipeJar().isEmpty())   t = QStringLiteral("newpipe-bridge.jar is missing from Waxwing's folder.");
            else if (YtDlp::javaExe().isEmpty()) t = QStringLiteral("Install Java 11 or newer, then restart Waxwing.");
            else t = QStringLiteral("Java found. Browser cookies aren't used with NewPipe.");
        }
        m_backendNote->setText(t);
        m_backendNote->setVisible(!t.isEmpty());
    }
    void saveDiscord()
    {
        QSettings s;
        s.setValue(QStringLiteral("discord/enabled"), m_dEnable->isChecked());
        s.setValue(QStringLiteral("discord/clientId"), m_dId->text().trimmed());
        if (m_rpc) m_rpc->reloadSettings();
    }
    void saveGoogleFields()
    {
        m_auth->setCredentials(m_gId->text().trimmed(), m_gSecret->text().trimmed());
        QSettings s;
        s.setValue(QStringLiteral("google/clientId"), m_gId->text().trimmed());
        s.setValue(QStringLiteral("google/clientSecret"), m_gSecret->text().trimmed());
    }
    void refreshGoogle()
    {
        setRole(m_gStatus, "h3");
        if (m_auth->signedIn()) {
            const QString who = m_auth->accountName().isEmpty() ? QStringLiteral("your Google account") : m_auth->accountName();
            m_gStatus->setText(QStringLiteral("Logged in as %1").arg(who));
            m_gBtn->setText(QStringLiteral("Log out"));
            m_gBtn->setButtonStyle(Button::Soft);
        } else if (m_auth->signingIn()) {
            m_gStatus->setText(QStringLiteral("Finish signing in in your browser\u2026"));
            m_gBtn->setText(QStringLiteral("Cancel"));
            m_gBtn->setButtonStyle(Button::Soft);
        } else {
            m_gStatus->setText(QStringLiteral("Not logged in"));
            m_gBtn->setText(QStringLiteral("Log in with Google"));
            m_gBtn->setButtonStyle(Button::Primary);
        }
        m_gBtn->updateGeometry();
    }

    void refresh()
    {
        const QString exe = Yt::findYtDlp();
        if (exe.isEmpty()) {
            m_ytStatus->setText(QStringLiteral("Not installed. One click installs it for this app."));
            m_install->setText(QStringLiteral("Download yt-dlp"));
        } else {
            m_ytStatus->setText(QStringLiteral("Found: %1").arg(exe.toHtmlEscaped()));
            m_install->setText(QStringLiteral("Update yt-dlp"));
            auto* job = new YtJob(this);
            connect(job, &YtJob::line, this, [this, exe](const QByteArray& l) {
                m_ytStatus->setText(QStringLiteral("Found: %1<br>Version: %2")
                                        .arg(exe.toHtmlEscaped(), QString::fromUtf8(l).toHtmlEscaped()));
            });
            job->start(QStringList() << QStringLiteral("--version"), exe);
        }
        m_install->updateGeometry();

        const QPair<QString, QString> js = Yt::jsRuntime();
        if (js.first.isEmpty()) {
            m_jsStatus->setText(QStringLiteral(
                "None found, and YouTube playback needs one. Install <a href='https://deno.com'>Deno</a> "
                "(Windows: <i>winget install DenoLand.Deno</i>, macOS: <i>brew install deno</i>, "
                "Linux: <i>curl -fsSL https://deno.land/install.sh | sh</i>), then press \u201cCheck again\u201d. "
                "Node.js or Bun also work."));
        } else {
            m_jsStatus->setText(QStringLiteral("Using %1 (%2)").arg(js.first, js.second.toHtmlEscaped()));
        }
    }
    void note(const QString& t) { m_note->setText(t); m_note->setVisible(!t.isEmpty()); }
    void setBusy(bool b)
    {
        m_install->setEnabled(!b);
        m_progress->setVisible(b);
        if (b) m_progress->setRange(0, 0);
    }
    void chooseFile()
    {
        const QString f = QFileDialog::getOpenFileName(this, QStringLiteral("Locate yt-dlp"));
        if (f.isEmpty()) return;
        QSettings().setValue(QStringLiteral("yt/path"), f);
        QSettings().setValue(QStringLiteral("ytdlpPath"), f);      // the path playback reads
        refresh();
    }
    void installOrUpdate()
    {
        const QString cur = Yt::findYtDlp();
        if (cur.isEmpty()) { download(); return; }
        setBusy(true);
        note(QStringLiteral("Updating\u2026"));
        auto* job = new YtJob(this);
        auto last = std::make_shared<QString>();
        connect(job, &YtJob::line, this, [last](const QByteArray& l) { *last = QString::fromUtf8(l); });
        connect(job, &YtJob::done, this, [this, last](bool ok, const QString& err) {
            setBusy(false);
            note(ok ? (last->isEmpty() ? QStringLiteral("Done.") : *last) : err);
            refresh();
        });
        job->start(QStringList() << QStringLiteral("-U"), cur);
    }
    void download()
    {
        QString asset;
#if defined(Q_OS_WIN)
        asset = QStringLiteral("yt-dlp.exe");
#elif defined(Q_OS_MACOS)
        asset = QStringLiteral("yt-dlp_macos");
#else
        asset = QSysInfo::currentCpuArchitecture().contains(QLatin1String("arm"))
                    ? QStringLiteral("yt-dlp_linux_aarch64") : QStringLiteral("yt-dlp_linux");
#endif
        QNetworkRequest req{ QUrl(QStringLiteral("https://github.com/yt-dlp/yt-dlp/releases/latest/download/") + asset) };
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        setBusy(true);
        m_progress->setRange(0, 100);
        m_progress->setValue(0);
        note(QStringLiteral("Downloading yt-dlp\u2026"));
        QNetworkReply* rep = m_nam.get(req);
        connect(rep, &QNetworkReply::downloadProgress, this, [this](qint64 got, qint64 total) {
            if (total > 0) m_progress->setValue(int(got * 100 / total));
        });
        connect(rep, &QNetworkReply::finished, this, [this, rep] {
            rep->deleteLater();
            setBusy(false);
            if (rep->error() != QNetworkReply::NoError) {
                note(QStringLiteral("Download failed: %1").arg(rep->errorString()));
                return;
            }
            const QByteArray data = rep->readAll();
            if (data.size() < 1024 * 1024) {
                note(QStringLiteral("The download looked incomplete. Please try again."));
                return;
            }
            const QString path = Yt::managedPath();
            QDir().mkpath(QFileInfo(path).absolutePath());
            QSaveFile f(path);
            if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size() || !f.commit()) {
                note(QStringLiteral("Couldn\u2019t save yt-dlp to %1").arg(path));
                return;
            }
            QFile::setPermissions(path, QFile::permissions(path) | QFileDevice::ReadOwner | QFileDevice::WriteOwner
                                            | QFileDevice::ExeOwner | QFileDevice::ExeGroup | QFileDevice::ExeOther);
            note(QStringLiteral("Installed."));
            refresh();
        });
    }

    GoogleAccount*    m_auth = nullptr;
    DiscordRpc*       m_rpc = nullptr;
    SmoothScrollArea* m_scroll = nullptr;
    QComboBox        *m_backend = nullptr, *m_cookies = nullptr;
    QLabel           *m_backendNote = nullptr, *m_ytStatus = nullptr, *m_note = nullptr, *m_jsStatus = nullptr;
    QLabel           *m_gStatus = nullptr, *m_dStatus = nullptr, *m_cacheNote = nullptr;
    QLineEdit        *m_gId = nullptr, *m_gSecret = nullptr, *m_genius = nullptr, *m_dId = nullptr;
    Button           *m_install = nullptr, *m_gBtn = nullptr;
    Toggle           *m_preDl = nullptr, *m_dEnable = nullptr;
    QProgressBar*     m_progress = nullptr;
    QNetworkAccessManager m_nam;
    bool m_loading = false;
};

// ============================================================================
//  SettingsPage: General and Themes tabs inside the main window.
// ============================================================================
class SettingsPage : public TintWidget
{
public:
    std::function<void()> onBack;

    SettingsPage(GoogleAccount* auth, DiscordRpc* rpc, QWidget* parent = nullptr)
        : TintWidget(0.0, 18, parent), m_auth(auth), m_rpc(rpc)
    {
        auto* v = new QVBoxLayout(this);
        v->setContentsMargins(20, 16, 12, 14);
        v->setSpacing(12);
        auto* head = new QHBoxLayout;
        head->setSpacing(10);
        auto* back = new IconButton(Ico::Back, 38, QStringLiteral("Back (Esc)"));
        back->setFilled(true);
        head->addWidget(back);
        head->addWidget(roleLabel(QStringLiteral("Settings"), "h1"));
        head->addStretch(1);
        m_tabs = new Segmented({ QStringLiteral("General"), QStringLiteral("Themes") }, { Ico::Gear, Ico::Palette });
        head->addWidget(m_tabs);
        head->addSpacing(8);
        v->addLayout(head);
        m_stack = new QStackedWidget;
        v->addWidget(m_stack, 1);
        connect(back, &QAbstractButton::clicked, this, [this] { if (onBack) onBack(); });
        m_tabs->onPick = [this](int i) { open(i); };
    }

    void open(int tab)
    {
        const bool same = tab == m_tab && m_stack->currentWidget();
        if (same) return;
        const int dir = m_tab < 0 ? 0 : (tab > m_tab ? 1 : -1);
        PageFade::run(m_stack, [this, tab] {
            if (tab == 0) {
                keepThemes();                     // leaving the themes tab keeps what is on screen
                if (!m_general) { m_general = new GeneralSettings(m_auth, m_rpc); m_stack->addWidget(m_general); }
                m_stack->setCurrentWidget(m_general);
            } else {
                if (!m_themes) {
                    m_themes = new ThemeEditor;
                    m_themes->onDone = [this] { dropThemes(); if (onBack) onBack(); };
                    m_stack->addWidget(m_themes);
                }
                m_stack->setCurrentWidget(m_themes);
            }
        }, dir);
        m_tab = tab;
        m_tabs->setCurrent(tab);
    }
    // Called when the page is left for any other one.
    void leave()
    {
        keepThemes();
        if (m_general) { m_stack->removeWidget(m_general); m_general->deleteLater(); m_general = nullptr; }
        m_tab = -1;
    }

private:
    void keepThemes()
    {
        if (!m_themes) return;
        ThemeEditor* t = m_themes;
        t->onDone = nullptr;
        t->accept();
        dropThemes();
    }
    void dropThemes()
    {
        if (!m_themes) return;
        m_stack->removeWidget(m_themes);
        m_themes->hide();
        m_themes->deleteLater();
        m_themes = nullptr;
        m_tab = -1;
    }

    GoogleAccount*   m_auth;
    DiscordRpc*      m_rpc;
    Segmented*       m_tabs = nullptr;
    QStackedWidget*  m_stack = nullptr;
    GeneralSettings* m_general = nullptr;
    ThemeEditor*     m_themes = nullptr;
    int              m_tab = -1;
};
