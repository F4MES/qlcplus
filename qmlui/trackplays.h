/*
  Q Light Controller Plus - TRACK
  trackplays.h

  TRACK_APP_HANDS_R714: TWO FINGERS, LASER, HARP, ROULETTE, FIRE and SWING, as the approved mockup plays them (r24/src9/hands.js),
  in the frame of trackhands.h. Where the mockup reckoned with another room than the real one it says so. BOUNCE and SPIN:
  trackhands2.h.

  WHAT A RIG MAY WANT TURNED stands first, one name each. The log has the same words (sig:control:hand:SWING ...), so that what he
  says about a night can be found and turned quickly.
  Plain C++17 / C++20, no Qt.
*/

#ifndef TRACKPLAYS_H
#define TRACKPLAYS_H


#include <algorithm>
#include <cmath>
#include <vector>
#include <utility>
#include <cstdlib>
#include "trackhands.h"

/* ---- SWING ---- */
#define SWING_MOST          41.0     // degrees to each side: what the motors can do in two beats at 122 (faster music: less, see SWING_MOTOR)
#define SWING_MOTOR         0.98     // ... of the tilt's speed (TRACK_HAND_TILT)
#define SWING_EVEN_LEAST    22.0     // it never dies out: it settles to an even swing between these
#define SWING_EVEN_MOST     33.0
#define SWING_FALLS         0.87     // each swing is this much of the one before, until it is even
#define SWING_HAND          0.167    // how far his finger has to pull for how much (room lengths; smaller = it answers more)
#define SWING_POOL          0.9      // the beams, metres on the floor ...
#define SWING_POOL_WAY      0.06     // ... reckoned at this distance, room widths: one zoom all the way over and back
#define SWING_LOW           0.75     // the heads' light between the ends
#define SWING_STROBE_FALL   2.6      // the hit on the side they reach: how fast it goes, a beat

/* ---- ROULETTE ---- */
#define ROULETTE_PUSH       0.30     // room lengths a beat: a slower let-go is no push
#define ROULETTE_HARD       1.4      // ... from here it runs a bar longer
#define ROULETTE_SHORT      8.5      // beats it runs at least, and to the next 1 from there
#define ROULETTE_LONG       13.0
#define ROULETTE_LEAST      6.2          // ... its last clicks take so long
#define ROULETTE_QUICK      2.6          // ... (before a drop: only the last of them)
#define ROULETTE_TO_DROP    17.0         // ... and a drop this near is what it stops on
#define ROULETTE_GO         2.6      // beats before the stop: a head the wheel is done with sets out for the guest, dark
#define ROULETTE_GO_ALL     1.3      // ... and all of them
#define ROULETTE_POOL       1.36     // a head's light on the floor right under it, metres
#define ROULETTE_GUEST      0.76     // ... and all seven on the guest
#define ROULETTE_SEEN       5        // it stops where at least so many of the heads can see, if there is such a place
#define ROULETTE_WARM       0xFFDCAEu            // light on people, as on a screen (CONTROL_WARM is the same as it goes out on the DMX)
/* where a guest may be: free floor and tables, x, y of the room */
#define ROULETTE_PLACES     { 0.12, 0.42 }, { 0.62, 0.45 }, { 0.86, 0.50 }, { 0.60, 0.72 }, { 0.14, 0.62 }, { 0.55, 0.28 }, { 0.84, 0.24 }, \
                            { 0.14, 0.86 }, { 0.60, 0.90 }, { 0.90, 0.68 }, { 0.30, 0.22 }

/* ---- HARP ---- */
#define HARP_GLOW           0.08     // the heads under the strings
#define HARP_POOL           1.36
#define HARP_FINGER         0.013    // how far from a string (room lengths) his finger still holds it: the strings are 0.0106 apart
#define HARP_FULL           0.35     // beats a string stands, then it flutters (on quarters of a beat) ...
#define HARP_LIFE           0.9      // ... this long in all, a light touch
#define HARP_LIFE_HARD      1.5      // ... and so much more for a hard one
#define HARP_CHORD          3.0      // beats the chord rings on the 1 ...
#define HARP_HOMES          0.5      // ... the last of them dark: the bars' mirrors go back to the engine's figure

/* ---- FIRE ---- */
#define FIRE_HEATS          0.19     // heat for a room length of rubbing (nine beats of a brisk thumb to white)
#define FIRE_FASTEST        1.6      // room lengths a beat: rubbing faster than this heats no faster
#define FIRE_COOLS          0.035    // a beat, with the finger on
#define FIRE_COOLS_OFF      0.13     // ... and off
#define FIRE_GLOW           0.40     // the heads' light when it is cold (the mockup had 0.28: on a real lamp a dark red at that is next to nothing)
#define FIRE_SWAY           12.0     // degrees the flames sway to each side when cold, and this much more when white
#define FIRE_BREATH         0.5      // beats of black before the bang
#define FIRE_RINGS          4.0      // beats the bang rings
#define FIRE_COLOURS        { 0x3A0602u, 0x8A1406u, 0xE03010u, 0xFF7A1Au, 0xFFC04Au, 0xFFECC0u }        // dark red to white, as on a screen
#define FIRE_BEAM_RED       0.45     // the lasers' fixed colours: red up to this heat ...
#define FIRE_BEAM_ORANGE    0.80     // ... orange up to this, then white

/* ---- LASER ---- (only his finger, live: Tobias 12-25, "det skal rent og skaer vaere live") */
#define LASER_BEAMS         4        // the beams under his finger
#define LASER_TAIL          0.22     // beats a beam he has passed stands ...
#define LASER_LEAST         0.10     // ... and seconds at least: a quick stroke leaves no gaps, and nothing is older than a quarter of a beat
#define LASER_STILL         0.0025   // room lengths: a finger that trembles does not move them
#define LASER_OFF           0.5      // a lift this close to the 1 (beats) waits for the next one: between two strokes nothing of the engine's flashes
#define LASER_HOMES         1.0      // ... and so many beats before it the bars' mirrors go back to the engine's figure, in the dark: not on the 1, lit
#define LASER_SIDE          0.15     // the finger this far to the side (room widths) of where it went down: the bars still stand flat ...
#define LASER_SIDE_FULL     0.35     // ... and this much further out: tipped up all the way (CONTROL_LASER_RISE in trackcontrol3.cpp says how far that is)
#define LASER_KNOB          1.0      // seconds a controller's knob stands still: the finger is off

/* ---- TWO FINGERS ---- */
#define TWO_PINCH           0.17     // room lengths between the fingers: closer than this it is a point, and bursts
#define TWO_POINT           0.06     // ... here it is all white ...
#define TWO_WALL            0.30     // ... and this much further apart not at all
#define TWO_TURNS           0.25     // radians a beat: a turn that is let go in it goes on ...
#define TWO_TURNS_FAST      0.55     // ... half round in one bar from here, else in two
#define TWO_TURNS_SETTLE    2.0      // beats the heads take to their places on a line that goes on turning
#define TWO_TURNS_LONG      0.60     // ... and it is no longer than this then, room lengths (the room is 0.625 across)
#define TWO_POOL            1.13     // the beams of the wall, metres on the floor
#define TWO_POOL_POINT      0.51     // ... and of the point
#define TWO_LOW             0.78     // between the kicks
#define TWO_BURST_WAY       1.1      // room lengths the beams run out
#define TWO_BOOTH           { 0.236, 0.771, 0.09 }       // the DJ's: x from, x to, and the light stays behind this y

struct TrackHandHit { double t = 0.0, v = 0.0; TrackHandVec d; };
inline TrackHandVec trackHandLess(const TrackHandVec &a, const TrackHandVec &b) { TrackHandVec o; o.u = a.u - b.u; o.v = a.v - b.v; return o; }
inline TrackHandVec trackHandPlace(double u, double v) { TrackHandVec o; o.u = u; o.v = v; return o; }
inline TrackHandVec trackHandHangs(const TrackHandLamp &p) { return trackHandPlace(p.u, p.v); }
inline TrackHandVec trackHandMiddle() { return trackHandPlace(TRACK_HAND_WIDE / 2.0, 0.5); }

/* =====================================================================
 *  SWING: he takes hold of all seven beams, pulls them to one side, lets go: a bell. Its ends fall on the 1 and the 3
 * ===================================================================== */
class TrackSwing : public TrackHand
{
public:
    const char *name() const override { return "SWING"; }
    bool runs() const override { return m_on; }
    void stop() override { m_on = m_held = false; m_off = -1.0; m_run = false; m_hits.clear(); m_a = m_s = TrackHandVec(); m_even = 0.0; }

