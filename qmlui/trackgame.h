/*
  Q Light Controller Plus - TRACK
  trackgame.h

  TRACK_APP_GAMES_R733: what the games for two in the room have in common (Tobias 12-29: "saa to personer med telefon, kan spille ping-pong i rummet",
  and yes to the bomb and the duel). trackpong.h is PONG, trackgames.h BOMB and DUEL; trackcontrolgames.h is the program's side.

    the SEATS   two ends: 0 stands by the DJ, 1 at the back wall. A phone each, a finger on the desk, or the engine
    the CLOCK   its own, in beats, laid on the music's. The deck stands still or there is none: it goes on at 125 beats a minute
    the WAY     a spot of light that goes from end to end, handed on from head to head in the dark; shares() plans who has it when
    the END     black for a beat, and on the next 1 the winner's colour runs through the room; the last one is the bang, and the show is back

  All of it lies on the big floor right of the wine shelf, and a head that does not see the place is dark (trackseen.h).
  A TrackHand (trackhands.h): the key, the chip, giving back, BLACKOUT and the log are the frame's.
  Metres on the map (x to the right, y from the DJ), the heads by trackaim.h. Plain C++17 / C++20, no Qt.
*/

#ifndef TRACKGAME_H
#define TRACKGAME_H

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "trackhands.h"
#include "trackhandaim.h"
#if __has_include("trackseen.h")
#include "trackseen.h"                   // TRACK_APP_SHELF_R733: the shelf and the pillars
#define GAME_SEES(dmx, x, y) trackSeen(dmx, x, y)
#else
#define GAME_SEES(dmx, x, y) trackAimSees(dmx, (x) / TRACK_AIM_WIDE, (y) / TRACK_AIM_LONG)
#endif

/* ---- where it is played, metres ---- */
#define GAME_LEFT           5.2      // from side to side: right of the shelf ...
#define GAME_RIGHT          10.4
#define GAME_MIDDLE         7.8
#define GAME_FRONT          2.7      // ... where the spot lands at the DJ's end (the booth is free) ...
#define GAME_REAR           10.4     // ... and at the back (in front of the two pillars there)
#define GAME_FRONT_BAT      2.2      // the players' own spots are just behind
#define GAME_REAR_BAT       10.85
#define GAME_FRONT_HEAD     23       // the head that is the player's at the DJ's end ...
#define GAME_REAR_HEAD      1        // ... and at the back
#define GAME_POOL           1.3      // the spot, metres across
#define GAME_BAT_POOL       1.5
#define GAME_BAT_LIGHT      0.42     // a player's own light; full when something happens there
#define GAME_BARS           0.35     // a laser bar when the spot goes by ...
#define GAME_BARS_FALL      4.0      // ... and how quick it falls, a beat
#define GAME_HOMES          1.2      // beats of the last bang the bars are in
/* ---- time ---- */
#define GAME_LEAST          0.90     // seconds: no way from end to end is quicker than this (the heads' motors, the handing over)
#define GAME_AWAY           5.0      // seconds without a word: the engine has that end ...
#define GAME_GONE           10.0     // ... and when all of them are gone: over
#define GAME_LONGEST        240.0    // seconds
#define GAME_OWN_BEAT       0.48     // no deck: 125 beats a minute
/* ---- the motors ---- */
#define GAME_PAN            160.0    // degrees a second it is asked for at the most (CONTROL_PAN_SPEED 180) ...
#define GAME_TILT           98.0     // ... (110)
#define GAME_STEPS          24       // a way is planned in so many

class TrackGame : public TrackHand
{
public:
    enum State { Off = 0, Serve, Fly, Lost, Wave, End, Hold, Dark, Go };
    enum Who { Engine = 0, Phone, Desk };
    struct Spot { double x = 0.0, y = 0.0; };

    int takes() const override { return TakesRoom | TakesBars; }
    bool key() const override { return false; }              // (one key for all of them: GAMES, trackcontrolgames.h)
    bool runs() const override { return m_state != Off; }
    bool ownClock() const override { return true; }
    bool finishes() const override { return true; }
    bool ownHeat() const override { return true; }           // (WHITE leaves the players' colours alone)
    void stop() override
    {
        m_state = Off;
        m_heads.clear();
        m_plan.clear();
        m_began = m_drop = m_bang = -1.0;
        for (Seat &q : m_seats)
            q = Seat();
        m_phones = false;
    }

