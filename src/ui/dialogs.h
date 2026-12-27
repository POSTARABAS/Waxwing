#pragma once
#include <QtWidgets>
#include <functional>
#include "../core/google.h"
#include "../core/online.h"
#include "controls.h"

// ============================================================================
//  Dialogs: rounded cards that fade in. Naming and deleting playlists, and
//  importing them from YouTube / YouTube Music.
// ============================================================================
class CardDialog : public QDialog
{
public:
    explicit CardDialog(QWidget* parent) : QDialog(parent, Qt::Dialog | Qt::FramelessWindowHint)
    {
        setAttribute(Qt::WA_TranslucentBackground);
        setFocusPolicy(Qt::StrongFocus);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(Theme::fgA(40), 1));
        p.setBrush(Theme::greyAt(0.035));
        p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 22, 22);
    }
    void showEvent(QShowEvent* e) override
    {
        QDialog::showEvent(e);
        // Don't open with a button already ringed; text fields keep the focus they asked for.
        if (!qobject_cast<QLineEdit*>(focusWidget())) setFocus();
        if (parentWidget()) {
            const QRect pr = parentWidget()->window()->geometry();
            const QPoint to = pr.center() - rect().center();
            auto* m = new QPropertyAnimation(this, "pos", this);
            m->setDuration(360);
            m->setStartValue(to + QPoint(0, 22));
            m->setEndValue(to);
            m->setEasingCurve(bounce(1.4));
            m->start(QAbstractAnimation::DeleteWhenStopped);
        }
        auto* a = new QPropertyAnimation(this, "windowOpacity", this);
        a->setDuration(200);
        a->setStartValue(0.0);
        a->setEndValue(1.0);
        a->start(QAbstractAnimation::DeleteWhenStopped);
    }
    // frameless, so let it be dragged by any empty spot
    void mousePressEvent(QMouseEvent* e) override
    {
        if (e->button() == Qt::LeftButton) m_grab = e->globalPosition().toPoint() - pos();
    }
    void mouseMoveEvent(QMouseEvent* e) override
    {
        if (e->buttons() & Qt::LeftButton) move(e->globalPosition().toPoint() - m_grab);
    }

private:
    QPoint m_grab;
};

class NameDialog : public CardDialog
{
public:
    static bool ask(QWidget* parent, const QString& heading, const QString& initial, const QString& okText, QString& out)
    {
        NameDialog d(parent, heading, initial, okText);
        if (d.exec() != QDialog::Accepted) return false;
        out = d.m_edit->text().trimmed();
        return !out.isEmpty();
    }

protected:
    void showEvent(QShowEvent* e) override
    {
        CardDialog::showEvent(e);
        m_edit->setFocus();
        m_edit->selectAll();
    }

private:
    NameDialog(QWidget* parent, const QString& heading, const QString& initial, const QString& okText) : CardDialog(parent)
    {
        setFixedWidth(420);
        auto* v = new QVBoxLayout(this);
        v->setContentsMargins(26, 24, 26, 20);
        v->setSpacing(16);
        v->addWidget(roleLabel(heading, "h2"));
        m_edit = new QLineEdit(initial);
        m_edit->setMaxLength(80);
        m_edit->setFixedHeight(44);
        m_edit->setPlaceholderText(QStringLiteral("Playlist name"));
        v->addWidget(m_edit);
        auto* row = new QHBoxLayout;
        auto* cancel = new Button(QStringLiteral("Cancel"), Button::Ghost);
        auto* ok = new Button(okText, Button::Primary);
        row->addStretch(1);
        row->addWidget(cancel);
        row->addWidget(ok);
        v->addLayout(row);
        ok->setEnabled(!initial.trimmed().isEmpty());
        connect(m_edit, &QLineEdit::textChanged, this, [ok](const QString& t) { ok->setEnabled(!t.trimmed().isEmpty()); });
        connect(m_edit, &QLineEdit::returnPressed, this, [this, ok] { if (ok->isEnabled()) accept(); });
        connect(ok, &QPushButton::clicked, this, [this] { accept(); });
        connect(cancel, &QPushButton::clicked, this, [this] { reject(); });
    }
    QLineEdit* m_edit = nullptr;
};