    void down(TrackHandFinger &f, TrackHandStage &) override
    {
        if (m_on == false)
            stop();
        m_on = m_held = true;
        m_id = f.id;
        m_s0 = m_s;
        m_off = -1.0;
        m_run = false;
        m_even = 0.0;
    }
    void move(TrackHandFinger &f, TrackHandStage &) override
    {
        if (m_on == false || m_held == false || f.id != m_id)
            return;
        TrackHandVec pull = trackHandLess(f.p, f.p0);
        pull.u += m_s0.u;
        pull.v += m_s0.v;
        const double l = trackHandLong(pull);
        m_a = l < 1e-6 ? TrackHandVec() : trackHandTimes(pull, std::min(SWING_MOST, std::atan(l / SWING_HAND) * 57.29577951308232) / l);
        m_s = bob(m_a);
    }
    void up(TrackHandFinger &f, TrackHandStage &s) override
    {
        if (m_on == false || m_held == false || f.id != m_id)
            return;
        m_held = false;
        const double r = trackHandLong(m_a), fast = trackHandLong(f.speed);
        if (f.gone || (r < 9.0 && fast < 0.18))
        {
            m_off = s.next1();                   // let go in the middle: the room is back on the 1
            return;
        }
        TrackHandVec d;
        double most = 0.0;
        if (fast > 0.35 || r < 1e-3)                             // (TRACK_APP_FIX_R716: ... or no lean at all: there is only the way his finger goes)
        {
            d = trackHandTimes(f.speed, 1.0 / fast);             // a push: that way, as far as it was hard
            most = trackHandClamp(20.0 + fast * 24.0, 20.0, SWING_MOST);
        }
        else
        {
            d = trackHandTimes(m_a, -1.0 / r);                   // let go out at the side: over to the other
            most = r * 0.97;
        }
        // the first end it can reach: a 1 or a 3, with the time the motors need
        const double to = std::ceil((s.b + 1.35) / 2.0) * 2.0, time = (to - s.b) * s.beat, along = m_a.u * d.u + m_a.v * d.v;
        most = std::min(most, std::max(16.0, along + TRACK_HAND_TILT * SWING_MOTOR * time * 0.73));
        m_run = true;
        m_from = s.b;
        m_to = to;
        m_p = m_a;
        m_q = trackHandTimes(d, most);
        s.logs.push_back("swing:" + std::to_string(int(most)));
    }
    void tick(TrackHandStage &s) override
    {
        if (m_on == false)
            return;
        if (m_off >= 0.0 && s.b >= m_off)
        {
            stop();
            s.land = TrackHandStage::RoomLanding;
            return;
        }
        if (m_held || m_run == false)
            return;
        while (s.b >= m_to)
        {
            const double a = std::max(1.0, trackHandLong(m_q));
            TrackHandHit h;
            h.t = m_to;
            h.d = trackHandTimes(m_q, 1.0 / a);
            h.v = trackHandClamp(a / 34.0, 0.4, 1.0);
            m_hits.push_back(h);
            if (m_hits.size() > 4)
                m_hits.erase(m_hits.begin());
            // it does not die out: an even swing until he ends it, or the section does (Tobias 12-25)
            if (m_even <= 0.0)
                m_even = trackHandClamp(a * 0.82, SWING_EVEN_LEAST, SWING_EVEN_MOST);
            const double next = std::min(std::max(m_even, a * SWING_FALLS), TRACK_HAND_TILT * SWING_MOTOR * s.beat * 0.73);
            m_p = m_q;
            m_q = trackHandTimes(m_q, -next / a);
            m_from = m_to;
            m_to += 2.0;
        }
        const double x = trackHandSoft((s.b - m_from) / (m_to - m_from));
        m_a.u = m_p.u + (m_q.u - m_p.u) * x;
        m_a.v = m_p.v + (m_q.v - m_p.v) * x;
        m_s = bob(m_a);
    }
    void light(const TrackHandStage &s, TrackHandFrame &f) override
    {
        if (m_on == false)
            return;
        trackHandOut(s, f, 0.0);
        const double pull = trackHandClamp(trackHandLong(m_s) / 0.14);
        const double k = m_hits.empty() ? 0.0 : std::exp(-1.6 * (s.b - m_hits.back().t));
        for (size_t i = 0; i < f.size(); i++)
        {
            const TrackHandLamp &p = s.lamps[i];
            if (p.on == false)
                continue;
            if (p.kind == TrackHandLamp::Heads)
            {
                f[i].l = m_held ? 0.5 + 0.5 * pull : SWING_LOW + (1.0 - SWING_LOW) * k;
                f[i].colour = trackHandRoom(m_held ? 0.5 * pull * pull : 0.55 * k);
                f[i].aim = TrackHandLight::Lean;
                f[i].at = m_a;
                f[i].quick = 40.0;
                f[i].pool = SWING_POOL;
                f[i].way = SWING_POOL_WAY;
            }
            for (const TrackHandHit &h : m_hits)
            {
                const double x = s.b - h.t;
                if (x > 2.0)
                    continue;
                if (p.kind == TrackHandLamp::Strobes || p.kind == TrackHandLamp::Minis)
                    trackHandRaise(f[i], side(trackHandHangs(p), h.d) * h.v * std::exp(-SWING_STROBE_FALL * x), p.kind == TrackHandLamp::Strobes ? trackHandOther() : trackHandRoom());
            }
        }
        for (const TrackHandHit &h : m_hits)
            if (s.b - h.t < 0.3 + 0.35 * h.v)
                for (const TrackHandBeam &q : s.beams)
                    if (s.lamps[size_t(q.lamp)].on && side(trackHandPlace(s.lamps[size_t(q.lamp)].u, q.v), h.d) > 0.3)
                        trackHandLight(f[size_t(q.lamp)], q.eye, TrackBeamRoom);
    }
    void marks(const TrackHandStage &, TrackHandMarks *m) const override
    {
        TrackHandVec p = trackHandMiddle();
        p.u += m_s.u;
        p.v += m_s.v;
        m->place("x", "y", p);
        m->numbers["held"] = m_held ? 1.0 : 0.0;
    }
    /** a controller's button, tapped in time: a push the way it goes, or to the side when it hangs still */
    void push(TrackHandStage &s)
    {
        TrackHandFinger f;
        f.id = -1;
        const bool stands = m_on == false || m_run == false;
        f.speed.u = stands || (m_q.u - m_p.u) >= 0.0 ? 0.8 : -0.8;
        down(f, s);
        up(f, s);
    }
    TrackHandVec leans() const { return m_a; }
    const std::vector<TrackHandHit> &hits() const { return m_hits; }

private:
    static TrackHandVec bob(const TrackHandVec &a)
    {
        const double l = trackHandLong(a);
        return l < 1e-6 ? TrackHandVec() : trackHandTimes(a, SWING_HAND * std::tan(l / 57.29577951308232) / l);
    }
    static double side(const TrackHandVec &p, const TrackHandVec &d)
    {
        const TrackHandVec o = trackHandLess(p, trackHandMiddle());
        return trackHandClamp((o.u * d.u + o.v * d.v - 0.03) / 0.12);
    }
    bool m_on = false, m_held = false, m_run = false;
    int m_id = 0;
    TrackHandVec m_a, m_s, m_s0;         // the lean, degrees; where the bob is under his finger; ... when he took hold
    TrackHandVec m_p, m_q;               // this swing: from, to
    double m_from = 0.0, m_to = 0.0, m_even = 0.0, m_off = -1.0;
    std::vector<TrackHandHit> m_hits;
};

/* =====================================================================
 *  ROULETTE: one light runs from lamp to lamp round the room, slower and slower, on the beat, and stops on somebody on the 1
 * ===================================================================== */
class TrackRoulette : public TrackHand
{
public:
    enum State { Off = 0, Hand, Run, Win, Stay };
    const char *name() const override { return "ROULETTE"; }
    bool runs() const override { return m_state != Off; }
    bool goesOn() const override { return m_state == Run || m_state == Win; }
    bool finishes() const override { return m_state == Run; }         // TRACK_APP_NEWPLAY_R725
    void stop() override { m_state = Off; m_off = -1.0; m_trail.clear(); m_told = false; }

