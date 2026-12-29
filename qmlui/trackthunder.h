/*
  Q Light Controller Plus - TRACK
  trackthunder.h

  TRACK_APP_THUNDER_R733 (Tobias 12-29: "Kan du lave en torden effekt til control?", "og den skal foelge musikken", "vi skal bruge det som drop-effekt i
  motoren ogsaa"): a storm in the room. One play, twice:

    THUNDER   CONTROL's key on page 3. The room goes a dark, deep blue that pumps on the kick; faint far glimpses where the song has its small
              sounds; now and then lightning on a 1. A tap in the room: it strikes there. His finger held: it gathers there. Let go: all of
              the lamps, on the next beat, or on the drop when one is at most four bars away. He has picked colours himself: it is in those
    STORM     the engine's own, no key (trackstorm.h draws it for some of the very biggest drops): in the room's colours, white only where that
              is the room's colour. All seven heads on the pillar on the drop's 1, then a strike a bar from the DJ to the back wall

  A STRIKE: three uneven glimpses, on the beat, a sixteenth and an eighth after it: the nearest three heads, narrow, that have stood ready there in the dark;
  the nearest two strobe lamps; and forks: some of the laser bars' beams, others each glimpse. Then the THUNDER: a ring of light that rolls
  out through the room in about two beats, and pumps with the kick.
  Never more than THUNDER_FLASHES glimpses in any one second, his own taps too. What strikes by itself strikes on a kick that is there.

  TRACK_APP_HITSTORM_R734: STORM as his DROP HIT's fourth (hits()): a strike on every bar's 1 that has a kick, every other one big, and the drop's
  own big hits as well; from the middle on two a bar, all of the first ones big. A big one: every strobe lamp, a beat of sixteenths. Tobias 12-29:
  "skal altid vaere hvid, medmindre der er valgt en farve manuelt": all of it in the lightning's cold white, a breath of deep blue between the kicks;
  in his own colours where he has picked some. The room's colour is back on the 1 it ends on, not before.

  A TrackHand (trackhands.h). Plain C++17 / C++20, no Qt.
*/

#ifndef TRACKTHUNDER_H
#define TRACKTHUNDER_H


#include <algorithm>
#include <cmath>
#include <vector>
#include <utility>
#include "trackhandset.h"
#include "trackhandaim.h"

/* ---- what the rig may want turned ---- */
#define THUNDER_FLASHES     3        // glimpses in any one second, at most
#define THUNDER_FLASHES_HIT 5        // ... in his DROP HIT's (TRACK_APP_HITSTORM_R734; STROBE is eight and a half for four bars): nothing moves off its beat
#define THUNDER_BANG        2        // ... the drop's own sixteenths on the strobe lamps, beats; a big strike's: one
#define THUNDER_ICE         0xE2EEFFu            // the lightning: cold white (as on a screen) ...
#define THUNDER_BLUE        0x3468FFu            // ... the thunder ...
#define THUNDER_DEEP        0x1C3ABEu            // ... and the clouds
#define THUNDER_FAR         0x96B9FFu            // a glimpse far off
#define THUNDER_FALL        0.115    // beats a glimpse takes to fall (to a third) ...
#define THUNDER_FALL_BIG    0.17     // ... in the big one
#define THUNDER_POOL        1.1      // metres of light under a head that strikes ...
#define THUNDER_POOL_WIDE   3.2      // ... and under one that is a cloud
#define THUNDER_CLOUD       0.50     // the clouds on the kick ...
#define THUNDER_CLOUD_LOW   0.16     // ... and where there is none
#define THUNDER_STORM_CLOUD 1.0      // the engine's: a drop
#define THUNDER_RUNS        5.0      // the thunder, metres a beat ...
#define THUNDER_WIDE        2.0      // ... so wide, and a little more each beat
#define THUNDER_GROUND      0.03     // his DROP HIT's: the deep blue between the kicks
#define THUNDER_PAN         150.0    // what a head in the dark is reckoned to do, degrees a second (CONTROL's own: 180 and 110, it brakes) ...
#define THUNDER_TILT        90.0
#define THUNDER_LONGEST     6.0      // ... and no head is out for longer than so many beats before the drop
#define THUNDER_TAP         0.45     // seconds: held for longer it gathers
#define THUNDER_FULL        2.6      // ... and so long to gather all of it
#define THUNDER_WAITS       16.5     // beats: a drop so near is waited for

enum { TrackBeamThunder = 12 };      // (a colour of a bar's beam, beside trackhands.h' TrackHandBeamColour: blue)

class TrackThunder : public TrackHand
{
public:
    enum Part { Groove = 0, Break, Build, Drop };                                    // TrackHandStage::part
    explicit TrackThunder(bool engine = false) : m_engine(engine) {}

