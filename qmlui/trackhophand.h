/*
  Q Light Controller Plus - TRACK
  trackhophand.h

  TRACK_APP_HOP_R733 (Tobias 12-29, the heads that stand still and take turns to blink: "Den effekt maa ogsaa gerne vaere en effekt i control ogsaa"):
  CONTROL's key HOP, the engine's hop on the kick (trackhop.h) in his hand. Tap: it is on, no finger has to come first; tap again: the room's own look is
  back on the 1. Three teams of heads: on every kick the next one is lit where it stands, sharp, and falls with the kick; the others go to a new place in the
  dark. A finger in the room: that is where the next one blinks, as long as it is there. No kick: who is lit stays; in a break the light changes hands softly
  on the 1. In the room's colour and its partner. The rest of the room is out, ON TOP plays on.
  Plain C++, no Qt.
*/

#ifndef TRACKHOPHAND_H
#define TRACKHOPHAND_H


#include <algorithm>
#include <cmath>
#include <vector>
#include "trackhands2.h"
#include "trackhop.h"

#define HOP_FALL     2.6             // how fast a blink falls, a beat ...
#define HOP_LOW      0.02            // ... and how far
#define HOP_QUIET    0.55            // the light in a break without a kick
#define HOP_POOL     0.7             // metres across on the floor: sharp

class TrackHopHand : public TrackHand
{
public:
    int every = 1;                       // SPEED: a blink on every so many beats

    const char *name() const override { return "HOP"; }
    bool runs() const override { return m_on; }
    void stop() override
    {
        m_on = false;
        m_id = -1;
        m_heads.clear();
    }

    void go(TrackHandStage &s)
    {
        if (m_on)
            return;
        m_on = true;
        m_id = -1;
        m_beat = std::floor(s.b);
        m_hop.clear(3, unsigned(s.dice() * 1e6) + 1u);
        m_heads.clear();
        for (size_t k = 0; k < s.lamps.size(); k++)
        {
            const TrackHandLamp &p = s.lamps[k];
            const int row = p.kind == TrackHandLamp::Heads && p.known && p.on ? trackFigIndex(p.dmx) : -1;
            if (row < 0)
                continue;
            Head h;
            h.lamp = k;
            h.row = row;
            m_heads.push_back(h);
        }
        stand(s);
        s.logs.push_back("hop");
    }

    void down(TrackHandFinger &f, TrackHandStage &s) override
    {
        go(s);
        if (m_id < 0)
            m_id = f.id;
        move(f, s);
    }
    void move(TrackHandFinger &f, TrackHandStage &s) override
    {
        (void)s;
        if (f.id == m_id)
            m_finger = f.p;
    }
    void up(TrackHandFinger &f, TrackHandStage &s) override
    {
        (void)s;
        if (f.id == m_id)
            m_id = -1;
    }

    void tick(TrackHandStage &s) override
    {
        if (m_on == false)
            return;
        if (m_hop.lit < 0)
            stand(s);                                        // (the room plays on: they are where that has them)
        const double n = std::floor(s.b);
        if (n != m_beat)
        {
            m_beat = n;
            const int at = int(n - 64.0 * std::floor(n / 64.0));
            m_soft = s.kick == false && s.quiet;
            if (m_soft ? at % 4 == 0 : s.kick && at % std::max(1, every) == 0)
                blink(s);
        }
        for (Head &h : m_heads)
            if (h.time < h.takes)
            {
                h.time = std::min(h.takes, h.time + s.dt);
                const double u = trackFigSmooth(h.time / h.takes);
                h.pan = h.fromPan + (h.toPan - h.fromPan) * u;
                h.tilt = h.fromTilt + (h.toTilt - h.fromTilt) * u;
            }
    }

