/*
  Q Light Controller Plus - TRACK
  trackball.h

  BOUNCE (TRACK_APP_HANDS_R714, Tobias 12-25: "Alt er godkendt"): a ball of light that goes from wall to wall, a wall on every
  beat, and the moving heads are at the wall before it. The mockup's own sums (r24/src9/hands.js) with the real heads in them.

    - pulled back like a slingshot and let go: it flies the other way. The way is known from the start: mirrored in every wall
    - one wall a beat after a hard pull, one every other beat (the 1 and the 3) after a soft one, however long the way is; the
      first comes when the ball has had a moment to fly, so that all of them lie on beats
    - which head waits at which wall is worked out in beats ahead: how far each has to turn from where it stands (trackaim.h),
      at the motors' speed. It leaves the wall before when its light is out there, and is at the next before the ball comes.
      First every wall gets one, then a second, then a third: better one at each than three at every other
    - nobody can be there in time: no head at that wall. Strobe lamp and beams still hit

  Places are the room's map (x 0 left .. 1 right, y 0 DJ .. 1 back wall); lengths of a pull and distances from the ball are in
  depths of the room, as in the mockup, so that a circle is a circle. Time is beats, a multiple of 4 is a 1 (trackhands.h).
  Plain C++, no Qt, one thread.
*/

#ifndef TRACKBALL_H
#define TRACKBALL_H

#include <algorithm>
#include <cmath>
#include <vector>

#include "trackaim.h"
#include "trackfigures.h"

/* ---- what the rig may want turned ---- */
#define BALL_PAN          180.0      // degrees a second the pan is reckoned with (CONTROL_PAN_SPEED) ...
#define BALL_TILT         110.0      // ... and the tilt: a head that comes late at the walls = lower these two
#define BALL_SETTLE_MS    170.0      // it stands still this long before the ball is there (the motors brake)
#define BALL_LEAVES       0.60       // beats after a wall before its heads set out for the next: their light there is out by then
#define BALL_AHEAD        8          // beats worked out ahead
#define BALL_HEADS_ONE    3          // heads at a wall with one ball ...
#define BALL_HEADS_MORE   2          // ... and with two or three in the room
#define BALL_MOST         3          // balls (he: two are plenty)
#define BALL_BOOTH        (TRACK_FIG_BOOTH / TRACK_AIM_ASPECT)       // no head shines nearer to the DJ's wall than this: over the booth
#define BALL_EDGE         0.012      // the light lands this far inside a side wall
#define BALL_BESIDE       0.08       // a pillar stands in the way: a head may shine so far beside the ball, along the wall (depths: 1.3 m)

/* ---- the mockup's own ---- */
#define BALL_GRAB         0.15       // a finger this near takes hold of a ball that flies
#define BALL_TAP          0.035      // a pull shorter than this is a tap: it bursts
#define BALL_SOFT         0.15       // ... a pull shorter than this a soft one: a wall every other beat
#define BALL_FULL         0.28       // the longest pull that still gives more light in his hand
#define BALL_CORNER       0.10       // two walls closer together than this are one: a corner
#define BALL_SHAPE        0.625      // the drawing's width over its depth: the ball flies on the map (TRACK_APP_TRUEROOM_R720: the heads aim in the real room)

struct TrackBallPoint { double x, y; };                  // the map

struct TrackBall
{
    enum State { Hand = 0, Fly };
    int id = 0;                          // its own number, never used twice
    int colour = 0;                      // 0, 1, 2
    int state = Hand;
    int finger = -1;
    bool caught = false;
    TrackBallPoint from = { 0.5, 0.5 };  // where he took hold ...
    TrackBallPoint at = { 0.5, 0.5 };    // ... and where the finger is
    /* flying */
    double let = 0.0;                    // the beat he let go on
    double first = 0.0;                  // the first wall's
    int step = 1;                        // beats from wall to wall: 1, or 2 after a soft pull
    double dx = 0.0, dy = 0.0;           // the way it has after the last wall that is known (depths)
    std::vector<TrackBallPoint> walls;   // [0] where he let go, [n] the wall it is on at beat first + (n - 1) x step
};