    const char *name() const override { return m_engine ? "STORM" : "THUNDER"; }
    bool key() const override { return m_engine == false; }
    bool runs() const override { return m_on; }
    bool goesOn() const override { return m_on && m_engine == false; }
    bool drops() const override { return true; }                                     // the drop's first beat is its own
    double given(const TrackHandStage &s) const override { return std::ceil(s.b + 0.15); }        // tapped off: the next beat, not the next 1
    double waits() const override { return m_on && m_drop ? m_go : -1.0; }
    bool instead(TrackHandStage &s) override { m_drop = false; m_go = std::ceil(s.b + 0.05); return true; }
    bool hushes(double b) const override
    {
        // the last beat before the drop is black. (The heads stand there lit already where the engine has them alone in the last bar)
        return m_on && ((m_engine && m_stands == false && b < m_from && b >= m_from - 1.0) || (m_engine == false && m_black && m_part == Build));
    }
    void stop() override
    {
        m_on = m_drop = m_black = false;
        m_go = -1.0;
        m_id = -1;
        m_gathers = 0.0;
        m_strikes.clear();
        m_glows.clear();
        m_gone.clear();
        m_from = -1e9;
        m_till = 1e9;
        m_wild = false;
    }
    /** its bars stand at home, their mirrors still (not where the engine plays them under it) */
    bool holds(const TrackHandStage &s) const { return m_on && s.barsPlay == false && barsOut(s) == false; }

    /* ---- it begins ---- */
    void go(TrackHandStage &s)
    {
        if (m_on)
            return;
        stop();
        m_on = true;
        m_since = s.b;
        m_sec = s.section;
        m_part = s.part;
        m_beat = -1.0;
        m_rest = s.b;
        m_plan = -1.0;
        m_side = s.dice() < 0.5 ? 0 : 1;
        for (double &w : m_ways)
            w = s.dice() * 6.283;
    }
    /** the engine's: from this beat (the drop) to that one. `stands`: the heads are lit on the pillar already */
    void storm(TrackHandStage &s, double from, double till, bool stands, bool wild = false)
    {
        stop();
        go(s);
        m_from = from;
        m_till = till;
        m_stands = stands;
        m_landed = false;
        m_wild = wild;
    }
    /** TRACK_APP_HITSTORM_R734: it is his DROP HIT's, and the drop is there */
    void hits(double from)
    {
        m_wild = true;
        if (m_landed == false)
            m_from = from;
    }
    double from() const { return m_from; }
    void till(double b) { m_till = b; }

    /* ---- his finger ---- */
    void down(TrackHandFinger &f, TrackHandStage &s) override
    {
        go(s);
        if (m_id >= 0)
            return;                                          // (the first one has it)
        m_id = f.id;
        m_at = f.p;
        m_down = s.now;
        m_drop = false;
        m_go = -1.0;
    }
    void move(TrackHandFinger &f, TrackHandStage &s) override
    {
        (void)s;
        if (f.id == m_id)
            m_at = f.p;
    }
    void up(TrackHandFinger &f, TrackHandStage &s) override
    {
        if (f.id != m_id)
            return;
        m_id = -1;
        m_rest = s.b + 8.0;                                  // after his own it rests two bars
        if (f.gone)
        {
            m_gathers = 0.0;
            return;
        }
        m_at = f.p;
        if (s.now - m_down <= THUNDER_TAP && s.nears(0.0, 1.0 / s.beat) == false)          // (in the last second before a drop a tap is the drop's)
        {
            strike(s, std::ceil(s.b * 4.0 - 0.05) / 4.0, m_at, false, true);
            s.logs.push_back("thunder:tap");
            return;
        }
        m_drop = s.nears(0.0, THUNDER_WAITS);
        m_go = m_drop ? s.drop : std::ceil(s.b + 0.05);
        s.logs.push_back(m_drop ? "thunder:waits:drop" : "thunder:big");
    }

    bool section(TrackHandStage &s, bool held) override
    {
        // his: it lives through a break and a build into the drop, and over a section he has only just begun it before
        const bool lives = held || (s.part == Drop && (m_part == Build || m_part == Break)) || (s.part == Build && m_part == Break);
        if (m_engine == false && lives == false)
            stop();
        return false;
    }

    void tick(TrackHandStage &s) override
    {
        if (m_on == false)
            return;
        if (m_engine && s.b >= m_till - 1e-6)
        {
            stop();
            return;
        }
        // the music stands still: the clouds go nearly out, softly
        m_dim += ((s.dark ? 0.05 : 1.0) - m_dim) * (1.0 - std::exp(-s.dt / 0.25));
        // his finger: how far it has gathered
        const double wants = m_id >= 0 ? trackHandClamp((s.now - m_down - 0.15) / THUNDER_FULL) : m_go >= 0.0 ? 1.0 : 0.0;
        m_gathers = wants > m_gathers ? wants : std::max(wants, m_gathers - s.dt / 0.3);
        for (size_t i = m_strikes.size(); i-- > 0; )
            if (s.b - m_strikes[i].at > 7.0)
                m_strikes.erase(m_strikes.begin() + long(i));
        for (size_t i = m_glows.size(); i-- > 0; )
            if ((s.b - m_glows[i].at) * s.beat > 1.05)               // (may() counts them for a second)
                m_glows.erase(m_glows.begin() + long(i));
        // the drop: a section's first beat, or the beat the engine was told
        const bool begins = m_engine ? m_landed == false && s.b >= m_from - 1e-6 : s.part == Drop && (m_part != Drop || std::fabs(s.section - m_sec) > 0.5);
        const bool turned = m_part != s.part || std::fabs(s.section - m_sec) > 0.5;
        if (begins)
        {
            m_landed = true;
            const bool his = m_id >= 0 || m_go >= 0.0;       // he holds it, or it waits: it is where his finger is
            for (Strike &h : m_strikes)
                h.cut(s.b);
            strike(s, s.b, his ? m_at : pillar(), true, his, his == false);
            if (his)
                m_rest = s.b + 8.0;
            m_go = -1.0;
            m_drop = false;
            m_down = s.now;                                  // (still held: it gathers again)
            m_plan = -1.0;
            m_walk = 0;
            s.logs.push_back(his ? "thunder:drop:his" : "thunder:drop:pillar");
        }
        else if (turned)
            m_plan = -1.0;
        m_sec = s.section;
        m_part = s.part;
        if (m_go >= 0.0 && m_drop && std::fabs(s.drop - m_go) > 0.5)
        {
            // the DJ's loop or jump: the drop is somewhere else
            m_drop = s.nears(0.0, THUNDER_WAITS + 4.0);
            m_go = m_drop ? s.drop : std::ceil(s.b + 0.05);
        }
        if (m_go >= 0.0 && m_drop == false && s.b >= m_go - 1e-6)
        {
            strike(s, s.b, m_at, true, true);
            m_go = -1.0;
            m_rest = s.b + 8.0;
        }
        m_black = s.top == false && s.part == Build && s.nears(-0.01, 1.0) && m_go < 0.0 && m_id < 0;
        // a beat begins
        const double beat = std::floor(s.b + 1e-6);
        if (beat != m_beat)
        {
            m_beat = beat;
            m_kick = s.kick;
            m_lastKick = m_kick ? beat : m_lastKick;
            m_fired = 0;
            if (m_wild)
            {
                own(s);                                      // (the next one may be two beats away)
                plansHit(s, beat);
            }
            else
                plans(s, beat);
        }
        own(s);
        glimpses(s);
    }