class ConfirmDialog : public CardDialog
{
public:
    static bool ask(QWidget* parent, const QString& heading, const QString& body, const QString& okText)
    {
        ConfirmDialog d(parent, heading, body, okText);
        return d.exec() == QDialog::Accepted;
    }

private:
    ConfirmDialog(QWidget* parent, const QString& heading, const QString& body, const QString& okText) : CardDialog(parent)
    {
        setFixedWidth(420);
        auto* v = new QVBoxLayout(this);
        v->setContentsMargins(26, 24, 26, 20);
        v->setSpacing(12);
        v->addWidget(roleLabel(heading, "h2", true));
        v->addWidget(roleLabel(body, "sub", true));
        v->addSpacing(8);
        auto* row = new QHBoxLayout;
        auto* cancel = new Button(QStringLiteral("Cancel"), Button::Ghost);
        auto* ok = new Button(okText, Button::Danger);
        row->addStretch(1);
        row->addWidget(cancel);
        row->addWidget(ok);
        v->addLayout(row);
        connect(ok, &QPushButton::clicked, this, [this] { accept(); });
        connect(cancel, &QPushButton::clicked, this, [this] { reject(); });
    }
};

// ---------------------------------------------------------------- the one-time Google client setup
class GoogleSetupDialog : public CardDialog
{
public:
    GoogleSetupDialog(GoogleAccount* g, QWidget* parent) : CardDialog(parent), m_g(g)
    {
        setFixedWidth(600);
        auto* v = new QVBoxLayout(this);
        v->setContentsMargins(26, 24, 26, 20);
        v->setSpacing(12);
        v->addWidget(roleLabel(QStringLiteral("Connect your own Google project"), "h2"));

        auto* info = roleLabel(QStringLiteral(
            "Google only lets an app read your YouTube playlists through an OAuth client that you create. "
            "It is free and takes a few minutes, once:<br><br>"
            "1. <a href=\"https://console.cloud.google.com/projectcreate\">Create a project</a> (any name).<br>"
            "2. <a href=\"https://console.cloud.google.com/apis/library/youtube.googleapis.com\">Enable "
            "\"YouTube Data API v3\"</a> for it.<br>"
            "3. <a href=\"https://console.cloud.google.com/apis/credentials/consent\">Set up the consent screen</a> "
            "(User type: External) and add your own Google account as a <i>Test user</i>.<br>"
            "4. <a href=\"https://console.cloud.google.com/apis/credentials\">Create credentials, then OAuth client ID</a>, "
            "application type <b>Desktop app</b>.<br>"
            "5. Paste the client ID and secret below, or load the JSON file Google lets you download.<br><br>"
            "Waxwing only asks for read-only access to your YouTube data. While your project is in \"Testing\" mode Google "
            "ends the sign-in after 7 days; set it to \"In production\" to avoid that (Google will show an "
            "\"unverified app\" warning, which is normal for your own project)."), "sub", true);
        info->setTextFormat(Qt::RichText);
        info->setOpenExternalLinks(true);
        v->addWidget(info);

        m_id = new QLineEdit(g->clientId());
        m_id->setPlaceholderText(QStringLiteral("Client ID  (xxxx.apps.googleusercontent.com)"));
        m_secret = new QLineEdit(g->clientSecret());
        m_secret->setPlaceholderText(QStringLiteral("Client secret"));
        m_secret->setEchoMode(QLineEdit::Password);
        v->addWidget(m_id);
        v->addWidget(m_secret);
        m_msg = roleLabel(QString(), "error", true);
        m_msg->hide();
        v->addWidget(m_msg);

        auto* row = new QHBoxLayout;
        auto* load = new Button(QStringLiteral("Load JSON file\u2026"), Button::Soft, Ico::File);
        auto* cancel = new Button(QStringLiteral("Cancel"), Button::Ghost);
        auto* save = new Button(QStringLiteral("Save"), Button::Primary);
        row->addWidget(load);
        row->addStretch(1);
        row->addWidget(cancel);
        row->addWidget(save);
        v->addLayout(row);

        connect(load, &QPushButton::clicked, this, [this] {
            const QString f = QFileDialog::getOpenFileName(this, QStringLiteral("OAuth client JSON"), QString(),
                                                           QStringLiteral("JSON (*.json);;All files (*)"));
            if (f.isEmpty()) return;
            QString id, secret;
            if (!GoogleAccount::parseCredentialsFile(f, id, secret)) {
                fail(QStringLiteral("That file doesn't contain a client ID and secret. Download the JSON of a "
                                    "\"Desktop app\" OAuth client."));
                return;
            }
            m_msg->hide();
            m_id->setText(id);
            m_secret->setText(secret);
        });
        connect(cancel, &QPushButton::clicked, this, [this] { reject(); });
        connect(save, &QPushButton::clicked, this, [this] {
            if (m_id->text().trimmed().isEmpty() || m_secret->text().trimmed().isEmpty()) {
                fail(QStringLiteral("Enter both the client ID and the client secret."));
                return;
            }
            m_g->setCredentials(m_id->text(), m_secret->text());
            accept();
        });
    }

private:
    void fail(const QString& t) { m_msg->setText(t); m_msg->show(); adjustSize(); }
    GoogleAccount* m_g;
    QLineEdit *m_id = nullptr, *m_secret = nullptr;
    QLabel* m_msg = nullptr;
};

