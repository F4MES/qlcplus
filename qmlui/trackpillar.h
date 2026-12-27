/*
  Q Light Controller Plus - TRACK
  trackpillar.h

  TRACK_APP_PILLAR_R717 (Tobias 12-26: "Tag PIllar med"): PILLAR, a key among HANDS. The pillar just under the wine shelf, the one
  CENTER COLUMN aims at, is the room's heart. His finger down, wherever: the room is dark, all seven heads go to the pillar unseen
  and beat there with the kick. Pulled out from it: how far his finger is, is how far the light runs: on every kick a ring goes out
  from the pillar through the strobe lamps, the bars' beams and the Minis, as far as he has it, and what lies outside is dark. Let go
  at the pillar (or only tapped): the heart beats on. Let go further out: half a beat of dark, and on the next 1 it bursts from the
  pillar through the whole room, and the engine has it.
  Only where there IS a kick: without one nothing beats and no ring runs, the heads glow on the pillar and breathe.

  A TrackHand (trackhands.h): the keys, the chip, giving back, BLACKOUT, the sections and the log are the frame's.
  Plain C++17 / C++20, no Qt.
*/

#ifndef TRACKPILLAR_H
#define TRACKPILLAR_H

#include <algorithm>
#include <cmath>

#include "trackhands.h"

/* ---- what the rig may want turned ---- */
#define PILLAR_X            TRACK_AIM_PILLAR_X               // the pillar's middle on the map (trackaim.h: the one his "Soejle stop" fits) ...
#define PILLAR_Y            TRACK_AIM_PILLAR_Y
#define PILLAR_FALL         4.6      // the heart: full on the kick, and 1 % at the end of the beat
#define PILLAR_BREATH       8.0      // beats a breath takes when there is no kick ...
#define PILLAR_BREATH_LOW   0.12     // ... from here ...
#define PILLAR_BREATH_HIGH  0.38     // ... to here
#define PILLAR_RUNS         1.7      // how fast a ring runs, room lengths a beat (the furthest lamp hangs 0.75 from it: under half a beat)
#define PILLAR_RING_FALL    6.0      // ... and how quick a lamp falls when it has passed
#define PILLAR_BEAM         0.20     // beats a laser beam is lit as the ring passes it
#define PILLAR_WHITE        0.45     // the heads are so much whiter on the kick
#define PILLAR_POOL         0.9      // metres of light on the pillar
#define PILLAR_THERE        5.0      // a head is lit when it is this near its aim, degrees ...
#define PILLAR_COMES        8.0      // ... and comes up over so many more

/* ---- his finger ---- */
#define PILLAR_MOVED        0.035    // room lengths: a finger that has moved less is a tap, wherever it is
#define PILLAR_CLOSE        0.10     // let go nearer the pillar than this: the heart goes on
#define PILLAR_FULL         0.62     // so far out it is the whole room
#define PILLAR_FOLLOW       10.0     // how quick the reach follows him (1 / s): where he puts his finger down is not where the pillar is
#define PILLAR_DARK         0.5      // beats of dark before the burst
#define PILLAR_BURST        0.45     // beats the burst takes to the furthest lamp
#define PILLAR_BURST_FALL   1.3      // ... and how it falls

inline TrackHandVec trackHandPlaceOf(const TrackHandLamp &l) { TrackHandVec p; p.u = l.u; p.v = l.v; return p; }
inline TrackHandVec trackPillarPlace() { TrackHandVec p; p.u = PILLAR_X * TRACK_HAND_WIDE; p.v = PILLAR_Y; return p; }

class TrackPillar : public TrackHand
{
public:
    enum State { Off = 0, Heart, Hand, Wait };
    const char *name() const override { return "PILLAR"; }
    bool runs() const override { return m_state != Off; }
    bool lives() const override { return m_state != Off || m_bang >= 0.0; }
    bool goesOn() const override { return m_state == Heart || m_state == Wait; }
    void stop() override
    {
        m_state = Off;
        m_reach = m_want = 0.0;
        m_go = m_bang = -1.0;
        m_id = -1;
        m_knob = false;
    }

    void down(TrackHandFinger &f, TrackHandStage &s) override
    {
        if (m_state == Hand && m_knob == false)
            return;                                      // (the first finger has it)
        begin(s);
        m_state = Hand;
        m_knob = false;
        m_id = f.id;
        m_moved = false;
    }
    void move(TrackHandFinger &f, TrackHandStage &s) override
    {
        (void)s;
        if (m_state != Hand || f.id != m_id)
            return;
        m_moved = m_moved || std::hypot(f.p.u - f.p0.u, f.p.v - f.p0.v) > PILLAR_MOVED;
        const double d = std::hypot(f.p.u - trackPillarPlace().u, f.p.v - trackPillarPlace().v);
        m_want = m_moved && d > PILLAR_CLOSE ? d : 0.0;
    }
    void up(TrackHandFinger &f, TrackHandStage &s) override
    {
        if (m_state != Hand || f.id != m_id)
            return;
        m_id = -1;
        letGo(s, f.gone);
    }