    /* ---- the light ---- */
    void light(const TrackHandStage &s, TrackHandFrame &f) override
    {
        if (m_on == false)
            return;
        if (m_engine && s.b < m_from - 1e-6)
            return before(s, f);
        const double x = trackHandFrac(s.b), pumps = m_kick ? std::exp(-4.6 * x) : 1.0;          // (down to 1 %)
        const double eases = trackHandClamp((s.b - m_lastKick - 1.0) / 2.0);             // no kick: it comes up softly over two beats, never on the beat
        const bool over = s.top && m_engine == false;        // ON TOP: the room plays on, only the lightning lies over it
        trackHandOut(s, f, 0.0);
        const bool white = m_wild && s.tiles == false, own = (m_engine && white == false) || s.tiles;            // (white: TRACK_APP_HITSTORM_R734)
        const TrackHandColour cloud = own ? trackHandRoom() : trackHandOwn(white ? THUNDER_ICE : THUNDER_DEEP);
        const TrackHandColour thunder = own ? trackHandRoom() : trackHandOwn(white ? THUNDER_ICE : THUNDER_BLUE);
        const int rolls = own ? int(TrackBeamRoom) : white ? int(TrackBeamWhite) : int(TrackBeamThunder), forks = own ? int(TrackBeamOther) : int(TrackBeamWhite);
        const double top = m_engine ? THUNDER_STORM_CLOUD : THUNDER_CLOUD, low = (m_engine ? 0.35 : THUNDER_CLOUD_LOW) * m_dim;
        const bool finger = m_id >= 0 || m_go >= 0.0;
        const std::vector<int> close = finger ? nearest(s, m_at, m_go >= 0.0 && m_go - s.b < 4.0 ? 9 : 3) : std::vector<int>();
        for (size_t i = 0; i < f.size(); i++)
        {
            const TrackHandLamp &p = s.lamps[i];
            TrackHandLight &l = f[i];
            if (p.on == false || p.kind == TrackHandLamp::Laser)
                continue;
            const TrackHandVec at = here(p);
            const double r = over || (p.kind == TrackHandLamp::Strobes && spent(s, int(i))) ? 0.0 : rolling(s, at) * (m_kick ? pumps : 0.6 * eases);
            if (p.kind == TrackHandLamp::Bars)
            {
                bars(s, f, int(i), r, rolls, forks);
                continue;
            }
            if (p.kind == TrackHandLamp::Heads)
            {
                if (m_engine && gives(s, int(i)))
                {
                    l = TrackHandLight();                    // it is the engine's again: one by one, before the storm is over
                    l.m = white ? 0.0 : 1.0;                 // (the white one's: on its way in the dark, lit in the room's colour on the 1)
                    continue;
                }
                const bool strikes = head(s, l, int(i), cloud, thunder, own, m_kick ? top * pumps : low * eases, r,
                                          std::find(close.begin(), close.end(), int(i)) != close.end());
                if (white && l.l < THUNDER_GROUND && strikes == false && l.lit == false && planned(int(i)) == false)
                {
                    l.l = THUNDER_GROUND;
                    l.colour = trackHandOwn(THUNDER_DEEP);
                }
                l.glow = strikes ? 0.0 : l.l;
                if (over && l.aim == TrackHandLight::NoAim)
                    l = TrackHandLight();
                continue;
            }
            // the strobe lamps and the Minis
            trackHandRaise(l, r * (p.kind == TrackHandLamp::Strobes ? 0.8 : 0.9), thunder);
            if (white && m_kick && s.b >= m_till - 3.0)
                trackHandRaise(l, 0.55 * pumps, thunder);    // (its heads and bars go back in the dark: the beat stays)
            for (const Glow &g : m_glows)
                if (g.lamp == int(i) && s.b >= g.at && over == false)
                {
                    const double t = (s.b - g.at) / 0.15, v = g.light * std::max(std::exp(-t), t > 1.8 ? 0.7 * std::exp(-(t - 1.8) / 1.7) : 0.0);
                    trackHandRaise(l, v, own ? trackHandRoom() : trackHandOwn(THUNDER_FAR));
                }
            l.glow = l.l;
            for (const Strike &h : m_strikes)
            {
                const double v = h.now(s.b) * (h.big || std::find(h.lamps.begin(), h.lamps.end(), int(i)) != h.lamps.end() ? 1.0 : 0.0);
                if (v <= l.l || (p.kind == TrackHandLamp::Minis && h.big == false))
                    continue;
                trackHandRaise(l, v, own ? trackHandOther() : trackHandOwn(THUNDER_ICE));
                l.pale = own == false && p.kind == TrackHandLamp::Strobes;
                l.glow = 0.0;
            }
            if (m_wild && p.kind == TrackHandLamp::Strobes)
                for (const Strike &h : m_strikes)
                    if (h.big && s.b >= h.at - 1e-6 && s.b - h.at < (h.column ? double(THUNDER_BANG) : 1.0))
                    {
                        l.l = trackHandFrac((s.b - h.at) * 4.0 + 1e-6) < 0.5 ? 1.0 : 0.0;            // the sixteenths, half of each
                        l.colour = own ? trackHandOther() : trackHandOwn(THUNDER_ICE);
                        l.pale = own == false;               // (the lamp's own W: in a strike only)
                    }
        }
        leaves(s, f);
        if (m_engine)
            for (TrackHandLight &l : f)
                l.glow = l.l;                                // CONTROL's WHITE is for what HE plays
    }

