// trackbars.h: TRACK_APP_BARS_R728 (Tobias 12-27: the laser bars' programmes "ser ofte for random ud"; then, letter by letter, which of them
// he wants more of and which must go, and "laser-tag og hvor alt er taendt med forskellige farver (det er klart de fedeste)").
// The engine's own pictures on a row of laser bars. Every one of them is a loop of 2, 4 or 8 steps, so with a step a beat, two beats
// or a bar it comes round on the 1, and from one step to the next the light goes to the bar beside it (or on round the room).
// First those that walk, then those with the whole row lit, where only the colours walk, then three on the eyes of every bar. No Qt here but the types: the figures can be
// tried on their own.
#ifndef TRACKBARS_H
#define TRACKBARS_H

#include <cmath>    // (Packet, Step and KickFill are drawn by trackbarkick.h, and KickRun since R731)

struct TrackBars
{
    enum Figure { None = 0, Whole, OddEven, OutIn, Fill, Face, Clump, Round, KickRun,
                  Roof, ByBar, Slide, Mirror, Wander, Fan, Gap, Roll,
                  Quarters, Swap, Diagonal,
                  Packet, Step, KickFill, Count };       // TRACK_APP_BARS_R731 (last: saved looks keep the numbers they have; trackbarkick.h)
    enum Eye { Dark = 0, One, Other, Between };          // the look's colour, its partner, the hue between the two

    static const char *name(int figure)
    {
        static const char *const names[Count] = { "", "whole", "odd-even", "out-in", "fill", "wall-shelf", "clump", "round", "kick-run",
                                                  "roof", "roof-bars", "roof-slide", "roof-mirror", "roof-wander", "roof-fan", "roof-gap", "roof-roll",
                                                  "quarters", "halves-swap", "diagonal",
                                                  "kick-packet", "kick-step", "kick-fill" };
        return figure > 0 && figure < Count ? names[figure] : "";
    }

    // a row of four or six; another row keeps the patterns it had (their loops would not be bars)
    static bool fits(int bars) { return bars == 4 || bars == 6; }

    static bool allLit(int figure) { return figure >= Roof && figure <= Roll; }
    static bool onEyes(int figure) { return figure > Roof && figure < Packet; }      // the picture is the eyes' own codes, the row is whole
    static bool runs(int figure) { return figure == KickRun || figure >= Packet; }   // a kick-chase: every kick sends its light down the row (R731)
    static bool walks(int figure) { return figure > Whole && figure < KickRun; }     // bars that are lit in turn
    static bool twoColours(int figure) { return figure > Roof && figure < Gap; }     // nothing to see in one colour

    static int wrap(int step, int round) { return round < 1 ? 0 : ((step % round) + round) % round; }

    // 0 1 2 .. places-1 .. 2 1: the turn at the ends is not played twice
    static int toAndFro(int step, int places)
    {
        if (places < 2)
            return 0;
        const int k = wrap(step, 2 * places - 2);
        return k < places ? k : 2 * places - 2 - k;
    }

    static int steps(int figure, int bars)
    {
        switch (figure)
        {
            case OutIn: case Fill: return bars - 2;                 // six bars: four steps, one bar of music
            case Clump: case Mirror: case Wander: return bars == 6 ? 4 : 2;
            case Quarters: return 4;
            case OddEven: case Face: case ByBar: case Swap: return 2;
            case Round: case Slide: case Fan: case Gap: case Diagonal: return 8;
            case KickRun: return 16;
            default: return 1;
        }
    }

    // one bar alone, a beat each, down the wall and back along the shelf, whose two stand for two: once round the room in eight.
    // No shelf: down the row, its two ends stand for two
    static int roundAt(int step, int bars, unsigned shelf)
    {
        int wall[8], back[8], w = 0, b = 0;
        for (int i = 0; i < bars && i < 8; i++)
        {
            if ((shelf >> i) & 1u)
                back[b++] = i;
            else
                wall[w++] = i;
        }
        const int k = wrap(step, 8);
        if (bars == 6 && w == 4 && b == 2)
            return k < 4 ? wall[k] : (k < 6 ? back[1] : back[0]);
        if (bars == 6)
            return k < 1 ? 0 : (k > 6 ? 5 : k - 1);
        return k / 2 < bars ? k / 2 : bars - 1;
    }

