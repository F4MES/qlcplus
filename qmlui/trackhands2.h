/*
  Q Light Controller Plus - TRACK
  trackhands2.h

  TRACK_APP_HANDS_R714: two more plays for CONTROL's third page, in trackhands.h's frame.

    TrackBounce  BOUNCE: he pulls a ball of light back like a slingshot and lets go. It goes from wall to wall, a wall on every beat
                 (a soft pull: on the 1 and the 3), the lamps flare where it comes by, and the moving heads wait at the wall in the
                 dark before it gets there (trackball.h). It goes on till he taps his key, a ball, or the section turns: on a 1 all
                 of them burst and the whole room with them
    TrackSpin    SPIN: the room is a record he turns, holds, scratches, lets run in time and throws back (trackspin.h)

  Their light is the mockup's own (r24/src9/hands.js, light()). What a rig may want turned stands here and at the top of trackball.h
  and trackspin.h, nowhere else.
*/

#ifndef TRACKHANDS2_H
#define TRACKHANDS2_H

#include "trackhandset.h"
#include "trackball.h"
#include "trackspin.h"

/* ---- what the rig may want turned ---- */
#define BALL_POOL         1.2        // the heads' light on a wall and under a ball in his hand, metres across
#define BALL_POOL_DRAWN   0.7        // ... the sling drawn all the way
#define BALL_HAND_LOW     0.35       // their light when he takes hold; full when it is drawn
#define BALL_WIDE         0.10       // the ball lights the lamps this near to it (depths of the room: 1.7 m)
#define BALL_BEAM         0.020      // ... and the laser beams this near
#define BALL_WALL_BEAMS   0.045      // the beams beside the place on the wall it hits
#define BALL_HEAD_FALL    1.5        // how fast the heads' light on the wall dies (a beat: down to e^-this)
#define BALL_STROBE_FALL  3.0        // ... and the strobe lamp's
#define BALL_THIRD        0xFFDCAE   // the third ball's colour (warm white; the first two wear the look's own two)
#define SPIN_POOL         1.1        // SPIN: the heads' light, metres across
#define SPIN_BASE         0.42       // ... what they give between two arms
#define SPIN_TAIL         0.42       // a lamp glows on this long after an arm (radians) ...
#define SPIN_TAIL_FAST    0.90       // ... and so much longer when it runs its fastest
#define SPIN_ARM_BEAMS    0.034      // the laser beams this near to where an arm meets the side wall
#define SPIN_DARK         0.70       // the spin-back goes dark over the last so many beats before its bang ...
#define SPIN_BREATH       0.50       // ... and for this long all of the room is black, LASER too
#define SPIN_KNOB         0.25       // seconds a controller's wheel stands still: his hand is off the record

/** The heads that move, as trackball.h wants them */
inline std::vector<TrackBallHead> trackHandHeads(const TrackHandStage &s)
{
    std::vector<TrackBallHead> out;
    for (const TrackHandLamp &p : s.lamps)
    {
        if (p.kind != TrackHandLamp::Heads || p.known == false)
            continue;
        TrackBallHead h;
        h.dmx = p.dmx;
        h.free = p.on;
        h.pan = p.pan >= 0.0 ? p.pan : 32768.0;
        h.tilt = p.tilt >= 0.0 ? p.tilt : 32768.0;
        out.push_back(h);
    }
    return out;
}

inline void trackHandMotor(TrackHandLight &p, double pan, double tilt, double pool, double way, double quick)
{
    p.aim = TrackHandLight::Motor;
    p.pan = int(trackHandClamp(pan, 0.0, 65535.0));
    p.tilt = int(trackHandClamp(tilt, 0.0, 65535.0));
    p.pool = pool;
    p.way = way;
    p.quick = quick;
}

/* =====================================================================
 *  BOUNCE
 * ===================================================================== */

class TrackBounce : public TrackHand
{
public:
    const char *name() const override { return "BOUNCE"; }
    bool runs() const override { return m_on; }
    bool goesOn() const override { return m_on && int(m_balls.balls.size()) > m_balls.inHand(); }
    int landing() const override { return TrackHandStage::OwnLanding; }

