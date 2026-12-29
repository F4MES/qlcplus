/*
  Q Light Controller Plus - TRACK
  tracksnake.h

  TRACK_APP_SNAKE_R727 (Tobias 12-27, idea D: "Hovederne foelger din finger et ad gangen som en hale. Naar du slipper, koerer slangen videre
  rundt i rummet og samler sig paa droppet."): SNAKE, a key among HANDS. The room is out. Under his finger is the head whose light is there
  quickest, and the other heads come after it one by one along the very way his finger went: a chain of narrow beams, white in front and
  a little dimmer for each one back. Let go: it goes on by itself, from the way and the speed he had, winding round the room, off the DJ,
  never the same way twice. Is a drop two bars ahead (when he lets go, or later by itself) it coils up: in the last beat all of them are
  on ONE place, and on the drop it bursts out through the room from there.

    the NOSE    a place that goes after his finger, or by itself, no faster than the first head's motors
    the WAY     where the nose has been, and when (its own clock, beats)
    the BODY    the heads in their order. Each rides the way so many beats behind the nose, exactly on it, as fast as its motors can: one
                that has a longer turn to make falls back, those behind it wait, and they close up again
    unseen      a head that has to come from somewhere else goes to a place on the way before the snake does, and is lit when it is there

  The way is reckoned in METRES of the map (x to the right, y from the DJ), the heads by trackaim.h.
  A TrackHand (trackhands.h): the keys, the chip, giving back, BLACKOUT, the sections and the log are the frame's.
  Plain C++17 / C++20, no Qt.
*/

#ifndef TRACKSNAKE_H
#define TRACKSNAKE_H

#include <algorithm>
#include <cmath>
#include <vector>

#include "trackhands.h"
#include "trackhandaim.h"

/* ---- what the rig may want turned ---- */
#define SNAKE_GAP           0.5      // beats from one head to the next
#define SNAKE_PAN           150.0    // degrees a second a pan is asked for at the most (CONTROL_PAN_SPEED is 180: there is always some left to catch up with) ...
#define SNAKE_TILT          92.0     // ... and a tilt (110): a snake that is dark in places = lower these two
#define SNAKE_POOL          0.7      // the beams, metres on the floor: narrow, or it is no snake
#define SNAKE_FADE          0.87     // each head has this much of the light of the one before it
#define SNAKE_WHITE         0.85     // the first one is so white; the next a third of it, the rest wear the room's colour
#define SNAKE_KICK          0.22     // ... and it falls so much between two kicks
#define SNAKE_THERE         6.0      // a head is lit when it is this near its aim, degrees ...
#define SNAKE_COMES         8.0      // ... and comes up over so many more

/* ---- by itself ---- */
#define SNAKE_SLOW          1.1      // metres a beat: slower than this he can not send it ...
#define SNAKE_QUICK         2.2      // ... nor quicker
#define SNAKE_MOST          4.4      // ... and never more than so many metres a second, whatever the tempo
#define SNAKE_ROUND         1.15     // the tightest turn it makes, metres
#define SNAKE_WINDS         0.60     // radians it winds to each side ...
#define SNAKE_WINDS_OVER    4.0      // ... once over so many beats
#define SNAKE_LEFT          0.8      // where it goes: from the left wall, metres ...
#define SNAKE_RIGHT         10.4     // ... to here ...
#define SNAKE_FRONT         2.4      // ... never nearer to the wall behind the DJ than this (the booth's heads: 1.6) ...
#define SNAKE_REAR          13.1     // ... and to here

/* ---- the drop ---- */
#define SNAKE_LEAST         1.0      // beats: let go later than this before a drop, and it goes on over it
#define SNAKE_COILED        1.0      // all of them are on the place so many beats before it
#define SNAKE_BURST         0.45     // beats the burst takes to the furthest lamp ...
#define SNAKE_BURST_FALL    1.3      // ... and how it falls (both as PILLAR's)

class TrackSnake : public TrackHand
{
public:
    enum State { Off = 0, Hand, Run, Coil };
    struct Spot { double x = 0.0, y = 0.0; };            // metres on the map

    const char *name() const override { return "SNAKE"; }
    bool runs() const override { return m_state != Off; }
    bool lives() const override { return m_state != Off || m_bang >= 0.0; }
    bool goesOn() const override { return m_state == Run || m_state == Coil; }
    void stop() override
    {
        m_state = Off;
        m_id = -1;
        m_bang = m_go = -1.0;
        m_body.clear();
        m_way.clear();
        m_been.clear();
    }