// ---------------------------------------------------------------- import playlists
class ImportDialog : public CardDialog
{
public:
    // Called once per playlist; returns a one-line result ("Imported X (12 songs)") shown in the dialog.
    using Handler = std::function<QString(const QString& name, const QString& source, const QVector<OnlineItem>& items)>;

    ImportDialog(GoogleAccount* g, YtDlp* yt, QWidget* parent) : CardDialog(parent), m_g(g), m_yt(yt)
    {
        setWindowTitle(QStringLiteral("Import playlists"));
        setFixedSize(600, 580);
        auto* v = new QVBoxLayout(this);
        v->setContentsMargins(26, 22, 26, 20);
        v->setSpacing(10);

        auto* head = new QHBoxLayout;
        head->addWidget(roleLabel(QStringLiteral("Import from YouTube"), "h2"), 1);
        auto* x = new IconButton(Ico::Close, 32, QStringLiteral("Close"));
        head->addWidget(x);
        v->addLayout(head);
        connect(x, &QAbstractButton::clicked, this, [this] { accept(); });

        auto* tabs = new Segmented({ QStringLiteral("Google account"), QStringLiteral("From link") });
        auto* pages = new QStackedWidget;
        pages->addWidget(buildAccountTab());
        pages->addWidget(buildLinkTab());
        tabs->setCurrent(0);
        m_showLinkTab = [tabs, pages] { tabs->setCurrent(1); pages->setCurrentIndex(1); };
        tabs->onPick = [tabs, pages](int i) {
            if (i == pages->currentIndex()) return;
            tabs->setCurrent(i);
            PageFade::run(pages, [pages, i] { pages->setCurrentIndex(i); }, i > pages->currentIndex() ? 1 : -1);
        };
        v->addWidget(tabs);
        v->addSpacing(4);
        v->addWidget(pages, 1);

        m_result = roleLabel(QString(), "h3", true);
        m_result->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_result->hide();
        v->addWidget(m_result);

        connect(m_g, &GoogleAccount::stateChanged, this, [this] { updateState(); });
        connect(m_g, &GoogleAccount::signInFailed, this, [this](const QString& e) { showAccountMsg(e, true); updateState(); });
        connect(m_g, &GoogleAccount::playlistsReady, this, [this](const QVector<RemotePlaylist>& l, const QString& e) { onPlaylists(l, e); });
        connect(m_g, &GoogleAccount::itemsProgress, this, [this](const QString& id, int got, int total) {
            if (id != m_cur.id) return;
            showAccountMsg(QStringLiteral("Reading \"%1\"\u2026  %2%3").arg(m_cur.title).arg(got)
                               .arg(total > 0 ? QStringLiteral(" of %1").arg(total) : QString()), false);
        });
        connect(m_g, &GoogleAccount::itemsReady, this,
                [this](const QString& id, const QVector<OnlineItem>& items, const QString& err) { onItems(id, items, err); });
        connect(m_yt, &YtDlp::playlistImported, this,
                [this](quint64 tok, const QString& title, const QVector<OnlineItem>& items, const QString& err) {
            onLinkImported(tok, title, items, err);
        });

        updateState();
        if (m_g->signedIn() && !m_tried) loadPlaylists();
    }

    void setHandler(Handler h) { m_handler = std::move(h); }
    // For people who haven't set Google up, pasting a link is the way that works straight away.
    void preferLinkTab() { if (!m_g->signedIn() && !m_g->hasCredentials()) m_showLinkTab(); }