    void down(TrackHandFinger &f, TrackHandStage &s) override
    {
        m_balls.setHeads(trackHandHeads(s));
        begin(s);
        const TrackBall *b = m_balls.down(f.id, place(f.p), s.b);
        if (b->caught)
            s.logs.push_back("bounce-caught");
    }

    void move(TrackHandFinger &f, TrackHandStage &s) override
    {
        (void)s;
        m_balls.move(f.id, place(f.p));
    }

    void up(TrackHandFinger &f, TrackHandStage &s) override
    {
        m_balls.setHeads(trackHandHeads(s));
        const TrackBall *b = m_balls.held(f.id);
        const int id = b != nullptr ? b->id : 0;
        const int what = m_balls.up(f.id, s.b, f.gone);
        if (what == 1)
        {
            for (const TrackBall &q : m_balls.balls)
                if (q.id == id)
                    s.logs.push_back(q.step == 2 ? "bounce-shot:soft" : "bounce-shot:hard");
        }
        else if (what == 2)
            s.logs.push_back("bounce-burst");
        if (what != 0 && m_balls.empty())
            goes(s, what == 2 ? 0.6 : 0.25);                 // none left: the room is back on the 1
    }

    /** TRACK_APP_LANDDROP_R726: the room is back on the 1, or on a drop a bar ahead at most (it is dark until then) */
    void goes(const TrackHandStage &s, double least)
    {
        m_off = s.lands(least, TRACK_HAND_TO_DROP_BAR);
        m_drop = s.nears(least, TRACK_HAND_TO_DROP_BAR);
    }
    double waits() const override { return m_on && m_off >= 0.0 && m_drop && m_balls.empty() ? m_off : -1.0; }
    bool instead(TrackHandStage &s) override { m_off = s.b; tick(s); return true; }

    /** A controller's button: one from the DJ */
    void shoot(TrackHandStage &s)
    {
        m_balls.setHeads(trackHandHeads(s));
        begin(s);
        m_balls.shoot(s.b);
        s.logs.push_back("bounce-shot:button");
    }

    void tick(TrackHandStage &s) override
    {
        if (m_on == false)
            return;
        m_balls.setHeads(trackHandHeads(s));
        m_balls.tick(s.b, 1000.0 * s.beat);
        for (const TrackBallHit &h : m_balls.hits)
            if (h.at > m_seen + 1e-6 && h.at <= s.b + 1e-6 && s.b - h.at < 0.5)
                s.ring(spot(h.p), h.burst ? 1.2 : 0.8);
        m_seen = s.b;
        if (m_off < 0.0 && m_balls.empty())
            goes(s, 0.25);                                   // TRACK_APP_FIX_R716: a section took the last of them
        if (m_off >= 0.0 && s.b >= m_off - 1e-6 && m_balls.empty())
        {
            s.land = TrackHandStage::OwnLanding;
            stop();
        }
    }

