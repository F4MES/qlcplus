// trackbarways.h: TRACK_APP_BARWAYS_R731 (Tobias 12-29, with a film of his own rig, and then movement by movement): how the laser bars' beams move, as a
// layer of its own under whatever light the bars have. One list, one line of speed for all of them, and the way a mirror gets from where it is to where the
// movement has it, which is the only way it ever moves: it starts softly, stops softly, and never leaps.
// "langsomme flotte bevaegelser. Ogsaa i drops"; "farten som paa videoen er ogsaa MAX farten. Du skal tage hoejde for hvor langt en bevaegelse bevaeger sig";
// "langsomme, stilede og uden de hakker".
// Heights are units of tilt over home (+ up, - down): one is 0.274 m at the end of a 20 m beam. No Qt and no clock here: it can be drawn and measured
// alone (r45/moves/index.html draws the same formulas).
#ifndef TRACKBARWAYS_H
#define TRACKBARWAYS_H

#include <cmath>

struct TrackBarWays
{
    // a new movement goes before Own, with its line below and its way in at(). The ones after Own live elsewhere too: their floor is read there
    enum Way { Drift = 0, All, Slow, Back, Centre, Low, More, Zig, Turn, Screw, Wee, Wave, Dip, Glide, Roof, Own,
               Sink = Own, Rise, Figure, Helix, Cross, Lines };

    struct Line
    {
        const char *name;                // the log's and a saved look's name for it: never change one
        bool on;
        double from, to;                 // ENERGY, 0 .. 1
        double often;                    // how often beside the others in a groove or a drop; 0: drawn elsewhere (a big drop, a break)
    };

    struct Table
    {
        Line line[Lines] = {
            { "drift",  true,  0.30, 1.00, 4.0 },       // every bar floats to a new height of its own
            { "all",    true,  0.30, 0.80, 1.0 },       // the row as one
            { "slow",   true,  0.35, 0.90, 2.0 },       // the wave, bar after bar
            { "back",   true,  0.43, 1.00, 1.5 },
            { "centre", true,  0.48, 1.00, 1.5 },
            { "low",    true,  0.55, 1.00, 3.0 },       // his Virtual Console: OFFSET LOW, OFFSET MORE, ZIGZAG
            { "more",   true,  0.60, 1.00, 2.5 },
            { "zig",    true,  0.65, 1.00, 1.5 },
            { "turn",   true,  0.70, 1.00, 1.5 },
            { "screw",  true,  0.75, 1.00, 2.5 },
            { "small",  true,  0.70, 1.00, 0.0 },       // under home, so in a big drop alone: this one, the wave, the dip and the rise
            { "wave",   true,  1.00, 1.00, 0.0 },
            { "dip",    true,  1.00, 1.00, 0.0 },
            { "glide",  true,  0.38, 1.00, 0.0 },       // a break's
            { "roof",   true,  0.40, 1.00, 0.0 },
            { "sink",   true,  0.45, 1.00, 0.0 },       // a build's (r730BarsPlan)
            { "rise",   true,  0.75, 1.00, 0.0 },       // the drop form
            { "figure", false, 0.43, 1.00, 0.0 },       // drawSweep's: slow, back, centre and all are it now
            { "helix",  false, 0.75, 1.00, 0.0 },       // R621's: the screw is it
            { "cross",  false, 0.75, 1.00, 0.0 },       // ... the wall against the shelf: he dropped it
        };
        static int find(const char *name)
        {
            const Table t;
            for (int i = 0; name != nullptr && i < Lines; i++)
            {
                const char *a = t.line[i].name, *b = name;
                while (*a != 0 && *a == *b)
                    a++, b++;
                if (*a == *b)
                    return i;
            }
            return -1;
        }
        bool on(int way) const { return way >= 0 && way < Lines && line[way].on; }
        bool plays(int way, double energy) const
        {
            return on(way) && energy > line[way].from - 0.005 && energy < line[way].to + 0.005;
        }
    };