    void done(int r) override
    {
        m_yt->cancelImport();
        m_g->cancelAll();
        QDialog::done(r);
    }

private:
    // ------------------------------------------------------------ Google tab
    QWidget* buildAccountTab()
    {
        auto* w = new QWidget;
        auto* v = new QVBoxLayout(w);
        v->setContentsMargins(0, 4, 0, 0);
        v->setSpacing(10);

        m_status = roleLabel(QString(), "sub", true);
        m_status->setTextFormat(Qt::RichText);
        v->addWidget(m_status);

        auto* row = new QHBoxLayout;
        row->setSpacing(8);
        m_signIn = new Button(QStringLiteral("Sign in with Google"), Button::Primary);
        m_signOut = new Button(QStringLiteral("Sign out"), Button::Soft);
        m_setup = new Button(QStringLiteral("Google setup\u2026"), Button::Ghost, Ico::Gear);
        row->addWidget(m_signIn);
        row->addWidget(m_signOut);
        row->addStretch(1);
        row->addWidget(m_setup);
        v->addLayout(row);

        m_accMsg = roleLabel(QString(), "sub", true);
        m_accMsg->hide();
        v->addWidget(m_accMsg);

        m_list = new QListWidget;
        m_list->setSelectionMode(QAbstractItemView::NoSelection);
        v->addWidget(m_list, 1);

        auto* row2 = new QHBoxLayout;
        row2->setSpacing(8);
        m_refresh = new Button(QStringLiteral("Refresh"), Button::Soft, Ico::Refresh);
        m_toggleAll = new Button(QStringLiteral("Select all"), Button::Ghost);
        m_importSel = new Button(QStringLiteral("Import selected"), Button::Primary);
        row2->addWidget(m_refresh);
        row2->addWidget(m_toggleAll);
        row2->addStretch(1);
        row2->addWidget(m_importSel);
        v->addLayout(row2);

        connect(m_setup, &QPushButton::clicked, this, [this] {
            GoogleSetupDialog d(m_g, this);
            if (d.exec() == QDialog::Accepted) { showAccountMsg(QString(), false); updateState(); }
        });
        connect(m_signIn, &QPushButton::clicked, this, [this] {
            if (m_g->signingIn()) { m_g->cancelSignIn(); showAccountMsg(QString(), false); }
            else { showAccountMsg(QString(), false); m_g->signIn(); }
            updateState();
        });
        connect(m_signOut, &QPushButton::clicked, this, [this] {
            m_list->clear();
            m_tried = false;
            showAccountMsg(QString(), false);
            m_g->signOut();
        });
        connect(m_refresh, &QPushButton::clicked, this, [this] { loadPlaylists(); });
        connect(m_toggleAll, &QPushButton::clicked, this, [this] {
            const bool on = !m_allOn;
            for (int i = 0; i < m_list->count(); ++i) m_list->item(i)->setCheckState(on ? Qt::Checked : Qt::Unchecked);
            setAllLabel(on);
            updateState();
        });
        connect(m_list, &QListWidget::itemChanged, this, [this] { if (!m_busy) updateState(); });
        connect(m_list, &QListWidget::itemClicked, this, [](QListWidgetItem* it) {
            // clicking anywhere on a row (not just the box) ticks it
            if (it->data(Qt::UserRole + 2).toInt() == int(it->checkState()))
                it->setCheckState(it->checkState() == Qt::Checked ? Qt::Unchecked : Qt::Checked);
            it->setData(Qt::UserRole + 2, int(it->checkState()));
        });
        connect(m_importSel, &QPushButton::clicked, this, [this] { startImport(); });
        return w;
    }

    void setAllLabel(bool allOn)
    {
        m_allOn = allOn;
        m_toggleAll->setText(allOn ? QStringLiteral("Select none") : QStringLiteral("Select all"));
        m_toggleAll->updateGeometry();
    }
    void showAccountMsg(const QString& text, bool error)
    {
        setRole(m_accMsg, error ? "error" : "sub");
        m_accMsg->setText(text);
        m_accMsg->setVisible(!text.isEmpty());
    }