    /* ---- his finger ---- */
    void down(TrackHandFinger &f, TrackHandStage &s) override
    {
        (void)s;
        if (m_state == Hand)
            return;                                          // (the first finger has it)
        m_want = off(f.p);
        if (m_state == Off || away(m_want, m_nose) > 1.5)
            begin(m_want);                                   // (close to its head: he takes hold of the one that runs)
        m_bang = m_go = -1.0;
        m_state = Hand;
        m_id = f.id;
    }
    void move(TrackHandFinger &f, TrackHandStage &s) override
    {
        (void)s;
        if (m_state == Hand && f.id == m_id)
            m_want = off(f.p);
    }
    void up(TrackHandFinger &f, TrackHandStage &s) override
    {
        if (m_state != Hand || f.id != m_id)
            return;
        m_id = -1;
        // on by itself, the way he went and as quick
        double dx = f.speed.u / TRACK_HAND_WIDE * TRACK_AIM_WIDE, dy = f.speed.v * TRACK_AIM_LONG;
        if (std::hypot(dx, dy) < 0.4)
        {
            dx = m_vx;
            dy = m_vy;
        }
        sets(s, dx, dy);
    }
    /** a controller's button: one from the middle of the floor */
    void go(TrackHandStage &s)
    {
        Spot p;
        p.x = TRACK_AIM_WIDE * (0.45 + 0.2 * s.dice());
        p.y = TRACK_AIM_LONG * (0.35 + 0.3 * s.dice());
        begin(p);
        m_want = p;
        m_id = -1;
        sets(s, 0.0, 0.0);
    }

    /* ---- time ---- */
    void tick(TrackHandStage &s) override
    {
        if (m_bang >= 0.0 && s.b - m_bang > 2.5)
            m_bang = -1.0;
        if (m_state == Off)
            return;
        if (m_state == Coil && s.b >= m_go - 1e-6)
            return bang(s);
        if (m_body.empty())
            order(s);
        drop(s);
        m_c += s.db;
        if (s.dt > 1e-5)
        {
            const Spot was = m_nose;
            noses(s);
            if (s.db > 1e-6)
            {
                const double part = 1.0 - std::exp(-s.db / 0.15);
                m_vx += ((m_nose.x - was.x) / s.db - m_vx) * part;
                m_vy += ((m_nose.y - was.y) / s.db - m_vy) * part;
            }
        }
        if (m_way.empty() == false && m_way.back().c >= m_c - 1e-9)
            m_way.back().p = m_nose;
        else
            m_way.push_back(Step{ m_c, m_nose });
        if (m_way.size() > 64 && m_c - m_way.front().c > 16.0)
            m_way.erase(m_way.begin(), m_way.begin() + 32);
        ride(s);
    }
    bool section(TrackHandStage &s, bool held) override
    {
        if (m_state == Coil)
        {
            bang(s);                                         // the drop it is coiled up for
            return true;
        }
        if (held == false)
            stop();
        return false;
    }

    /* ---- the light ---- */
    void light(const TrackHandStage &s, TrackHandFrame &f) override
    {
        if (m_state != Off)
        {
            trackHandOut(s, f, 0.0);
            const double beat = s.kick ? 1.0 - SNAKE_KICK * (1.0 - std::exp(-3.5 * trackHandFrac(s.b))) : 1.0 - 0.5 * SNAKE_KICK;
            const double coil = m_state == Coil ? trackHandClamp((s.b - m_go + 2.0) / 1.0) : 0.0;                // the last two beats: they are one light
            const double hot = m_state == Coil ? trackHandClamp((s.b - m_go + SNAKE_COILED) / SNAKE_COILED) : 0.0;
            double fade = 1.0;
            for (size_t k = 0; k < m_body.size(); k++, fade *= SNAKE_FADE)
            {
                const Body &q = m_body[k];
                if (q.lamp >= f.size() || s.lamps[q.lamp].on == false)
                    continue;
                TrackHandLight &l = f[q.lamp];
                l.aim = TrackHandLight::Motor;
                l.pan = int(trackHandClamp(q.pan, 0.0, 65535.0));
                l.tilt = int(trackHandClamp(q.tilt, 0.0, 65535.0));
                l.quick = 60.0;                              // (the way is reckoned out already)
                l.lit = true;                                // (there(): unseen on its way)
                l.pool = SNAKE_POOL;
                l.way = trackHandClamp(q.far1, 0.1, 1.2);
                l.l = (fade + (1.0 - fade) * coil) * (beat + (1.0 - beat) * hot) * q.lit * there(s.lamps[q.lamp], q);
                const double white = k == 0 ? SNAKE_WHITE : k == 1 ? SNAKE_WHITE / 3.0 : 0.0;
                l.colour = trackHandRoom(std::max(white * (1.0 - coil), coil * (0.25 + 0.6 * hot)));
            }
        }
        if (m_bang >= 0.0)
            burst(s, f);
    }

    double waits() const override { return m_state == Coil ? m_go : -1.0; }              // TRACK_APP_LANDDROP_R726
    bool instead(TrackHandStage &s) override { bang(s); return true; }