    /* ---- the seats. 0 stands at the DJ's end, 1 at the back ---- */
    /** a phone sits down: its end, or -1, both are taken. The first one has the DJ's end */
    int sits(const std::string &who, double now)
    {
        const int has = seatOf(who);
        if (has >= 0)
            return has;
        for (int side = 0; side < 2; side++)
        {
            Seat &q = m_seats[side];
            if (q.who.empty() == false && now - q.heard < GAME_GONE)
                continue;
            q.who = who;
            q.heard = now;
            q.x = GAME_MIDDLE;
            q.in = busy() == false;                          // (PONG: between two points)
            m_phones = true;
            return side;
        }
        return -1;
    }
    int seatOf(const std::string &who) const { return who.empty() ? -1 : m_seats[0].who == who ? 0 : m_seats[1].who == who ? 1 : -1; }
    /** where his finger has the bat, 0 .. 1 across the room; `x` under 0: only that he is there */
    void phone(const std::string &who, double x, double now)
    {
        const int side = seatOf(who);
        if (side < 0)
            return;
        m_seats[side].heard = now;
        if (x >= 0.0)
            m_seats[side].x = inside(x * TRACK_AIM_WIDE);
    }
    void leaves(const std::string &who)
    {
        const int side = seatOf(who);
        if (side >= 0)
            m_seats[side] = Seat();
    }
    /** a finger on the desk's room: the bat it is nearest to is his for as long as it is down */
    void desk(int id, double x, double y, double now)
    {
        int side = m_seats[0].desk == id ? 0 : m_seats[1].desk == id ? 1 : -1;
        if (side < 0)
            side = y < 0.5 ? 0 : 1;
        m_seats[side].desk = id;
        m_seats[side].deskHeard = now;
        m_seats[side].deskX = inside(x * TRACK_AIM_WIDE);
    }
    void deskOff(int id)
    {
        for (Seat &q : m_seats)
            if (q.desk == id)
                q.desk = -1;
    }
    int deskSide(int id) const { return m_seats[1].desk == id ? 1 : 0; }
    bool deskHas(int id) const { return m_seats[0].desk == id || m_seats[1].desk == id; }
    int plays(int side, double now) const
    {
        const Seat &q = m_seats[side];
        return q.desk >= 0 && now - q.deskHeard < 3.0 ? Desk : q.who.empty() == false && q.in && now - q.heard < GAME_AWAY ? Phone : Engine;
    }

    /* ---- it begins ---- */
    void begin(TrackHandStage &s)
    {
        const Seat keep[2] = { m_seats[0], m_seats[1] };     // (who has sat down already plays)
        const bool phones = m_phones;
        stop();
        for (int side = 0; side < 2; side++)
        {
            m_seats[side] = keep[side];
            m_seats[side].in = true;
        }
        m_phones = phones;
        m_began = m_heard = s.now;
        m_b = m_k = 0.0;
        m_laid = false;
        m_points[0] = m_points[1] = 0;
        m_winner = -1;
        m_bat[0] = m_bat[1] = GAME_MIDDLE;
        m_hit[0] = m_hit[1] = -100.0;
        std::fill(m_passed, m_passed + 512, -100.0);
        lays(s);
        m_go = one(s, 3.0);                                  // the heads have to get there, and both have to see where they stand
        starts(s);
    }
    /** what a phone (or a finger on the desk) does besides standing somewhere: BOMB throws, DUEL hits. `ms`: DUEL, his own time */
    void acts(const std::string &who, int ms, TrackHandStage &s)
    {
        const int side = seatOf(who);
        if (side >= 0 && plays(side, s.now) == Phone)
            act(s, side, ms);
    }
    virtual void act(TrackHandStage &s, int side, int ms) { (void)s; (void)side; (void)ms; }

