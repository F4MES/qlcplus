/*
  Q Light Controller Plus - TRACK
  trackpong.h

  TRACK_APP_PONG_R733 (Tobias 12-29: "Tilfoej ogsaa ping-pong versionen til control ... saa to personer med telefon, kan spille ping-pong i
  rummet."): PONG, one of the GAMES. One player stands at the DJ's end, one at the back wall, each with a phone; the ball is ONE sharp spot
  that goes from end to end and lands on the beat. The room is out. First to three (as in the animation he said yes to: the strobe lamps show it).

    the BALL    five heads hand it on to each other: the next one is aimed in the dark before it lights. When a ball is hit, its whole way is
                known, and shares() plans it: who can see it there, whose motors keep up, who can be there in time
    the BATS    a head for each end, a spot that follows the finger from side to side. No tap in time: the bat has to be where the ball lands.
                Where on the bat it lands gives the way it goes back
    the POINTS  on the strobe lamps, half of them a side, softly in the players' colours
    the BARS    light softly when the ball goes by, at home: they never move
    a MISS      black for a beat, and on the next 1 the winner's colour runs from the loser's end through the whole room. The third is the bang
    nobody at a bat: the engine plays it, and misses now and then. A phone that is gone for five seconds: the engine has its bat until it is back

  It is a play a section does not end; a drop under a game: the ball lands on its 1, a bang in the ball's colour, and it goes on.
  What all games share is trackgame.h.
*/

#ifndef TRACKPONG_H
#define TRACKPONG_H


#include <algorithm>
#include <cmath>
#include <vector>
#include "trackgame.h"

#define PONG_POINTS         0.22     // a point on a strobe lamp
#define PONG_WINS           3
#define PONG_HALF           1.1      // half a bat, metres: how far beside its middle a ball is still hit
#define PONG_HALF_LEAST     0.65     // ... in a long rally it gets smaller from the twelfth hit to the twenty-fourth: somebody has to win
#define PONG_SWAY           2.5      // a ball that lands on the very end of a bat goes so far to that side on its way back
#define PONG_SLOW           8        // beats a crossing, the first four of a point ...
#define PONG_QUICK          4        // ... the next four ...
#define PONG_QUICKER        2        // ... and from then on (GAME_LEAST: else PONG_QUICK stays)
#define PONG_GRACE          0.15     // seconds a bat may come late (the net)

class TrackPong : public TrackGame
{
public:
    const char *name() const override { return "PONG"; }
    bool ballOn() const override { return m_state == Fly || (m_state == Serve && m_b >= m_go - 1.0); }
    double landsAt() const { return m_state == Fly ? m_t1 : -1.0; }
    int hits() const { return m_hits; }

protected:
    int goal() const override { return PONG_WINS; }
    bool busy() const override { return m_state == Fly; }
    void starts(TrackHandStage &s) override { serves(s, 0); }
    void again(TrackHandStage &s) override { serves(s, 1 - m_winner); }        // who lost it has the ball
    void plays1(TrackHandStage &s) override
    {
        if (m_plan.empty() && m_heads.empty() == false && (m_state == Serve || m_state == Fly))
            shares(s, -1);
        if (m_state == Serve && m_b >= m_go)
            flies(s, m_go);
        else if (m_state == Fly && m_b >= m_t1)
            lands(s);
    }
    void songDrops(TrackHandStage &s) override
    {
        // the ball lands on it (beats()): a bang in its colour, and the game goes on
        if (m_state == Lost || m_state == Wave || m_state == End)
            return;
        m_bang = m_b;
        m_bangBy = m_by;
        TrackHandVec p;
        p.u = m_at.x / TRACK_AIM_WIDE * TRACK_HAND_WIDE;
        p.v = m_at.y / TRACK_AIM_LONG;
        s.ring(p, 1.0);
        s.logs.push_back("pong:drop");
    }
    void tells(const TrackHandStage &s, TrackHandMarks *m) const override { (void)s; m->numbers["half"] = half() / TRACK_AIM_WIDE; }