    void tick(TrackHandStage &s) override
    {
        if (m_bang >= 0.0 && s.b - m_bang > 2.5)
            m_bang = -1.0;
        if (m_state == Off)
            return;
        m_reach += (m_want - m_reach) * (1.0 - std::exp(-PILLAR_FOLLOW * s.dt));
        // the kick is the beat's: is there one on this one?
        const double beat = std::floor(s.b + 1e-6);
        if (beat != m_beat)
        {
            m_beat = beat;
            m_kick = s.kick;
            m_ring = m_reach;                            // (a ring runs as far as he has it when it sets out, or further while he pulls)
        }
        m_ring = std::max(m_ring, m_reach);
        if (m_state == Wait && s.b >= m_go - 1e-6)
            bang(s);
    }
    bool section(TrackHandStage &s, bool held) override
    {
        if (m_state == Wait)
        {
            bang(s);                                     // the 1 he waits for begins a section
            return true;
        }
        if (held == false)
            stop();
        return false;
    }
    bool hushes(double b) const override { return m_state == Wait && m_go - b <= PILLAR_DARK; }

    void light(const TrackHandStage &s, TrackHandFrame &f) override
    {
        const TrackHandVec at = trackPillarPlace();
        if (m_state != Off)
        {
            trackHandOut(s, f, 0.0);
            const double x = trackHandFrac(s.b);
            const double beats = m_kick ? std::exp(-PILLAR_FALL * x) : 0.0;
            const double breath = PILLAR_BREATH_LOW + (PILLAR_BREATH_HIGH - PILLAR_BREATH_LOW)
                                * (0.5 - 0.5 * std::cos(6.283185307179586 * (s.b - m_since) / PILLAR_BREATH)) + 0.3 * trackHandClamp(m_reach / PILLAR_FULL);
            const double ring = m_ring > PILLAR_FULL ? 9.0 : m_ring;
            for (size_t i = 0; i < f.size(); i++)
            {
                const TrackHandLamp &p = s.lamps[i];
                if (p.on == false)
                    continue;
                if (p.kind == TrackHandLamp::Heads)
                {
                    aim(p, f[i], at);
                    f[i].l = (m_kick ? beats : breath) * there(p);
                    f[i].colour = trackHandRoom(m_kick ? PILLAR_WHITE * beats : 0.0);
                    continue;
                }
                if ((p.kind != TrackHandLamp::Strobes && p.kind != TrackHandLamp::Minis) || m_kick == false || m_ring <= 0.02)
                    continue;
                const double d = std::hypot(p.u - at.u, p.v - at.v), y = x - d / PILLAR_RUNS;
                if (d <= ring && y >= 0.0)
                    trackHandRaise(f[i], std::exp(-PILLAR_RING_FALL * y), p.kind == TrackHandLamp::Strobes ? trackHandOther() : trackHandRoom());
            }
            if (m_kick && m_ring > 0.02)
                for (const TrackHandBeam &q : s.beams)
                {
                    const double d = beamAway(q, at), y = x - d / PILLAR_RUNS;
                    if (s.lamps[size_t(q.lamp)].on && d <= ring && y >= 0.0 && y < PILLAR_BEAM)
                        trackHandLight(f[size_t(q.lamp)], q.eye, q.eye % 2 ? TrackBeamOther : TrackBeamRoom);
                }
        }
        if (m_bang < 0.0)
            return;
        // the burst: out from the pillar; each lamp is dark until it is there, and the engine's own room comes up under it as it falls
        const double x = s.b - m_bang;
        for (size_t i = 0; i < f.size(); i++)
        {
            const TrackHandLamp &p = s.lamps[i];
            if (p.on == false || p.kind == TrackHandLamp::Laser || p.kind == TrackHandLamp::Bars)
            {
                if (x < 1.0 && p.kind == TrackHandLamp::Laser)
                    f[i].m = 0.0;                        // (never both laser types)
                if (x < 1.0 && p.kind == TrackHandLamp::Bars)
                    f[i].m = 0.0;
                continue;
            }
            const double y = x - std::hypot(p.u - at.u, p.v - at.v) / 0.75 * PILLAR_BURST;
            if (x < 1.0)
                f[i].m = 0.0;
            if (y >= 0.0)
                trackHandRaise(f[i], std::exp(-(p.kind == TrackHandLamp::Heads ? 1.0 : 2.2) * PILLAR_BURST_FALL * y),
                               p.kind == TrackHandLamp::Strobes ? trackHandOther() : trackHandRoom(0.6 * std::exp(-2.0 * y)));
        }
        if (x < 1.0)
            for (const TrackHandBeam &q : s.beams)
            {
                const double y = x - beamAway(q, at) / 0.75 * PILLAR_BURST;
                if (s.lamps[size_t(q.lamp)].on && y >= 0.0)
                    trackHandLight(f[size_t(q.lamp)], q.eye, q.eye % 2 ? TrackBeamOther : TrackBeamRoom);
            }
    }