    void marks(const TrackHandStage &s, TrackHandMarks *m) const override
    {
        (void)s;
        m->words["state"] = m_state == Hand ? "hand" : m_state == Coil ? "coil" : "run";
        // the heads' places from the first to the last, and one between each two; and which of them are lit
        std::vector<double> way, lit;
        for (size_t k = 0; k < m_body.size(); k++)
        {
            const Spot p = at(m_body[k].c);
            if (k > 0)
            {
                const Spot q = at(0.5 * (m_body[k].c + m_body[k - 1].c));
                way.push_back(q.x / TRACK_AIM_WIDE);
                way.push_back(q.y / TRACK_AIM_LONG);
            }
            way.push_back(p.x / TRACK_AIM_WIDE);
            way.push_back(p.y / TRACK_AIM_LONG);
            lit.push_back(m_body[k].lit > 0.5 ? 1.0 : 0.0);
        }
        m->lists["way"] = way;
        m->lists["lit"] = lit;
    }

    /* (for a test) */
    int state() const { return m_state; }
    double goes() const { return m_go; }
    double banged() const { return m_bang; }
    struct Body                                              // one head
    {
        size_t lamp = 0;                                     // TrackHandStage::lamps' index
        int dmx = 0;
        double pan = 32768.0, tilt = 32768.0;                // where it is sent, 0 .. 65535
        double c = 0.0;                                      // where on the way it is (the way's clock)
        double lit = 0.0, far1 = 0.3;
        bool on = false;                                     // it is on the way (else it comes, unseen)
    };
    const std::vector<Body> &body() const { return m_body; }
    Spot nose() const { return m_nose; }
    double clock() const { return m_c; }
    Spot at(double c) const
    {
        if (m_way.empty())
            return m_nose;
        size_t hi = size_t(std::lower_bound(m_way.begin(), m_way.end(), c, [](const Step &a, double v) { return a.c < v; }) - m_way.begin());
        if (hi == 0)
            return m_way.front().p;
        if (hi >= m_way.size())
            return m_way.back().p;
        const Step &a = m_way[hi - 1], &b = m_way[hi];
        return mix(a.p, b.p, (c - a.c) / std::max(1e-9, b.c - a.c));
    }

private:
    struct Step { double c = 0.0; Spot p; };
    int m_state = Off, m_id = -1;
    Spot m_nose, m_want, m_to, m_from, m_home;               // the nose; his finger; the place it makes for; where the coil began, and its middle
    double m_vx = 0.0, m_vy = 0.0;                           // the nose, metres a beat
    double m_c = 0.0;                                        // the way's clock: beats, whatever the deck jumps to
    std::vector<Step> m_way;
    std::vector<Body> m_body;
    std::vector<Spot> m_been;                                // the last places it made for
    double m_turn = 0.0, m_pace = 1.6, m_sense = 1.0, m_since = 0.0;         // by itself: where it heads, metres a beat, which way round the room
    double m_go = -1.0, m_bang = -1.0, m_coil = 0.0, m_winds = 0.0;          // the drop; the burst; the coil: since when, and how far round
    double m_v0x = 0.0, m_v0y = 0.0;

    static double away(const Spot &a, const Spot &b) { return std::hypot(a.x - b.x, a.y - b.y); }
    static Spot mix(const Spot &a, const Spot &b, double t) { Spot o; o.x = a.x + (b.x - a.x) * t; o.y = a.y + (b.y - a.y) * t; return o; }
    static double smooth(double t) { t = trackHandClamp(t); return t * t * (3.0 - 2.0 * t); }
    static Spot off(const TrackHandVec &p)
    {
        // his finger on the map; never over the booth (as BOUNCE)
        Spot o;
        o.x = trackHandClamp(p.u / TRACK_HAND_WIDE, 0.012, 0.988) * TRACK_AIM_WIDE;
        o.y = trackHandClamp(p.v * TRACK_AIM_LONG, 1.575, 0.99 * TRACK_AIM_LONG);
        return o;
    }
    static Spot inside(Spot p)
    {
        p.x = trackHandClamp(p.x, SNAKE_LEFT, SNAKE_RIGHT);
        p.y = trackHandClamp(p.y, SNAKE_FRONT, SNAKE_REAR);
        return p;
    }

