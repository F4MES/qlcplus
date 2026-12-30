/*
  Q Light Controller Plus - TRACK
  trackduet.h

  Two lamp types at a time beside the moving heads (TRACK_APP_DUET_R734; Tobias 12-29: "Enten er strobe-lamper med movingheads, eller ogsaa er det movingheads
  og laser-bars paa drops. Derudover skal det foelge hinanden meget bedre", "hvis laser-bars er taendt, skal strobe-lamper ikke vaere det og omvendt", "de giver
  nogle fede effekter, naar de gaar et beat pr lampe gennem rummet, og naar de laver kick-chase gennem rummet").

  Only the lengths, the shares and the light of one strobe lamp at one moment are here; when, is trackduetengine.h's. Plain C++, no Qt, no state.

    Walk    a lamp a kick, to and fro along the row
    Run     every kick runs through the lamps from the DJ to the back wall, evenly, and is gone before the next one. Never the other way, never without a kick
    Pairs   two lamps a kick, away from the DJ: three steps
    Half    the walk with a lamp between two kicks too, smaller
    Pump    the whole row from full to one per cent, on the kick
    Wave    a soft wave from the DJ to the back wall on every kick, as the heads' own (trackkickwave.h)
    Breath  a break: trackbreath.h
*/

#ifndef TRACKDUET_H
#define TRACKDUET_H

#include <algorithm>
#include <cmath>

#define TRACK_DUET_PACE   0.15       // Run: beats from one depth in the room to the next (five of them)
#define TRACK_DUET_SOFT   0.03       // the weak light a run goes over
#define TRACK_DUET_NEAR   0.45       // Walk: what a head at the other end of the room keeps of its pump

struct TrackDuet
{
    enum Figure { None = 0, Walk, Run, Pairs, Half, Pump, Wave, Breath, Count };
    enum Colours { One = 0, EveryKick, Soft };                   // one colour; one a kick; over the weak light in the other one

    static const char *name(int figure)
    {
        static const char *names[Count] = { "none", "walk", "run", "pairs", "half", "pump", "wave", "breath" };
        return names[figure < 0 || figure >= Count ? 0 : figure];
    }

    /** Beats from the drop's first one in which everything plays */
    static int landing(double energy, double size, bool second, int length, double times)
    {
        const bool big = size >= 0.82 || (second && size >= 0.50);
        int beats = energy >= 0.995 ? (big ? 64 : 32) : energy < 0.45 ? 8 : energy < 0.75 || big == false ? 16 : 32;
        if (length > 0)
            beats = std::min(beats, std::max(8, length / 3));
        return std::max(0, int(beats * times / 4.0 + 0.5) * 4);
    }

    /** ... and after a change-over */
    static int overlap(double energy) { return energy >= 0.995 ? 16 : energy >= 0.945 ? 4 : 0; }

    /** The strobe lamps' part of the turns */
    static double share(double energy) { return 0.50 + 0.13 * std::min(1.0, std::max(0.0, (energy - 0.90) / 0.05)); }

    /** What a lamp has while one or two of the row are lit at a time. His fader for the strobe lamps begins a night at a half, so the 60 % a whole row has at 60 %
     *  ENERGY came out as 30 % (24 with MASTER at 80) on one lamp of six: it was not seen beside the heads. (The fader and MASTER are on top of this, and stay the ceiling) */
    static double seen(double energy) { return 0.55 + 0.45 * std::min(1.0, std::max(0.0, (energy - 0.30) / 0.45)); }
    static int pingpong(int step, int n)
    {
        const int period = std::max(1, 2 * n - 2), k = ((step % period) + period) % period;
        return k < n ? k : period - k;
    }

    static double fall(double t, double stands, double tau) { return t < 0.0 ? 0.0 : t < stands ? 1.0 : std::exp(-(t - stands) / tau); }

    /** TRACK_APP_STROBES_R738: a lamp comes up over an eighth of a beat and falls away */
    static double wave(double t) { return t <= -0.12 ? 0.0 : t < 0.0 ? 1.0 + t / 0.12 : std::exp(-t / 0.20); }

