/*
  Q Light Controller Plus - TRACK
  trackgames.h

  TRACK_APP_GAMES_R733 (Tobias 12-29: yes to the bomb and the duel, as in the animations he has seen): the two other games for two phones in the room.
  What they share with PONG (the ends, the clock, the way from head to head, the bang) is trackgame.h.

    BOMB  a glowing spot lies with one of the two and ticks on the beat. A stroke away from him throws it over: two beats in the air. He has to keep it
          a beat before he can throw. The strobe lamps are the fuse: they go out one by one, and it ticks twice, then four times a beat. It goes off on
          the song's drop when one comes in 4 to 16 bars, else after 8 bars. Who has it then has lost, also when it is still on its way to him.
    DUEL  two spots, one each; then black, only a weak heartbeat on every other beat. On a beat nobody knows (4 to 16 of them later) the whole room
          flashes once. The first who taps wins; too early loses. Each phone measures its own time from its own flash, so the net does not count.

  Plain C++17 / C++20, no Qt.
*/

#ifndef TRACKGAMES_H
#define TRACKGAMES_H


#include <algorithm>
#include <cmath>
#include <vector>
#include "trackgame.h"

#define GAME_FIRE           0xFF9628u    // the bomb ...
#define GAME_FLASH          0xFFF0DEu    // ... and the duel's flash: warm white of red, green and blue, never the W

#define BOMB_BEATS          32.0     // the fuse, when no drop comes ...
#define BOMB_LEAST          16.0     // ... and how near and how far a drop may be to be what it goes off on
#define BOMB_MOST           64.0
#define BOMB_FLIES          2.0      // beats (four where two are too quick for the motors)
#define BOMB_KEEPS          1.0      // ... so long he has it before he can throw it
#define BOMB_FUSE           0.35     // the strobe lamps
#define DUEL_LEAST          4        // beats of dark at the least ...
#define DUEL_MORE           13       // ... and so many more, by dice
#define DUEL_WAITS          0.40     // seconds the other one's time may still come in after the first
#define DUEL_LONGEST        8.0      // beats; nobody taps: once more

class TrackBomb : public TrackGame
{
public:
    const char *name() const override { return "BOMB"; }
    bool ballOn() const override { return m_state == Fly || m_state == Hold; }
    int has() const { return m_state == Fly ? m_to : m_by; }                   // who would lose it now
    double left() const { return m_bangs - m_b; }
    void act(TrackHandStage &s, int side, int ms) override
    {
        (void)ms;
        if (m_state != Hold || side != m_by || m_b < m_since + BOMB_KEEPS)
            return;
        m_state = Fly;
        m_t0 = m_b;
        m_t1 = std::max(std::round(m_b + flies(s)), m_b + flies(s) - 0.25);    // (it lands on a beat)
        m_hit[side] = m_b;
        s.logs.push_back(side == 0 ? "bomb:throw:dj" : "bomb:throw:back");
    }

protected:
    void starts(TrackHandStage &s) override
    {
        m_state = Serve;
        const double drop = s.still || s.drop > 1e8 ? -1.0 : s.drop + m_k - m_go;
        m_bangs = m_go + (drop >= BOMB_LEAST && drop <= BOMB_MOST ? drop : BOMB_BEATS);
        m_fuse = m_bangs - m_go;
        lies(s, s.dice() < 0.5 ? 0 : 1, m_go, -1);
        m_state = Serve;
    }
    void plays1(TrackHandStage &s) override
    {
        if (m_state != Serve && m_state != Hold && m_state != Fly)
            return;
        if (m_plan.empty() && m_heads.empty() == false)
            shares(s, -1);
        if (m_state == Serve && m_b >= m_go)
            m_state = Hold;
        if (m_state != Serve && m_b >= m_bangs)
            return bang(s);
        if (m_state == Hold)
        {
            m_t0 = m_b;                                      // (the way over is ready all the time: the next head stands where it will take it)
            m_t1 = m_b + flies(s);
            if (plays(m_by, s.now) == Engine && m_b > m_since + m_think)
                act(s, m_by, 0);
        }
        else if (m_state == Fly && m_b >= m_t1)
            lies(s, m_to, m_t1, m_plan.empty() ? -1 : int(m_plan.back().head));
    }
    void songDrops(TrackHandStage &s) override
    {
        if (m_state == Hold || m_state == Fly)
            bang(s);                                         // (a drop is a drop, also one that came sooner than he thought)
    }
    double ballGlow() const override { return tick1(); }
    TrackHandColour ballHue() const override { return trackHandOwn(GAME_FIRE); }
    double batGlow(int side) const override { return m_state == Serve ? 1.0 : m_state == Fly || (m_state == Hold && side != m_by) ? 0.8 : m_state == Hold ? 0.3 : 0.0; }
    void lamps(const TrackHandStage &s, TrackHandFrame &f) const override
    {
        if (m_state != Hold && m_state != Fly)
            return;
        const std::vector<size_t> row = strobes(s);
        const double l = left() / std::max(1.0, m_fuse) * double(row.size());
        for (size_t k = 0; k < row.size(); k++)
            if (s.lamps[row[k]].on && l > double(k))
                trackHandRaise(f[row[k]], l > double(k) + 1.0 ? BOMB_FUSE : BOMB_FUSE * tick1(), trackHandOwn(GAME_FIRE));
    }
    void tells(const TrackHandStage &s, TrackHandMarks *m) const override
    {
        const bool on = m_state == Hold || m_state == Fly;
        m->numbers["has"] = on ? has() : -1;
        m->numbers["fuse"] = on ? trackHandClamp(left() / std::max(1.0, m_fuse)) : 1.0;
        m->numbers["ticks"] = ticks();
        m->numbers["tick"] = tick1();
        m->numbers["can"] = m_state == Hold && m_b >= m_since + BOMB_KEEPS ? 1.0 : 0.0;
        m->numbers["left1"] = 1000.0 * beatOf(s) * std::max(0.0, left());
    }

private:
    double m_bangs = 0.0, m_fuse = BOMB_BEATS, m_since = 0.0, m_think = 3.0;