    /* ---- a head and its motors ---- */
    static bool aim(int dmx, const Spot &p, double pan0, double tilt0, double *pan, double *tilt, double *off1 = nullptr)
    {
        const TrackAimHead *h = trackAimHead(dmx);
        if (h == nullptr)
            return false;
        double x = p.x / TRACK_AIM_WIDE, y = p.y / TRACK_AIM_LONG;
        trackAimIn(&x, &y);
        const double ax = x - h->x - h->dx, ay = (y - h->y - h->dy) * TRACK_AIM_ASPECT;
        int p1 = 0, t1 = 0;
        if (trackHandAimOff(dmx, ax, ay, pan0, tilt0, &p1, &t1) == false)
            return false;
        *pan = p1;
        *tilt = t1;
        if (off1 != nullptr)
            *off1 = std::hypot(ax, ay);
        return true;
    }
    static bool sees(int dmx, const Spot &p) { return trackAimSees(dmx, p.x / TRACK_AIM_WIDE, p.y / TRACK_AIM_LONG); }
    static bool pillar(const Spot &p)
    {
        double x = p.x / TRACK_AIM_WIDE, y = p.y / TRACK_AIM_LONG;
        trackAimIn(&x, &y);
        for (int i = 0; i < 4; i++)
        {
            const double *box = trackAimRoom().pillars[i];
            if (x > box[0] - 0.03 && x < box[1] + 0.03 && y > box[2] - 0.025 && y < box[3] + 0.025)
                return true;
        }
        return trackSeenIn(trackSeenShelf(), x, y, 0.3);     // TRACK_APP_SHELF_R733
    }
    static double panOff(double a, double b) { return std::fabs(a - b) / 65536.0 * TRACK_AIM_PAN; }
    static double tiltOff(double a, double b) { return std::fabs(a - b) / 65536.0 * TRACK_AIM_TILT; }
    /** seconds from one aim to another */
    static double wayTakes(double pan, double tilt, double pan2, double tilt2) { return std::max(panOff(pan, pan2) / SNAKE_PAN, tiltOff(tilt, tilt2) / SNAKE_TILT); }
    static double wayTakes(const Body &q, const Spot &p)
    {
        double pan = 0.0, tilt = 0.0;
        return aim(q.dmx, p, q.pan, q.tilt, &pan, &tilt) ? wayTakes(q.pan, q.tilt, pan, tilt) : 9.0;
    }
    /** 0 on its way, 1 where it is sent: by its motors */
    static double there(const TrackHandLamp &p, const Body &q)
    {
        if (p.pan < 0.0)
            return 0.0;
        const double left = std::max(panOff(p.pan, q.pan) * std::min(1.0, 0.15 + 1.4 * q.far1), tiltOff(p.tilt, q.tilt));        // (close under the lamp a pan moves little light)
        return trackHandClamp(1.0 - (left - SNAKE_THERE) / SNAKE_COMES);
    }

    /* ---- where it begins ---- */
    void begin(const Spot &p)
    {
        m_nose = p;
        m_way.clear();
        m_body.clear();                                      // (order(), when the stage knows how the heads stand)
        m_been.clear();
        m_vx = m_vy = 0.0;
        m_bang = m_go = -1.0;
    }
    void order(const TrackHandStage &s)
    {
        // first the head whose light is there quickest; then from neighbour to neighbour, the shortest way through the rest of them
        std::vector<Body> all;
        for (size_t i = 0; i < s.lamps.size(); i++)
        {
            const TrackHandLamp &p = s.lamps[i];
            if (p.kind != TrackHandLamp::Heads || p.on == false || p.known == false || trackAimHead(p.dmx) == nullptr)
                continue;
            Body q;
            q.lamp = i;
            q.dmx = p.dmx;
            q.pan = p.pan >= 0.0 ? p.pan : 32768.0;
            q.tilt = p.tilt >= 0.0 ? p.tilt : 32768.0;
            q.c = m_c;
            all.push_back(q);
        }
        if (all.empty())
            return;
        std::vector<double> time;
        for (const Body &q : all)
            time.push_back(wayTakes(q, m_nose) + (sees(q.dmx, m_nose) ? 0.0 : 2.0));
        const size_t lead = size_t(std::min_element(time.begin(), time.end()) - time.begin());
        std::vector<size_t> rest, best;
        for (size_t i = 0; i < all.size(); i++)
            if (i != lead)
                rest.push_back(i);
        best = rest;
        double least = 1e18;
        int tries = 0;
        do
        {
            double cost = 0.0;
            size_t was = lead;
            for (size_t k = 0; k < rest.size() && cost < least; k++)
            {
                const TrackAimHead *a = trackAimHead(all[was].dmx), *b = trackAimHead(all[rest[k]].dmx);
                cost += std::hypot((a->x - b->x) * TRACK_AIM_WIDE, (a->y - b->y) * TRACK_AIM_LONG)
                      + 4.0 * std::max(0.0, time[rest[k]] - double(k + 1) * SNAKE_GAP * s.beat);         // (... and there when its turn comes)
                was = rest[k];
            }
            if (cost < least)
            {
                least = cost;
                best = rest;
            }
        }
        while (++tries < 5040 && std::next_permutation(rest.begin(), rest.end()));
        m_body.push_back(all[lead]);
        for (size_t i : best)
            m_body.push_back(all[i]);
    }