    void marks(const TrackHandStage &s, TrackHandMarks *m) const override
    {
        m->words["state"] = m_go >= 0.0 ? "wait" : m_id >= 0 ? "hold" : "storm";
        m->place("x", "y", m_at);
        m->numbers["full"] = m_gathers;
        std::vector<double> now;                             // the last strikes: where, how bright, how far the thunder has rolled (room lengths), which
        for (size_t i = m_strikes.size(); i-- > 0 && now.size() < 15; )
        {
            const Strike &h = m_strikes[i];
            const double t = s.b - h.at;
            if (t < 0.0 || t > 3.5)
                continue;
            now.push_back(h.p.u / TRACK_HAND_WIDE);
            now.push_back(h.p.v);
            now.push_back(h.now(s.b));
            now.push_back(std::max(0.0, t - 0.4) * THUNDER_RUNS / TRACK_AIM_LONG);
            now.push_back(h.seed);
        }
        m->lists["strikes"] = now;
    }

    /* (for a test) */
    size_t strikes() const { return m_strikes.size(); }
    double struck() const { return m_strikes.empty() ? -1.0 : m_strikes.back().at; }

private:
    struct Strike
    {
        double at = 0.0;                 // the first glimpse
        TrackHandVec p;
        bool big = false, column = false;            // all of the lamps; the heads by his own aim at the pillar
        double seed = 0.0;
        std::vector<double> flashes, light;          // when, and how bright
        std::vector<int> heads, lamps;
        double now(double b) const
        {
            double v = 0.0;
            for (size_t i = 0; i < flashes.size(); i++)
                if (b >= flashes[i] - 1e-6)
                    v = std::max(v, light[i] * std::exp(-(b - flashes[i]) / (big ? THUNDER_FALL_BIG : THUNDER_FALL)));
            return v < 0.012 ? 0.0 : v;
        }
        int glimpse(double b) const { int n = 0; for (double t : flashes) n += b >= t - 1e-6 ? 1 : 0; return n; }
        void cut(double b)               // another one: what has not come of this one does not
        {
            while (flashes.empty() == false && flashes.back() > b + 1e-6)
            {
                flashes.pop_back();
                light.pop_back();
            }
        }
    };
    struct Glow { double at = 0.0, light = 0.0; int lamp = 0; };