    /* ---- time ---- */
    void down(TrackHandFinger &f, TrackHandStage &s) override { (void)f; (void)s; }          // (TrackControl::gameFinger())
    void tick(TrackHandStage &s) override
    {
        if (m_state == Off)
            return;
        lays(s);
        if (m_heads.empty())
            order(s);
        if (s.drop < 1e8)
            m_drop = s.drop;
        // everybody has gone, or it has lasted long enough: over on the 1
        for (const Seat &q : m_seats)
            m_heard = std::max(m_heard, std::max(q.who.empty() ? 0.0 : q.heard, q.deskHeard));
        if (back < 0.0 && m_state != End && ((m_phones && s.now - m_heard > GAME_GONE) || s.now - m_began > GAME_LONGEST))
        {
            s.logs.push_back(s.now - m_began > GAME_LONGEST ? "game:time" : "game:nobody");
            if (s.still)
                return stop();
            back = s.next1();
        }
        bats(s);
        if (m_state == Lost && m_b >= m_go)
            scores(s);
        else if (m_state == Wave && m_b >= m_go + 2.0)
        {
            m_go += 4.0;
            again(s);
        }
        else if (m_state == End && m_b >= m_go + 6.0)
            return stop();                                   // (the room is back already)
        else
            plays1(s);
        if (m_state != Off)
            moves(s);
    }
    bool section(TrackHandStage &s, bool held) override
    {
        (void)held;
        if (m_drop >= 0.0 && std::fabs(s.b - m_drop) < 0.6 && m_state != Off)
            songDrops(s);
        m_drop = -1.0;
        return true;
    }

    /* ---- the light ---- */
    void light(const TrackHandStage &s, TrackHandFrame &f) override
    {
        if (m_state == Off)
            return;
        const double x = m_b - m_go, comes = m_state == End ? trackHandClamp((x - 2.0) / 3.5) : 0.0;
        if (comes > 0.0)
        {
            // the bang is over: the show comes back softly under what is left of it
            for (size_t i = 0; i < f.size(); i++)
                f[i].m = std::min(f[i].m, comes * comes);
            runs1(s, f, m_winner, x, 0.5, 0.75);
            return;
        }
        trackHandOut(s, f, 0.0);
        heads(s, f);
        for (size_t i = 0; i < f.size(); i++)
            if (s.lamps[i].kind == TrackHandLamp::Bars && s.lamps[i].on)
            {
                const double v = s.lamps[i].dmx < 512 ? GAME_BARS * std::exp(-GAME_BARS_FALL * std::max(0.0, m_b - m_passed[s.lamps[i].dmx])) : 0.0;
                if (v > 0.01)
                    beams(f[i], v, m_passedBy);
            }
        if (m_state == Wave || m_state == End)
            runs1(s, f, m_winner, x, m_state == End ? 0.5 : 1.5, m_state == End ? 0.75 : 1.6);
        if (m_bang >= 0.0 && m_b - m_bang < 2.5)
            for (size_t i = 0; i < f.size(); i++)
                raise(s, f, i, std::exp(-1.8 * (m_b - m_bang)), m_bangBy);
        lamps(s, f);
    }

    void marks(const TrackHandStage &s, TrackHandMarks *m) const override
    {
        static const char *const words[] = { "off", "serve", "fly", "lost", "wave", "end", "hold", "dark", "go" };
        m->words["state"] = words[m_state];
        m->words["c0"] = hues[0];
        m->words["c1"] = hues[1];
        m->numbers["x"] = m_at.x / TRACK_AIM_WIDE;
        m->numbers["y"] = m_at.y / TRACK_AIM_LONG;
        m->numbers["on"] = ballOn() ? 1.0 : 0.0;
        m->numbers["by"] = m_by;
        m->numbers["win"] = m_winner;
        for (int side = 0; side < 2; side++)
        {
            const std::string n = std::to_string(side);
            m->numbers["b" + n] = m_bat[side] / TRACK_AIM_WIDE;
            m->numbers["p" + n] = m_points[side];
            m->numbers["w" + n] = plays(side, s.now);
            m->numbers["h" + n] = m_b - m_hit[side] < 0.35 ? 1.0 : 0.0;
        }
        m->numbers["y0"] = GAME_FRONT / TRACK_AIM_LONG;
        m->numbers["y1"] = GAME_REAR / TRACK_AIM_LONG;
        m->numbers["left"] = GAME_LEFT / TRACK_AIM_WIDE;
        m->numbers["right"] = GAME_RIGHT / TRACK_AIM_WIDE;
        // its way, for a page that draws it between two words from here: from where, how far to the side, how much of it is gone, the ms that are left
        const double beat = beatOf(s);
        m->numbers["from"] = m_a.x / TRACK_AIM_WIDE;
        m->numbers["way"] = m_dx / TRACK_AIM_WIDE;
        m->numbers["gone"] = m_state == Fly ? trackHandClamp((m_b - m_t0) / (m_t1 - m_t0)) : 0.0;
        m->numbers["ms"] = 1000.0 * beat * (m_state == Fly ? std::max(0.0, m_t1 - m_b) : m_state == Serve ? std::max(0.0, m_go - m_b) : 0.0);
        m->numbers["beat"] = 1000.0 * beat;
        tells(s, m);
    }