struct TrackBallHit                      // a wall (or a ball that bursts) on a beat
{
    double at = 0.0;
    TrackBallPoint p = { 0.5, 0.5 };
    int colour = 0;
    bool burst = false;
    std::vector<int> heads;              // dmx: those that were sent there
};

struct TrackBallHead                     // a head he may use, and where it stands
{
    int dmx = 0;
    double pan = 32768.0, tilt = 32768.0;                    // 0 .. 65535
    bool free = true;                    // (his other finger has it, its group is off ...)
};

struct TrackBallDuty                     // a head that waits at a wall
{
    int ball = 0;
    double at = 0.0;                     // the beat the ball is there
    TrackBallPoint p = { 0.5, 0.5 };
    int pan = 0, tilt = 0;
};

inline double trackBallAway(const TrackBallPoint &a, const TrackBallPoint &b) { return std::hypot((a.x - b.x) * BALL_SHAPE, a.y - b.y); }

/** The next wall from p along (dx, dy) (depths), and the way after it */
inline TrackBallPoint trackBallWall(const TrackBallPoint &p, double *dx, double *dy, double *way)
{
    const double u = p.x * BALL_SHAPE, v = p.y;
    double t = 9.0;
    int side = 0;
    if (*dx > 1e-6 && (BALL_SHAPE - u) / *dx < t) { t = (BALL_SHAPE - u) / *dx; side = 0; }
    if (*dx < -1e-6 && -u / *dx < t) { t = -u / *dx; side = 0; }
    if (*dy > 1e-6 && (1.0 - v) / *dy < t) { t = (1.0 - v) / *dy; side = 1; }
    if (*dy < -1e-6 && -v / *dy < t) { t = -v / *dy; side = 1; }
    const TrackBallPoint q = { trackFigBound(0.0, (u + *dx * t) / BALL_SHAPE, 1.0), trackFigBound(0.0, v + *dy * t, 1.0) };
    if (side == 0) *dx = -*dx; else *dy = -*dy;
    *way = t;
    return q;
}

/** The ball's way goes on until `n` walls are known */
inline void trackBallOn(TrackBall *b, int n)
{
    for (int guard = 0; int(b->walls.size()) <= n && guard < 4 * n + 40; guard++)
    {
        double way = 0.0;
        const TrackBallPoint q = trackBallWall(b->walls.back(), &b->dx, &b->dy, &way);
        if (way < BALL_CORNER && b->walls.size() > 1)
            b->walls.back() = q;                             // a corner: one wall, one beat
        else
            b->walls.push_back(q);
    }
}

/** Where the ball is */
inline TrackBallPoint trackBallAt(const TrackBall &b, double at)
{
    if (b.state == TrackBall::Hand || b.walls.size() < 2)
        return b.at;
    const int last = int(b.walls.size()) - 2;
    int n = at < b.first ? 0 : int(std::floor((at - b.first) / b.step)) + 1;
    n = n > last ? last : n;
    const double u = trackFigBound(0.0, n > 0 ? (at - b.first) / b.step - n + 1.0 : (at - b.let) / (b.first - b.let), 1.0);
    const TrackBallPoint &p = b.walls[size_t(n)], &q = b.walls[size_t(n) + 1];
    return TrackBallPoint{ p.x + (q.x - p.x) * u, p.y + (q.y - p.y) * u };
}

/** Where a head has to shine for a ball on this wall: on the wall at a person's height, never over the booth */
inline TrackBallPoint trackBallShine(const TrackBallPoint &p)
{
    return TrackBallPoint{ trackFigBound(BALL_EDGE, p.x, 1.0 - BALL_EDGE), trackFigBound(BALL_BOOTH, p.y, 1.0 - BALL_EDGE * BALL_SHAPE) };
}