    // bar: 0 at the DJ. shelf: a bit for every bar that hangs across from the others (none: wall-shelf is one half and the other)
    static bool lit(int figure, int bars, int step, int bar, unsigned shelf)
    {
        const int pairs = bars / 2;
        const bool odd = (step % 2) != 0;
        switch (figure)
        {
            case OddEven: return (bar % 2 != 0) == odd;
            case OutIn: return (bar < pairs ? pairs - 1 - bar : bar - pairs) == toAndFro(step, pairs);
            case Fill: return bar / 2 <= toAndFro(step, pairs);          // (R731: only a look he saved has it still)
            case Face: return shelf != 0 ? (((shelf >> bar) & 1u) != 0) == odd : (bar >= pairs) == odd;
            case Clump:
            {
                // three beside each other, one on every beat, the one way: it comes in whole and goes out whole, never one alone at the end
                const int at = wrap(step, steps(Clump, bars));
                return bars == 6 ? bar >= at && bar < at + 3 : bar / 2 == at;
            }
            case Round: return bar == roundAt(step, bars, shelf);
            default: return true;                                    // the whole row, and a kick's run (its light is the clock's)
        }
    }

    // TRACK_APP_BARS_R739: how many steps in a row the same bars are lit, at the most (a turn at an end, the two on the shelf)
    static int holds(int figure, int bars, unsigned shelf)
    {
        int most = 1, now = 1;
        for (int s = 1; s <= 2 * steps(figure, bars); s++)
        {
            bool same = true;
            for (int b = 0; b < bars; b++)
                same = same && lit(figure, bars, s, b, shelf) == lit(figure, bars, s - 1, b, shelf);
            now = same ? now + 1 : 1;
            most = now > most ? now : most;
        }
        return most;
    }

    // the slow one ("de chases hvor de 'ruller' langsomt er fine nok"): a soft swell that rolls along the row and round again. part: how far
    // it is in its round, 0 .. 1. Always at least three bars in the light, and none of them quite dark
    static double roll(int bars, double part, int bar, bool back)
    {
        const double at = part - double(back ? bars - 1 - bar : bar) / double(bars < 1 ? 1 : bars);
        const double swell = 0.5 + 0.5 * std::cos(6.283185307179586 * at);
        return 0.06 + 0.94 * swell * (0.4 + 0.6 * swell);
    }

    // the picture on the eyes: which colour has this one (0 .. 7, counted the same way in the room on every bar)
    static int eye(int figure, int bars, int step, int bar, int at)
    {
        const int pairs = bars / 2, dist = bar < pairs ? pairs - 1 - bar : bar - pairs;
        switch (figure)
        {
            case ByBar: return (bar + step) % 2 != 0 ? Other : One;
            case Slide:
            {
                static const int bands[8] = { One, One, Between, Other, Other, Other, Between, One };
                return bands[wrap(at - step, 8)];
            }
            case Mirror: return dist == wrap(step, steps(Mirror, bars)) ? Other : One;        // from the middle out to both ends
            case Wander:
            {
                const int from = wrap(step, steps(Wander, bars));
                return (bars == 6 ? bar >= from && bar < from + 3 : bar / 2 == from) ? Other : One;
            }
            case Roll: return bar % 2 != 0 ? Other : One;            // (the light that rolls is roll()'s)
            case Fan: return wrap(at + 2 * bar - step, 8) < 4 ? One : Other;
            case Gap: return wrap(at - step, 8) < 2 ? Dark : ((bar / 2) % 2 != 0 ? Other : One);
            case Quarters: return wrap(at - 2 * step, 8) < 2 ? One : Dark;   // two eyes along every bar
            case Swap: return (at < 4) == (step % 2 == 0) ? One : Dark;      // one half of every bar, then the other
            case Diagonal: return wrap(at + bar - step, 8) < 3 ? One : Dark; // askew through the whole row
            default: return One;
        }
    }
};

#endif