    const bool m_engine;
    bool m_wild = false;                 // TRACK_APP_HITSTORM_R734
    bool m_on = false, m_kick = false, m_drop = false, m_black = false, m_stands = false, m_landed = false;
    int m_part = Groove, m_id = -1, m_side = 0, m_walk = 0, m_fired = 0, m_calm = 0;
    double m_since = 0.0, m_sec = -1e9, m_beat = -1.0, m_rest = 0.0, m_down = 0.0, m_go = -1.0, m_gathers = 0.0;
    double m_dim = 1.0, m_lastKick = -1e9, m_from = -1e9, m_till = 1e9;
    double m_ways[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
    TrackHandVec m_at;
    std::vector<Strike> m_strikes;
    std::vector<Glow> m_glows;
    /* the next one of its own: the heads go there in the dark first */
    double m_plan = -1.0;
    bool m_planBig = false;
    TrackHandVec m_planAt;
    std::vector<int> m_planHeads;

    static TrackHandVec here(const TrackHandLamp &p) { TrackHandVec o; o.u = p.u; o.v = p.v; return o; }
    static TrackHandVec pillar() { TrackHandVec o; o.u = TRACK_AIM_PILLAR_X * TRACK_HAND_WIDE; o.v = TRACK_AIM_PILLAR_Y; return o; }
    static double metres(const TrackHandVec &a, const TrackHandVec &c)
    {
        return std::hypot((a.u - c.u) / TRACK_HAND_WIDE * TRACK_AIM_WIDE, (a.v - c.v) * TRACK_AIM_LONG);
    }

    /* ---- never more than three glimpses in a second ---- */
    bool may(double at, double beat) const
    {
        // as many as there are in the second that begins with any of them
        std::vector<double> all;
        for (const Strike &h : m_strikes)
            all.insert(all.end(), h.flashes.begin(), h.flashes.end());
        for (const Glow &g : m_glows)
            all.push_back(g.at);
        all.push_back(at);
        for (double a : all)
        {
            int n = 0;
            for (double c : all)
                n += c >= a - 1e-6 && (c - a) * beat < 1.0 ? 1 : 0;
            if (n > (m_wild ? THUNDER_FLASHES_HIT : THUNDER_FLASHES))
                return false;
        }
        return true;
    }
    void strike(TrackHandStage &s, double at, const TrackHandVec &p, bool big, bool his, bool column = false)
    {
        for (Strike &h : m_strikes)
            h.cut(s.b);
        Strike h;
        while (may(at, s.beat) == false && at < s.b + 4.0)
            at += 0.25;                                      // (he taps and taps: the next sixteenth there is room for)
        h.at = at;
        h.p = p;
        h.big = big;
        h.column = column;
        h.seed = std::floor(s.dice() * 997.0);
        const double when[3] = { 0.0, 0.25, 0.5 }, light[3] = { 1.0, big ? 0.60 : 0.50, big ? 0.95 : 0.75 };
        for (int i = 0; i < 3; i++)
        {
            m_strikes.push_back(h);                          // (may() sees those it has got so far)
            const bool room = may(at + when[i], s.beat);
            m_strikes.pop_back();
            if (room)
            {
                h.flashes.push_back(at + when[i]);
                h.light.push_back(light[i]);
            }
        }
        h.heads = big && (m_wild == false || m_plan < 0.0) ? nearest(s, p, 9) : m_plan >= 0.0 && his == false ? m_planHeads : nearest(s, p, 3);
        if (column)
        {
            h.heads.clear();
            for (size_t i = 0; i < s.lamps.size(); i++)
                if (s.lamps[i].kind == TrackHandLamp::Heads)
                    h.heads.push_back(int(i));
        }
        std::vector<std::pair<double, int> > lamps;
        for (size_t i = 0; i < s.lamps.size(); i++)
            if (s.lamps[i].kind == TrackHandLamp::Strobes && s.lamps[i].on)
                lamps.push_back(std::make_pair(metres(here(s.lamps[i]), p), int(i)));
        std::sort(lamps.begin(), lamps.end());
        for (size_t i = 0; i < lamps.size() && i < 2; i++)
            h.lamps.push_back(lamps[i].second);
        m_strikes.push_back(h);
        if (m_engine == false)
            s.ring(p, big ? 2.0 : 1.2);
        if (his)
            m_rest = std::max(m_rest, at + 8.0);
        m_plan = -1.0;
    }

    std::vector<int> nearest(const TrackHandStage &s, const TrackHandVec &p, size_t most) const
    {
        // the heads that can see the place, the nearest first; those a pillar stands before only where too few see it
        std::vector<std::pair<double, int> > all;
        for (size_t i = 0; i < s.lamps.size(); i++)
        {
            const TrackHandLamp &l = s.lamps[i];
            if (l.kind != TrackHandLamp::Heads || l.on == false)
                continue;
            const bool sees = l.known == false || trackAimSees(l.dmx, p.u / TRACK_HAND_WIDE, p.v);
            all.push_back(std::make_pair(metres(here(l), p) + (sees ? 0.0 : 30.0), int(i)));
        }
        std::sort(all.begin(), all.end());
        std::vector<int> out;
        for (size_t i = 0; i < all.size() && i < most; i++)
            if (all[i].first < 30.0 || i < 2)
                out.push_back(all[i].second);
        return out;
    }

    /* ---- what it does by itself ---- */
    void plans(TrackHandStage &s, double beat)
    {
        // two beats before a 1: is there a strike in the bar that comes, and where? (Only on a kick that will be there)
        const int in = int(beat - 4.0 * std::floor(beat / 4.0));
        if (in != 2 || m_plan >= 0.0 || m_id >= 0 || m_go >= 0.0 || s.b < m_rest - 2.0 || (s.part != Groove && s.part != Drop) || s.kicks == nullptr)
            return;
        if (s.end - beat < 3.0 || (m_engine && beat + 2.0 > m_till - 3.0) || (m_engine && beat < m_from))
            return;                                          // a new section, or the end of the storm
        int to = s.kicks(2) != 0 ? 2 : -1;
        for (int k = 3; k < 6 && s.bigs != nullptr && s.bigs(2) == 0; k++)
            if (s.bigs(k) >= 2 && s.kicks(k) != 0)
                to = k;                                      // one of the drop's own big hits: that one instead of the 1
        if (to < 0)
            return;
        // a groove: about every other bar, never three of them without and never three running
        if (s.part == Groove)
        {
            const bool now = m_calm >= 2 || (m_calm > -2 && s.dice() < 0.5);
            m_calm = now ? std::min(m_calm, 0) - 1 : std::max(m_calm, 0) + 1;
            if (now == false)
                return;
        }
        m_planAt = place(s);
        m_plan = beat + to;
        m_planHeads = nearest(s, m_planAt, 3);
    }
    TrackHandVec place(TrackHandStage &s)
    {
        // from the DJ to the back wall, and to and fro across
        const double v = s.part == Drop ? 0.16 + 0.70 * (m_walk % 6) / 5.0 : 0.15 + 0.72 * s.dice();
        m_walk++;
        m_side = 1 - m_side;
        TrackHandVec best;
        double least = 1e9;
        for (int i = 0; i < 12; i++)
        {
            TrackHandVec p;
            p.u = TRACK_HAND_WIDE * (m_side == 0 ? 0.20 + 0.26 * s.dice() : 0.54 + 0.26 * s.dice());
            p.v = trackHandClamp(v + 0.08 * (s.dice() - 0.5), 0.14, 0.88);
            const int see = s.sees != nullptr ? s.sees(p) : 3;
            const double cost = 2.0 * std::max(0, 3 - see) + s.dice();
            if (cost < least)
            {
                least = cost;
                best = p;
            }
        }
        return best;
    }
    /** TRACK_APP_HITSTORM_R734: his hit's: the 1, and in the bar one of the drop's own big hits; from the middle on always a second one */
    bool second() const { return m_beat - m_from >= 0.5 * (m_till - m_from) - 1e-6; }
    void plansHit(TrackHandStage &s, double beat)
    {
        if (m_plan >= 0.0 || s.kicks == nullptr || s.part != Drop || beat < m_from - 1e-6)
            return;
        const int in = int(beat - 4.0 * std::floor(beat / 4.0));
        int to = -1;
        if (in == 0)
        {
            for (int k = 3; k >= 2 && s.bigs != nullptr; k--)
                if (s.bigs(k) >= 2 && s.kicks(k) != 0)
                    to = k;
            if (to < 0 && second() && s.kicks(2) != 0)
                to = 2;
        }
        else if (in >= 2 && s.kicks(4 - in) != 0)
            to = 4 - in;
        // not on a new section's 1 (but where the drop goes on), nor in the last bit
        if (to < 0 || s.end - beat < to - 0.01 || (s.end - beat < to + 0.01 && s.drop > 1e8) || beat + to > m_till - 3.0)
            return;
        m_planAt = place(s);
        m_plan = beat + to;
        m_planBig = in == 0 ? s.bigs != nullptr && s.bigs(to) >= 2 : (second() || int(std::floor((m_plan - m_from) / 4.0 + 0.5)) % 2 == 0);
        // (those that stand in the last one's light still are not asked)
        m_planHeads.clear();
        for (int i : nearest(s, m_planAt, 9))
            if (m_planHeads.size() < 3 && (m_strikes.empty() || m_plan - m_strikes.back().at > 2.5 || m_strikes.back().column
                || std::find(m_strikes.back().heads.begin(), m_strikes.back().heads.end(), i) == m_strikes.back().heads.end()))
                m_planHeads.push_back(i);
    }
    bool planned(int i) const { return m_plan >= 0.0 && std::find(m_planHeads.begin(), m_planHeads.end(), i) != m_planHeads.end(); }
    /** a position he holds keeps the heads: they are lit where they stand */
    void leaves(const TrackHandStage &s, TrackHandFrame &f) const
    {
        for (size_t i = 0; m_wild && s.held && i < f.size(); i++)
            if (s.lamps[i].kind == TrackHandLamp::Heads)
                f[i].aim = TrackHandLight::NoAim;
    }
    void own(TrackHandStage &s)
    {
        if (m_plan < 0.0 || s.b < m_plan - 1e-6)
            return;
        const bool late = s.b - m_plan > 0.4;
        if (late || m_kick == false || m_id >= 0 || m_go >= 0.0 || s.dark || s.b < m_rest - 1e-6)
        {
            m_plan = -1.0;                                   // no kick after all (the DJ's loop, a jump), or his finger
            return;
        }
        strike(s, s.b, m_planAt, m_wild && m_planBig, false);
    }
    void glimpses(TrackHandStage &s)
    {
        // far off, on the song's own small sounds, some of them: never a rhythm. In a build, and round his finger, closer and more of them
        if (m_engine || s.sounds == 0)
            return;
        const int q = int(trackHandFrac(s.b + 1e-6) * 4.0);
        if ((m_fired & (1 << q)) != 0)
            return;
        m_fired |= 1 << q;
        if ((s.sounds & (1 << q)) == 0 || m_black)
            return;
        const double left = s.part == Build && s.end < 1e8 ? trackHandClamp(1.0 - (s.end - s.b) / 32.0) : 0.0, near1 = std::max(m_gathers, left);
        if (s.dice() > (s.part == Break ? 0.6 : 0.16) + 0.34 * near1 || (m_glows.empty() == false && s.b - m_glows.back().at < 0.45 + 0.75 * (1.0 - near1) * s.dice())
            || may(s.b, s.beat) == false || (m_plan >= 0.0 && (m_plan - s.b) * s.beat < 1.0))
            return;
        std::vector<std::pair<double, int> > lamps;
        TrackHandVec c = m_at;
        if (m_gathers <= 0.0)
        {
            c.u = 0.5 * TRACK_HAND_WIDE;
            c.v = 0.5;
        }
        for (size_t i = 0; i < s.lamps.size(); i++)
            if (s.lamps[i].kind == TrackHandLamp::Strobes && s.lamps[i].on)
                lamps.push_back(std::make_pair(metres(here(s.lamps[i]), c), int(i)));
        if (lamps.empty())
            return;
        std::sort(lamps.begin(), lamps.end());
        const size_t among = std::max(size_t(1), size_t(std::ceil(double(lamps.size()) * (1.0 - 0.6 * near1))));
        Glow g;
        g.at = s.b;
        g.lamp = lamps[size_t(s.dice() * double(among)) % among].second;
        g.light = 0.10 + 0.14 * s.dice() + 0.28 * near1;
        m_glows.push_back(g);
    }

    /* ---- the thunder: how bright a place is as it rolls by ---- */
    double rolling(const TrackHandStage &s, const TrackHandVec &p) const
    {
        double v = 0.0;
        for (const Strike &h : m_strikes)
        {
            const double t = s.b - h.at - 0.4;
            if (t < 0.0)
                continue;
            const double d = metres(p, h.p), w = THUNDER_WIDE + 0.6 * t, y = (d - THUNDER_RUNS * t) / w;
            const double shakes = m_engine ? 1.0 : 0.80 + 0.20 * std::sin(s.b * 15.0 + p.u * 21.0) * std::sin(s.b * 8.2 + p.v * 14.0);
            v = std::max(v, std::exp(-y * y) * std::exp(-t * (h.big ? 0.22 : 0.38)) * (m_engine ? 1.0 : h.big ? 0.95 : 0.65) * shakes);
        }
        return v < 0.02 ? 0.0 : v;
    }

    /** a strobe lamp that has just struck has had its glimpses for this second */
    bool spent(const TrackHandStage &s, int lamp) const
    {
        for (const Strike &h : m_strikes)
            if (s.b >= h.at && (s.b - h.at) * s.beat < 1.0 && (h.big || std::find(h.lamps.begin(), h.lamps.end(), lamp) != h.lamps.end()))
                return true;
        return false;
    }

    bool head(const TrackHandStage &s, TrackHandLight &l, int i, const TrackHandColour &cloud, const TrackHandColour &thunder, bool own, double light, double r, bool close)
    {
        const TrackHandLamp &p = s.lamps[size_t(i)];
        l.way = -1.0;
        l.lit = false;                                       // (little light in a long swing, full on the spot)
        // the strike it is in: from its first glimpse for a beat and a bit it stands there
        for (size_t k = m_strikes.size(); k-- > 0; )
        {
            const Strike &h = m_strikes[k];
            const double t = s.b - h.at;
            const std::vector<int>::const_iterator it = std::find(h.heads.begin(), h.heads.end(), i);
            // (after the big one they leave one by one, the others pump on there with the kick: never all of them in the dark)
            if (it == h.heads.end() || t > 1.0 + (h.big ? 0.5 * double(it - h.heads.begin()) : 0.0))
                continue;
            aims(p, l, h.p, h.column);
            const double v = h.now(s.b);
            l.l = std::max(v, h.big && t > 0.9 ? light : 0.0);           // (the big one: they pump there with the kick once more)
            l.colour = l.l > v ? thunder : own ? trackHandOther() : trackHandOwn(THUNDER_ICE);
            return true;
        }
        // the one it goes to in the dark
        if (m_plan >= 0.0 && std::find(m_planHeads.begin(), m_planHeads.end(), i) != m_planHeads.end() && s.b >= m_plan - lead(s, p))
        {
            aims(p, l, m_planAt, false);
            l.l = 0.0;
            return false;
        }
        if (m_engine == false && s.nears(0.0, 2.5) && m_id < 0 && m_go < 0.0)
        {
            aims(p, l, pillar(), true);                      // the drop: ready on the pillar, in the dark
            l.l = 0.0;
            return false;
        }
        if (close)
        {
            aims(p, l, m_at, false);
            l.pool = THUNDER_POOL + 1.4 * (1.0 - m_gathers);
            l.l = m_go >= 0.0 ? 0.0 : (0.10 + 0.30 * m_gathers) * (m_kick ? light / THUNDER_CLOUD : 1.0);
            l.colour = thunder;
            return false;
        }
        if (s.top && m_engine == false)
            return false;
        // a cloud: wide and slow, over the floor it hangs over
        const double a = m_ways[i & 7], t = (s.b - m_since) * (m_engine ? 0.26 : 0.10);
        TrackHandVec to;
        to.u = trackHandClamp(p.u + (0.13 * std::sin(t + a)) * (m_engine ? 1.4 : 1.0) + (p.u < 0.5 * TRACK_HAND_WIDE ? 0.05 : -0.05), 0.07, TRACK_HAND_WIDE - 0.07);
        to.v = trackHandClamp(p.v + 0.10 + 0.13 * std::cos(0.83 * t + 1.7 * a) * (m_engine ? 1.3 : 1.0), 0.12, 0.90);
        trackHandAim(l, to, m_engine ? 1.8 : THUNDER_POOL_WIDE, 3.0);
        l.l = std::max(light, r) * (m_wild && s.held ? 1.0 : there(p, to));
        l.colour = r > light ? thunder : cloud;
        return false;
    }
    /** a cloud on its way back from a strike is dark until it is nearly there: nothing swings lit */
    static double there(const TrackHandLamp &p, const TrackHandVec &to)
    {
        if (p.pan < 0.0)
            return 1.0;
        const TrackHandVec lean = trackHandLean(trackHandTrue(here(p), to), p.drop);
        return trackHandClamp(1.0 - (std::hypot(p.lean.u - lean.u, p.lean.v - lean.v) - 6.0) / 8.0);
    }
    double lead(const TrackHandStage &s, const TrackHandLamp &p) const
    {
        // so many beats before its strike a head leaves in the dark: as few as its way there allows
        int pan = 0, tilt = 0;
        const TrackAimHead *h = trackAimHead(p.dmx);
        if (h == nullptr || p.pan < 0.0)
            return 2.0;
        double x = m_planAt.u / TRACK_HAND_WIDE, y = m_planAt.v;
        trackAimIn(&x, &y);
        if (trackHandAimOff(p.dmx, x - h->x - h->dx, (y - h->y - h->dy) * TRACK_AIM_ASPECT, p.pan, p.tilt, &pan, &tilt) == false)
            return 2.0;
        return trackHandClamp(way(p, pan, tilt) / s.beat, 0.75, 2.0);
    }
    /** seconds, with the brake at the end */
    static double way(const TrackHandLamp &p, double pan, double tilt)
    {
        return std::max(std::fabs(p.pan - pan) / 65536.0 * TRACK_AIM_PAN / THUNDER_PAN, std::fabs(p.tilt - tilt) / 65536.0 * TRACK_AIM_TILT / THUNDER_TILT) + 0.30;
    }
    void aims(const TrackHandLamp &p, TrackHandLight &l, const TrackHandVec &at, bool column) const
    {
        l.quick = 12.0;
        l.pool = THUNDER_POOL;
        l.clear = column == false;
        if (column && p.columnPan >= 0)
        {
            l.aim = TrackHandLight::Motor;
            l.pan = p.columnPan;
            l.tilt = p.columnTilt;
            l.way = trackHandClamp(trackHandLong(trackHandTrue(here(p), pillar())) * TRACK_AIM_ASPECT, 0.15, 1.2);
            return;
        }
        l.aim = TrackHandLight::Place;
        l.at = at;
    }

    void bars(const TrackHandStage &s, TrackHandFrame &f, int lamp, double r, int rolls, int forks) const
    {
        // the forks: some of its beams, others at each glimpse. Else the thunder on all eight of them
        TrackHandLight &l = f[size_t(lamp)];
        if (barsOut(s))
            return;
        for (const Strike &h : m_strikes)
        {
            const double v = h.now(s.b) * (h.big ? 1.0 : std::exp(-std::pow((s.lamps[size_t(lamp)].v - h.p.v) * TRACK_AIM_LONG, 2.0) / 7.0));
            if (v < 0.06 || v <= std::max(l.l, r))
                continue;
            const double share = (h.big ? 0.55 : 0.38) + (m_engine ? 0.12 * trackHandClamp((s.energy - 0.90) * 10.0) : 0.0);
            const int g = h.glimpse(s.b);
            std::fill(l.eyes, l.eyes + 8, static_cast<unsigned char>(TrackBeamOff));
            bool any = false;
            for (int e = 0; e < 8; e++)
                if (trackHandHash(h.seed + 7.0 * g + 13.0 * lamp, e + 1.0) < share)
                {
                    l.eyes[e] = static_cast<unsigned char>(forks);
                    any = true;
                }
            if (any == false)
                l.eyes[(int(h.seed) + 3 * g) & 7] = static_cast<unsigned char>(forks);
            l.l = v;
        }
        if (l.l > r || r < 0.02)
            return;
        l.l = r;
        std::fill(l.eyes, l.eyes + 8, static_cast<unsigned char>(rolls));
        l.glow = r;
    }

    /* ---- the engine's: before the 1, and out of it ---- */
    /** the bars are dark in the last bit: their mirrors go back to where the engine has them, not under its first light */
    bool barsOut(const TrackHandStage &s) const { return m_engine ? s.b >= m_till - 1.25 : back >= 0.0; }
    void before(const TrackHandStage &s, TrackHandFrame &f) const
    {
        for (size_t i = 0; i < f.size(); i++)
        {
            const TrackHandLamp &p = s.lamps[i];
            if (p.kind != TrackHandLamp::Heads || p.on == false || p.columnPan < 0 || (m_wild && s.held))
                continue;
            // each as late as its way there allows
            double need = 1.0;
            if (p.pan >= 0.0)
                need = way(p, p.columnPan, p.columnTilt) / s.beat;
            if (m_stands)
                need = 0.5;
            if (s.b < m_from - trackHandClamp(need, 1.0, THUNDER_LONGEST) && m_gone.count(int(i)) == 0)
                continue;
            m_gone[int(i)] = true;                           // (its way gets shorter while it goes: it stays on it)
            aims(p, f[i], pillar(), true);
            if (m_stands == false)
                f[i].m = 0.0;
        }
        if (s.b < m_from - 1.0)
            return;
        if (m_stands == false)
            for (TrackHandLight &l : f)
                l.m = l.l = 0.0;
    }
    mutable std::map<int, bool> m_gone;
    bool gives(const TrackHandStage &s, int i) const
    {
        // the last three beats: a head on every half of one, those that are furthest from the DJ last
        int before1 = 0;
        for (size_t k = 0; k < s.lamps.size(); k++)
            before1 += s.lamps[k].kind == TrackHandLamp::Heads && s.lamps[k].v < s.lamps[size_t(i)].v ? 1 : 0;
        return s.b >= m_till - 3.0 + 0.5 * before1 * 0.8;
    }
};

#endif // TRACKTHUNDER_H