    void light(const TrackHandStage &s, TrackHandFrame &f) override
    {
        if (m_on == false)
            return;
        trackHandOut(s, f, 0.0);
        const size_t n = s.lamps.size();
        // the heads: at his hand, on their way to a wall or waiting there; those with nothing to do hang straight down
        for (size_t i = 0; i < n; i++)
        {
            const TrackHandLamp &p = s.lamps[i];
            if (p.kind != TrackHandLamp::Heads || p.on == false)
                continue;
            const TrackBallDuty *d = m_balls.duty(p.dmx);
            if (d != nullptr)
            {
                trackHandMotor(f[i], d->pan, d->tilt, BALL_POOL, trackAimAway(p.dmx, d->p.x, d->p.y), 40.0);
                continue;
            }
            f[i].aim = TrackHandLight::Lean;
            f[i].at = TrackHandVec();
            f[i].quick = 12.0;
        }
        for (const TrackBall &b : m_balls.balls)
        {
            const TrackHandColour own = colour(b.colour);
            if (b.state == TrackBall::Hand)
            {
                const double pull = trackHandClamp(trackBallAway(b.from, b.at) / BALL_FULL);
                TrackHandVec at = spot(b.at);
                if (pull > 0.5)
                    at.u += 0.012 * (pull - 0.5) * std::sin(s.b * 40.0);                 // it trembles in his hand
                TrackHandColour hot = own;
                hot.white = 0.7 * pull;
                for (int dmx : m_balls.handHeads(b))
                    for (size_t i = 0; i < n; i++)
                        if (s.lamps[i].kind == TrackHandLamp::Heads && s.lamps[i].dmx == dmx && s.lamps[i].on)
                        {
                            trackHandRaise(f[i], BALL_HAND_LOW + (1.0 - BALL_HAND_LOW) * pull, hot);
                            trackHandAim(f[i], at, BALL_POOL + (BALL_POOL_DRAWN - BALL_POOL) * pull);
                        }
                continue;
            }
            for (int j = 0; j < 5; j++)
            {
                // where it is, and a tail of where it just was
                const TrackHandVec q = spot(trackBallAt(b, std::fmax(b.let, s.b - 0.09 * j)));
                const double fade = std::pow(0.62, j);
                for (size_t i = 0; i < n; i++)
                {
                    const TrackHandLamp &p = s.lamps[i];
                    const bool head = p.kind == TrackHandLamp::Heads;
                    if (p.on == false || (head == false && p.kind != TrackHandLamp::Strobes && p.kind != TrackHandLamp::Minis)
                        || (head && (m_balls.duty(p.dmx) != nullptr || trackHandLong(p.lean) > 14.0 || f[i].l > 0.0)))
                        continue;                            // (a head that waits at a wall stays dark; one that hangs idle flares as a lamp)
                    const double d = std::hypot(p.u - q.u, p.v - q.v) / (head ? 1.1 * BALL_WIDE : BALL_WIDE), v = fade * std::exp(-d * d);
                    if (v > 0.02)
                        trackHandRaise(f[i], v, own);
                }
                if (j < 2)
                    for (const TrackHandBeam &w : s.beams)
                    {
                        const double du = q.u < w.u0 ? w.u0 - q.u : q.u > w.u1 ? q.u - w.u1 : 0.0;
                        if (s.lamps[size_t(w.lamp)].on && std::hypot(du, q.v - w.v) < BALL_BEAM)
                            trackHandLight(f[size_t(w.lamp)], w.eye, beam(b.colour));
                    }
            }
        }
        // the walls (and a ball that bursts)
        for (const TrackBallHit &h : m_balls.hits)
        {
            const double x = s.b - h.at;
            if (x < 0.0 || x > 1.4)
                continue;
            const TrackHandVec at = spot(h.p);
            TrackHandColour hot = colour(h.colour);
            hot.white = 0.75 * std::exp(-4.0 * x);
            double nearest = 1e9;
            for (const TrackHandLamp &p : s.lamps)
                if (p.kind == TrackHandLamp::Strobes && p.on)
                    nearest = std::fmin(nearest, std::hypot(p.u - at.u, p.v - at.v));
            for (size_t i = 0; i < n; i++)
            {
                const TrackHandLamp &p = s.lamps[i];
                if (p.on == false)
                    continue;
                if (p.kind == TrackHandLamp::Heads && x < BALL_LEAVES && std::find(h.heads.begin(), h.heads.end(), p.dmx) != h.heads.end())
                {
                    trackHandRaise(f[i], std::exp(-BALL_HEAD_FALL * x) * trackHandClamp((BALL_LEAVES - x) * 8.0), hot);
                    if (h.burst)
                        trackHandAim(f[i], at, BALL_POOL);
                }
                else if (p.kind == TrackHandLamp::Strobes && std::hypot(p.u - at.u, p.v - at.v) <= nearest + 1e-9)
                {
                    TrackHandColour c = colour(h.colour);
                    c.white = 0.6;
                    trackHandRaise(f[i], std::exp(-BALL_STROBE_FALL * x), c);
                }
            }
            if (x < 0.5)
                for (const TrackHandBeam &w : s.beams)
                    if (s.lamps[size_t(w.lamp)].on && std::fabs(w.v - at.v) < BALL_WALL_BEAMS && at.u > 0.3)
                        trackHandLight(f[size_t(w.lamp)], w.eye, beam(h.colour));
        }
    }