    /* ---- the nose ---- */
    void noses(TrackHandStage &s)
    {
        Spot to = m_nose;
        double turn = m_turn;
        if (m_state == Hand)
        {
            const double d = away(m_want, m_nose), go1 = std::min(d * (1.0 - std::exp(-16.0 * s.dt)), 16.0 * s.dt);
            to = d > 1e-6 ? mix(m_nose, m_want, go1 / d) : m_want;
        }
        else if (m_state == Coil)
            to = coils(s.b);
        else
            to = winds(s, &turn);
        // no faster than the first head's motors, once it is on the way
        double part = 1.0;
        if (m_body.empty() == false && m_body.front().on && m_state != Coil)
        {
            const Body &q = m_body.front();
            double pan = 0.0, tilt = 0.0;
            if (aim(q.dmx, to, q.pan, q.tilt, &pan, &tilt) && wayTakes(q.pan, q.tilt, pan, tilt) > s.dt && panOff(q.pan, pan) < 40.0)
            {
                double lo = 0.0, hi = 1.0;
                for (int i = 0; i < 7; i++)
                {
                    const double mid = 0.5 * (lo + hi);
                    if (aim(q.dmx, mix(m_nose, to, mid), q.pan, q.tilt, &pan, &tilt) && wayTakes(q.pan, q.tilt, pan, tilt) <= s.dt)
                        lo = mid;
                    else
                        hi = mid;
                }
                part = std::max(lo, 0.12);                   // (it never stands still for it)
            }
        }
        m_nose = mix(m_nose, to, part);
        m_turn += trackHandWrap(turn - m_turn) * part;
    }

    /* by itself: from place to place round the room, and it winds as it goes */
    void sets(TrackHandStage &s, double dx, double dy)
    {
        const double v = std::hypot(dx, dy);
        m_state = Run;
        m_go = -1.0;
        m_sense = s.dice() < 0.5 ? -1.0 : 1.0;
        Spot mid;
        mid.x = TRACK_AIM_WIDE / 2.0;
        mid.y = 0.55 * TRACK_AIM_LONG;
        if (v > 0.25)
        {
            m_turn = std::atan2(dy, dx);
            const double round = (m_nose.x - mid.x) * dy - (m_nose.y - mid.y) * dx;
            if (std::fabs(round) > 0.5)
                m_sense = round > 0.0 ? 1.0 : -1.0;          // the way round he went
        }
        else
            m_turn = std::atan2(mid.y - m_nose.y, mid.x - m_nose.x) + 2.0 * (s.dice() - 0.5);        // (it stood: out into the room)
        m_pace = v > 0.25 ? trackHandClamp(v, SNAKE_SLOW, SNAKE_QUICK) : 1.5;
        m_been.clear();
        m_to.x = m_want.x + 2.2 * std::cos(m_turn);          // first on the way he went
        m_to.y = m_want.y + 2.2 * std::sin(m_turn);
        m_to = inside(m_to);
        if (away(m_to, m_nose) < 1.2)
            next(s);
        m_since = m_c;
        s.logs.push_back("snake:runs:" + std::to_string(int(std::lround(10.0 * m_pace))));       // (tenths of a metre a beat)
    }
    void next(TrackHandStage &s)
    {
        // the next place: on round the room, not where it has just been, most of the heads can see the way there
        m_been.push_back(m_to);
        if (m_been.size() > 5)
            m_been.erase(m_been.begin());
        if (s.dice() < 0.18)
            m_sense = -m_sense;
        const double cx = TRACK_AIM_WIDE / 2.0, cy = 0.55 * TRACK_AIM_LONG, now = std::atan2(m_nose.y - cy, m_nose.x - cx);
        double least = 1e18;
        Spot best = m_to;
        for (int k = 0; k < 16; k++)
        {
            Spot p;
            p.x = SNAKE_LEFT + (SNAKE_RIGHT - SNAKE_LEFT) * s.dice();
            p.y = SNAKE_FRONT + (SNAKE_REAR - SNAKE_FRONT) * s.dice();
            const double d = away(p, m_nose);
            double cost = 0.5 * s.dice() + (d < 3.2 ? 1.2 * (3.2 - d) : d > 6.5 ? 0.6 * (d - 6.5) : 0.0);
            cost += 0.45 * std::fabs(trackHandWrap(std::atan2(p.y - m_nose.y, p.x - m_nose.x) - m_turn));
            cost += 0.40 * std::fabs(m_sense * trackHandWrap(std::atan2(p.y - cy, p.x - cx) - now) - 1.1);
            cost += trackSeenFloor(p.x, p.y) ? 0.0 : 2.5;    // TRACK_APP_SHELF_R733: where people are, not under the shelf or left of it
            for (const Spot &q : m_been)
                cost += 0.35 * std::max(0.0, 3.0 - away(p, q));
            for (int j = 1; j <= 4; j++)
                for (const Body &q : m_body)
                    cost += sees(q.dmx, mix(m_nose, p, j / 4.0)) ? 0.0 : 0.20;
            for (int j = 1; j <= 12; j++)
            {
                const Spot q = mix(m_nose, p, j / 12.0);
                cost += pillar(q) ? 0.5 : 0.0;                                           // round the pillars, and not close by under a lamp: its pan has to whip
                for (const Body &o : m_body)
                    cost += trackAimAway(o.dmx, q.x / TRACK_AIM_WIDE, q.y / TRACK_AIM_LONG) * TRACK_AIM_WIDE < 0.8 ? 0.12 : 0.0;
            }
            if (cost < least)
            {
                least = cost;
                best = p;
            }
        }
        m_to = best;
        m_since = m_c;
    }
    Spot winds(TrackHandStage &s, double *turn)
    {
        const double d = away(m_to, m_nose);
        if (d < 1.3 || m_c - m_since > 9.0)
            next(s);
        // it waits a little for one that falls back
        double late = 0.0;
        for (size_t k = 0; k < m_body.size(); k++)
            late = std::max(late, m_c - double(k) * SNAKE_GAP - m_body[k].c);
        double v = std::min(m_pace, SNAKE_MOST * s.beat) * (1.0 - 0.6 * trackHandClamp((late - 0.15) / 0.8));
        v *= 1.0 + 0.2 * std::cos(6.283185307179586 * s.b);                              // a push on every beat
        const double go1 = v * s.db;
        const double wind = SNAKE_WINDS * std::cos(6.283185307179586 * s.b / SNAKE_WINDS_OVER) * trackHandClamp((d - 0.8) / 1.5);
        const double most = go1 / SNAKE_ROUND, need = trackHandWrap(std::atan2(m_to.y - m_nose.y, m_to.x - m_nose.x) + wind - m_turn);
        *turn = m_turn + trackHandClamp(need, -most, most);
        Spot p;
        p.x = m_nose.x + go1 * std::cos(*turn);
        p.y = m_nose.y + go1 * std::sin(*turn);
        if (m_nose.y >= SNAKE_FRONT && m_nose.x >= SNAKE_LEFT && m_nose.x <= SNAKE_RIGHT && m_nose.y <= SNAKE_REAR)
            return inside(p);
        const Spot in = inside(p);                           // (he let go outside of it: it comes in gently)
        return mix(p, in, trackHandClamp(2.0 * s.db));
    }