    void updateState()
    {
        const bool cred = m_g->hasCredentials();
        const bool in = m_g->signedIn();
        const bool signing = m_g->signingIn();
        if (!cred)
            m_status->setText(QStringLiteral("Google isn't set up yet. Click <b>Google setup</b> and add your client ID and "
                                             "secret (one time)."));
        else if (signing)
            m_status->setText(QStringLiteral("Finish signing in in your browser, then come back here."));
        else if (!in)
            m_status->setText(QStringLiteral("Not signed in. Sign in to import your own playlists, including private ones."));
        else
            m_status->setText(m_g->accountName().isEmpty()
                ? QStringLiteral("Signed in to Google.")
                : QStringLiteral("Signed in as <b>%1</b>").arg(m_g->accountName().toHtmlEscaped()));

        m_signIn->setVisible(!in);
        m_signIn->setText(signing ? QStringLiteral("Cancel sign-in") : QStringLiteral("Sign in with Google"));
        m_signIn->updateGeometry();
        m_signIn->setEnabled(cred && !m_busy);
        m_signOut->setVisible(in);
        m_signOut->setEnabled(!m_busy);
        m_setup->setEnabled(!m_busy && !signing);
        m_list->setEnabled(in && !m_busy);
        m_refresh->setEnabled(in && !m_busy);
        m_toggleAll->setEnabled(in && !m_busy && m_list->count() > 0);

        int checked = 0;
        for (int i = 0; i < m_list->count(); ++i) if (m_list->item(i)->checkState() == Qt::Checked) ++checked;
        m_importSel->setEnabled(in && !m_busy && checked > 0);
        m_importSel->setText(checked > 0 ? QStringLiteral("Import %1 playlist%2").arg(checked).arg(checked == 1 ? "" : "s")
                                         : QStringLiteral("Import selected"));
        m_importSel->updateGeometry();

        if (!in) m_tried = false;
        else if (!m_tried && !m_busy) loadPlaylists();                    // just signed in: show the playlists
    }

    void loadPlaylists()
    {
        if (!m_g->signedIn()) return;
        m_tried = true;
        m_list->clear();
        showAccountMsg(QStringLiteral("Loading your playlists\u2026"), false);
        updateState();
        m_g->fetchPlaylists();
    }

    void onPlaylists(const QVector<RemotePlaylist>& lists, const QString& err)
    {
        m_list->clear();
        if (!err.isEmpty()) { showAccountMsg(err, true); updateState(); return; }
        {
            QSignalBlocker b(m_list);
            for (const RemotePlaylist& p : lists) {
                auto* it = new QListWidgetItem(p.count >= 0
                    ? QStringLiteral("%1  (%2 video%3)").arg(p.title).arg(p.count).arg(p.count == 1 ? "" : "s")
                    : p.title);
                it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
                it->setCheckState(Qt::Unchecked);
                it->setData(Qt::UserRole, p.id);
                it->setData(Qt::UserRole + 1, p.title);
                it->setData(Qt::UserRole + 2, int(Qt::Unchecked));
                m_list->addItem(it);
            }
        }
        setAllLabel(false);
        showAccountMsg(lists.isEmpty() ? QStringLiteral("No playlists found on this account.") : QString(), false);
        updateState();
    }

    void startImport()
    {
        m_pending.clear();
        for (int i = 0; i < m_list->count(); ++i) {
            QListWidgetItem* it = m_list->item(i);
            if (it->checkState() != Qt::Checked) continue;
            RemotePlaylist p;
            p.id = it->data(Qt::UserRole).toString();
            p.title = it->data(Qt::UserRole + 1).toString();
            m_pending.push_back(p);
        }
        if (m_pending.isEmpty()) return;
        m_log.clear();
        m_total = int(m_pending.size());
        m_busy = true;
        m_result->hide();
        updateState();
        nextPlaylist();
    }

    void nextPlaylist()
    {
        if (m_pending.isEmpty()) {
            m_busy = false;
            m_cur = RemotePlaylist();
            showAccountMsg(QString(), false);
            showResult(m_log.join(QLatin1Char('\n')));
            updateState();
            return;
        }
        m_cur = m_pending.takeFirst();
        showAccountMsg(QStringLiteral("Reading \"%1\"  (%2 of %3)\u2026")
                           .arg(m_cur.title).arg(m_total - int(m_pending.size())).arg(m_total), false);
        m_g->fetchPlaylistItems(m_cur.id);
    }