    bool section(TrackHandStage &s, bool held) override
    {
        if (held == false)
        {
            stop();
            return false;
        }
        if (s.black || s.fresh)
            return false;                                    // BLACKOUT is on: what he plays goes on over the section (R725: or it is new)
        // a ball in his hand he keeps; those that fly burst with the section
        std::vector<int> out;
        for (const TrackBall &b : m_balls.balls)
            if (b.state == TrackBall::Fly)
                out.push_back(b.id);
        for (int id : out)
            m_balls.drop(id);
        return false;
    }

    void stop() override
    {
        m_balls.clear();
        m_on = false;
        m_off = -1.0;
    }

    void marks(const TrackHandStage &s, TrackHandMarks *m) const override
    {
        std::vector<TrackHandMarks> rows;
        for (const TrackBall &b : m_balls.balls)
        {
            TrackHandMarks r;
            const TrackBallPoint at = trackBallAt(b, s.b);
            r.place("x", "y", spot(at));
            r.words["state"] = b.state == TrackBall::Hand ? "hand" : "fly";
            r.numbers["n"] = b.id;
            r.numbers["colour"] = b.colour;
            std::vector<double> way;                         // in his hand: where it will go. Flying: where it has just been
            if (b.state == TrackBall::Hand)
            {
                r.place("x0", "y0", spot(b.from));
                TrackBall t = b;
                const double dx = (b.from.x - b.at.x) * BALL_SHAPE, dy = b.from.y - b.at.y, pull = std::hypot(dx, dy);
                r.numbers["pull"] = trackHandClamp(pull / BALL_FULL);
                r.numbers["soft"] = pull < BALL_SOFT ? 1.0 : 0.0;
                if (pull >= BALL_TAP)
                {
                    t.dx = dx / pull;
                    t.dy = dy / pull;
                    t.walls.assign(1, b.from);
                    trackBallOn(&t, 3);
                    for (size_t k = 0; k < t.walls.size() && k < 4; k++)
                    {
                        way.push_back(t.walls[k].x);
                        way.push_back(t.walls[k].y);
                    }
                }
            }
            else
                for (int j = 6; j >= 0; j--)
                {
                    const TrackBallPoint q = trackBallAt(b, std::fmax(b.let, s.b - 0.05 * j));
                    way.push_back(q.x);
                    way.push_back(q.y);
                }
            r.lists["way"] = way;
            rows.push_back(r);
        }
        m->rows["balls"] = rows;
    }

    const TrackBalls &balls() const { return m_balls; }      // (for a test)

private:
    TrackBalls m_balls;
    bool m_on = false;
    double m_off = -1.0;                 // the last ball is gone: the room is back on this 1
    bool m_drop = false;                 // TRACK_APP_LANDDROP_R726: ... or on this drop
    double m_seen = 0.0;

    static TrackBallPoint place(const TrackHandVec &p) { return TrackBallPoint{ trackHandClamp(p.u / TRACK_HAND_WIDE), trackHandClamp(p.v) }; }
    static TrackHandVec spot(const TrackBallPoint &p)
    {
        TrackHandVec o;
        o.u = p.x * TRACK_HAND_WIDE;
        o.v = p.y;
        return o;
    }
    static TrackHandColour colour(int c) { return c == 0 ? trackHandRoom() : c == 1 ? trackHandOther() : trackHandOwn(BALL_THIRD); }
    static int beam(int c) { return c == 0 ? TrackBeamRoom : c == 1 ? TrackBeamOther : TrackBeamWhite; }