    void down(TrackHandFinger &f, TrackHandStage &s) override
    {
        if (m_state == Win)
        {
            m_off = s.next1(0.2);                // a tap on the guest: the room is back on the 1
            f.tag = 1;
            return;
        }
        if (m_state == Run)
        {
            f.tag = 2;
            return;
        }
        ring(s);
        if (m_ring.size() < 2)
            return;
        stop();
        m_state = Hand;
        m_id = f.id;
        m_at = closest(s, f.p);
        m_trail.push_back(std::make_pair(s.b, m_at));
    }
    void move(TrackHandFinger &f, TrackHandStage &s) override
    {
        if (m_state != Hand || f.id != m_id)
            return;
        const int n = closest(s, f.p);
        if (n == m_at)
            return;
        m_at = n;
        m_trail.push_back(std::make_pair(s.b, n));
        if (m_trail.size() > 8)
            m_trail.erase(m_trail.begin());
    }
    void up(TrackHandFinger &f, TrackHandStage &s) override
    {
        if (f.tag == 1)
            return;
        if (f.tag == 2)
        {
            // his secret: a tap on a table while it runs, and there it stops
            if (m_state == Run && f.gone == false && m_end - s.b > ROULETTE_GO)
            {
                goal(s, f.p);
                m_told = true;
                s.logs.push_back("roulette:told");
            }
            return;
        }
        if (m_state != Hand || f.id != m_id)
            return;
        const double fast = trackHandLong(f.speed);
        if (fast < ROULETTE_PUSH || f.gone)
        {
            m_state = Stay;
            m_off = s.next1(0.2);
            return;
        }
        const TrackHandVec c = trackHandLess(f.p, trackHandMiddle());
        push(s, c.u * f.speed.v - c.v * f.speed.u >= 0.0 ? 1 : -1, fast);
    }
    /** a push; also a controller's button (its own strength) */
    void push(TrackHandStage &s, int way, double fast)
    {
        if (m_state == Win)
        {
            m_off = s.next1(0.2);
            return;
        }
        ring(s);
        if (m_state == Run || m_ring.size() < 2)
            return;
        m_trail.clear();
        m_way = way;
        m_told = false;
        m_off = -1.0;
        // two to four bars; where the section ends first it stops a bar before that
        m_end = s.next1(fast > ROULETTE_HARD ? ROULETTE_LONG : ROULETTE_SHORT);
        m_drop = s.nears(ROULETTE_QUICK, ROULETTE_TO_DROP);      // TRACK_APP_LANDDROP_R726: a drop it can reach is what it stops on
        if (m_drop)
            m_end = s.drop;
        else if (m_end > s.end - 4.0 && s.end - 4.0 - s.b >= ROULETTE_LEAST)
            m_end = s.end - 4.0;
        // the wheel's own clicks, counted back from the 1 it stops on: 2, 1, 1, then halves, quarters, eighths
        m_t.assign(1, m_end);
        double x = m_end;
        static const double gaps[] = { 2.0, 1.0, 1.0, 0.5, 0.5, 0.5, 0.5 };
        for (double g : gaps)
            if (m_drop == false || x - g > s.b + 0.05)
                m_t.push_back(x -= g);
        while (x - 0.25 > std::max(s.b + 0.05, m_end - 10.0))
            m_t.push_back(x -= 0.25);
        while (x - 0.125 > s.b + 0.05)
            m_t.push_back(x -= 0.125);
        std::reverse(m_t.begin(), m_t.end());
        static const double free[][2] = { ROULETTE_PLACES };
        const int count = int(sizeof(free) / sizeof(free[0]));
        // (somebody most of the heads can see: there are pillars)
        std::vector<int> good;
        for (int least = ROULETTE_SEEN; good.empty(); least--)
            for (int k = 0; k < count; k++)
                if (least <= 0 || !s.sees || s.sees(trackHandPlace(free[k][0] * TRACK_HAND_WIDE, free[k][1])) >= least)
                    good.push_back(k);
        const int n = good[size_t(std::min(int(good.size()) - 1, int(s.dice() * double(good.size()))))];
        m_state = Run;
        goal(s, trackHandPlace(free[n][0] * TRACK_HAND_WIDE, free[n][1]));
        s.logs.push_back("roulette:runs:" + std::to_string(int(std::ceil(m_end - s.b))));
    }
    void tick(TrackHandStage &s) override
    {
        if (m_state == Run && s.b >= m_end)
        {
            m_state = Win;
            if (m_drop)
                m_off = m_end + 4.0;             // TRACK_APP_LANDDROP_R726: the drop has its room; the guest has the heads for a bar
            s.ring(m_goal, 1.2);
            s.logs.push_back(m_drop ? "roulette:stops:drop" : "roulette:stops");
        }
        if (m_off >= 0.0 && s.b >= m_off && (m_state == Win || m_state == Stay))
        {
            const bool lit = m_state == Win && m_drop;           // (the room is lit already: nothing lands)
            stop();
            if (lit == false)
                s.land = TrackHandStage::RoomLanding;
        }
    }
    void light(const TrackHandStage &s, TrackHandFrame &f) override
    {
        if (m_state == Off)
            return;
        if (m_state != Win || m_drop == false)
            trackHandOut(s, f, 0.0);
        const double left = m_end - s.b;
        for (size_t i = 0; i < f.size(); i++)
            if (s.lamps[i].kind == TrackHandLamp::Heads)
            {
                f[i].m = 0.0;
                f[i].aim = TrackHandLight::Lean;         // straight down: each lights the floor under it
                f[i].lit = true;
                f[i].pool = ROULETTE_POOL;
                f[i].way = 0.0;
            }
        if (m_state == Hand || m_state == Stay)
        {
            for (size_t j = 0; j < m_trail.size(); j++)
                put(s, f, m_trail[j].second, j + 1 == m_trail.size() ? 1.0 : 0.7 * std::exp(-2.2 * (s.b - m_trail[j + 1].first)));
            return;
        }
        if (m_state == Run)
        {
            const int n = now(s.b), last = int(m_t.size()) - 1;
            for (int j = 0; j < 4 && n - j >= 0; j++)
            {
                const int k = n - j;
                const double gap = (k < last ? m_t[size_t(k) + 1] : m_end) - m_t[size_t(k)], x = s.b - m_t[size_t(k)];
                if (x < 0.0)
                    continue;
                put(s, f, m_seq[size_t(k)], k == n ? (gap > 1.5 ? std::exp(-1.5 * std::max(0.0, x - 0.5)) : std::max(0.55, std::exp(-0.8 * x / std::max(0.05, gap))))
                                                   : 0.8 * std::exp(-(gap > 0.6 ? 4.0 : 2.4) * (s.b - m_t[size_t(k) + 1]) - 0.35 * j));
            }
            // as soon as the wheel is done with a head it goes to the guest in the dark
            if (left < ROULETTE_GO)
                for (size_t i = 0; i < f.size(); i++)
                {
                    if (s.lamps[i].kind != TrackHandLamp::Heads)
                        continue;
                    bool wanted = false;
                    for (int k = n; k < last; k++)
                        wanted = wanted || m_ring[size_t(m_seq[size_t(k)])] == int(i);
                    if ((wanted == false || left < ROULETTE_GO_ALL) && f[i].l < 0.06)
                        f[i].l = 0.0;
                    else if (left >= ROULETTE_GO_ALL)
                        continue;
                    trackHandAim(f[i], m_goal, ROULETTE_GUEST);
                    f[i].way = -1.0;
                    f[i].lit = true;
                }
            return;
        }
        const double x = s.b - m_end, v = x < 4.0 ? 0.55 + 0.45 * std::exp(-2.2 * trackHandFrac(s.b)) : 0.8;
        for (size_t i = 0; i < f.size(); i++)
        {
            const TrackHandLamp &p = s.lamps[i];
            if (p.on == false)
                continue;
            if (p.kind == TrackHandLamp::Heads)
            {
                trackHandAim(f[i], m_goal, ROULETTE_GUEST);
                f[i].way = -1.0;
                f[i].lit = false;
                f[i].clear = true;
                f[i].l = v;
                f[i].colour = trackHandOwn(ROULETTE_WARM);
            }
            else if (p.kind == TrackHandLamp::Strobes && x < 1.2 && trackHandLong(trackHandLess(trackHandHangs(p), m_goal)) < 0.3)
                trackHandRaise(f[i], std::exp(-2.4 * x), trackHandOwn(0xFFFFFFu));
        }
    }
    void marks(const TrackHandStage &s, TrackHandMarks *m) const override
    {
        static const char *const words[] = { "", "hand", "run", "win", "stay" };
        m->words["state"] = words[m_state];
        int at = m_at;
        if (m_state == Run)
            at = m_seq[size_t(now(s.b))];
        if (m_state != Win && at >= 0 && at < int(m_ring.size()) && size_t(m_ring[size_t(at)]) < s.lamps.size())
            m->place("x", "y", trackHandHangs(s.lamps[size_t(m_ring[size_t(at)])]));
        else
            m->place("x", "y", m_goal);
        if (m_state == Win || (m_state == Run && m_told))
            m->place("gx", "gy", m_goal);
        m->numbers["told"] = m_told ? 1.0 : 0.0;
        m->numbers["left"] = m_state == Run ? std::max(0.0, m_end - s.b) : 0.0;
    }
    /** the lamps it runs round (indices into the stage's lamps) */
    static std::vector<int> round(const TrackHandStage &s)
    {
        std::vector<std::pair<double, int> > all;
        for (size_t i = 0; i < s.lamps.size(); i++)
            if (s.lamps[i].on && (s.lamps[i].kind == TrackHandLamp::Heads || s.lamps[i].kind == TrackHandLamp::Strobes))
            {
                const TrackHandVec o = trackHandLess(trackHandHangs(s.lamps[i]), trackHandMiddle());
                all.push_back(std::make_pair(std::atan2(o.v, o.u), int(i)));
            }
        std::sort(all.begin(), all.end());
        std::vector<int> out;
        for (const std::pair<double, int> &p : all)
            out.push_back(p.second);
        return out;
    }
    State state() const { return m_state; }
    TrackHandVec guest() const { return m_goal; }
    double stops() const { return m_end; }
    double waits() const override { return m_state == Run && m_drop ? m_end : -1.0; }                // TRACK_APP_LANDDROP_R726

private:
    void ring(const TrackHandStage &s) { if (m_state == Off || m_state == Hand || m_state == Stay) m_ring = round(s); }
    int now(double b) const
    {
        int n = 0;
        while (n + 1 < int(m_t.size()) && m_t[size_t(n) + 1] <= b)
            n++;
        return n;
    }
    int closest(const TrackHandStage &s, const TrackHandVec &p) const
    {
        int n = 0;
        double best = 1e9;
        for (size_t i = 0; i < m_ring.size(); i++)
        {
            const double d = trackHandLong(trackHandLess(trackHandHangs(s.lamps[size_t(m_ring[i])]), p));
            if (d < best)
            {
                best = d;
                n = int(i);
            }
        }
        return n;
    }
    void goal(const TrackHandStage &s, const TrackHandVec &p)
    {
        // it ends on the lamp nearest the guest, whatever the way there
        m_goal = p;
        const int end = closest(s, p), n = int(m_ring.size()), steps = int(m_t.size());
        m_seq.resize(m_t.size());
        for (int i = 0; i < steps; i++)
            m_seq[size_t(i)] = (((end - m_way * (steps - 1 - i)) % n) + n) % n;
    }
    void put(const TrackHandStage &s, TrackHandFrame &f, int n, double v) const
    {
        if (n < 0 || n >= int(m_ring.size()) || size_t(m_ring[size_t(n)]) >= f.size() || s.lamps[size_t(m_ring[size_t(n)])].on == false)
            return;
        trackHandRaise(f[size_t(m_ring[size_t(n)])], v, trackHandRoom(0.55 * v));
    }
    State m_state = Off;
    int m_id = 0, m_at = 0, m_way = 1;
    bool m_told = false, m_drop = false;
    double m_end = 0.0, m_off = -1.0;
    TrackHandVec m_goal;
    std::vector<int> m_ring, m_seq;
    std::vector<double> m_t;
    std::vector<std::pair<double, int> > m_trail;
};

