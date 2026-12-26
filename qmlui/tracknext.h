/*
  Q Light Controller Plus - TRACK
  tracknext.h

  NEXT (TRACK_APP_NEXT_R714, Tobias 12-25: "Alt er godkendt"): the strip beside the room. He pulls the next look in over the room;
  where his thumb is the two meet: the new one on this side, the old one on that. Past the middle, or with a push, it goes through
  and is there on the 1; before the middle it is gone on the next beat and nothing is taken.

  ON PAPER, BEFORE IT WAS WRITTEN
  The mockup plays two whole looks at once and knows the next one before he asks. The engine can do neither:
    1. It has no next look. It draws one on the beat that needs it (tick(), forceNext): colour, partner, lamps, patterns,
       programmes, each with the common dice. To ask it beforehand is to throw the dice, and then the light is another one than
       if nobody had looked at the strip.
    2. It plays one look. A programme runs on a whole lamp TYPE - the six strobe lamps, the seven heads - and not on the half of
       them that hangs nearer to the DJ. Two programmes on one type write the same channels.
  The whole of it would be a second engine beside the first: its state is some thousand members, and the programmes are the show's
  own functions, of which there is one each. That is not a change for CONTROL, it is another engine.
  So this is THE SMALLER NEXT, and what it shows is true:
    - a look is what a guest sees first: ITS COLOURS and WHICH LAMP TYPES PLAY. These two are chosen beforehand, with dice of their
      own, among what the engine itself could choose on this beat (its colours by its own draw, its lamps from its own pool, as
      many places as it has now), and they stay as long as they can be had
    - pulled in, a lamp type that both looks have plays on in the new colour: the engine's own programme under a tint. One that
      only the new look has plays a plain programme of CONTROL's own for this kind of section (nextPlay()); one it has not is out
    - on the 1 the engine draws a NEXT LOOK as always - new patterns, programmes, figures - but for the promise: the colours and
      the lamps are those on the strip. After it the section is the engine's own again, as after his NEXT LOOK
    - nothing is learned: no down vote, no taste, no memory of what he threw away. UNDO LOOK takes it back
  What a whole NEXT would add to it: that the new look's own programmes are seen before the 1. The step on the way there, if he
  misses it, is to draw the coming programmes for the types that rest now (they are free to run in the dark), type by type.

  The animation laser crosses the whole room: it is out while two looks stand there, and is in the new one from the 1.

  Plain C++, no Qt. Time is the bar grid: beats, a multiple of 4 is a 1.
*/

#ifndef TRACKNEXT_H
#define TRACKNEXT_H

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

/* ---- the mockup's own ---- */
#define NEXT_MIDDLE       0.50       // past this it goes through ...
#define NEXT_PUSH         0.35       // ... or with a push of so many strips a beat (and a pull back as quick as this undoes it)
#define NEXT_LEAST        0.45       // beats to the 1 at least; nearer it takes the 1 after
#define NEXT_AWAY         0.40       // not taken: gone on the first beat that is so far off
#define NEXT_STANDS       0.28       // beats without a move: the finger stood, there is no push
/* ---- a controller's fader ---- */
#define NEXT_KNOB_OFF     0.04       // so far off its end the look begins to come in ...
#define NEXT_KNOB_THERE   0.97       // ... and here it is through

/** The strip: where the two looks meet */
class TrackNextPull
{
public:
    enum Way { Hand = 0, Through, Away };
    bool on = false;
    bool down = false;                   // a finger (or a fader off its end) is on it
    bool knob = false;
    int from = 0;                        // 0: it comes in from the DJ's end, 1: from the back wall's
    int way = Hand;
    double y = 0.0;                      // the line: 0 the DJ .. 1 the back wall
    double end = 0.0;                    // Through, Away: the beat it is over on

    void clear() { const double rest = m_rest; *this = TrackNextPull(); m_rest = rest; }

    /** Is this place (along the room) on the new look's side? */
    bool isNew(double at) const { return on && (from == 1 ? at > y : at < y); }
    /** How far it is in, 0 .. 1 */
    double in() const { return from == 1 ? 1.0 - y : y; }

    void press(double at, double b)
    {
        // on a line that stands (lifted and touched again before it is gone): it goes on from its own end
        const bool goes = on && way == Hand;
        from = goes ? from : at < 0.5 ? 0 : 1;
        on = down = true;
        knob = false;
        way = Hand;
        y = bound(at);
        m_trail.assign(1, At{ b, y });
    }