    void begin(const TrackHandStage &s)
    {
        if (m_on == false)
            m_seen = s.b;
        m_on = true;
        m_off = -1.0;
    }
};

/* =====================================================================
 *  SPIN
 * ===================================================================== */

class TrackSpin : public TrackHand
{
public:
    const char *name() const override { return "SPIN"; }
    bool runs() const override { return m_record.state != TrackRecord::None; }
    bool goesOn() const override { return m_record.state == TrackRecord::Run || m_record.state == TrackRecord::Back; }
    bool hushes(double b) const override { return m_record.state == TrackRecord::Back && m_record.over - b < SPIN_BREATH; }

    void down(TrackHandFinger &f, TrackHandStage &s) override
    {
        if (m_finger >= 0)
            return;                                          // one finger has the record: another beside it turns nothing
        begin(s);
        m_finger = f.id;
        m_wheel = false;
        m_record.down(f.p.u - TRACK_HAND_WIDE / 2.0, f.p.v - 0.5, s.b - s.ago);
    }

    void move(TrackHandFinger &f, TrackHandStage &s) override
    {
        if (f.id == m_finger)
            m_record.move(f.p.u - TRACK_HAND_WIDE / 2.0, f.p.v - 0.5, s.b - s.ago);
    }

    void up(TrackHandFinger &f, TrackHandStage &s) override
    {
        if (f.id != m_finger)
            return;
        letGo(s, f.gone);
    }

    /** A controller's wheel or knob is his finger on the record: a whole turn of it (0 .. 1, and round again) is a turn of the room */
    void wheel(double at, TrackHandStage &s)
    {
        const double a = at * SPIN_TURN;
        if (m_wheel == false)
        {
            if (m_finger >= 0)
                return;
            begin(s);
            m_wheel = true;
            m_record.down(0.27 * std::cos(a), 0.27 * std::sin(a), s.b);
        }
        else
            m_record.move(0.27 * std::cos(a), 0.27 * std::sin(a), s.b);
        m_wheelAt = s.now;
    }

    /** A controller's buttons: it runs once round a bar; the spin-back */
    void run(TrackHandStage &s)
    {
        begin(s);
        m_finger = -1;
        m_wheel = false;
        m_record.run(s.b, 0.25, 1);
        s.logs.push_back("spin-run:button");
    }
    void throwBack(TrackHandStage &s)
    {
        begin(s);
        m_finger = -1;
        m_wheel = false;
        m_record.drop = s.nears(1.2) ? s.drop : 1e9;         // TRACK_APP_LANDDROP_R726
        m_record.throwBack(s.b, m_record.way > 0 ? -1.0 : 1.0, s.end);
        s.logs.push_back("spin-back:button");
    }

    void tick(TrackHandStage &s) override
    {
        if (runs() == false)
            return;
        if (m_wheel && s.now - m_wheelAt > SPIN_KNOB)
            letGo(s, false);
        const bool over = m_record.tick(s.b, s.dt);
        // the circles the heads' light runs in: tight when it is fast, open when it is slow
        const double want = trackSpinWide(m_record.speed);
        m_wide += (want - m_wide) * (1.0 - std::exp(-s.dt / (want < m_wide ? SPIN_CLOSES : SPIN_OPENS)));
        for (Head &h : m_heads)
        {
            if (h.first)
                for (const TrackHandLamp &p : s.lamps)
                    if (p.kind == TrackHandLamp::Heads && p.dmx == h.dmx)
                    {
                        h.pan = p.pan >= 0.0 ? p.pan : 32768.0;
                        h.tilt = p.tilt >= 0.0 ? p.tilt : 32768.0;
                    }
            h.aims = trackSpinAim(h.dmx, h.middle, m_wide, m_record.angle, h.first, &h.pan, &h.tilt);
            h.first = h.first && h.aims == false;
        }
        if (over)
        {
            // thrown back: the bang on the 1 is his. Stopped with a tap: the room is back on it
            s.land = m_record.state == TrackRecord::Back ? int(TrackHandStage::OwnLanding) : int(TrackHandStage::RoomLanding);
            stop();
        }
    }