/** ... and for one head: there, or as near to it as it can see along the wall. False: it sees nothing of it */
inline bool trackBallSeen(int dmx, const TrackBallPoint &wall, TrackBallPoint *shine)
{
    const TrackBallPoint p = trackBallShine(wall);
    const bool side = wall.x < 1e-6 || wall.x > 1.0 - 1e-6;              // (a side wall: along it is y)
    for (int k = 0; k <= 8; k++)
    {
        const double off = BALL_BESIDE / 4.0 * ((k + 1) / 2) * (k % 2 == 1 ? 1.0 : -1.0);
        const TrackBallPoint q = trackBallShine(TrackBallPoint{ side ? p.x : wall.x + off / BALL_SHAPE, side ? wall.y + off : p.y });
        if (trackAimSees(dmx, q.x, q.y))
        {
            *shine = q;
            return true;
        }
    }
    return false;
}

/** Beats a head needs from here to there */
inline double trackBallTravel(double pan, double tilt, double pan2, double tilt2, double beatMs)
{
    const double p = std::fabs(pan2 - pan) / 65536.0 * TRACK_AIM_PAN / BALL_PAN, t = std::fabs(tilt2 - tilt) / 65536.0 * TRACK_AIM_TILT / BALL_TILT;
    return (1000.0 * (p > t ? p : t) + BALL_SETTLE_MS) / (beatMs > 200.0 ? beatMs : 200.0);
}

/** The balls, what they hit, and which head waits where. The caller says when a finger goes down, moves and lifts, and once a
 *  frame what beat it is */
class TrackBalls
{
public:
    std::vector<TrackBall> balls;
    std::vector<TrackBallHit> hits;                          // the last few, and one that comes (a burst)
    std::vector<TrackBallHead> heads;                        // the rig's: setHeads()

    void clear() { balls.clear(); hits.clear(); m_duty.clear(); m_done = -1e9; m_planned = -1e9; }
    bool empty() const { return balls.empty(); }
    int inHand() const { return int(std::count_if(balls.begin(), balls.end(), [](const TrackBall &b) { return b.state == TrackBall::Hand; })); }

    void setHeads(const std::vector<TrackBallHead> &now)
    {
        // where each stands now; a head that was free and is not any more loses what it was sent to
        heads = now;
        if (m_duty.size() != heads.size())
            m_duty.assign(heads.size(), std::vector<TrackBallDuty>());
        for (size_t i = 0; i < heads.size(); i++)
            if (heads[i].free == false)
                m_duty[i].clear();
    }

    /** A finger takes hold: of a ball that comes by, or a new one is under it */
    TrackBall *down(int finger, TrackBallPoint p, double at)
    {
        TrackBall *best = nullptr;
        double near2 = BALL_GRAB;
        for (TrackBall &b : balls)
            if (b.state == TrackBall::Fly && trackBallAway(trackBallAt(b, at), p) < near2)
            {
                near2 = trackBallAway(trackBallAt(b, at), p);
                best = &b;
            }
        if (best != nullptr)
        {
            forget(best->id, at);
            best->caught = true;
        }
        else
        {
            if (int(balls.size()) >= BALL_MOST)
            {
                // the oldest that flies goes out (all three in his hands: the oldest)
                size_t out = 0;
                while (out < balls.size() && balls[out].state == TrackBall::Hand)
                    out++;
                out = out < balls.size() ? out : 0;
                forget(balls[out].id, at);
                balls.erase(balls.begin() + long(out));
            }
            TrackBall b;
            b.id = ++m_ids;
            b.colour = freeColour();
            balls.push_back(b);
            best = &balls.back();
        }
        best->state = TrackBall::Hand;
        best->finger = finger;
        best->from = best->at = p;
        best->walls.clear();
        plan(at, true);
        return best;
    }

    TrackBall *held(int finger)
    {
        for (TrackBall &b : balls)
            if (b.state == TrackBall::Hand && b.finger == finger)
                return &b;
        return nullptr;
    }