    void move(double at, double b)
    {
        if (on == false || down == false)
            return;
        y = bound(at);
        m_trail.push_back(At{ b, y });
        while (m_trail.size() > 2 && b - m_trail.front().b > 0.25)
            m_trail.erase(m_trail.begin());
    }

    /** He lets go: through, or away. `gone`: the finger was taken away */
    void lift(double b, bool gone)
    {
        if (on == false || down == false)
            return;
        const At &a = m_trail.front(), &z = m_trail.back();
        const double push = m_trail.size() < 2 || b - z.b > NEXT_STANDS ? 0.0 : (z.y - a.y) / std::fmax(0.04, z.b - a.b) * (from == 1 ? -1.0 : 1.0);
        leave(b, gone == false && (push > NEXT_PUSH || (in() > NEXT_MIDDLE && push > -NEXT_PUSH)));
    }

    void leave(double b, bool through)
    {
        down = false;
        way = through ? Through : Away;
        m_at = b;
        m_y = y;
        end = through ? 4.0 * std::ceil((b + NEXT_LEAST) / 4.0) : std::ceil(b + NEXT_AWAY);
    }

    /** A controller's fader: off one end the look comes in from there, at the other it is through. True: it has begun */
    bool fader(double at, double b)
    {
        at = bound(at);
        if (on == false || knob == false)
        {
            if (m_rest < 0.0)
                m_rest = at < 0.5 ? 0.0 : 1.0;               // (heard for the first time: the end it is nearer to is the one it rests at)
            if (std::fabs(at - m_rest) < NEXT_KNOB_OFF)
                return false;
            press(at, b);
            from = m_rest < 0.5 ? 0 : 1;
            knob = true;
            return true;
        }
        if (down == false)
        {
            if (way == Through)
                return false;                                // it is on its way: the fader is only taken home
            press(at, b);
            from = m_rest < 0.5 ? 0 : 1;
            knob = true;
        }
        move(at, b);
        if (in() >= NEXT_KNOB_THERE)
        {
            m_rest = 1.0 - m_rest;
            leave(b, true);
        }
        else if (in() <= NEXT_KNOB_OFF / 2.0)
            leave(b, false);
        return false;
    }

    /** Once a frame: the line runs on by itself once he has let go. True: it is over now */
    bool tick(double b)
    {
        if (on == false || down || way == Hand)
            return false;
        const double u = std::fmin(1.0, std::fmax(0.0, (b - m_at) / std::fmax(0.05, end - m_at)));
        const double to = way == Through ? 1.0 - from : double(from);
        y = m_y + (to - m_y) * (way == Through ? u : u * u);
        return b >= end;
    }

private:
    struct At { double b, y; };
    std::vector<At> m_trail;
    double m_at = 0.0, m_y = 0.0, m_rest = -1.0;
    static double bound(double v) { return v < 0.0 ? 0.0 : v > 1.0 ? 1.0 : v; }
};

/* ---- which lamps the next look has ---- */

struct TrackNextAsk
{
    enum Kind { Other = 0, Bars, Strobes, Laser, Minis };
    std::vector<std::string> pool;       // the lamp groups the engine may choose among on this beat, in its order (the heads, its base, are always there)
    std::vector<int> kinds;              // ... what they are
    int places = 0;                      // how many of them play
    std::vector<std::string> now;        // those that play now
    std::vector<std::vector<std::string> > seen;             // looks of this section he has had or thrown away
    bool drop = false;
};

/** The lamps of the next look: as many as now, as unlike the present ones and those he has seen as the pool allows; in a drop the
 *  strobe lamps stay (they carry its rhythm), never both laser types, the Minis never alone. `dice` gives 0 .. 1 */