/* =====================================================================
 *  HARP: the 48 beams of the laser bars are strings. Let go: everything he plucked rings once more, together, on the 1
 * ===================================================================== */
class TrackHarp : public TrackHand
{
public:
    const char *name() const override { return "HARP"; }
    int takes() const override { return TakesRoom | TakesBars; }
    bool needsBars() const override { return true; }
    bool runs() const override { return m_on; }
    bool goesOn() const override { return m_on && m_at >= 0.0; }
    bool lives() const override { return m_on || m_chord >= 0.0; }
    void stop() override { m_on = false; m_at = m_chord = -1.0; m_strings.clear(); }

    void down(TrackHandFinger &f, TrackHandStage &s) override
    {
        if (m_on == false || m_strings.size() != s.beams.size())
        {
            stop();
            m_strings.assign(s.beams.size(), String());
            m_on = true;
        }
        m_at = m_chord = -1.0;
        pluck(s, f.p.v - 0.012, f.p.v + 0.012, 0.5);
    }
    void move(TrackHandFinger &f, TrackHandStage &s) override
    {
        if (m_on == false)
            return;
        double fast = 0.0;
        if (f.way.size() > 1)
            fast = std::fabs(f.way.back().v - f.way.front().v) / std::max(0.03, f.way.back().b - f.way.front().b);
        pluck(s, std::min(f.was.v, f.p.v), std::max(f.was.v, f.p.v), trackHandClamp(fast / 1.2, 0.25, 1.0));
    }
    void up(TrackHandFinger &, TrackHandStage &s) override
    {
        if (m_on && s.fingers.empty())
        {
            m_at = s.lands(0.2, TRACK_HAND_TO_DROP_BAR);      // TRACK_APP_LANDDROP_R726
            m_drop = s.nears(0.2, TRACK_HAND_TO_DROP_BAR);
        }
    }
    void tick(TrackHandStage &s) override
    {
        if (m_on && m_at >= 0.0 && s.b >= m_at)
        {
            m_on = false;
            m_chord = m_at;
            m_at = -1.0;
            s.land = TrackHandStage::RoomLanding;
            s.logs.push_back("harp:chord");
        }
        if (m_chord >= 0.0 && s.b - m_chord > HARP_CHORD)
            stop();
    }
    /** TRACK_APP_FIX_R716: the 1 he waits for begins a section: what he plucked rings on it all the same */
    bool section(TrackHandStage &s, bool held) override
    {
        if (held)
            return false;
        if (m_on && m_at >= 0.0)
        {
            m_at = std::min(m_at, s.b);
            tick(s);
            return true;
        }
        stop();
        return false;
    }
    void light(const TrackHandStage &s, TrackHandFrame &f) override
    {
        if (lives() == false)
            return;
        if (m_on)
        {
            trackHandOut(s, f, HARP_GLOW);
            for (size_t i = 0; i < f.size(); i++)
                if (s.lamps[i].kind == TrackHandLamp::Heads)
                {
                    f[i].aim = TrackHandLight::Lean;
                    f[i].lit = true;             // (a glow: there is nothing to see of the way)
                    f[i].pool = HARP_POOL;
                    f[i].way = 0.0;
                }
        }
        else
            for (size_t i = 0; i < f.size(); i++)
                if (s.lamps[i].kind == TrackHandLamp::Bars || s.lamps[i].kind == TrackHandLamp::Laser)
                {
                    f[i] = TrackHandLight();
                    f[i].m = 0.0;                // the chord has the bars; the room is back round it
                }
        for (size_t n = 0; n < s.beams.size() && n < m_strings.size(); n++)
            if (s.lamps[size_t(s.beams[n].lamp)].on && string(s, n) > 0)
                trackHandLight(f[size_t(s.beams[n].lamp)], s.beams[n].eye, barOf(s, n) % 2 ? TrackBeamOther : TrackBeamRoom);
    }
    double waits() const override { return m_on && m_at >= 0.0 && m_drop ? m_at : -1.0; }            // TRACK_APP_LANDDROP_R726
    bool instead(TrackHandStage &s) override { m_at = s.b; tick(s); return true; }
    /** 0 still, 1 lit (a laser can not fade: it stands, then it flutters, thinner and thinner), 2 lit under his finger */
    int string(const TrackHandStage &s, size_t n) const
    {
        if (n >= m_strings.size())
            return 0;
        const String &q = m_strings[n];
        if (m_chord >= 0.0)
        {
            const double x = s.b - m_chord;
            return q.t < -1e8 || rang(s) ? 0 : x < 2.0 ? 1 : trackHandFrac(s.b * 4.0) < 0.5 * (HARP_CHORD - x) ? 1 : 0;
        }
        for (const TrackHandFinger &f : s.fingers)
            if (std::fabs(f.p.v - s.beams[n].v) < HARP_FINGER)
                return 2;
        const double x = s.b - q.t, life = HARP_LIFE + HARP_LIFE_HARD * q.v;
        return x < HARP_FULL ? 1 : x > life ? 0 : trackHandFrac(s.b * 4.0) < 0.62 * (1.0 - x / life) + 0.12 ? 1 : 0;
    }
    void marks(const TrackHandStage &s, TrackHandMarks *m) const override
    {
        std::vector<double> lit, swing;
        for (size_t n = 0; n < s.beams.size(); n++)
        {
            lit.push_back(string(s, n));
            swing.push_back(n < m_strings.size() ? trackHandClamp(1.0 - (s.b - m_strings[n].t) / 2.4) : 0.0);
        }
        m->lists["lit"] = lit;
        m->lists["swing"] = swing;
    }
    int plucked() const
    {
        int n = 0;
        for (const String &q : m_strings)
            n += q.t > -1e8 ? 1 : 0;
        return n;
    }
    /** the bars' mirrors are held at home as long as a string may be lit. The last bit of the chord is dark: there they go back to where
     *  the engine's own figure has them, not under its first light */
    bool holds(const TrackHandStage &s) const { return lives() && rang(s) == false; }
    /** LASER has the beams now: what he had plucked is forgotten */
    void robbed(TrackHandStage &) override { m_strings.assign(m_strings.size(), String()); m_chord = -1.0; }

private:
    struct String { double t = -1e9, v = 0.0; };
    bool rang(const TrackHandStage &s) const { return m_chord >= 0.0 && s.b - m_chord > HARP_CHORD - HARP_HOMES; }
    void pluck(const TrackHandStage &s, double a, double c, double v)
    {
        for (size_t n = 0; n < s.beams.size() && n < m_strings.size(); n++)
            if (s.beams[n].v >= a && s.beams[n].v <= c)
            {
                m_strings[n].t = s.b;
                m_strings[n].v = v;
            }
    }
    static int barOf(const TrackHandStage &s, size_t n)
    {
        // the bars take turns in the two colours, along the room
        int bar = 0;
        for (size_t k = 1; k <= n; k++)
            bar += s.beams[k].lamp != s.beams[k - 1].lamp ? 1 : 0;
        return bar;
    }
    bool m_on = false;
    double m_at = -1.0, m_chord = -1.0;
    bool m_drop = false;                 // TRACK_APP_LANDDROP_R726
    std::vector<String> m_strings;
};