    double ticks() const { return left() > 16.0 ? 1.0 : left() > 8.0 ? 2.0 : 4.0; }
    double tick1() const { return 0.28 + 0.72 * std::exp(-3.4 * trackHandFrac((m_b - m_go) * ticks())); }
    static double flies(const TrackHandStage &s) { return BOMB_FLIES * beatOf(s) < GAME_LEAST ? 2.0 * BOMB_FLIES : BOMB_FLIES; }
    void lies(TrackHandStage &s, int side, double since, int hasHead)
    {
        m_state = Hold;
        m_by = side;
        m_to = 1 - side;
        m_a.x = GAME_MIDDLE;
        m_a.y = side == 0 ? GAME_FRONT : GAME_REAR;
        m_at = m_a;
        m_dx = 0.0;
        m_since = since;
        m_think = left() < 7.0 ? 1.0 + 2.4 * s.dice() : 1.5 + 3.5 * s.dice();
        // planned as if it went over in a beat and a half: so long the others have to get to their places in the dark
        m_t0 = m_b + 1.5;
        m_t1 = m_t0 + flies(s);
        m_plan.clear();
        if (m_heads.empty() == false)
            shares(s, hasHead);
    }
    void bang(TrackHandStage &s)
    {
        s.logs.push_back(has() == 0 ? "bomb:bang:dj" : "bomb:bang:back");
        m_winner = 1 - has();
        m_go = m_b;
        scores(s);
    }
};