template <typename Dice> inline std::vector<std::string> trackNextLamps(const TrackNextAsk &a, Dice dice)
{
    const int n = int(std::min(a.pool.size(), size_t(12))), places = std::min(a.places, n);
    std::vector<std::string> best;
    double least = 1e9;
    for (int size = places; size > 0 && best.empty(); size--)                            // (both laser types are all there is: one place less)
        for (unsigned set = 1; set < (1u << n); set++)
        {
            int count = 0, bars = 0, laser = 0, strobes = 0, minis = 0;
            double cost = 0.0;
            std::vector<std::string> picks;
            for (int i = 0; i < n; i++)
                if ((set >> i) & 1u)
                {
                    count++;
                    bars += a.kinds[size_t(i)] == TrackNextAsk::Bars;
                    laser += a.kinds[size_t(i)] == TrackNextAsk::Laser;
                    strobes += a.kinds[size_t(i)] == TrackNextAsk::Strobes;
                    minis += a.kinds[size_t(i)] == TrackNextAsk::Minis;
                    picks.push_back(a.pool[size_t(i)]);
                    cost += std::find(a.now.begin(), a.now.end(), a.pool[size_t(i)]) != a.now.end() ? 2.0 : 0.0;
                }
            if (count != size || (bars > 0 && laser > 0))
                continue;
            if (a.drop && strobes == 0 && std::find(a.kinds.begin(), a.kinds.end(), int(TrackNextAsk::Strobes)) != a.kinds.end())
                cost += 5.0;
            if (minis == count)
                cost += 4.0;
            cost += 0.5 * laser;                                                         // (he sees it only from the 1 on)
            std::vector<std::string> sorted = picks;
            std::sort(sorted.begin(), sorted.end());
            for (std::vector<std::string> s : a.seen)
            {
                std::sort(s.begin(), s.end());
                cost += s == sorted ? 3.0 : 0.0;
            }
            cost += 1.4 * dice();
            if (cost < least)
            {
                least = cost;
                best = picks;
            }
        }
    return best;
}

/* ---- the plain programme of a lamp type that only the new look has ---- */

enum TrackNextScene { NextGroove = 0, NextBreak, NextBuild, NextDrop, NextSoft };                // NextSoft: an intro, an outro

inline int trackNextWalk(int n, int count)
{
    if (count <= 1)
        return 0;
    const int turn = 2 * count - 2, p = ((n % turn) + turn) % turn;
    return p < count ? p : turn - p;
}

/** One lamp of it, 0 .. 1: `place` of `count` of its kind, `b` the bar grid, `rise` how far a build has come. `eyes`: a bar's */
inline double trackNextPlay(int kind, int scene, int place, int count, double b, double rise, int *eyes)
{
    const double n = std::floor(b), f = b - n, kick = std::exp(-3.4 * f);
    if (kind == TrackNextAsk::Strobes)
    {
        // one lamp at a time, to and fro: a step a beat, two in a build, a soft walk of two beats where there is no kick
        const double pace = scene == NextBuild ? 2.0 : scene == NextBreak || scene == NextSoft ? 0.5 : 1.0, w = b * pace;
        return trackNextWalk(int(std::floor(w)), count) == place ? std::exp(-(pace < 1.0 ? 1.6 : 2.4) * (w - std::floor(w))) : 0.0;
    }
    if (kind == TrackNextAsk::Bars)
    {
        if (scene == NextDrop)
        {
            const int here = trackNextWalk(int(n), count), was = trackNextWalk(int(n) - 1, count);
            return place == here ? std::fmax(kick, 0.15) : place == was ? 0.25 * kick : 0.0;
        }
        const int step = int(n) + place;
        for (int e = 0; e < 8; e++)
            *eyes = e == 0 ? (((e + step) % 4 + 4) % 4 < 2 ? 1 : 0) : *eyes | ((((e + step) % 4 + 4) % 4 < 2 ? 1 : 0) << e);
        return scene == NextBreak || scene == NextSoft ? 0.55 + 0.35 * std::sin(b * 0.39269908) : kick;
    }
    if (kind == TrackNextAsk::Minis)
        return scene == NextBreak || scene == NextSoft ? 0.40 + 0.20 * std::sin(b * 0.39269908 + 1.5) : 0.75 * std::exp(-3.5 * (2.0 * b - std::floor(2.0 * b)));
    // the heads (they are nearly always in both looks)
    if (scene == NextBreak)
        return 0.34 + 0.16 * std::sin(b * 0.39269908);
    if (scene == NextBuild)
    {
        const double w = b * (rise > 0.75 ? 2.0 : 1.0);
        return 0.14 + (0.35 + 0.5 * rise) * std::exp(-3.0 * (w - std::floor(w)));
    }
    return scene == NextDrop ? 0.10 + 0.90 * kick : scene == NextGroove ? 0.20 + 0.60 * kick : 0.30 + 0.20 * kick;
}

#endif // TRACKNEXT_H