    void light(const TrackHandStage &s, TrackHandFrame &f) override
    {
        if (runs() == false)
            return;
        trackHandOut(s, f, 0.0);
        const bool back = m_record.state == TrackRecord::Back;
        const double fast = back ? 1.0 - m_record.back(s.b) : m_record.state == TrackRecord::Run ? trackHandClamp(m_record.rate / 0.5) : 0.0;
        const double tail = SPIN_TAIL + SPIN_TAIL_FAST * fast, dim = back ? trackHandClamp((m_record.over - s.b) / SPIN_DARK) : 1.0;
        for (size_t i = 0; i < s.lamps.size(); i++)
        {
            const TrackHandLamp &p = s.lamps[i];
            if (p.on == false || p.kind == TrackHandLamp::Bars || p.kind == TrackHandLamp::Laser)
                continue;
            int which = 0;
            const double v = m_record.arm(std::atan2(p.v - 0.5, p.u - TRACK_HAND_WIDE / 2.0), tail, &which);
            if (p.kind == TrackHandLamp::Heads)
            {
                trackHandRaise(f[i], dim * std::fmax(SPIN_BASE, v), trackHandRoom(back ? 0.6 : 0.5 * v));
                for (const Head &h : m_heads)
                    if (h.dmx == p.dmx && h.aims)
                        trackHandMotor(f[i], h.pan, h.tilt, SPIN_POOL, SPIN_OUT, 40.0);
            }
            else if (v > 0.12)
                trackHandRaise(f[i], dim * v, which == 1 ? trackHandOther() : trackHandRoom());
        }
        // the beams where each arm meets the side wall
        if (dim > 0.4)
            for (int j = 1; j >= 0; j--)
            {
                const double a = m_record.angle + j * 3.141592653589793, at = 0.5 + std::sin(a) / std::fmax(0.02, std::fabs(std::cos(a))) * TRACK_HAND_WIDE / 2.0;
                for (const TrackHandBeam &w : s.beams)
                    if (s.lamps[size_t(w.lamp)].on && std::fabs(w.v - at) < SPIN_ARM_BEAMS)
                        trackHandLight(f[size_t(w.lamp)], w.eye, j == 1 ? TrackBeamOther : TrackBeamRoom);
            }
    }

    void stop() override
    {
        m_record.clear();
        m_heads.clear();
        m_finger = -1;
        m_wheel = false;
        m_wide = SPIN_LEAST;
    }

    void marks(const TrackHandStage &s, TrackHandMarks *m) const override
    {
        (void)s;
        const char *const states[] = { "", "hand", "run", "back", "still" };
        m->words["state"] = states[m_record.state];
        m->numbers["angle"] = trackSpinWrap(m_record.angle);                             // radians in the room's shape: 0 right, minus a quarter turn the DJ
        TrackHandVec end;
        end.u = TRACK_HAND_WIDE / 2.0 + 0.27 * std::cos(m_record.angle);
        end.v = 0.5 + 0.27 * std::sin(m_record.angle);
        m->place("x", "y", end);                                                         // the first arm's end; the other is right across the middle
        m->numbers["rate"] = m_record.state == TrackRecord::Run ? m_record.rate * m_record.way : 0.0;                    // turns a beat
        if (m_record.state == TrackRecord::Back)
            m->numbers["left"] = std::fmax(0.0, m_record.over - s.b);
    }

    double waits() const override { return m_record.state == TrackRecord::Back && m_record.drop < 1e8 ? m_record.over : -1.0; }      // TRACK_APP_LANDDROP_R726
    bool instead(TrackHandStage &s) override { m_record.over = std::fmin(m_record.over, s.b); return true; }
    const TrackRecord &record() const { return m_record; }   // (for a test)

private:
    struct Head { int dmx = 0; TrackFigPlace middle = { 0.5, 0.8 }; double pan = 32768.0, tilt = 32768.0; bool first = true, aims = false; };
    TrackRecord m_record;
    std::vector<Head> m_heads;
    double m_wide = SPIN_LEAST;
    int m_finger = -1;
    bool m_wheel = false;
    double m_wheelAt = 0.0;