/* =====================================================================
 *  LASER: the light in his hand, live and nothing else (Tobias 12-25: "det skal rent og skaer vaere live, saa jeg kan koere min finger
 *  frem og tilbage som det passer mig"). The four of the 48 beams that are nearest his finger, steady, now; they go with him as fast as
 *  he goes. What he passes stands a tenth of a second and is out: nothing stays, is repeated or waits for the beat. Only the bars are
 *  his: heads, strobes and Minis play on. Finger off: out at once; the engine has its bars back on the next 1.
 *  Height, live too: as far as he has gone to the side since he put the finger down the bars tip up, and come back as he comes back.
 *  All six follow the nearest finger, so that a bar he comes to is already where his hand is
 *  TRACK_APP_LASERTOP_R728 (Tobias 12-27: LASER "skal altid tage over det der kører, medmindre man har on-top aktiveret"): with ON TOP on
 *  the engine's bar programme plays on, and a bar is his only while one of his beams is lit on it (TrackControl::topMine()). Its mirrors
 *  stay the engine's then (over()): a hand that pulled them home and up would jerk a lit programme. So no height until he has let go.
 *  Has the engine nothing on the bars when he begins, he holds them as ever
 * ===================================================================== */
class TrackLaser : public TrackHand
{
public:
    const char *name() const override { return "LASER"; }
    int takes() const override { return TakesBars; }
    bool needsBars() const override { return true; }
    bool tool() const override { return true; }
    bool runs() const override { return m_his; }         // the bars are his: from the first touch to the 1 after the last
    bool goesOn() const override { return false; }
    int landing() const override { return TrackHandStage::NoLanding; }           // the room was never away
    void stop() override { m_his = m_over = false; m_till = -1.0; m_hands.clear(); }
    void robbed(TrackHandStage &) override { stop(); }
    /** TRACK_APP_LASERTOP_R728: his beams lie over the engine's programme, whose mirrors they are; and a finger is on it */
    bool over() const { return m_his && m_over; }
    bool held() const { return m_hands.empty() == false; }

    void down(TrackHandFinger &f, TrackHandStage &s) override
    {
        if (s.beams.empty())
            return;
        if (m_his == false)
            m_over = s.barsPlay;                 // (from the first touch to the 1 after the last: the mirrors change hands in the dark only)
        Hand h;
        // the first finger has the look's second colour (it stands out from the heads), the second the room's own
        for (const std::pair<const int, Hand> &o : m_hands)
            if (o.second.colour == 0)
                h.colour = 1;
        h.n = under(s, f.p.v, 0);
        h.v = f.p.v;
        h.gone.assign(s.beams.size(), -1e9);
        m_hands[f.id] = h;
        m_his = true;
        m_till = -1.0;
    }
    void move(TrackHandFinger &f, TrackHandStage &s) override
    {
        const std::map<int, Hand>::iterator it = m_hands.find(f.id);
        if (it == m_hands.end() || it->second.gone.size() != s.beams.size())
            return;
        Hand &h = it->second;
        h.v = f.p.v;
        h.tip = trackHandClamp((std::fabs(f.p.u - f.p0.u) / TRACK_HAND_WIDE - LASER_SIDE) / LASER_SIDE_FULL);
        // every beam between here and there, in his order, however far he got since the last word from him
        const int n = under(s, f.p.v, h.n), count = std::abs(n - h.n), many = int(std::min(size_t(LASER_BEAMS), s.beams.size()));
        const double before = f.way.size() > 1 ? f.way[f.way.size() - 2].now : s.now, from = std::max(before, s.now - 0.015);
        for (int j = 1; j <= count; j++)
            h.gone[size_t(n > h.n ? h.n + j - 1 : h.n - j + many)] = from + (s.now - from) * j / count;
        h.n = n;
    }
    void up(TrackHandFinger &f, TrackHandStage &s) override
    {
        const std::map<int, Hand>::const_iterator it = m_hands.find(f.id);
        const bool up = it != m_hands.end() && it->second.tip > 0.1;
        if (m_hands.erase(f.id) == 0 || m_hands.empty() == false)
            return;
        m_till = s.still ? s.b : s.next1(up ? LASER_HOMES : LASER_OFF);        // (tipped up: the motors need the time to come home in the dark)
    }
    void tick(TrackHandStage &s) override
    {
        if (m_his && m_hands.empty() && (s.still || s.b >= m_till))
            stop();
    }
    bool section(TrackHandStage &, bool) override
    {
        // no finger on it: the engine's bars land with the rest. Under a finger the beams stay his, on a drop too
        if (m_hands.empty())
            stop();
        return true;                             // (the room was never away)
    }
    void light(const TrackHandStage &s, TrackHandFrame &f) override
    {
        if (m_his == false)
            return;
        for (size_t i = 0; i < f.size(); i++)
            if (s.lamps[i].kind == TrackHandLamp::Bars || s.lamps[i].kind == TrackHandLamp::Laser)
            {
                f[i] = TrackHandLight();         // what the engine or another play has on them is out, and the animation laser rests
                f[i].m = 0.0;
            }
        const std::vector<int> on = lit(s);
        for (size_t n = 0; n < s.beams.size(); n++)
            if (on[n] != 0 && s.lamps[size_t(s.beams[n].lamp)].on)
                trackHandLight(f[size_t(s.beams[n].lamp)], s.beams[n].eye, on[n] == 1 ? TrackBeamOther : TrackBeamRoom);
    }
    /** each beam: 0 out, 1 the first finger's, 2 the second's */
    std::vector<int> lit(const TrackHandStage &s) const
    {
        std::vector<int> out(s.beams.size(), 0);
        const double tail = std::max(LASER_TAIL * s.beat, LASER_LEAST);
        for (const std::pair<const int, Hand> &h : m_hands)
            for (size_t n = 0; n < out.size() && n < h.second.gone.size(); n++)
                if (s.now - h.second.gone[n] < tail)
                    out[n] = h.second.colour + 1;
        for (const std::pair<const int, Hand> &h : m_hands)
            for (int j = 0; j < LASER_BEAMS; j++)
                if (size_t(h.second.n + j) < out.size())
                    out[size_t(h.second.n + j)] = h.second.colour + 1;
        return out;
    }
    /** the bars' mirrors are his: at home and up from there. Finger off, and the 1 is near: the engine's again (LASER_HOMES) */
    bool holds(const TrackHandStage &s) const { return m_his && m_over == false && (m_hands.empty() == false || m_till - s.b > LASER_HOMES); }
    /** how far a bar is tipped up, 0 .. 1 (only up from home) */
    double rises(double v) const
    {
        double best = 9.0, out = 0.0;
        if (m_over)
            return 0.0;
        for (const std::pair<const int, Hand> &h : m_hands)
            if (std::fabs(h.second.v - v) < best)
            {
                best = std::fabs(h.second.v - v);
                out = h.second.tip;
            }
        return out;
    }
    void marks(const TrackHandStage &s, TrackHandMarks *m) const override
    {
        const std::vector<int> on = lit(s);
        m->lists["lit"] = std::vector<double>(on.begin(), on.end());
        m->numbers["down"] = double(m_hands.size());
    }

private:
    struct Hand { int colour = 0, n = 0; double v = 0.5, tip = 0.0; std::vector<double> gone; };       // n: the first of the four; gone: when he passed a beam, seconds
    static int under(const TrackHandStage &s, double v, int n)
    {
        const int most = int(s.beams.size()) - LASER_BEAMS;
        if (most <= 0)
            return 0;
        n = std::max(0, std::min(n, most));
        while (n < most && v > (s.beams[size_t(n)].v + s.beams[size_t(n + LASER_BEAMS)].v) / 2.0 + LASER_STILL)
            n++;
        while (n > 0 && v < (s.beams[size_t(n - 1)].v + s.beams[size_t(n + LASER_BEAMS - 1)].v) / 2.0 - LASER_STILL)
            n--;
        return n;
    }
    bool m_his = false, m_over = false;
    double m_till = -1.0;
    std::map<int, Hand> m_hands;
};