    static double clamp(double u) { return u < 0.0 ? 0.0 : (u > 1.0 ? 1.0 : u); }
    static double soft(double u) { u = clamp(u); return u * u * u * (u * (6.0 * u - 15.0) + 10.0); }
    static double line(double x, const double (*p)[2], int n)
    {
        if (x <= p[0][0])
            return p[0][1];
        for (int i = 1; i < n; i++)
            if (x < p[i][0])
                return p[i - 1][1] + (p[i][1] - p[i - 1][1]) * (x - p[i - 1][0]) / (p[i][0] - p[i - 1][0]);
        return p[n - 1][1];
    }

    static bool top(double energy) { return energy > 0.995; }          // exactly 100 %
    static double metre() { return 1.0 / 0.274; }
    static double floorEnergy() { return 0.30; }                       // under it nothing moves

    // THE LINE: units a second, the most any of them does. His film is 4.25 m/s at the end of a 20 m beam, and only at 100 %
    static double fastest(double energy)
    {
        static const double p[5][2] = { { 0.30, 0.25 }, { 0.60, 0.45 }, { 0.75, 0.65 }, { 0.90, 0.90 }, { 0.99, 1.20 } };
        return (top(energy) ? 4.25 : line(energy, p, 5)) * metre();
    }
    // the row's way home under a kick-chase: quicker than the line, about eight beats
    static double homeward(double energy) { return (top(energy) ? 3.0 : 2.0) * metre(); }
    // how quickly a speed may change, units a second a second: what is under 5 has no jerk in it one can see (t/jerk.py)
    static double ease(double energy) { return top(energy) ? 40.0 : 4.6; }

    struct Range { double low = 0.0, high = 0.0; };
    static Range range(int way, double energy, bool big)
    {
        static const double drift[2][2] = { { 0.35, 11.0 }, { 0.99, 17.0 } };
        Range r;
        switch (way)
        {
            case All: r.high = 12.0; break;
            case Slow: r.high = 13.0; break;
            case Glide: case Roof: r.high = 14.0; break;
            case Back: case Sink: r.high = 15.0; break;
            case Centre: r.high = 16.0; break;
            case Low: case More: case Zig: case Turn: r.high = 18.0; break;
            case Drift: r.high = top(energy) ? 18.0 : line(energy, drift, 2); break;
            case Screw: r.low = top(energy) && big ? -18.5 : 0.0; r.high = top(energy) && big ? 18.5 : 20.0; break;
            case Wee: r.low = -4.0; r.high = 10.0; break;
            case Wave: r.low = -18.5; r.high = 18.5; break;
            case Dip: r.low = -24.0; break;
            default: break;
        }
        return r;
    }
    static double driftStep(double energy)
    {
        static const double p[2][2] = { { 0.35, 6.0 }, { 0.99, 12.0 } };
        return top(energy) ? 14.0 : line(energy, p, 2);
    }

    // a round, in beats: what the way there and back asks for at the line's speed, up to whole bars (whole twos under 75 %)
    static double round(int way, double energy, bool big, double beatSec)
    {
        if (way == Wave || (way == Screw && top(energy)))
            return 16.0;
        if (way == Dip)
            return 24.0;
        const Range r = range(way, energy, big);
        const double whole = energy < 0.75 - 0.005 ? 8.0 : 4.0, v = fastest(energy) * (beatSec > 0.2 ? beatSec : 0.2);
        double beats = 3.141592653589793 * (r.high - r.low) * (way == Turn ? 1.6 : 1.0) / v;
        if (way == Drift)
            beats = driftStep(energy) * 1.875 / v / 0.8;
        beats = std::ceil(beats / whole - 0.02) * whole;
        return beats < 8.0 ? 8.0 : beats;
    }