    void letGo(TrackHandStage &s, bool gone)
    {
        m_record.drop = s.nears(1.2) ? s.drop : 1e9;         // TRACK_APP_LANDDROP_R726
        m_record.up(s.b, gone, s.end, m_wheel, s.ago);
        m_finger = -1;
        m_wheel = false;
        s.logs.push_back(m_record.state == TrackRecord::Back ? "spin-back" : m_record.state == TrackRecord::Still ? "spin-still"
                       : m_record.rate > 0.3 ? "spin-run:2" : m_record.rate > 0.2 ? "spin-run:1" : "spin-run:half");
    }

    void begin(const TrackHandStage &s)
    {
        if (m_heads.empty() == false)
            return;
        std::vector<int> dmx;
        for (const TrackHandLamp &p : s.lamps)
            if (p.kind == TrackHandLamp::Heads && p.known && p.on)
                dmx.push_back(p.dmx);
        std::vector<TrackFigPlace> middles;
        trackSpinMiddles(dmx, &middles);
        for (size_t i = 0; i < dmx.size(); i++)
        {
            Head h;
            h.dmx = dmx[i];
            h.middle = middles[i];
            m_heads.push_back(h);
        }
    }
};

/* =====================================================================
 *  trackcontrol3.cpp asks: what else is on page 3, and what of it a controller can play
 * ===================================================================== */

inline void trackHandsMore(std::vector<TrackHand *> *plays)
{
    plays->push_back(new TrackBounce);
    plays->push_back(new TrackSpin);
}

/** The controller's targets: { what, the page's word, kind }, kind 0 a fader or a wheel, 1 a button (as TrackControl::midiTargets2()) */
struct TrackHandTarget { const char *what, *word; int kind; };
inline const std::vector<TrackHandTarget> &trackHandsMoreTargets()
{
    static const std::vector<TrackHandTarget> all = {
        { "hand-bounce", "BOUNCE", 1 },                      // one ball from the DJ, out into the room
        { "hand-spin", "SPIN", 1 },                          // the record runs, once round a bar; it runs: it is given back on the 1
        { "hand-spin-back", "SPIN BACK", 1 },                // ... thrown back: black, and the bang on the 1
        { "hand-spin-turn", "SPIN TURN", 0 } };              // ... his hand on it: a wheel or a knob
    return all;
}

/** A button of those was pressed or let go of. False: it is not one of them */
inline bool trackHandsMoreButton(TrackHandSet &set, const std::string &what, bool down)
{
    TrackBounce *ball = dynamic_cast<TrackBounce *>(set.play("BOUNCE"));
    TrackSpin *spin = dynamic_cast<TrackSpin *>(set.play("SPIN"));
    if (what == "hand-bounce" && ball != nullptr)
    {
        if (down)
        {
            ball->shoot(set.begins(ball));
            set.said(ball);
        }
        return true;
    }
    if ((what == "hand-spin" || what == "hand-spin-back") && spin != nullptr)
    {
        if (down == false)
            return true;
        if (what == "hand-spin" && spin->goesOn())
        {
            set.give("SPIN");
            return true;
        }
        TrackHandStage &s = set.begins(spin);
        what == "hand-spin" ? spin->run(s) : spin->throwBack(s);
        set.said(spin);
        return true;
    }
    return false;
}

inline bool trackHandsMoreKnob(TrackHandSet &set, const std::string &what, double at)
{
    TrackSpin *spin = dynamic_cast<TrackSpin *>(set.play("SPIN"));
    if (what != "hand-spin-turn" || spin == nullptr)
        return false;
    spin->wheel(at, set.begins(spin));
    set.said(spin);
    return true;
}

#endif // TRACKHANDS2_H