    void light(const TrackHandStage &s, TrackHandFrame &f) override
    {
        if (m_on == false || m_hop.lit < 0)
            return;                                          // (the room plays on to the first kick)
        trackHandOut(s, f, 0.0);
        const double since = s.b - m_at;
        for (const Head &h : m_heads)
        {
            if (h.lamp >= f.size() || s.lamps[h.lamp].on == false)
                continue;
            const int team = trackHopTeam(h.row, m_hop.teams);
            const bool there = h.known && h.time >= h.takes; // (never lit on its way)
            const double l = team != m_hop.lit || there == false ? 0.0
                           : m_soft ? HOP_QUIET * trackHandClamp(since / 1.0) : HOP_LOW + (1.0 - HOP_LOW) * std::exp(-HOP_FALL * std::fmax(0.0, since));
            trackHandMotor(f[h.lamp], h.pan, h.tilt, HOP_POOL, -1.0, 60.0);
            f[h.lamp].l = l;
            f[h.lamp].lit = true;
            f[h.lamp].colour = team == 1 ? trackHandOther() : trackHandRoom();
        }
    }

    void marks(const TrackHandStage &s, TrackHandMarks *m) const override
    {
        (void)s;
        m->words["state"] = m_id >= 0 ? "hand" : "run";
        if (m_hop.lit >= 0)
        {
            m->numbers["x"] = m_hop.at[m_hop.lit].x / TRACK_AIM_WIDE;
            m->numbers["y"] = m_hop.at[m_hop.lit].y / TRACK_AIM_LONG;
        }
    }

    const TrackHop &hop() const { return m_hop; }            // (for a test)

private:
    struct Head
    {
        size_t lamp = 0;
        int row = 0;
        double pan = 0.0, tilt = 0.0, fromPan = 0.0, fromTilt = 0.0, toPan = 0.0, toTilt = 0.0, time = 0.0, takes = 0.0;
        bool known = false;                                  // where it stands
    };
    bool m_on = false, m_soft = false;
    int m_id = -1;
    double m_beat = 0.0, m_at = 0.0;
    TrackHandVec m_finger;
    TrackHop m_hop;
    std::vector<Head> m_heads;

    void stand(const TrackHandStage &s)
    {
        for (Head &h : m_heads)
            if (h.lamp < s.lamps.size())
            {
                const TrackHandLamp &p = s.lamps[h.lamp];
                h.known = p.pan >= 0.0 && p.tilt >= 0.0;
                h.pan = h.toPan = h.known ? p.pan : 32768.0;
                h.tilt = h.toTilt = h.known ? p.tilt : 32768.0;
            }
    }

    void blink(const TrackHandStage &s)
    {
        const auto now = [this](int row, double *pan, double *tilt) {
            for (const Head &h : m_heads)
                if (h.row == row)
                {
                    *pan = h.toPan;
                    *tilt = h.toTilt;
                    return true;
                }
            return false; };
        m_at = std::floor(s.b);
        m_hop.kick(s.beat * (m_soft ? 4.0 : double(std::max(1, every))), now);
        if (m_id >= 0)
        {
            double x = m_finger.u / TRACK_HAND_WIDE, y = m_finger.v;
            trackAimIn(&x, &y);
            m_hop.points(x * TRACK_AIM_WIDE, y * TRACK_AIM_LONG);
        }
        for (Head &h : m_heads)
        {
            const TrackHop::Place p = m_hop.of(h.row);
            int pan = int(h.pan), tilt = int(h.tilt);
            if (trackHopTeam(h.row, m_hop.teams) == m_hop.lit && h.known && h.time >= h.takes)
                continue;                                    // it stands
            if (trackAimAtRoom(trackFigRow(h.row), p.x / TRACK_AIM_WIDE, p.y / TRACK_AIM_LONG, &pan, &tilt, int(h.pan), int(h.tilt)) == false
                || (std::fabs(pan - h.toPan) < 8.0 && std::fabs(tilt - h.toTilt) < 8.0))
                continue;
            h.fromPan = h.pan;
            h.fromTilt = h.tilt;
            h.toPan = pan;
            h.toTilt = tilt;
            h.time = 0.0;
            h.takes = h.known == false ? 1.2 : std::fmax(0.12, TRACK_HOP_SOFT / 256.0 * std::fmax(std::fabs(pan - h.pan) / TRACK_HOP_PAN, std::fabs(tilt - h.tilt) / TRACK_HOP_TILT));
            h.known = true;
        }
    }
};

#endif // TRACKHOPHAND_H