    void onItems(const QString& id, const QVector<OnlineItem>& items, const QString& err)
    {
        if (!m_busy || id != m_cur.id) return;
        const QString title = m_cur.title;
        if (!err.isEmpty()) {
            m_log << QStringLiteral("%1: %2").arg(title, err);
        } else if (items.isEmpty()) {
            m_log << QStringLiteral("%1: nothing to import (empty, or only private or deleted videos)").arg(title);
        } else if (m_handler) {
            const QString name = (title == QLatin1String("Liked videos")) ? QStringLiteral("YouTube liked videos") : title;
            m_log << m_handler(name, QStringLiteral("yt:") + id, items);
        }
        nextPlaylist();
    }

    // ------------------------------------------------------------ link tab
    QWidget* buildLinkTab()
    {
        auto* w = new QWidget;
        auto* v = new QVBoxLayout(w);
        v->setContentsMargins(0, 4, 0, 0);
        v->setSpacing(12);
        v->addWidget(roleLabel(QStringLiteral(
            "Paste the link of a YouTube or YouTube Music playlist. This works for public and unlisted playlists and "
            "needs no sign-in. Importing the same link again only adds songs that are new."), "sub", true));
        m_link = new QLineEdit;
        m_link->setPlaceholderText(QStringLiteral("https://music.youtube.com/playlist?list=\u2026"));
        m_link->setClearButtonEnabled(true);
        v->addWidget(m_link);
        auto* row = new QHBoxLayout;
        m_linkBtn = new Button(QStringLiteral("Import playlist"), Button::Primary, Ico::Import);
        row->addWidget(m_linkBtn);
        row->addStretch(1);
        v->addLayout(row);
        m_linkMsg = roleLabel(QString(), "sub", true);
        m_linkMsg->hide();
        v->addWidget(m_linkMsg);
        v->addStretch(1);
        connect(m_linkBtn, &QPushButton::clicked, this, [this] { importLink(); });
        connect(m_link, &QLineEdit::returnPressed, this, [this] { importLink(); });
        return w;
    }

    void showLinkMsg(const QString& text, bool error)
    {
        setRole(m_linkMsg, error ? "error" : "sub");
        m_linkMsg->setText(text);
        m_linkMsg->setVisible(!text.isEmpty());
    }

    void importLink()
    {
        if (m_linkTok) return;
        m_linkId = YtDlp::playlistIdFromLink(m_link->text());
        if (m_linkId.isEmpty()) {
            showLinkMsg(QStringLiteral("That doesn't look like a playlist link. It should contain \"list=\"."), true);
            return;
        }
        if (!m_yt->available()) {
            showLinkMsg(QStringLiteral("yt-dlp isn't installed yet. Close this window and use \"Install automatically\" "
                                       "in the banner on Home, then try again."), true);
            return;
        }
        m_linkBtn->setEnabled(false);
        showLinkMsg(QStringLiteral("Reading the playlist\u2026 big ones can take a minute."), false);
        m_linkTok = m_yt->importPlaylist(m_linkId);
    }

    void onLinkImported(quint64 tok, const QString& title, const QVector<OnlineItem>& items, const QString& err)
    {
        if (tok != m_linkTok) return;
        m_linkTok = 0;
        m_linkBtn->setEnabled(true);
        if (!err.isEmpty()) { showLinkMsg(err, true); return; }
        const QString name = title.isEmpty() ? QStringLiteral("Imported playlist") : title;
        const QString msg = m_handler ? m_handler(name, QStringLiteral("yt:") + m_linkId, items) : QString();
        showLinkMsg(msg, false);
        m_link->clear();
    }

    void showResult(const QString& text)
    {
        m_result->setText(text);
        m_result->setVisible(!text.isEmpty());
    }

    std::function<void()> m_showLinkTab;
    GoogleAccount* m_g;
    YtDlp*         m_yt;
    Handler        m_handler;
    QLabel       *m_status = nullptr, *m_accMsg = nullptr, *m_result = nullptr, *m_linkMsg = nullptr;
    Button       *m_signIn = nullptr, *m_signOut = nullptr, *m_setup = nullptr;
    Button       *m_refresh = nullptr, *m_toggleAll = nullptr, *m_importSel = nullptr, *m_linkBtn = nullptr;
    QListWidget*  m_list = nullptr;
    QLineEdit*    m_link = nullptr;
    QVector<RemotePlaylist> m_pending;
    RemotePlaylist m_cur;
    QStringList   m_log;
    QString       m_linkId;
    quint64       m_linkTok = 0;
    int           m_total = 0;
    bool          m_busy = false, m_tried = false, m_allOn = false;
};