/* =====================================================================
 *  FIRE: rub the room. The faster he rubs, the hotter it gets, from dark red to white, and it spreads from his finger. Hot all
 *  through: it blows up by itself on the next 1, or on the drop. Stops he, it goes out
 * ===================================================================== */
class TrackFire : public TrackHand
{
public:
    struct Spark { double t = 0.0, v = 0.0, l = 0.2, s = 0.5; };
    const char *name() const override { return "FIRE"; }
    bool ownHeat() const override { return true; }       // TRACK_APP_WHITE_R718
    bool runs() const override { return m_on; }
    bool goesOn() const override { return false; }
    bool lives() const override { return m_on || m_bang >= 0.0; }
    void stop() override { m_on = false; m_go = m_off = m_bang = -1.0; m_q = m_rub = 0.0; m_waited = false; m_sparks.clear(); }

    void down(TrackHandFinger &f, TrackHandStage &) override
    {
        if (m_on == false)
            stop();
        m_on = true;
        m_p = f.p;
        m_off = -1.0;
        f.at0 = TrackHandVec();                  // which way he rubs: not known yet
    }
    void move(TrackHandFinger &f, TrackHandStage &s) override
    {
        if (m_on == false)
            return;
        const TrackHandVec d = trackHandLess(f.p, f.was);
        const double l = trackHandLong(d);
        m_p = f.p;
        m_rub += l;
        if (l <= 0.004)
            return;
        const TrackHandVec way = trackHandTimes(d, 1.0 / l);
        if (way.u * f.at0.u + way.v * f.at0.v < -0.2)            // he turns: the lasers spit sparks
            for (int j = 0; j < 3 + int(5.0 * m_q); j++)
            {
                Spark k;
                k.t = s.b;
                k.v = f.p.v + (s.dice() - 0.5) * (0.12 + 0.5 * m_q);
                k.l = 0.18 + 0.25 * s.dice();
                k.s = s.dice();
                m_sparks.push_back(k);
            }
        f.at0 = way;
    }
    void up(TrackHandFinger &, TrackHandStage &s) override
    {
        if (m_on && m_go < 0.0 && s.fingers.empty())
            m_off = s.next1(0.6);
    }
    /** a controller's fader: how far it was moved is how far he rubbed */
    void pump(double way, TrackHandStage &s)
    {
        if (m_on == false)
        {
            stop();
            m_on = true;
            m_p = trackHandMiddle();
        }
        m_rub += std::fabs(way);
        m_off = s.next1(1.6);                    // (it says nothing when it stands still)
    }
    void tick(TrackHandStage &s) override
    {
        if (m_bang >= 0.0 && s.b - m_bang > FIRE_RINGS)
            m_bang = -1.0;
        if (m_on == false)
            return;
        if (m_go < 0.0)
        {
            const double u = std::min(m_rub, FIRE_FASTEST * s.db);
            m_rub = std::min(m_rub - u, 0.2);
            m_q = trackHandClamp(m_q + u * FIRE_HEATS - (m_off >= 0.0 ? FIRE_COOLS_OFF : FIRE_COOLS) * s.db);
            if (m_q >= 0.999)
            {
                m_go = s.lands(0.6);              // TRACK_APP_LANDDROP_R726: it stands white-hot until the drop
                m_drop = s.nears(0.6);
                s.logs.push_back(m_drop ? "fire:white:drop" : "fire:white");
            }
        }
        for (size_t i = m_sparks.size(); i > 0; i--)
            if (s.b - m_sparks[i - 1].t >= 0.5)
                m_sparks.erase(m_sparks.begin() + long(i - 1));
        if (m_go >= 0.0 && s.b >= m_go)
        {
            bang(s, m_go);
            return;
        }
        if (m_off >= 0.0 && m_go < 0.0 && s.b >= m_off)
        {
            if (m_q > 0.25 && m_waited == false)
            {
                m_waited = true;                 // it was warm: one bar more to go out in
                m_off += 4.0;
                return;
            }
            stop();
            s.land = TrackHandStage::RoomLanding;
        }
    }
    bool section(TrackHandStage &s, bool held) override
    {
        if (m_on && m_q > 0.5)
        {
            bang(s, s.b);                        // the drop comes and it is hot: it takes it along
            return true;
        }
        if (held == false)
            stop();
        return false;
    }
    /** the breath before the bang is everybody's (LASER's too) */
    bool hushes(double b) const override { return m_on && m_go >= 0.0 && m_go - b < FIRE_BREATH; }

    void light(const TrackHandStage &s, TrackHandFrame &f) override
    {
        if (m_on)
            burn(s, f);
        if (m_bang < 0.0)
            return;
        const double x = s.b - m_bang;
        for (size_t i = 0; i < f.size(); i++)
        {
            const TrackHandLamp &p = s.lamps[i];
            if (p.on == false || p.kind == TrackHandLamp::Laser)
                continue;
            if (p.kind == TrackHandLamp::Bars)
                continue;
            // its first beat is the fire's own light, then the room comes through as it falls
            if (x < 1.0)
                f[i].m = 0.0;
            trackHandRaise(f[i], std::exp(-(p.kind == TrackHandLamp::Heads ? 1.1 : 1.6) * x), trackHandOwn(p.kind == TrackHandLamp::Heads ? heat(1.0 - 0.35 * x) : 0xFFF2D8u));
        }
        if (x < 1.4)
            for (const TrackHandBeam &q : s.beams)
                if (s.lamps[size_t(q.lamp)].on)
                {
                    f[size_t(q.lamp)].m = 0.0;
                    trackHandLight(f[size_t(q.lamp)], q.eye, beamHeat(0.9 - 0.3 * x));
                }
    }
    void marks(const TrackHandStage &s, TrackHandMarks *m) const override
    {
        m->place("x", "y", m_p);
        m->numbers["heat"] = m_q;
        m->numbers["full"] = m_go >= 0.0 ? 1.0 : 0.0;
        m->numbers["down"] = s.fingers.empty() ? 0.0 : 1.0;
    }
    static unsigned heat(double t)
    {
        static const unsigned steps[] = FIRE_COLOURS;
        const int count = int(sizeof(steps) / sizeof(steps[0]));
        t = trackHandClamp(t) * (count - 1);
        const int i = std::min(count - 2, int(t));
        unsigned out = 0;
        for (int shift = 16; shift >= 0; shift -= 8)
        {
            const double a = double((steps[i] >> shift) & 255u), c = double((steps[i + 1] >> shift) & 255u);
            out |= unsigned(a + (c - a) * (t - i) + 0.5) << shift;
        }
        return out;
    }
    static int beamHeat(double t) { return t < FIRE_BEAM_RED ? TrackBeamRed : t < FIRE_BEAM_ORANGE ? TrackBeamOrange : TrackBeamWhite; }
    double waits() const override { return m_on && m_go >= 0.0 && m_drop ? m_go : -1.0; }            // TRACK_APP_LANDDROP_R726
    bool instead(TrackHandStage &s) override { bang(s, s.b); return true; }
    double heatNow() const { return m_q; }
    double goes() const { return m_go; }
    double banged() const { return m_bang; }

private:
    void bang(TrackHandStage &s, double at)
    {
        stop();
        m_bang = at;
        s.land = TrackHandStage::RoomLanding;    // the whole room with it (under BLACKOUT only the fire's own)
        s.ring(m_p, 1.0);
        s.logs.push_back("fire:bang");
    }
    void burn(const TrackHandStage &s, TrackHandFrame &f) const
    {
        trackHandOut(s, f, 0.0);
        const double q = m_q, reach = 0.16 + 1.05 * q, rate = 3.0 + 5.0 * q, open = trackHandClamp((q - 0.10) / 0.35);
        const bool breath = hushes(s.b);
        auto warm = [&](const TrackHandVec &p) { return trackHandClamp(1.25 - trackHandLong(trackHandLess(p, m_p)) / reach); };
        int head = 0, strobe = 0;
        for (size_t i = 0; i < f.size(); i++)
        {
            const TrackHandLamp &p = s.lamps[i];
            const TrackHandVec at = trackHandHangs(p);
            const int n = int(i);
            if (p.kind == TrackHandLamp::Heads)
            {
                const double z = warm(at);
                f[i].l = p.on && breath == false ? z * (FIRE_GLOW + (1.0 - FIRE_GLOW) * q) * (0.45 + 0.4 * q * q + (0.55 - 0.4 * q * q) * trackHandFlicker(s.b, head, rate)) : 0.0;
                f[i].colour = trackHandOwn(heat(q * (0.30 + 0.68 * z) + 0.10));
                // glowing at his finger, and burning where each hangs when it is hot; the flames sway
                TrackHandVec lean = trackHandLean(trackHandTimes(trackHandTrue(at, m_p), 1.0 - open), p.drop);
                const double sway = FIRE_SWAY * (1.0 + q);
                lean.u += (trackHandFlicker(s.b, head + 20, 2.0) - 0.5) * 2.0 * sway;
                lean.v += (trackHandFlicker(s.b, head + 40, 2.0) - 0.5) * 2.0 * sway;
                f[i].aim = TrackHandLight::Lean;
                f[i].at = lean;
                f[i].quick = 7.0;
                f[i].lit = q > 0.3;
                f[i].pool = 1.0 + 0.4 * q;
                f[i].way = 0.10;
                head++;
            }
            else if (p.kind == TrackHandLamp::Minis && p.on && breath == false)
                trackHandRaise(f[i], warm(at) * trackHandFlicker(s.b, n + 60, rate) * q, trackHandOwn(heat(0.3 + 0.6 * q)));
            else if (p.kind == TrackHandLamp::Strobes)
                strobe++;
        }
        if (breath)
            return;
        if (q > 0.45 && strobe > 0)
        {
            // one strobe lamp at a time, never two
            const double rush = q > 0.8 ? 4.0 : 2.0, n = std::floor(s.b * rush), x = trackHandFrac(s.b * rush);
            int k = std::min(strobe - 1, int(trackHandHash(n, 7.0) * strobe));
            if (trackHandHash(n, 3.0) < q * 1.1)
                for (size_t i = 0; i < f.size(); i++)
                    if (s.lamps[i].kind == TrackHandLamp::Strobes && k-- == 0 && s.lamps[i].on)
                        trackHandRaise(f[i], (q - 0.2) * std::exp(-2.5 * x) * trackHandClamp(warm(trackHandHangs(s.lamps[i])) * 2.0), trackHandOwn(heat(0.45 + 0.5 * q)));
        }
        const double n4 = std::floor(s.b * 4.0);
        for (size_t n = 0; n < s.beams.size(); n++)
        {
            const TrackHandBeam &w = s.beams[n];
            if (s.lamps[size_t(w.lamp)].on == false)
                continue;
            for (const Spark &k : m_sparks)
                if (std::fabs(w.v - k.v) < 0.007 && s.b - k.t < k.l)
                    trackHandLight(f[size_t(w.lamp)], w.eye, beamHeat(0.35 + 0.6 * q * k.s + 0.1));
            if (q > 0.3 && trackHandHash(n4 + w.lamp * 3.1, w.eye + w.lamp * 8.0) < (q - 0.3) * 0.42 && warm(trackHandPlace(TRACK_HAND_WIDE / 2.0, w.v)) > 0.2)
                trackHandLight(f[size_t(w.lamp)], w.eye, beamHeat(0.3 + 0.65 * q * trackHandHash(w.eye, n4)));
        }
    }
    bool m_on = false, m_waited = false;
    double m_q = 0.0, m_rub = 0.0, m_go = -1.0, m_off = -1.0, m_bang = -1.0;
    bool m_drop = false;                 // TRACK_APP_LANDDROP_R726
    TrackHandVec m_p;
    std::vector<Spark> m_sparks;
};