    // a wave: how high the bar is, p rounds after it began. bar: 0 at the DJ
    static double at(int way, const Range &r, int bars, int bar, double p)
    {
        static const double low[6] = { 0.0, 0.75, 0.50, 0.25, 0.0, 0.75 };                          // 0 10 20 30 40 50, on a figure that turns 27 times a loop
        static const double more[6] = { 0.0, 20.0 / 360.0, 40.0 / 360.0, 80.0 / 360.0, 160.0 / 360.0, 320.0 / 360.0 };
        const double tau = 6.283185307179586;
        const int six = bar % 6;
        double w = p;
        switch (way)
        {
            case Dip:
                w = 2.0 * (p - std::floor(p));
                return w < 1.0 ? r.low * 0.5 * (1.0 - std::cos(tau * w)) : 0.0;
            case Wee: case Wave: w -= 0.15 * bar; break;
            case Low: w += low[six]; break;
            case More: w += more[six]; break;
            case Zig: w += six < 4 ? 0.0 : 160.0 / 360.0; break;
            case Slow: w -= 0.11 * bar; break;
            case Back: w += 0.11 * bar; break;
            case Centre: w -= 0.14 * std::floor(std::fabs(2.0 * bar - (bars - 1)) / 2.0); break;
            case Turn: w -= 0.15 * bar * std::cos(tau * p / 8.0); break;
            case Screw: w -= double(bar) / double(bars < 1 ? 1 : bars); break;
            default: break;
        }
        return 0.5 * (r.low + r.high) - 0.5 * (r.high - r.low) * std::cos(tau * w);
    }

    // the drift: a height of its own, 0 .. 1, for every bar and every step of it
    static double chance(unsigned seed, int n, int bar)
    {
        unsigned x = seed ^ (unsigned(n) * 2654435761u) ^ (unsigned(bar + 1) * 3266489917u);
        x = (x ^ (x >> 16)) * 0x45d9f3bu;
        x = (x ^ (x >> 16)) * 0x45d9f3bu;
        return double((x ^ (x >> 16)) % 1000u) / 999.0;
    }
};

// where the mirrors are, and how they get to where they are wanted. want is written on the beats; step() on every tick of the DMX
struct TrackBarMotion
{
    enum { Most = 12 };
    enum Goal { Home = 0, Under, Moves, Holds, Sinks };        // home; home under a kick-chase; a movement; up on one height; the roof that sinks
    struct Want
    {
        int goal = Home, way = -1;
        unsigned seed = 0;
        double energy = 0.0, beatSec = 0.5, hand = 1.0;          // hand: SPEED, 2 is twice as quick
        bool big = false;                // a big drop: under home is allowed
        double height = 0.0;             // Holds, and where Sinks begins
        double sunk = 0.0, sinks = 0.0;  // how much of its way down it has done, and how much a beat
        double darkIn = -1.0;            // seconds from now until nobody sees them (< 0: they are lit)
        bool his = false;                // somebody else has the mirrors: out of the way at once
    };
    Want want;
    int bars = 0;
    double now[Most] = {}, speed[Most] = {};
    double alone = 0.0;                  // seconds since the last word from the engine

    void tell(const Want &w)
    {
        if (w.goal == Moves && (want.goal != Moves || w.way != want.way || w.seed != want.seed))
        {
            turn = 0.0;
            n = 0;
            begins = true;
        }
        if (w.darkIn < 0.0 || want.darkIn < 0.0)
            count = w.darkIn;            // (dark already: it goes on counting)
        want = w;
        alone = 0.0;
    }
    bool away() const
    {
        for (int i = 0; i < bars; i++)
            if (std::fabs(now[i]) > 0.02 || std::fabs(speed[i]) > 0.02)
                return true;
        return false;
    }
    void stand()                         // nobody holds the aim: nothing of a movement is left over it
    {
        for (int i = 0; i < bars; i++)
            now[i] = speed[i] = last[i] = 0.0;
    }
    bool rests() const { return away() == false && (want.goal == Home || want.goal == Under); }