    std::string hues[2];                                     // the players' colours, the palette's words (trackcontrolgames.h picks them)

    /* (for a test, and the program's side) */
    int state() const { return m_state; }
    int points(int side) const { return m_points[side]; }
    int winner() const { return m_winner; }
    double clock() const { return m_b; }
    Spot ball() const { return m_at; }
    virtual bool ballOn() const { return m_state == Fly; }
    double bat(int side) const { return m_bat[side]; }
    struct Head                                              // one that plays: the ball's, or a player's
    {
        size_t lamp = 0;
        int dmx = 0, bat = -1;                               // -1: the ball's
        double pan = 32768.0, tilt = 32768.0, lit = 0.0, far1 = 0.3;
    };
    struct Part { size_t head = 0; double from = 0.0, to = 0.0; };             // of the spot's way: whose it is, beats after m_t0
    const std::vector<Head> &heads() const { return m_heads; }
    const std::vector<Part> &plan() const { return m_plan; }
    /** the laser bars' mirrors are held at home; the engine has them back in the dark before the room is */
    bool holds(const TrackHandStage &s) const { return m_state != Off && (m_state != End || m_b < m_go + GAME_HOMES) && (back < 0.0 || back - s.b > 0.35); }

protected:
    /* ---- what each of them is ---- */
    virtual void starts(TrackHandStage &s) = 0;              // the heads go to their places; it is on at m_go
    virtual void plays1(TrackHandStage &s) = 0;              // every frame
    virtual void again(TrackHandStage &s) { (void)s; }       // after a point that was not the last one
    virtual void songDrops(TrackHandStage &s) { (void)s; }       // the song's drop falls now
    virtual int goal() const { return 1; }
    virtual void bats(const TrackHandStage &s) { (void)s; }
    virtual void lamps(const TrackHandStage &s, TrackHandFrame &f) const { (void)s; (void)f; }         // the strobe lamps, and what lies over all
    virtual void tells(const TrackHandStage &s, TrackHandMarks *m) const { (void)s; (void)m; }
    virtual bool busy() const { return false; }              // somebody who sits down now has to wait
    virtual double ballGlow() const { return 1.0; }
    virtual TrackHandColour ballHue() const { return hue(m_by); }
    virtual double batGlow(int side) const { return (m_state == Lost && side != m_winner) || m_state == Wave || m_state == End ? 0.0 : 1.0; }

    struct Seat
    {
        std::string who;                                     // the phone's name ("": nobody)
        bool in = false;                                     // ... it plays (not before the point that runs is over)
        double heard = -100.0, x = GAME_MIDDLE;
        int desk = -1;                                       // a finger on the desk
        double deskHeard = -100.0, deskX = GAME_MIDDLE;
    };
    int m_state = Off;
    Seat m_seats[2];
    bool m_phones = false, m_laid = false;
    double m_began = -1.0, m_heard = 0.0;                    // seconds
    double m_b = 0.0, m_k = 0.0;                             // its own clock, beats; and how it lies on the music's
    int m_points[2] = { 0, 0 };
    int m_winner = -1, m_by = 0, m_to = 1;                   // of the last point; whose colour the spot has; whose end it goes to
    Spot m_a, m_at;                                          // where its way began; the spot now
    double m_dx = 0.0, m_t0 = 0.0, m_t1 = 1.0;               // ... how far it goes to the side (before the walls), from beat to beat
    double m_go = 0.0;                                       // the serve; the wave
    double m_bat[2] = { GAME_MIDDLE, GAME_MIDDLE }, m_hit[2] = { -100.0, -100.0 };
    double m_drop = -1.0, m_bang = -1.0;
    int m_bangBy = 0, m_passedBy = 0;
    double m_passed[512] = { 0.0 };                          // a laser bar -> when the spot went by
    std::vector<Head> m_heads;
    std::vector<Part> m_plan;
    double m_cost = 0.0;