    /* ---- the drop ---- */
    void drop(TrackHandStage &s)
    {
        if (m_state == Run && back < 0.0 && s.nears(SNAKE_LEAST))                          // (given back: it is over before that)
        {
            coil(s, s.drop);
            s.logs.push_back("snake:waits:drop");
        }
        else if (m_state == Coil && s.drop < 1e8 && std::fabs(s.drop - m_go) > 0.5 && m_go - s.b > 0.6)
        {
            // the DJ's loop or jump: the drop is somewhere else now
            if (s.nears(SNAKE_LEAST, TRACK_HAND_TO_DROP + 1.0))
                coil(s, s.drop);
            else if (s.drop - s.b > TRACK_HAND_TO_DROP)
            {
                m_state = Run;
                m_go = -1.0;
                m_turn = std::atan2(m_vy, m_vx);
                next(s);
            }
        }
    }
    void coil(TrackHandStage &s, double to)
    {
        // the place all of them can see and reach, and the way there: round it, closer and closer
        m_state = Coil;
        m_go = to;
        m_coil = s.b;
        m_from = m_nose;
        m_v0x = m_vx;
        m_v0y = m_vy;
        const double v = std::max(1.0, std::hypot(m_vx, m_vy)), time = std::max(0.3, coiled() - s.b), wanted = trackHandClamp(0.36 * v * time, 0.0, 2.6);
        double least = 1e18;
        for (double x = 1.4; x < TRACK_AIM_WIDE - 1.2; x += 0.6)
            for (double y = 3.0; y < TRACK_AIM_LONG - 1.6; y += 0.6)
            {
                Spot p;
                p.x = x;
                p.y = y;
                const double d = away(p, m_nose);
                double cost = 0.6 * std::fabs(d - wanted) + 0.08 * std::hypot(x - TRACK_AIM_WIDE / 2.0, y - TRACK_AIM_LONG / 2.0);
                // (ahead of it, a little to the side: it curls in)
                if (d > 0.3)
                    cost += 0.25 * std::fabs(std::fabs(trackHandWrap(std::atan2(p.y - m_nose.y, p.x - m_nose.x) - std::atan2(m_vy, m_vx))) - (time > 2.5 ? 1.3 : 0.0));
                for (int j = 0; j < 8; j++)                  // (never on a pillar, and the coil round it not through one)
                {
                    Spot q;
                    q.x = p.x + 0.5 * std::cos(0.785398 * j);
                    q.y = p.y + 0.5 * std::sin(0.785398 * j);
                    cost += pillar(q) ? 1.5 : 0.0;
                }
                for (const Body &q : m_body)
                {
                    cost += sees(q.dmx, p) ? 0.0 : 3.0;
                    if (time < 3.0)
                        cost += 1.5 * std::max(0.0, wayTakes(q, p) / s.beat - std::max(0.3, to - SNAKE_COILED - s.b));
                }
                if (cost < least)
                {
                    least = cost;
                    m_home = p;
                }
            }
        const double r = std::max(0.4, away(m_home, m_nose)), side = (m_nose.x - m_home.x) * m_vy - (m_nose.y - m_home.y) * m_vx;
        m_winds = time < 2.5 ? 0.0 : (side < 0.0 ? -1.0 : 1.0) * trackHandClamp(2.0 * (v * time / r - 1.0), 0.0, 9.0);
    }
    double coiled() const { return m_go - SNAKE_COILED - 0.6; }              // the nose is there a little before the others
    Spot coils(double b) const
    {
        const double time = std::max(0.3, coiled() - m_coil), t = trackHandClamp((b - m_coil) / time);
        const double r0 = away(m_from, m_home), a = std::atan2(m_from.y - m_home.y, m_from.x - m_home.x) + m_winds * (1.6 * t - 0.6 * t * t), r = r0 * (1.0 - smooth(t));
        const double soft = std::min(time, 2.0), u = trackHandClamp((b - m_coil) / soft), slip = soft * u * (1.0 - u) * (1.0 - u);        // ... from the way and the speed it had
        const double turns = r0 * 1.6 * m_winds / time, a0 = std::atan2(m_from.y - m_home.y, m_from.x - m_home.x);
        Spot p;
        p.x = m_home.x + r * std::cos(a) + (m_v0x + turns * std::sin(a0)) * slip;
        p.y = m_home.y + r * std::sin(a) + (m_v0y - turns * std::cos(a0)) * slip;
        p.x = trackHandClamp(p.x, std::min(SNAKE_LEFT, m_from.x), std::max(SNAKE_RIGHT, m_from.x));
        p.y = trackHandClamp(p.y, std::min(SNAKE_FRONT, m_from.y), std::max(SNAKE_REAR, m_from.y));
        return p;
    }

