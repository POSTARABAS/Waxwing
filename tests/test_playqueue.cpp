#include "../src/core/playqueue.h"
#include <cstdio>
#include <cstdlib>

#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); std::exit(1); } } while (0)
using V = QVector<int>;

int main()
{
    const V list{1, 2, 3, 4, 5};
    {   // plays through the whole list, then stops
        PlayQueue q; q.play(list, 1);
        for (int want = 2; want <= 5; ++want) CHECK(q.next(true) == want);
        CHECK(q.next(true) == -1);
        CHECK(q.current() == 5);
    }
    {   // queued songs go first (FIFO), then the playlist carries on where it was
        PlayQueue q; q.play(list, 2);
        q.addToQueue(9); q.addToQueue(8); q.playNext(7);
        CHECK(q.next(true) == 7); CHECK(q.next(true) == 9); CHECK(q.next(true) == 8);
        CHECK(q.next(true) == 3);
    }
    {   // previous follows playlist order; from a queued song it returns to the playlist song
        PlayQueue q; q.play(list, 3);
        CHECK(q.previous() == 2);
        q.addToQueue(9); CHECK(q.next(true) == 9);
        CHECK(q.previous() == 2);
        q.play(list, 1); CHECK(q.previous() == 1);
        q.setRepeat(PlayQueue::All); CHECK(q.previous() == 5);
    }
    {   // repeat one only holds on automatic advance
        PlayQueue q; q.play(list, 2); q.setRepeat(PlayQueue::One);
        CHECK(q.next(true) == 2); CHECK(q.next(false) == 3);
    }
    {   // repeat all wraps, and peek agrees with next
        PlayQueue q; q.play(list, 5); q.setRepeat(PlayQueue::All);
        CHECK(q.peek() == 1); CHECK(q.next(true) == 1);
    }
    for (int run = 0; run < 50; ++run) {   // shuffle: current stays, every other song exactly once
        PlayQueue q; q.play(list, 3); q.setShuffle(true);
        CHECK(q.current() == 3);
        V rest = q.upcoming(); std::sort(rest.begin(), rest.end());
        CHECK(rest == (V{1, 2, 4, 5}));
        q.setShuffle(false);
        CHECK(q.upcoming() == (V{4, 5}));
    }
    {   // editing the playlist while it plays
        PlayQueue q; q.play(list, 2);
        q.updateContext({1, 3, 4, 5, 6});            // the current song was removed
        CHECK(q.current() == 2); CHECK(q.next(true) == 3);
        q.updateContext({6, 5, 4, 3, 1});            // reordered
        CHECK(q.upcoming() == (V{1}));
    }
    {   // jumping and editing from the queue panel
        PlayQueue q; q.play(list, 1); q.addToQueue(8); q.addToQueue(9);
        CHECK(q.jumpQueued(1) == 9); CHECK(q.queued().isEmpty());
        CHECK(q.jumpUpcoming(2) == 4); CHECK(q.upcoming() == (V{5}));
        q.setUpcoming({7}, {}); CHECK(q.next(true) == 7); CHECK(q.next(true) == -1);
    }
    {   // songs that no longer exist are skipped
        PlayQueue q; q.setValidator([](int id) { return id != 2; });
        q.play(list, 1); CHECK(q.next(true) == 3); CHECK(q.previous() == 1);
    }
    {   // "Add to queue" survives starting something else
        PlayQueue q; q.play(list, 1); q.addToQueue(9); q.play(list, 3);
        CHECK(q.next(true) == 9); CHECK(q.next(true) == 4);
    }
    std::puts("all queue tests passed");
}