class TrackDuel : public TrackGame
{
public:
    const char *name() const override { return "DUEL"; }
    bool ballOn() const override { return false; }
    /** `ms`: his time from his own screen's flash; 0 or less: he was too early; under -1: ask the clock here (the desk) */
    void act(TrackHandStage &s, int side, int ms) override
    {
        if (m_state == Dark && ms <= 0)
        {
            m_early = side;
            s.logs.push_back(side == 0 ? "duel:early:dj" : "duel:early:back");
            loses(s, side);
        }
        else if (m_state == Go && m_ms[side] <= 0.0)
        {
            const double here = 1000.0 * (m_b - m_now) * beatOf(s);
            if (ms <= 0 && ms >= -1)                         // (his screen had not flashed yet)
            {
                m_early = side;
                return loses(s, side);
            }
            // (his own clock, but never more than what has gone by here, and never quicker than anybody is)
            m_ms[side] = std::max(60.0, ms > 0 ? std::min(double(ms), here) : here);
            m_hit[side] = m_b;
            if (m_first < 0.0)
                m_first = s.now;
        }
    }

protected:
    void starts(TrackHandStage &s) override
    {
        m_state = Serve;
        m_early = -1;
        m_rounds = 0;
        dark(s);
    }
    void plays1(TrackHandStage &s) override
    {
        if (m_state == Serve && m_b >= m_go)
            m_state = Dark;
        if (m_state == Dark && m_b >= m_now)
            m_state = Go;
        if (m_state != Go)
            return;
        const double here = 1000.0 * (m_b - m_now) * beatOf(s);
        for (int side = 0; side < 2; side++)
            if (plays(side, s.now) == Engine && m_ms[side] <= 0.0 && here >= m_own[side])
                act(s, side, int(m_own[side]));
        if (m_first >= 0.0 && s.now - m_first >= DUEL_WAITS)
        {
            const bool dj = m_ms[1] <= 0.0 || (m_ms[0] > 0.0 && m_ms[0] <= m_ms[1]);
            m_winner = dj ? 0 : 1;
            s.logs.push_back("duel:" + std::to_string(int(m_ms[0])) + "-" + std::to_string(int(m_ms[1])));
            m_state = Lost;
            m_go = std::ceil(m_b);
        }
        else if (m_first < 0.0 && m_b > m_now + DUEL_LONGEST)
        {
            if (++m_rounds > 1)
            {
                s.logs.push_back("duel:nobody");
                back = s.still ? s.b : s.next1();
                m_now = m_b;                                 // (over on the 1)
                return;
            }
            m_go = m_b;
            dark(s);
            m_state = Dark;
        }
    }
    double batGlow(int side) const override
    {
        if (m_state == Serve)
            return trackHandClamp((m_go - m_b) * 1.5);       // (they fade out into the dark)
        return m_state == Go && m_b > m_now + 0.8 && m_ms[side] > 0.0 ? 1.0 : 0.0;
    }
    void lamps(const TrackHandStage &s, TrackHandFrame &f) const override
    {
        if (m_state == Dark)
        {
            const double x = trackHandFrac((m_b - m_go) / 2.0) * 2.0, v = x < 1.0 ? 0.14 * std::exp(-4.0 * x) : 0.0;
            for (size_t i = 0; i < f.size() && v > 0.01; i++)
                if (s.lamps[i].kind == TrackHandLamp::Strobes && s.lamps[i].on)
                    trackHandRaise(f[i], v, trackHandOwn(GAME_FLASH));
        }
        else if (m_state == Go)
        {
            const double v = std::exp(-2.2 * (m_b - m_now));
            for (size_t i = 0; i < f.size() && v > 0.02; i++)
            {
                if (s.lamps[i].on == false || s.lamps[i].kind == TrackHandLamp::Laser)
                    continue;
                if (s.lamps[i].kind != TrackHandLamp::Bars)
                    trackHandRaise(f[i], v, trackHandOwn(GAME_FLASH));
                else if (v > f[i].l)
                {
                    f[i].l = v;
                    std::fill(f[i].eyes, f[i].eyes + 8, static_cast<unsigned char>(TrackBeamWhite));
                }
            }
        }
    }
    void tells(const TrackHandStage &s, TrackHandMarks *m) const override
    {
        const double beat = 1000.0 * beatOf(s);
        // (the phones hear of it a quarter of a second before, so that each of them flashes with the room)
        const double to = (m_now - m_b) * beat;
        m->numbers["now"] = m_state == Dark && to < 250.0 ? std::max(0.0, to) : m_state == Go ? to : 9999.0;
        m->numbers["t0"] = m_ms[0];
        m->numbers["t1"] = m_ms[1];
        m->numbers["early"] = m_early;
    }

private:
    double m_now = 0.0, m_ms[2] = { 0.0, 0.0 }, m_own[2] = { 250.0, 250.0 }, m_first = -1.0;
    int m_early = -1, m_rounds = 0;

    void dark(TrackHandStage &s)
    {
        m_now = std::ceil(m_go - 1e-6) + DUEL_LEAST + std::floor(s.dice() * DUEL_MORE);
        m_first = -1.0;
        for (int side = 0; side < 2; side++)
        {
            m_ms[side] = 0.0;
            m_own[side] = 200.0 + 220.0 * s.dice();
        }
    }
};

#endif // TRACKGAMES_H