    void move(int finger, TrackBallPoint p)
    {
        TrackBall *b = held(finger);
        if (b != nullptr)
            b->at = p;
    }

    /** ... and lets go. 0 nothing held, 1 it flies, 2 it bursts on the next beat, 3 it is gone (the finger was taken away) */
    int up(int finger, double at, bool gone)
    {
        TrackBall *b = held(finger);
        if (b == nullptr)
            return 0;
        const double dx = (b->from.x - b->at.x) * BALL_SHAPE, dy = b->from.y - b->at.y, pull = std::hypot(dx, dy);
        if (gone || pull < BALL_TAP)
        {
            if (gone == false)
            {
                TrackBallHit h;
                h.at = std::ceil(at + 0.02);
                h.p = b->at;
                h.colour = b->colour;
                h.burst = true;
                h.heads = handHeads(*b);
                hits.push_back(h);
            }
            drop(b->id);
            return gone ? 3 : 2;
        }
        b->state = TrackBall::Fly;
        b->finger = -1;
        b->let = at;
        b->step = pull < BALL_SOFT ? 2 : 1;
        b->first = b->step == 2 ? 2.0 * std::ceil((at + 0.70) / 2.0) : std::ceil(at + 0.35);
        b->dx = dx / pull;
        b->dy = dy / pull;
        b->walls.assign(1, b->at);
        trackBallOn(b, BALL_AHEAD + 2);
        plan(at, true);
        return 1;
    }

    /** One from the DJ out into the room (a controller's button): each a little another way */
    void shoot(double at)
    {
        const double way = ((m_ids % 4) - 1.5) * 0.36;
        TrackBall *b = down(-2, TrackBallPoint{ 0.5, 0.02 }, at);
        b->from = TrackBallPoint{ 0.5 + 0.25 * std::sin(way) / BALL_SHAPE, 0.02 + 0.25 * std::cos(way) };
        b->caught = false;
        up(-2, at, false);
    }

    /** What has come by now. True: a ball has hit a wall, or one has burst (hits' last) */
    bool tick(double at, double beatMs)
    {
        m_beatMs = beatMs > 200.0 ? beatMs : 200.0;
        bool any = false;
        const double now = std::floor(at + 1e-6);
        if (now - m_done > 1.5)
        {
            // the first time - or the clock went on to another bar (the DJ's loop, a jump): what the heads were on their way to is
            // past, and they get new walls from where they are
            m_done = now - 1.0;
            for (std::vector<TrackBallDuty> &all : m_duty)
                all.clear();
            m_planned = -1e9;
        }
        while (m_done < now)
        {
            m_done += 1.0;
            for (TrackBall &b : balls)
                if (b.state == TrackBall::Fly && m_done >= b.first - 1e-6 && int(std::lround(m_done - b.first)) % b.step == 0)
                {
                    const int n = int(std::lround(m_done - b.first)) / b.step + 1;
                    trackBallOn(&b, n + BALL_AHEAD + 1);
                    TrackBallHit h;
                    h.at = m_done;
                    h.p = b.walls[size_t(n)];
                    h.colour = b.colour;
                    for (size_t i = 0; i < m_duty.size(); i++)
                        for (const TrackBallDuty &d : m_duty[i])
                            if (d.ball == b.id && std::fabs(d.at - m_done) < 0.01)
                                h.heads.push_back(heads[i].dmx);
                    hits.push_back(h);
                    any = true;
                }
            for (const TrackBallHit &h : hits)
                any = any || (h.burst && std::fabs(h.at - m_done) < 0.01);
        }
        while (hits.empty() == false && at - hits.front().at > 1.5)
            hits.erase(hits.begin());
        for (std::vector<TrackBallDuty> &all : m_duty)
            while (all.empty() == false && at > all.front().at + BALL_LEAVES)
                all.erase(all.begin());
        if (now > m_planned)
            plan(at, false);
        return any;
    }