    /** The light (0 .. 1) of a lamp. `place`: in the row, of `n`. `comes`: beats after its kick a run is at it. `order`: its number from the DJ.
     *  `run`: the kicks so far, `t`: beats since the last one, `gap`: beats from the one before it to that one */
    static double lamp(int figure, int place, int n, double comes, int order, int run, double t, double gap)
    {
        switch (figure)
        {
            case Walk:  return pingpong(run, n) == place ? fall(t, 0.22, 0.17) : 0.0;    // (R736: seen a little longer, and gone before the next kick)
            case Pairs: return order / 2 == run % std::max(1, (n + 1) / 2) ? fall(t, 0.18, 0.16) : 0.0;
            case Pump:  return std::max(0.01, fall(t, 0.06, 0.17));
            case Half:
            {
                const double now = pingpong(2 * run, n) == place ? fall(t, 0.08, 0.10) : 0.0;
                return std::max(now, pingpong(2 * run + 1, n) == place && t < 1.4 ? 0.65 * fall(t - 0.5, 0.06, 0.09) : 0.0);
            }
            case Run:
            {
                return std::max(fall(t - comes, 0.07, 0.09), gap < 4.0 ? fall(t + gap - comes, 0.07, 0.09) : 0.0);
            }
            case Wave:  return std::max(wave(t - comes), gap < 4.0 ? wave(t + gap - comes) : 0.0);
            default:    return 1.0;
        }
    }

    /** TRACK_APP_STROBES_R739 (Tobias 12-30: "... gaar en lampe pr. kick gennem rummet, og saa starter forfra"): the walk one way. The number from the DJ of the
     *  lamp that has this kick, -1 before the look's first: all of them, and only then the first one again */
    static int oneWay(int run, int first, int n) { return n < 1 || first < 0 || run < first ? -1 : (run - first) % n; }

    /** ... the run in a build's last beats: four lamps a beat, away from the DJ. `at`: beats since it began; it grows on the way */
    static double rush(double at, int order, int n)
    {
        const int step = int(std::floor(at * 4.0));
        if (at < 0.0 || n < 1 || step % n != order)
            return 0.0;
        return std::min(1.0, 0.55 + 0.30 * at) * fall(at - step * 0.25, 0.13, 0.05);
    }

    /** ... and the lamp that goes through a build before that: weak at first, half of a kick's light at the end. `part`: how far the build is */
    static double climbs(double part) { const double p = std::min(1.0, std::max(0.0, part)); return 0.50 * p * p; }

    /** ... how often a build ends with it, beside the room's own run (R498), which more than half of them have at 70 to 80 % and a third at 90 */
    static double rushes(double energy) { return energy < 0.695 ? 0.0 : std::min(1.0, 0.20 + 0.80 * std::max(0.0, (energy - 0.76) / 0.12)); }

    /** ... the double blink on one lamp, more of it: the share of a drop's first four bars that have one of their own */
    static double blinks(double energy)
    {
        return energy < 0.645 ? 0.0 : energy < 0.75 ? 0.12 + 0.9 * (energy - 0.645) : std::min(0.56, 0.21 + 1.8 * (energy - 0.75));
    }

    /** ... all six once more, on the third bar's 1 */
    static double again(double energy, double size) { return energy < 0.595 ? 0.0 : energy >= 0.745 && size >= 0.60 ? 0.80 : 0.45; }

    /** ... the soft wave's weight among a groove's figures: up to 97 % */
    static double waves(double energy)
    {
        const double low = 86.4 - 64.8 * std::min(1.0, std::max(0.0, (energy - 0.60) / 0.30));
        return energy >= 0.975 ? 0.0 : energy <= 0.75 ? low : energy <= 0.90 ? 54.0 - 93.0 * (energy - 0.75) : 40.0 - 340.0 * (energy - 0.90);
    }

    /** What a head keeps of its pump beside the lamp that is lit, `metres` along the room from it */
    static double beside(double metres) { return TRACK_DUET_NEAR + (1.0 - TRACK_DUET_NEAR) * std::exp(-(metres * metres) / (3.5 * 3.5)); }
};

#endif // TRACKDUET_H