/* =====================================================================
 *  TWO FINGERS (pages 1, 2 and 3): the seven beams stand in a row between them. Together: one white-hot point. Apart: a wall.
 *  Turned: it turns, and goes on turning. It has no key; its fingers are two, always the same one the first (an even f.id)
 * ===================================================================== */
class TrackTwo : public TrackHand
{
public:
    enum State { Off = 0, Hand, Turn, StayTo1, Pinched, Burst };
    const char *name() const override { return "TWO FINGERS"; }
    bool key() const override { return false; }
    bool runs() const override { return m_state != Off; }
    bool goesOn() const override { return m_state == Turn; }
    // (given back it is the room's landing: under BLACKOUT there is none, black on the 1. The pinch's burst is his own light, light())
    int landing() const override { return TrackHandStage::RoomLanding; }
    void stop() override { m_state = Off; m_end = -1.0; m_way.clear(); m_share.clear(); }

    void down(TrackHandFinger &f, TrackHandStage &s) override
    {
        (f.id % 2 == 0 ? m_a : m_c) = f.p;
        if (s.fingers.size() < 2)
            return;
        stop();
        for (const TrackHandFinger &o : s.fingers)
            (o.id % 2 == 0 ? m_a : m_c) = o.p;
        // each head the place on the line that is nearest the way it hangs: nobody crosses anybody
        const TrackHandVec d = trackHandLess(m_c, m_a);
        const double l = std::max(1e-6, trackHandLong(d));
        std::vector<std::pair<double, size_t> > order;
        for (size_t i = 0; i < s.lamps.size(); i++)
            if (s.lamps[i].kind == TrackHandLamp::Heads && s.lamps[i].on)
                order.push_back(std::make_pair(((s.lamps[i].u - m_a.u) * d.u + (s.lamps[i].v - m_a.v) * d.v) / l, i));
        std::sort(order.begin(), order.end());
        m_share.assign(s.lamps.size(), -1.0);
        for (size_t n = 0; n < order.size(); n++)
            m_share[order[n].second] = order.size() < 2 ? 0.5 : double(n) / double(order.size() - 1);
        m_state = Hand;
        note(s, std::atan2(d.v, d.u));
    }
    void move(TrackHandFinger &f, TrackHandStage &s) override
    {
        if (m_state != Hand)
            return;
        (f.id % 2 == 0 ? m_a : m_c) = f.p;
        const TrackHandVec d = trackHandLess(m_c, m_a);
        const double last = m_way.back().u, a = std::atan2(d.v, d.u);
        note(s, last + trackHandWrap(a - last));
        while (m_way.size() > 2 && s.b - m_way.front().b > 0.3)
            m_way.erase(m_way.begin());
    }
    void up(TrackHandFinger &f, TrackHandStage &s) override
    {
        // one of them is up: the gesture is over, the other is on its way too
        if (m_state != Hand)
            return;
        const TrackHandFinger::At z = m_way.back(), a = m_way.front();
        const double dt = std::max(0.05, z.b - a.b);
        const double turn = f.gone || s.b - z.b >= 0.3 ? 0.0 : (z.u - a.u) / dt;
        m_mid = trackHandPlace((m_a.u + m_c.u) / 2.0, (m_a.v + m_c.v) / 2.0);
        m_len = trackHandLong(trackHandLess(m_c, m_a));
        m_th = z.u;
        if (m_len < TWO_PINCH && f.gone == false)
        {
            m_state = Pinched;                   // it stands, flickers, and bursts on the next beat
            m_at = std::ceil(s.b + 0.12);
            return;
        }
        if (std::fabs(turn) > TWO_TURNS)
        {
            // it goes on turning with the bar: half round in one bar or in two, and on the 1 it stands across the room or along it
            const double v = trackHandClamp(turn, -1.6, 1.6), w = (turn > 0.0 ? 1.0 : -1.0) * (std::fabs(turn) > TWO_TURNS_FAST ? 1.0 : 0.5) * 0.7853981633974483;
            m_t1 = std::ceil(s.b + 1.1);
            m_t0 = s.b;
            m_v = v;
            m_w = w;
            m_p = m_th;
            const double e0 = w * m_t1, want = m_th + (v + w) / 2.0 * (m_t1 - s.b);
            m_q = e0 + std::floor((want - e0) / 3.141592653589793 + 0.5) * 3.141592653589793;
            settle(s);
            m_state = Turn;
            s.logs.push_back(std::fabs(w) > 0.5 ? "two:turns:1" : "two:turns:2");
            return;
        }
        m_state = StayTo1;
        m_end = s.lands();                        // TRACK_APP_LANDDROP_R726
    }
    void tick(TrackHandStage &s) override
    {
        if (m_state == Pinched && s.b >= m_at)
        {
            m_state = Burst;
            m_end = s.quiet ? std::ceil((m_at + 1.5) / 4.0) * 4.0 : m_at + 2.0;
            s.ring(m_mid, 1.1);
            s.logs.push_back("two:burst");
        }
        if (m_state == Turn)
        {
            m_th = s.b < m_t1 ? trackHandGlide(m_p, m_v, m_q, m_w, m_t1 - m_t0, (s.b - m_t0) / (m_t1 - m_t0)) : m_q + m_w * (s.b - m_t1);
            // ... round the middle of the room before long
            const double home = 1.0 - std::exp(-0.24 * s.dt);
            m_mid.u += (TRACK_HAND_WIDE / 2.0 - m_mid.u) * home;
            m_mid.v += (0.5 - m_mid.v) * home;
            m_len += (std::min(m_len, TWO_TURNS_LONG) - m_len) * home;
            const double slid = trackHandSoft(trackHandClamp((s.b - m_t0) / TWO_TURNS_SETTLE));
            for (size_t i = 0; i < m_share.size() && i < m_from.size(); i++)
                m_share[i] = m_from[i] + (m_to[i] - m_from[i]) * slid;
            const TrackHandVec d = trackHandPlace(std::cos(m_th) * m_len / 2.0, std::sin(m_th) * m_len / 2.0);
            m_a = trackHandLess(m_mid, d);
            m_c = trackHandPlace(m_mid.u + d.u, m_mid.v + d.v);
        }
        if (m_end >= 0.0 && s.b >= m_end)
        {
            stop();
            s.land = TrackHandStage::RoomLanding;
        }
    }
    void light(const TrackHandStage &s, TrackHandFrame &f) override
    {
        if (m_state == Off)
            return;
        trackHandOut(s, f, 0.0);
        if (m_state == Burst)
        {
            burst(s, f);
            return;
        }
        const double len = trackHandLong(trackHandLess(m_c, m_a));
        const double w = m_state == Pinched ? 1.0 : 1.0 - trackHandClamp((len - TWO_POINT) / TWO_WALL);
        const double pump = s.quiet ? 1.0 : TWO_LOW + (1.0 - TWO_LOW) * std::exp(-2.6 * trackHandFrac(s.b));
        for (size_t i = 0; i < f.size(); i++)
        {
            if (s.lamps[i].kind != TrackHandLamp::Heads || s.lamps[i].on == false || share(i) < 0.0)
                continue;
            trackHandAim(f[i], at(i, &s), TWO_POOL + (TWO_POOL_POINT - TWO_POOL) * w, m_state == Turn ? 40.0 : 12.0);
            f[i].clear = m_state != Turn;    // TRACK_APP_SHELF_R733: one that sees nothing of the row, or not the point, stays dark: the others have it
            f[i].l = m_state == Pinched ? (trackHandFrac(s.b * 8.0) < 0.5 ? 1.0 : 0.55) : w > 0.6 ? 1.0 : pump;
            f[i].colour = trackHandRoom(w * w);
        }
    }
    void marks(const TrackHandStage &s, TrackHandMarks *m) const override
    {
        static const char *const words[] = { "", "hand", "turn", "stay", "wait", "burst" };
        m->words["state"] = words[m_state];
        m->place("x1", "y1", m_state == Pinched || m_state == Burst ? m_mid : m_a);
        m->place("x2", "y2", m_state == Pinched || m_state == Burst ? m_mid : m_c);
        std::vector<double> heads;
        for (size_t i = 0; i < s.lamps.size(); i++)
            if (m_state != Burst && share(i) >= 0.0)
            {
                heads.push_back(at(i, &s).u / TRACK_HAND_WIDE);
                heads.push_back(at(i, &s).v);
            }
        m->lists["heads"] = heads;
    }
    State state() const { return m_state; }
    TrackHandVec at(size_t i, const TrackHandStage *s = nullptr) const
    {
        TrackHandVec p = m_mid;
        if (m_state != Pinched)
        {
            p.u = m_a.u + (m_c.u - m_a.u) * share(i);
            p.v = m_a.v + (m_c.v - m_a.v) * share(i);
        }
        // TRACK_APP_SHELF_R733: one that does not see its place there past the wine shelf or a pillar has the nearest one in the row that it sees
        if ((m_state == Hand || m_state == StayTo1) && s != nullptr && s->seesOne && s->seesOne(s->lamps[i], p) == false)
            for (int k = 2; k <= 41; k++)
            {
                const double t = share(i) + (k % 2 ? -0.05 : 0.05) * (k / 2);
                const TrackHandVec q = trackHandPlace(m_a.u + (m_c.u - m_a.u) * t, m_a.v + (m_c.v - m_a.v) * t);
                if (t < 0.0 || t > 1.0 || s->seesOne(s->lamps[i], q) == false)
                    continue;
                p = q;
                break;
            }
        static const double booth[] = TWO_BOOTH;                 // seven beams are not for the DJ's eyes
        if (p.u > booth[0] * TRACK_HAND_WIDE && p.u < booth[1] * TRACK_HAND_WIDE)
            p.v = std::max(p.v, booth[2]);
        return p;
    }
    double angle() const { return m_th; }
    double bursts() const { return m_at; }

private:
    double share(size_t i) const { return i < m_share.size() ? m_share[i] : -1.0; }
    /** the line turns round the room's middle for ever, and a head whose place on it runs round the lamp itself would have to turn its
     *  pan for ever as well: it comes to the stop and has to throw itself over, dark. So the heads that hang furthest out have the ends of
     *  the line, each on the side it is on already; they glide along the line to where they shall be */
    void settle(const TrackHandStage &s)
    {
        m_from = m_to = m_share;
        std::vector<std::pair<double, size_t> > out;
        for (size_t i = 0; i < s.lamps.size(); i++)
            if (share(i) >= 0.0)
                out.push_back(std::make_pair(-trackHandLong(trackHandLess(trackHandHangs(s.lamps[i]), trackHandMiddle())), i));
        std::sort(out.begin(), out.end());
        const size_t n = out.size();
        for (size_t k = 0; k + 1 < n; k += 2)
        {
            const size_t a = out[k].second, c = out[k + 1].second;
            const double low = double(k / 2) / double(n - 1);
            const bool first = m_share[a] <= m_share[c];
            m_to[a] = first ? low : 1.0 - low;
            m_to[c] = first ? 1.0 - low : low;
        }
        if (n % 2 == 1)
            m_to[out[n - 1].second] = 0.5;
    }
    void note(const TrackHandStage &s, double angle)
    {
        TrackHandFinger::At a;
        a.b = s.b;
        a.u = angle;
        if (m_way.size() > 1 && m_way.back().b >= s.b)
            m_way.back() = a;                    // (both fingers moved in the same moment)
        else
            m_way.push_back(a);
    }
    void burst(const TrackHandStage &s, TrackHandFrame &f) const
    {
        const double x = s.b - m_at, v = x < 1.0 ? 1.0 : std::exp(-0.8 * (x - 1.0));
        for (size_t i = 0; i < f.size(); i++)
        {
            const TrackHandLamp &p = s.lamps[i];
            if (p.on == false)
                continue;
            TrackHandVec o = trackHandLess(trackHandHangs(p), m_mid);
            double l = trackHandLong(o);
            const double z = x - l * 1.15, ring = z < 0.0 ? 0.0 : std::exp(-2.2 * z);
            if (p.kind == TrackHandLamp::Heads)
            {
                if (l < 0.05)
                {
                    o = trackHandPlace(std::cos(double(i)), std::sin(double(i)));
                    l = 1.0;
                }
                trackHandAim(f[i], trackHandPlace(m_mid.u + o.u / l * TWO_BURST_WAY, m_mid.v + o.v / l * TWO_BURST_WAY), std::min(1.7, TWO_POOL_POINT + 1.7 * x), 40.0);
                f[i].way = 0.2;
                f[i].lit = true;                 // the beams run out through the room: that is what there is to see
                f[i].l = v;
                f[i].colour = trackHandRoom(1.0 - trackHandClamp(0.9 * x));
            }
            else if (p.kind == TrackHandLamp::Strobes || p.kind == TrackHandLamp::Minis)
                trackHandRaise(f[i], ring, trackHandOther(p.kind == TrackHandLamp::Strobes ? 1.0 - trackHandClamp(0.6 * x) : 0.0));
        }
        for (const TrackHandBeam &q : s.beams)
        {
            const double z = x - std::fabs(q.v - m_mid.v) * 1.15;
            if (z > 0.0 && z < 0.5 && s.lamps[size_t(q.lamp)].on)
                trackHandLight(f[size_t(q.lamp)], q.eye, TrackBeamRoom);
        }
    }
    State m_state = Off;
    TrackHandVec m_a, m_c, m_mid;
    std::vector<TrackHandFinger::At> m_way;      // u = the angle
    std::vector<double> m_from, m_to;            // ... while they glide to where a turning line needs them (settle())
    std::vector<double> m_share;                 // a lamp's place on the line, 0 .. 1 (-1: not a head)
    double m_len = 0.0, m_th = 0.0, m_at = 0.0, m_end = -1.0;
    double m_t0 = 0.0, m_t1 = 0.0, m_p = 0.0, m_v = 0.0, m_q = 0.0, m_w = 0.0;
};

#endif // TRACKPLAYS_H