    /* ---- the body ---- */
    void ride(const TrackHandStage &s)
    {
        double gap = SNAKE_GAP;
        if (m_state == Coil)                                 // it draws together
        {
            const double from = std::max(m_coil, m_go - 6.5), till = m_go - SNAKE_COILED - 0.35;
            gap *= till > from ? 1.0 - smooth((s.b - from) / (till - from)) : 0.0;
        }
        double before = m_c;
        for (size_t k = 0; k < m_body.size(); k++)
        {
            Body &q = m_body[k];
            const double want = k == 0 ? m_c : std::min(m_c - double(k) * gap, before - 0.7 * gap);
            bool seen = true;
            if (q.on)
                follow(q, want, s);
            else
                comes(q, std::max(want, m_way.front().c), s);
            // a pillar stands in the way (or does in a moment: it is out before its light jumps to it): dark, where another can see the place (TRACK_APP_SHELF_R733: was two)
            for (int j = 0; j < 2 && seen; j++)
            {
                const Spot p = at(q.c + 0.14 * j);
                if (sees(q.dmx, p))
                    continue;
                int others = 0;
                for (const Body &o : m_body)
                    others += sees(o.dmx, p) ? 1 : 0;
                seen = others < 1;
            }
            const double to = q.on && seen ? 1.0 : 0.0;
            q.lit += trackHandClamp(to - q.lit, -s.dt / 0.05, s.dt / 0.08);
            before = q.c;
        }
    }
    /** along the way, as far as its motors get in this frame */
    void follow(Body &q, double want, const TrackHandStage &s)
    {
        if (m_state == Coil && s.dt > 0.0)
        {
            // no time to go all the way round: straight to the place, unseen
            const double time = (m_go - SNAKE_COILED - s.b) * s.beat, need = wayTakes(q, m_home);
            if (need > 0.12 && time < need + 0.10 && m_way.back().c - q.c > 0.3)
            {
                q.on = false;
                return comes(q, want, s);
            }
        }
        want = std::min(want, m_way.back().c);
        double pan = q.pan, tilt = q.tilt, far1 = q.far1;
        if (want < q.c)
            want = q.c;
        const double most = std::min(want, q.c + std::max(3.0 * s.db, 0.02));             // (it closes up at three times the pace at most)
        if (aim(q.dmx, at(most), q.pan, q.tilt, &pan, &tilt, &far1) == false)
            return;
        if (wayTakes(q.pan, q.tilt, pan, tilt) <= s.dt)
        {
            q.pan = pan;
            q.tilt = tilt;
            q.far1 = far1;
            q.c = most;
            return;
        }
        if (wayTakes(q.pan, q.tilt, pan, tilt) > 0.25 && panOff(q.pan, pan) + tiltOff(q.tilt, tilt) > 40.0)
        {
            q.on = false;                                    // the end of its pan: it has to go all the way back, unseen
            return;
        }
        double lo = 0.0, hi = 1.0;
        for (int i = 0; i < 7; i++)
        {
            const double mid = 0.5 * (lo + hi);
            if (aim(q.dmx, at(q.c + mid * (most - q.c)), q.pan, q.tilt, &pan, &tilt) && wayTakes(q.pan, q.tilt, pan, tilt) <= s.dt)
                lo = mid;
            else
                hi = mid;
        }
        q.c += lo * (most - q.c);
        aim(q.dmx, at(q.c), q.pan, q.tilt, &pan, &tilt, &q.far1);
        turns(q, pan, tilt, s.dt);
        if (lo <= 0.0)                                       // (a corner of its aim: on towards it, however little)
        {
            aim(q.dmx, at(most), q.pan, q.tilt, &pan, &tilt);
            turns(q, pan, tilt, s.dt);
        }
    }
    static void turns(Body &q, double pan, double tilt, double dt)
    {
        const double p = SNAKE_PAN * dt / TRACK_AIM_PAN * 65536.0, t = SNAKE_TILT * dt / TRACK_AIM_TILT * 65536.0;
        q.pan += trackHandClamp(pan - q.pan, -p, p);
        q.tilt += trackHandClamp(tilt - q.tilt, -t, t);
    }
    /** from somewhere else, unseen: to the first place on the way where it is before the snake, and there it waits for its turn */
    void comes(Body &q, double want, const TrackHandStage &s)
    {
        double meets = want, pan = q.pan, tilt = q.tilt;
        const double last = m_way.back().c;
        const bool hurry = m_state == Coil && (m_go - s.b) * s.beat < wayTakes(q, m_home) + (SNAKE_COILED + 0.6) * s.beat;
        if (hurry)
            meets = last;
        else
            for (int i = 0; i <= 8; i++)
            {
                meets = want + (last - want) * i / 8.0;
                if (wayTakes(q, at(meets)) <= (meets - want) * s.beat + 0.02)
                    break;
            }
        if (hurry ? aim(q.dmx, m_home, q.pan, q.tilt, &pan, &tilt, &q.far1) : aim(q.dmx, at(meets), q.pan, q.tilt, &pan, &tilt, &q.far1))
        {
            const double left = wayTakes(q.pan, q.tilt, pan, tilt);
            turns(q, pan, tilt, 1.15 * s.dt);                // (still under CONTROL's own)
            q.c = meets;
            if (left < 0.03 && (meets <= want + 0.06 || (hurry && away(at(last), m_home) < 0.4)))
                q.on = true;
        }
    }