    void marks(const TrackHandStage &s, TrackHandMarks *m) const override
    {
        m->words["state"] = m_state == Wait ? "burst" : m_reach > 0.02 ? "ring" : "heart";
        m->place("x", "y", trackPillarPlace());
        m->numbers["r"] = m_reach > 0.02 ? m_reach : 0.0;
        m->numbers["beat"] = trackHandFrac(m_kick ? s.b : (s.b - m_since) / PILLAR_BREATH);       // 0 on the kick; without one a breath
    }

    /** a controller's button: the heart */
    void heart(TrackHandStage &s)
    {
        begin(s);
        m_state = Heart;
    }
    /** a controller's knob, 0 .. 1: how far out; back to nought from outside is the letting go */
    void pull(double v, TrackHandStage &s)
    {
        if (m_state == Off || m_state == Wait)
        {
            begin(s);
            m_state = v > 0.03 ? Hand : Heart;
            m_knob = true;
        }
        if (v > 0.03)
        {
            m_state = Hand;
            m_knob = m_moved = true;
            m_id = -1;
            m_want = PILLAR_CLOSE + (PILLAR_FULL + 0.1 - PILLAR_CLOSE) * trackHandClamp(v);
        }
        else if (m_state == Hand && m_knob)
            letGo(s, false);
    }

    double waits() const override { return m_state == Wait && m_drop ? m_go : -1.0; }                // TRACK_APP_LANDDROP_R726
    bool instead(TrackHandStage &s) override { bang(s); return true; }

    int state() const { return m_state; }                // (for a test)
    double goes() const { return m_go; }
    double banged() const { return m_bang; }

private:
    int m_state = Off, m_id = -1;
    bool m_moved = false, m_kick = true, m_knob = false, m_drop = false;
    double m_reach = 0.0, m_want = 0.0, m_ring = 0.0;    // how far the light runs, room lengths: now, where his finger is, this beat's ring
    double m_since = 0.0, m_beat = -1.0, m_go = -1.0, m_bang = -1.0;

    void begin(TrackHandStage &s)
    {
        if (m_state == Off)
        {
            m_reach = m_want = m_ring = 0.0;
            m_since = s.b;
            m_kick = s.kick;
            m_beat = std::floor(s.b + 1e-6);
        }
        m_go = m_bang = -1.0;
    }
    void letGo(TrackHandStage &s, bool gone)
    {
        m_knob = false;
        if (gone || m_moved == false || m_want <= 0.0)
        {
            m_state = Heart;                             // at the pillar, or a tap: it beats on
            m_want = 0.0;
            s.logs.push_back("pillar:heart");
            return;
        }
        m_state = Wait;
        m_go = s.lands(PILLAR_DARK);                      // TRACK_APP_LANDDROP_R726
        m_drop = s.nears(PILLAR_DARK);
        s.logs.push_back(m_drop ? "pillar:waits:drop" : "pillar:waits");
    }
    void bang(TrackHandStage &s)
    {
        const double at = s.b;
        stop();
        m_bang = at;
        s.ring(trackPillarPlace(), 1.0);
        s.logs.push_back("pillar:burst");
    }
    static double beamAway(const TrackHandBeam &q, const TrackHandVec &at)
    {
        // from the pillar to the nearest place of a beam that goes across the room
        const double du = at.u < q.u0 ? q.u0 - at.u : at.u > q.u1 ? at.u - q.u1 : 0.0;
        return std::hypot(du, q.v - at.v);
    }
    static void aim(const TrackHandLamp &p, TrackHandLight &l, const TrackHandVec &at)
    {
        l.lit = true;                                    // (there(): unseen on its way)
        l.quick = 12.0;
        l.pool = PILLAR_POOL;
        l.way = trackHandClamp(trackHandLong(trackHandTrue(trackHandPlaceOf(p), at)) * TRACK_AIM_ASPECT, 0.15, 1.2);
        if (p.columnPan >= 0)
        {
            l.aim = TrackHandLight::Motor;
            l.pan = p.columnPan;
            l.tilt = p.columnTilt;
            return;
        }
        l.aim = TrackHandLight::Place;                   // another rig: where the pillar stands
        l.at = at;
    }
    static double there(const TrackHandLamp &p)
    {
        // 0 on its way, 1 on the pillar: by its motors, degrees left to go
        if (p.columnPan < 0 || p.pan < 0.0)
            return 1.0;
        const double left = std::max(std::fabs(p.pan - p.columnPan) / 65536.0 * TRACK_AIM_PAN, std::fabs(p.tilt - p.columnTilt) / 65536.0 * TRACK_AIM_TILT);
        return trackHandClamp(1.0 - (left - PILLAR_THERE) / PILLAR_COMES);
    }
};

#endif // TRACKPILLAR_H