    void bats(const TrackHandStage &s) override
    {
        for (int side = 0; side < 2; side++)
        {
            const int who = plays(side, s.now);
            const Seat &q = m_seats[side];
            if (who != Engine)
            {
                m_bat[side] = who == Desk ? q.deskX : q.x;
                continue;
            }
            const double to = m_state == Fly ? m_aims[side] : GAME_MIDDLE, left = std::max(0.25, (m_to == side ? m_t1 - m_b : 2.0) - 0.4);
            m_bat[side] += trackHandClamp((to - m_bat[side]) * std::min(1.0, 2.2 * s.db / left), -6.0 * s.dt, 6.0 * s.dt);
        }
    }
    void lamps(const TrackHandStage &s, TrackHandFrame &f) const override
    {
        // the points: half of the strobe lamps a side, from its own end on. Before the first ball all of them: this is you
        const std::vector<size_t> row = strobes(s);
        const size_t each = row.size() / 2;
        const bool first = m_state == Serve && m_points[0] + m_points[1] == 0;
        for (size_t k = 0; k < each; k++)
            for (int side = 0; side < 2; side++)
            {
                const size_t i = side == 0 ? row[k] : row[row.size() - 1 - k];
                if (s.lamps[i].on && m_state != Lost && (first || int(k) < m_points[side]))
                    trackHandRaise(f[i], PONG_POINTS, hue(side));
            }
    }

private:
    int m_hits = 0;                                          // of this point
    double m_aims[2] = { GAME_MIDDLE, GAME_MIDDLE };

    double half() const { return PONG_HALF - (PONG_HALF - PONG_HALF_LEAST) * trackHandClamp((m_hits - 12) / 12.0); }
    /** how long the next crossing is. A drop that is near enough is what a ball lands on */
    double beats(const TrackHandStage &s) const
    {
        const double beat = beatOf(s);
        double n = m_hits < 4 ? PONG_SLOW : m_hits < 8 || PONG_QUICKER * beat < GAME_LEAST ? PONG_QUICK : PONG_QUICKER;
        if (s.still == false && s.drop < 1e8)
        {
            const double left = std::round(s.drop + m_k - m_t1);
            if (left >= 2.0 && left * beat >= GAME_LEAST && left < 2.0 * n)
                n = left <= 1.5 * n ? left : std::ceil(left / 2.0);
        }
        return n;
    }
    void serves(TrackHandStage &s, int side)
    {
        m_state = Serve;
        m_by = side;
        m_to = 1 - side;
        m_hits = 0;
        m_a.y = side == 0 ? GAME_FRONT : GAME_REAR;
        m_a.x = folded(m_bat[side]);
        m_at = m_a;
        way(s, 0.0);
        m_t0 = m_t1 = m_go;                                  // (beats(): counted from here)
        m_t1 = m_go + beats(s);
        m_plan.clear();
        if (m_heads.empty() == false)
            shares(s, -1);
    }
    /** which way it goes: from where on the bat it was, a little of its own */
    void way(TrackHandStage &s, double on) { m_dx = PONG_SWAY * trackHandClamp(on, -1.0, 1.0) + 1.5 * (s.dice() - 0.5); }
    void flies(TrackHandStage &s, double from)
    {
        m_state = Fly;
        m_t0 = from;
        m_hit[m_by] = from;
        // what the engine does with the ball that comes to a bat of its own: now and then it stands too far off
        const double n = m_t1 - m_t0, miss = n >= 7.0 ? 0.12 : n >= 3.5 ? 0.22 : 0.34, to = folded(m_a.x + m_dx);
        double off = (s.dice() - 0.5) * 1.5 * PONG_HALF;
        if (s.dice() < miss)
            off = (to < GAME_MIDDLE ? 1.0 : -1.0) * (PONG_HALF + 0.4 + s.dice());
        m_aims[m_to] = to + off;
        m_aims[1 - m_to] = GAME_MIDDLE + (s.dice() - 0.5) * 1.5;
    }
    void lands(TrackHandStage &s)
    {
        m_at = at(m_t1);
        const int side = m_to;
        const double on = (m_at.x - m_bat[side]) / half();
        if (std::fabs(on) > 1.0)
        {
            if (plays(side, s.now) != Engine && (m_b - m_t1) * beatOf(s) < PONG_GRACE)
                return;                                      // (his finger may be there already: the net)
            s.logs.push_back(side == 0 ? "pong:miss:dj" : "pong:miss:back");
            loses(s, side);
            return;
        }
        const int has = m_plan.empty() ? -1 : int(m_plan.back().head);
        m_hits++;
        m_by = side;
        m_to = 1 - side;
        m_a = m_at;
        way(s, on);
        const double from = m_t1, n = beats(s);
        m_t1 = from + n;
        flies(s, from);
        shares(s, has);
    }
};

#endif // TRACKPONG_H