    static double beatOf(const TrackHandStage &s) { return s.still ? GAME_OWN_BEAT : s.beat; }
    static double inside(double x) { return trackHandClamp(x, GAME_LEFT, GAME_RIGHT); }
    static double folded(double x)                           // the side walls
    {
        const double w = GAME_RIGHT - GAME_LEFT, t = trackHandFrac((x - GAME_LEFT) / (2.0 * w)) * 2.0 * w;
        return GAME_LEFT + (t > w ? 2.0 * w - t : t);
    }
    Spot at(double b) const
    {
        const double k = trackHandClamp((b - m_t0) / std::max(0.01, m_t1 - m_t0));
        Spot p;
        p.x = folded(m_a.x + m_dx * k);
        p.y = m_a.y + ((m_to == 1 ? GAME_REAR : GAME_FRONT) - m_a.y) * k;
        return p;
    }
    /** which head has the spot (-1: none) */
    int hasIt() const
    {
        int has = -1;
        for (const Part &p : m_plan)
            if (has < 0 || m_b >= m_t0 + p.from - 1e-6)
                has = int(p.head);
        return has;
    }

    /** this one has lost the point: black, and on the next 1 it is the other one's */
    void loses(TrackHandStage &s, int side)
    {
        m_state = Lost;
        m_winner = 1 - side;
        m_go = one(s, 0.75);
        m_plan.clear();
    }
    void scores(TrackHandStage &s)
    {
        m_points[m_winner]++;
        m_state = m_points[m_winner] >= goal() ? End : Wave;
        m_plan.clear();
        TrackHandVec p;
        p.u = 0.5 * TRACK_HAND_WIDE;
        p.v = m_winner == 0 ? 1.0 : 0.0;
        s.ring(p, m_state == End ? 1.0 : 2.0);
        s.logs.push_back("game:" + std::to_string(m_points[0]) + "-" + std::to_string(m_points[1]) + (m_state == End ? ":won" : ""));
        for (Seat &q : m_seats)
            q.in = true;                                     // (who came during the point plays from here)
    }