    void step(double sec)
    {
        typedef TrackBarWays W;
        alone += sec;
        const bool still = alone > (want.beatSec * 3.0 > 1.5 ? want.beatSec * 3.0 : 1.5);    // nobody counts any more: home, by the line
        const int goal = still ? int(Home) : want.goal;
        count -= want.darkIn >= 0.0 && count > 0.0 ? sec : 0.0;
        const bool dark = want.darkIn >= 0.0 && count <= 0.0, top = W::top(want.energy);
        // the line, and the pace of the round: a slider that is moved under a movement brings them along in some seconds
        const double line = W::fastest(want.energy) * want.hand, slow = 1.0 - std::exp(-sec / 1.6);
        cap = cap <= 0.0 ? line : cap + (line - cap) * slow;
        if (goal == Moves)
        {
            const W::Range r = W::range(want.way, want.energy, want.big);
            const double pace = want.hand / (W::round(want.way, want.energy, want.big, want.beatSec) * want.beatSec);
            if (begins)
            {
                size = r;
                rate = pace;
                for (int i = 0; i < bars; i++)
                    was[i] = next[i] = now[i];
                if (want.way == W::Drift)
                    draw();
                begins = false;
            }
            size.low += (r.low - size.low) * slow;
            size.high += (r.high - size.high) * slow;
            rate += (pace - rate) * slow;
            turn += sec * rate;
            if (want.way == W::Drift && turn >= 1.0)
            {
                turn -= 1.0;
                draw();
            }
        }
        else if (goal == Sinks)
            want.sunk = W::clamp(want.sunk + want.sinks * sec / want.beatSec);
        const bool hurry = dark || want.his;
        for (int i = 0; i < bars; i++)
        {
            double to = 0.0;
            if (goal == Moves && want.way == W::Drift)
                to = was[i] + (next[i] - was[i]) * W::soft((turn - 0.012 * i) / 0.8);
            else if (goal == Moves)
                to = W::at(want.way, size, bars, i, turn);
            else if (goal == Holds)
                to = want.height;
            else if (goal == Sinks)
                to = want.height * (1.0 - want.sunk);
            // how fast, and how softly. Under home where it must not be any more: up as under a kick-chase
            const bool up = goal == Under || (now[i] < -0.05 && to > now[i] && (want.big == false || (top == false && now[i] < -4.5)));
            const double most = hurry ? 60.0 : (up ? W::homeward(want.energy) : cap);
            double ease = hurry ? 500.0 : (up ? (top ? 12.0 : 4.7) : W::ease(want.energy) * (want.hand > 1.0 ? want.hand : 1.0));
            if (up == false && ease < 0.14 * cap * cap)
                ease = 0.14 * cap * cap;                     // (100 % left behind, or SPEED: it was quicker than that a moment ago, and slows down with the line)
            if (hurry == false && hurried)
                speed[i] = 0.0;          // the light is there again: from rest
            double flow = sec > 0.0 ? (to - last[i]) / sec : 0.0;
            flow = std::fabs(flow) > 1.05 * most + 0.05 ? 0.0 : flow;        // (another movement: no speed to take over)
            last[i] = to;
            const double miss = to - now[i] - speed[i] * sec, gap = std::fabs(miss);
            // (it brakes in time, by four fifths of the ease, and the last bit goes out evenly: no hunting)
            const double brake = 0.85 * ease, end = hurry ? 25.0 : 2.8;
            const auto pull = [&](double way) { return way <= 0.0 ? 0.0 : brake / end * (std::sqrt(1.0 + 2.0 * end * end * way / brake) - 1.0); };
            double go = flow + (miss < 0.0 ? -pull(gap) : pull(gap));
            // never past the lowest it may be on its way down
            const double floor = goal == Moves && size.low < 0.0 ? size.low : 0.0, room = now[i] + speed[i] * sec - floor;
            if (hurry == false && now[i] > floor - 0.05 && go < -pull(room))
                go = -pull(room);
            go = go > most ? most : (go < -most ? -most : go);
            const double change = ease * sec, d = go - speed[i];
            speed[i] += d > change ? change : (d < -change ? -change : d);
            now[i] += speed[i] * sec;
            if (to == 0.0 && std::fabs(now[i]) < 0.004 && std::fabs(speed[i]) < 0.02)
                now[i] = speed[i] = 0.0;
        }
        hurried = hurry;
    }

private:
    void draw()
    {
        // new heights, no step longer than the line has time for
        typedef TrackBarWays W;
        const double most = W::driftStep(want.energy);
        for (int i = 0; i < bars; i++)
        {
            const double d = size.low + (size.high - size.low) * W::chance(want.seed, n, i) - next[i];
            was[i] = next[i];
            next[i] += d > most ? most : (d < -most ? -most : d);
        }
        n++;
    }
    TrackBarWays::Range size;
    double cap = 0.0, rate = 0.0, turn = 0.0, count = -1.0;
    double was[Most] = {}, next[Most] = {}, last[Most] = {};
    int n = 0;
    bool begins = false, hurried = false;
};

#endif
