#pragma once
#include <QtCore>
#include <algorithm>
#include <functional>

// ============================================================================
//  PlayQueue: what plays now and what comes after it, following Spotify's rules.
//    context  - the list you pressed play on (a playlist, the library, results)
//    queued   - "Add to queue" / "Play next"; plays first, then the context resumes
//  Holds track ids only. Ids within one context are unique.
// ============================================================================
class PlayQueue
{
public:
    enum Repeat { Off, All, One };

    void setValidator(std::function<bool(int)> f) { m_valid = std::move(f); }

    void play(const QVector<int>& context, int startId)
    {
        m_context = context;
        m_current = startId;
        rebuild(startId);
    }
    void clear() { m_context.clear(); m_order.clear(); m_queued.clear(); m_pos = m_current = -1; }

    int  current() const { return m_current; }
    bool isEmpty() const { return m_context.isEmpty(); }
    bool shuffle() const { return m_shuffle; }
    Repeat repeat() const { return m_repeat; }
    void setRepeat(Repeat r) { m_repeat = r; }

    // The current song stays; only what comes after it is re-ordered.
    void setShuffle(bool on)
    {
        if (on == m_shuffle) return;
        m_shuffle = on;
        const int anchor = (m_pos >= 0 && m_pos < m_order.size()) ? m_order[m_pos] : m_current;
        rebuild(anchor);
    }

    // automatic = the song ended by itself (only then does "repeat one" hold it)
    int next(bool automatic)
    {
        if (automatic && m_repeat == One && m_current >= 0) return m_current;
        while (!m_queued.isEmpty()) {
            const int id = m_queued.takeFirst();
            if (valid(id)) return m_current = id;
        }
        for (int p = m_pos + 1; p < m_order.size(); ++p)
            if (valid(m_order[p])) { m_pos = p; return m_current = m_order[p]; }
        if (m_repeat == Off) return -1;
        if (m_shuffle) reshuffle();
        for (int p = 0; p < m_order.size(); ++p)
            if (valid(m_order[p])) { m_pos = p; return m_current = m_order[p]; }
        return -1;
    }

    // What next(true) would return, changing nothing (-1 when unknown).
    int peek() const
    {
        if (m_repeat == One) return m_current;
        for (int id : m_queued) if (valid(id)) return id;
        for (int p = m_pos + 1; p < m_order.size(); ++p) if (valid(m_order[p])) return m_order[p];
        if (m_repeat == All && !m_shuffle)
            for (int id : m_order) if (valid(id)) return id;
        return -1;
    }

    int previous()
    {
        const bool onContext = m_pos >= 0 && m_pos < m_order.size() && m_order[m_pos] == m_current;
        for (int p = onContext ? m_pos - 1 : m_pos; p >= 0 && p < m_order.size(); --p)
            if (valid(m_order[p])) { m_pos = p; return m_current = m_order[p]; }
        if (m_repeat != Off)
            for (int p = int(m_order.size()) - 1; p >= 0; --p)
                if (valid(m_order[p])) { m_pos = p; return m_current = m_order[p]; }
        return m_current;                                   // start of the list: restart this song
    }

    void addToQueue(int id) { m_queued.append(id); }
    void playNext(int id)   { m_queued.prepend(id); }

    const QVector<int>& queued() const { return m_queued; }
    QVector<int> upcoming() const { return m_order.mid(m_pos + 1); }

    int jumpQueued(int i)
    {
        if (i < 0 || i >= m_queued.size()) return -1;
        m_current = m_queued[i];
        m_queued.remove(0, i + 1);
        return m_current;
    }
    int jumpUpcoming(int i)
    {
        const int p = m_pos + 1 + i;
        if (i < 0 || p >= m_order.size()) return -1;
        m_pos = p;
        return m_current = m_order[p];
    }
    // Replaces what is still to come (used when the queue panel is re-ordered or trimmed).
    void setUpcoming(const QVector<int>& queued, const QVector<int>& rest)
    {
        m_queued = queued;
        m_order = m_order.mid(0, m_pos + 1) + rest;
    }

    // The list being played was edited (songs added, removed or moved).
    void updateContext(const QVector<int>& fresh)
    {
        const QSet<int> have(fresh.begin(), fresh.end());
        const int anchor = (m_pos >= 0 && m_pos < m_order.size()) ? m_order[m_pos] : -1;
        QVector<int> kept;                                  // old play order, minus removed songs
        int before = 0;
        for (int i = 0; i < m_order.size(); ++i) {
            if (!have.contains(m_order[i])) continue;
            if (i < m_pos) ++before;
            kept.append(m_order[i]);
        }
        const QSet<int> old(m_context.begin(), m_context.end());
        m_context = fresh;
        m_order = m_shuffle ? kept : fresh;
        m_pos = have.contains(anchor) ? m_order.indexOf(anchor) : before - 1;
        if (!m_shuffle) return;
        for (int id : fresh) {                              // new songs go somewhere ahead
            if (old.contains(id)) continue;
            const int lo = m_pos + 1;
            m_order.insert(lo + int(QRandomGenerator::global()->bounded(int(m_order.size()) - lo + 1)), id);
        }
    }

private:
    bool valid(int id) const { return !m_valid || m_valid(id); }

    void rebuild(int anchor)
    {
        m_order = m_context;
        const int i = m_order.indexOf(anchor);
        if (!m_shuffle) { m_pos = i; return; }
        if (i >= 0) { m_order.removeAt(i); }
        std::shuffle(m_order.begin(), m_order.end(), *QRandomGenerator::global());
        if (i >= 0) m_order.prepend(anchor);
        m_pos = i >= 0 ? 0 : -1;
    }
    void reshuffle()
    {
        if (m_order.size() < 2) return;
        std::shuffle(m_order.begin(), m_order.end(), *QRandomGenerator::global());
        if (m_order.first() == m_current) m_order.swapItemsAt(0, m_order.size() - 1);
    }

    QVector<int> m_context, m_order, m_queued;
    int m_pos = -1, m_current = -1;
    bool m_shuffle = false;
    Repeat m_repeat = Off;
    std::function<bool(int)> m_valid;
};