    /** Where a head is to look now: the wall it waits at (or a ball in his hand). Null: nothing to do, it hangs straight down */
    const TrackBallDuty *duty(int dmx) const
    {
        for (size_t i = 0; i < heads.size() && i < m_duty.size(); i++)
            if (heads[i].dmx == dmx)
                return m_duty[i].empty() ? nullptr : &m_duty[i].front();
        return nullptr;
    }

    /** The heads that go to a ball in his hand: the nearest three that see it (two while another flies), kept till he lets go */
    std::vector<int> handHeads(const TrackBall &b) const
    {
        std::vector<int> out;
        for (const std::pair<int, int> &h : m_hand)
            if (h.first == b.id)
                out.push_back(h.second);
        return out;
    }

    /** All duties, for a test */
    const std::vector<std::vector<TrackBallDuty> > &duties() const { return m_duty; }

    void drop(int id)
    {
        for (std::vector<TrackBallDuty> &all : m_duty)
            all.erase(std::remove_if(all.begin(), all.end(), [id](const TrackBallDuty &d) { return d.ball == id; }), all.end());
        m_hand.erase(std::remove_if(m_hand.begin(), m_hand.end(), [id](const std::pair<int, int> &h) { return h.first == id; }), m_hand.end());
        balls.erase(std::remove_if(balls.begin(), balls.end(), [id](const TrackBall &b) { return b.id == id; }), balls.end());
    }

private:
    std::vector<std::vector<TrackBallDuty> > m_duty;         // beside heads: each one's walls, in time
    std::vector<std::pair<int, int> > m_hand;                // ball, dmx
    double m_done = -1e9, m_planned = -1e9, m_beatMs = 490.0;
    int m_ids = 0;

    int freeColour() const
    {
        for (int c = 0; c < BALL_MOST; c++)
            if (std::none_of(balls.begin(), balls.end(), [c](const TrackBall &b) { return b.colour == c; }))
                return c;
        return 0;
    }

    void forget(int id, double at)
    {
        // the ball is caught: its walls to come are nobody's (a wall that is being hit rings out)
        for (std::vector<TrackBallDuty> &all : m_duty)
            all.erase(std::remove_if(all.begin(), all.end(), [id, at](const TrackBallDuty &d) { return d.ball == id && d.at > at; }), all.end());
    }

    bool fits(size_t i, const TrackBallPoint &p, double when, double at, TrackBallDuty *out) const
    {
        // can head i be there, after what it has before and in time for what it has after?
        const TrackBallHead &h = heads[i];
        const std::vector<TrackBallDuty> &all = m_duty[i];
        double pan = h.pan, tilt = h.tilt, from = at;
        size_t k = 0;
        for (; k < all.size() && all[k].at < when - 1e-6; k++)
        {
            pan = all[k].pan;
            tilt = all[k].tilt;
            from = std::max(at, all[k].at + BALL_LEAVES);
        }
        if (k < all.size() && all[k].at < when + BALL_LEAVES)
            return false;
        if (trackAimAt(h.dmx, p.x, p.y, &out->pan, &out->tilt, int(pan), int(tilt)) == false
            || from + trackBallTravel(pan, tilt, out->pan, out->tilt, m_beatMs) > when)
            return false;
        // (the next one was worked out from another wall: is it still on this side of the head, and in time?)
        return k >= all.size() || when + BALL_LEAVES + trackBallTravel(out->pan, out->tilt, all[k].pan, all[k].tilt, m_beatMs) <= all[k].at;
    }