    /* ---- the burst, as PILLAR's: out from the place; each lamp is dark until it is there ---- */
    void bang(TrackHandStage &s)
    {
        const Spot p = m_state == Coil && s.b > m_go - 1.2 ? m_home : m_nose;
        stop();
        m_bang = s.b;
        m_at.u = p.x / TRACK_AIM_WIDE * TRACK_HAND_WIDE;
        m_at.v = p.y / TRACK_AIM_LONG;
        m_reach = 0.3;
        for (const TrackHandLamp &l : s.lamps)
            m_reach = std::max(m_reach, std::hypot(l.u - m_at.u, l.v - m_at.v));
        s.ring(m_at, 1.0);
        s.logs.push_back("snake:burst");
    }
    void burst(const TrackHandStage &s, TrackHandFrame &f) const
    {
        const double x = s.b - m_bang;
        for (size_t i = 0; i < f.size(); i++)
        {
            const TrackHandLamp &p = s.lamps[i];
            if (x < 1.0)
                f[i].m = 0.0;                                // (never both laser types)
            if (p.on == false || p.kind == TrackHandLamp::Laser || p.kind == TrackHandLamp::Bars)
                continue;
            const double y = x - std::hypot(p.u - m_at.u, p.v - m_at.v) / m_reach * SNAKE_BURST;
            if (y >= 0.0)
                trackHandRaise(f[i], std::exp(-(p.kind == TrackHandLamp::Heads ? 1.0 : 2.2) * SNAKE_BURST_FALL * y),
                               p.kind == TrackHandLamp::Strobes ? trackHandOther() : trackHandRoom(0.6 * std::exp(-2.0 * y)));
        }
        if (x < 1.0)
            for (const TrackHandBeam &q : s.beams)
            {
                const double du = m_at.u < q.u0 ? q.u0 - m_at.u : m_at.u > q.u1 ? m_at.u - q.u1 : 0.0;
                if (s.lamps[size_t(q.lamp)].on && x >= std::hypot(du, q.v - m_at.v) / m_reach * SNAKE_BURST)
                    trackHandLight(f[size_t(q.lamp)], q.eye, q.eye % 2 ? TrackBeamOther : TrackBeamRoom);
            }
    }
    TrackHandVec m_at;                                       // the burst: from where, and how far the furthest lamp hangs from it
    double m_reach = 0.75;
};

#endif // TRACKSNAKE_H