    /* ---- the clock: the music's beats when there is music, laid on without a jump ---- */
    void lays(const TrackHandStage &s)
    {
        if (s.still)
        {
            m_b += s.dt / GAME_OWN_BEAT;
            m_laid = false;
            return;
        }
        if (m_laid == false || std::fabs(s.b + m_k - m_b) > 2.0)
            m_k = std::round(m_b - s.b);                     // (the DJ's jump, another deck: the beat nearest to where it is)
        m_laid = true;
        const double off = s.b + m_k - m_b - s.db;
        m_b = std::max(m_b, m_b + s.db + trackHandClamp(off, -0.3 * s.db, 0.3 * s.db));
    }
    /** the music's next 1, so many beats away at least, on this clock. No deck: a 1 of its own */
    double one(const TrackHandStage &s, double least) const
    {
        return s.still ? std::ceil((m_b + least) / 4.0) * 4.0 : s.next1(least) + m_k;
    }
    /* ---- a head and its motors (as trackbeam's and SNAKE's sums) ---- */
    static bool aim(int dmx, const Spot &p, double pan0, double tilt0, double *pan, double *tilt, double *far1 = nullptr)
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
        if (far1 != nullptr)
            *far1 = std::hypot(ax, ay);
        return true;
    }
    static bool sees(int dmx, const Spot &p) { return GAME_SEES(dmx, p.x, p.y); }
    static double panOff(double a, double b) { return std::fabs(a - b) / 65536.0 * TRACK_AIM_PAN; }
    static double tiltOff(double a, double b) { return std::fabs(a - b) / 65536.0 * TRACK_AIM_TILT; }
    static double takesTime(double pan, double tilt, double pan2, double tilt2) { return std::max(panOff(pan, pan2) / GAME_PAN, tiltOff(tilt, tilt2) / GAME_TILT); }
    /** how much of its light it may have: by how far its motors are from where it is sent */
    static double there(const TrackHandLamp &p, const Head &q)
    {
        if (p.pan < 0.0)
            return 0.0;
        const double left = std::max(panOff(p.pan, q.pan) * std::min(1.0, 0.15 + 1.4 * q.far1), tiltOff(p.tilt, q.tilt));
        return trackHandClamp(1.0 - (left - 6.0) / 8.0);
    }
    void order(const TrackHandStage &s)
    {
        int known = 0;
        for (const TrackHandLamp &p : s.lamps)
            known += p.kind == TrackHandLamp::Heads && p.on && p.known && trackAimHead(p.dmx) != nullptr ? 1 : 0;
        for (size_t i = 0; i < s.lamps.size(); i++)
        {
            const TrackHandLamp &p = s.lamps[i];
            if (p.kind != TrackHandLamp::Heads || p.on == false || p.known == false || trackAimHead(p.dmx) == nullptr)
                continue;
            Head q;
            q.lamp = i;
            q.dmx = p.dmx;
            q.bat = known < 5 ? -1 : p.dmx == GAME_FRONT_HEAD ? 0 : p.dmx == GAME_REAR_HEAD ? 1 : -1;        // (few heads: all of them are the ball's)
            q.pan = p.pan >= 0.0 ? p.pan : 32768.0;
            q.tilt = p.tilt >= 0.0 ? p.tilt : 32768.0;
            m_heads.push_back(q);
        }
    }

    /* ---- the ball's way, shared out. `has`: the head that has the ball now (-1: nobody has) ---- */
    void shares(const TrackHandStage &s, int has)
    {
        m_plan.clear();
        std::vector<size_t> who;
        for (size_t i = 0; i < m_heads.size(); i++)
            if (m_heads[i].bat < 0 && s.lamps[m_heads[i].lamp].on)
                who.push_back(i);
        if (who.empty())
            return;
        const size_t n = std::min<size_t>(who.size(), 7);
        const int steps = GAME_STEPS;
        const double beat = s.still ? GAME_OWN_BEAT : s.beat, whole = m_t1 - m_t0, step = whole * beat / steps, early = (m_t0 - m_b) * beat;
        std::vector<Spot> spot;
        for (int j = 0; j <= steps; j++)
            spot.push_back(at(m_t0 + whole * j / steps));
        // run[h][i][j]: what it costs that head h has the ball from step i to step j
        std::vector<double> run(n * size_t(steps) * size_t(steps + 1), 1e9);
        const auto cell = [steps](size_t h, int i, int j) { return h * size_t(steps) * size_t(steps + 1) + size_t(i) * size_t(steps + 1) + size_t(j); };
        for (size_t h = 0; h < n; h++)
        {
            const Head &q = m_heads[who[h]];
            for (int i = 0; i < steps; i++)
            {
                double pan = q.pan, tilt = q.tilt, far1 = 0.0;
                if (aim(q.dmx, spot[size_t(i)], pan, tilt, &pan, &tilt, &far1) == false)
                    continue;
                const double need = takesTime(q.pan, q.tilt, pan, tilt) + 0.12, time = early + i * step;
                const bool mine = i == 0 && has >= 0 && who[h] == size_t(has);
                double cost = mine ? 0.0 : i == 0 && has >= 0 ? 3.0 + need : 0.10 + 6.0 * std::max(0.0, need - time) / (whole * beat);
                for (int j = i; j < steps; j++)
                {
                    const Spot &to = spot[size_t(j + 1)];
                    double pan2 = pan, tilt2 = tilt;
                    if (aim(q.dmx, to, pan, tilt, &pan2, &tilt2, &far1) == false)
                        break;
                    const double rate = takesTime(pan, tilt, pan2, tilt2) / step, metres = far1 * TRACK_AIM_WIDE;
                    double dear = 0.0;
                    if (sees(q.dmx, to) == false)
                        dear += 14.0;
                    dear += rate > 1.0 ? 2.0 + 5.0 * std::min(2.0, rate - 1.0) : rate > 0.75 ? 2.0 * (rate - 0.75) : 0.0;
                    dear += 0.16 * std::max(0.0, metres - 2.5) + 0.4 * std::max(0.0, metres - 6.0);          // (a long spot is no ball)
                    dear += j - i > steps * 45 / 100 ? 0.8 : 0.0;            // they hand it on
                    cost += dear / steps;
                    pan = pan2;
                    tilt = tilt2;
                    run[cell(h, i, j + 1)] = cost;
                }
            }
        }
        // the cheapest way to the end, each head once
        const size_t masks = size_t(1) << n;
        std::vector<double> best(masks * size_t(steps + 1), 1e9);
        std::vector<int> from(masks * size_t(steps + 1), -1), by(masks * size_t(steps + 1), -1);
        best[0] = 0.0;
        for (int i = 0; i < steps; i++)
            for (size_t mask = 0; mask < masks; mask++)
            {
                const double so = best[mask * size_t(steps + 1) + size_t(i)];
                if (so >= 1e8)
                    continue;
                for (size_t h = 0; h < n; h++)
                {
                    if ((mask >> h) & 1u)
                        continue;
                    const size_t next = mask | (size_t(1) << h);
                    for (int j = i + 1; j <= steps; j++)
                    {
                        const double c = so + run[cell(h, i, j)];
                        const size_t k = next * size_t(steps + 1) + size_t(j);
                        if (c < best[k] - 1e-12)
                        {
                            best[k] = c;
                            from[k] = i;
                            by[k] = int(h);
                        }
                    }
                }
            }
        size_t mask = 0;
        double least = 1e9;
        for (size_t k = 1; k < masks; k++)
            if (best[k * size_t(steps + 1) + size_t(steps)] < least)
            {
                least = best[k * size_t(steps + 1) + size_t(steps)];
                mask = k;
            }
        m_cost = least;
        for (int j = steps; j > 0 && mask != 0;)
        {
            const size_t k = mask * size_t(steps + 1) + size_t(j);
            Part p;
            p.head = who[size_t(by[k])];
            p.from = whole * from[k] / steps;
            p.to = whole * j / steps;
            m_plan.insert(m_plan.begin(), p);
            mask &= ~(size_t(1) << by[k]);
            j = from[k];
        }
    }

    /* ---- every frame: the spot, and each head where it shall be ---- */
    void moves(TrackHandStage &s)
    {
        if (m_state == Serve || m_state == Hold)
            m_at = m_a;
        else if (m_state == Fly)
        {
            const double was = m_at.y;
            m_at = at(m_b);
            for (const TrackHandLamp &p : s.lamps)
                if (p.kind == TrackHandLamp::Bars && p.dmx >= 0 && p.dmx < 512)
                {
                    const double y = p.v * TRACK_AIM_LONG;
                    if ((was < y) != (m_at.y < y))
                    {
                        m_passed[p.dmx] = m_b;
                        m_passedBy = m_by;
                    }
                }
        }
        for (size_t i = 0; i < m_heads.size(); i++)
        {
            Head &q = m_heads[i];
            Spot to;
            double lit = 0.0;
            bool goes = false;
            if (q.bat >= 0)
            {
                to.x = m_bat[q.bat];
                to.y = q.bat == 0 ? GAME_FRONT_BAT : GAME_REAR_BAT;
                goes = m_state != End;
                lit = sees(q.dmx, to) ? batGlow(q.bat) : 0.0;
            }
            else
                for (const Part &p : m_plan)
                {
                    const double from = m_t0 + p.from;
                    if (p.head != i || m_b > m_t0 + p.to + 1e-9)
                        continue;
                    to = at(std::max(m_b, from));
                    goes = true;
                    // (a pillar stands in the way, or does in a moment: dark, before its light jumps to it)
                    lit = ballOn() && sees(q.dmx, to) && sees(q.dmx, at(std::max(m_b, from) + 0.12)) && (m_b >= from || p.from <= 1e-9) ? 1.0 : 0.0;
                    break;
                }
            if (m_state == Fly && q.bat < 0 && m_b >= m_t1 && m_plan.empty() == false && m_plan.back().head == i)
            {
                to = m_at;                                   // (it waits for his finger: PONG_GRACE)
                goes = true;
                lit = 1.0;
            }
            if (goes)
            {
                double pan = q.pan, tilt = q.tilt;
                if (aim(q.dmx, to, q.pan, q.tilt, &pan, &tilt, &q.far1))
                {
                    const double a = GAME_PAN * s.dt / TRACK_AIM_PAN * 65536.0, c = GAME_TILT * s.dt / TRACK_AIM_TILT * 65536.0;
                    q.pan += trackHandClamp(pan - q.pan, -a, a);
                    q.tilt += trackHandClamp(tilt - q.tilt, -c, c);
                    // (it is lit when it is on the spot, not when it is on its way there)
                    if (std::max(panOff(q.pan, pan) * std::min(1.0, 0.15 + 1.4 * q.far1), tiltOff(q.tilt, tilt)) > 9.0)
                        lit = 0.0;
                }
            }
            q.lit += trackHandClamp(lit - q.lit, -s.dt / 0.07, s.dt / 0.05);
        }
    }

    /* ---- the light ---- */
    static TrackHandColour hue(int side)
    {
        TrackHandColour c;
        c.from = side == 0 ? TrackHandColour::PlayerA : TrackHandColour::PlayerB;
        return c;
    }
    static void beams(TrackHandLight &p, double v, int side)
    {
        if (v <= p.l)
            return;
        p.l = v;
        for (unsigned char &eye : p.eyes)
            eye = static_cast<unsigned char>(side == 0 ? TrackBeamPlayerA : TrackBeamPlayerB);
    }
    void raise(const TrackHandStage &s, TrackHandFrame &f, size_t i, double v, int side) const
    {
        const TrackHandLamp &p = s.lamps[i];
        if (p.on == false || p.kind == TrackHandLamp::Laser || v < 0.01)
            return;                                          // (the bars play: never both laser types)
        if (p.kind == TrackHandLamp::Bars && (m_state != End || m_b < m_go + GAME_HOMES))
            beams(f[i], v, side);
        else if (p.kind == TrackHandLamp::Bars)
            return;
        else
            trackHandRaise(f[i], v, hue(side));
    }
    void heads(const TrackHandStage &s, TrackHandFrame &f) const
    {
        const bool runs2 = m_state == Wave || m_state == End;
        for (const Head &q : m_heads)
        {
            if (q.lamp >= f.size() || s.lamps[q.lamp].on == false)
                continue;
            TrackHandLight &l = f[q.lamp];
            l.aim = TrackHandLight::Motor;
            l.pan = int(trackHandClamp(q.pan, 0.0, 65535.0));
            l.tilt = int(trackHandClamp(q.tilt, 0.0, 65535.0));
            l.quick = 60.0;                                  // (the way is reckoned out already)
            l.lit = true;                                    // (there(): unseen on its way)
            l.way = trackHandClamp(q.far1, 0.1, 1.2);
            const double hot = q.bat >= 0 ? std::exp(-3.0 * std::max(0.0, m_b - m_hit[q.bat])) : 0.0;
            l.pool = runs2 || m_state == Go ? 4.0 : q.bat >= 0 ? GAME_BAT_POOL + 0.5 * hot : GAME_POOL;
            l.l = q.lit * there(s.lamps[q.lamp], q) * (q.bat >= 0 ? GAME_BAT_LIGHT + (1.0 - GAME_BAT_LIGHT) * hot : ballGlow());
            l.colour = q.bat >= 0 ? hue(q.bat) : ballHue();
        }
    }
    /** the strobe lamps, from the DJ's end on */
    static std::vector<size_t> strobes(const TrackHandStage &s)
    {
        std::vector<size_t> row;
        for (size_t i = 0; i < s.lamps.size(); i++)
            if (s.lamps[i].kind == TrackHandLamp::Strobes)
                row.push_back(i);
        std::stable_sort(row.begin(), row.end(), [&s](size_t a, size_t c) { return s.lamps[a].v < s.lamps[c].v; });
        return row;
    }
    /** the winner's colour through the room from the loser's end: `takes` beats to the other end, and how it falls */
    void runs1(const TrackHandStage &s, TrackHandFrame &f, int side, double x, double takes, double falls) const
    {
        for (size_t i = 0; i < f.size(); i++)
        {
            const double away = side == 0 ? 1.0 - s.lamps[i].v : s.lamps[i].v, y = x - takes * trackHandClamp(away);
            if (y >= 0.0)
                raise(s, f, i, y < 0.5 && m_state == End ? 1.0 : std::exp(-falls * (m_state == End ? y - 0.5 : y)), side);
        }
    }
};

#endif // TRACKGAME_H