    void plan(double at, bool anew)
    {
        // which head waits at which wall. `anew`: a ball more, or one less. What is about to happen stays, the rest is dealt out again
        m_planned = std::floor(at + 1e-6);
        if (m_duty.size() != heads.size())
            m_duty.assign(heads.size(), std::vector<TrackBallDuty>());
        int flying = 0;
        for (const TrackBall &b : balls)
            flying += b.state == TrackBall::Fly;
        const int each = int(balls.size()) > 1 ? BALL_HEADS_MORE : BALL_HEADS_ONE;
        if (anew)
            for (std::vector<TrackBallDuty> &all : m_duty)
                all.erase(std::remove_if(all.begin(), all.end(), [at](const TrackBallDuty &d) { return d.at > at + 1.0; }), all.end());
        // his hand first
        m_hand.erase(std::remove_if(m_hand.begin(), m_hand.end(), [this](const std::pair<int, int> &h) {
            return std::none_of(balls.begin(), balls.end(), [&h](const TrackBall &b) { return b.id == h.first && b.state == TrackBall::Hand; }); }), m_hand.end());
        for (const TrackBall &b : balls)
        {
            if (b.state != TrackBall::Hand || handHeads(b).empty() == false)
                continue;
            std::vector<std::pair<double, size_t> > close;
            for (size_t i = 0; i < heads.size(); i++)
                if (heads[i].free && isHand(heads[i].dmx) == false && m_duty[i].empty())
                    close.push_back(std::make_pair(trackAimAway(heads[i].dmx, b.at.x, b.at.y) + (trackAimSees(heads[i].dmx, b.at.x, b.at.y) ? 0.0 : 10.0), i));
            std::sort(close.begin(), close.end());
            while (close.size() > 1 && close.back().first >= 10.0 && close.front().first < 10.0)
                close.pop_back();                            // TRACK_APP_SHELF_R733: nobody shines at it through the wine shelf or a pillar
            for (size_t k = 0; k < close.size() && int(k) < (flying > 0 ? BALL_HEADS_MORE : BALL_HEADS_ONE); k++)
                m_hand.push_back(std::make_pair(b.id, heads[close[k].second].dmx));
        }
        // the walls to come, in time
        struct Wall { double at; int ball; TrackBallPoint p; int has; };
        std::vector<Wall> walls;
        for (TrackBall &b : balls)
        {
            if (b.state != TrackBall::Fly)
                continue;
            const int from = std::max(1, int(std::floor((at + 1e-6 - b.first) / b.step)) + 2), n1 = from + BALL_AHEAD / b.step;
            trackBallOn(&b, n1);
            for (int n = from; n < n1; n++)
            {
                Wall w = { b.first + (n - 1) * b.step, b.id, b.walls[size_t(n)], 0 };
                for (const std::vector<TrackBallDuty> &all : m_duty)
                    for (const TrackBallDuty &d : all)
                        w.has += d.ball == b.id && std::fabs(d.at - w.at) < 0.01;
                walls.push_back(w);
            }
        }
        std::stable_sort(walls.begin(), walls.end(), [](const Wall &a, const Wall &b) { return a.at < b.at; });
        for (int round = 0; round < each; round++)
            for (Wall &w : walls)
            {
                if (w.has != round)
                    continue;
                TrackBallDuty best;
                double away = 1e9;
                size_t who = heads.size();
                for (size_t i = 0; i < heads.size(); i++)
                {
                    const double d = trackAimAway(heads[i].dmx, w.p.x, w.p.y);
                    TrackBallDuty t;
                    if (heads[i].free == false || d < 0.0 || d >= away || isHand(heads[i].dmx) || trackBallSeen(heads[i].dmx, w.p, &t.p) == false
                        || fits(i, t.p, w.at, at, &t) == false)
                        continue;
                    t.ball = w.ball;
                    t.at = w.at;
                    best = t;
                    away = d;
                    who = i;
                }
                if (who >= heads.size())
                    continue;
                std::vector<TrackBallDuty> &all = m_duty[who];
                all.insert(std::upper_bound(all.begin(), all.end(), best, [](const TrackBallDuty &a, const TrackBallDuty &b) { return a.at < b.at; }), best);
                w.has++;
            }
    }

    bool isHand(int dmx) const
    {
        return std::any_of(m_hand.begin(), m_hand.end(), [dmx](const std::pair<int, int> &h) { return h.second == dmx; });
    }
};

#endif // TRACKBALL_H
