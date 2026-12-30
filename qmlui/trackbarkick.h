// trackbarkick.h: TRACK_APP_BARS_R731 (Tobias 12-29). The kick-chases of the laser bars, and how often the bars do what.
//  - "de skal altid gaa vaek fra djen": every kick sends its light from the bar at the DJ to the one at the back, never the other way.
//  - "forskellige farver ... saa laenge de passer sammen": two colours, by bar, by kick, across the row, or the packet's middle eye.
//  - "en chase skulle loebe henover det svage lys ... 1 % er det svageste": the whole row stands at 1 % and the kick runs over it.
//  - what the bars do in every kind of part at every ENERGY: they stand, their colours run, they pump, they chase, a kick runs down the row.
// Which bar has how much light, and which of its eyes which colour, at this very moment. No Qt here and no state: it can be tried on its own.
#ifndef TRACKBARKICK_H
#define TRACKBARKICK_H

#include <algorithm>
#include <cmath>
#include "trackbars.h"

#define TRACK_STAND_FROM    0.30      // ENERGY: under a real kick what stands still in the light goes over to the pump from here (TRACK_APP_LIGHT_R737) ...
#define TRACK_STAND_GONE    0.50      // ... and is all of it here, in grooves, drives and drops

struct TrackBarKick
{
    enum Colours { OneColour = 0, EveryBar, EveryKick, Across, Middle };     // his (a) (b) (c) (d) of 13:2x
    enum Does { Stands = 0, Runs, Pumps, Chases, Kick, DoesCount };
    enum Part { Break = 0, Build, Groove, Drop, PartCount };

    static double clamp(double v) { return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v); }
    static double line(double at, double from, double to) { return clamp((at - from) / (to - from)); }

    // beats the light takes from one bar to the next: quicker the higher the slider
    static double pace(int figure, double energy)
    {
        if (figure == TrackBars::Packet)
            return energy < 0.80 ? 0.25 : (energy < 0.95 ? 0.20 : 0.15);
        if (figure == TrackBars::KickFill)
            return 0.08;
        return energy < 0.80 ? 0.14 : (energy < 0.95 ? 0.11 : 0.08);
    }

    // the light of one run on the bar at this place, d beats after it came there; since: beats after its kick. base: over the soft row it falls
    // quicker, or there is always a tail on a bar and the colour that stands is not seen
    static double falls(int figure, double d, double since, double pace, int subs, bool base, int unit)
    {
        if (d < 0.0)
            return 0.0;
        const double fall = base ? 0.07 : 0.20;
        switch (figure)
        {
            case TrackBars::Packet:   return d < pace ? 1.0 : std::exp(-(d - pace) / 0.06);
            case TrackBars::KickFill: return since < 0.55 ? 1.0 : std::exp(-(since - 0.55) / 0.10);
            case TrackBars::Step:     return std::exp(-(d < 0.30 * unit / subs ? 0.0 : d - 0.30 * unit / subs) / (fall * unit / subs));
            default:                  return std::exp(-(d < 0.05 ? 0.0 : d - 0.05) / fall);
        }
    }

    struct Bar
    {
        double level = 0.0;      // 0 .. 1
        int run = 0;             // the kick whose light it has
        bool on = false;         // ... and it has some: else it waits, or stands because the kick is gone
    };

    // run: the kicks so far (Step: the bars so far, subs of them a kick). t: beats after the last kick, gap: from the one before it to that one; unit: beats a step
    static Bar bar(int figure, int bars, int place, int run, double t, double gap, int subs, double pace, double standsAfter, bool base, int unit)
    {
        Bar b;
        b.run = run;
        double now = 0.0, was = 0.0;
        if (figure == TrackBars::Step)
        {
            for (int j = 0; j < subs; j++)
            {
                if (TrackBars::wrap(run + j, bars) == place)
                    now = std::max(now, falls(figure, t - double(j) / subs, t, pace, subs, base, unit));
                if (gap < 4.0 && TrackBars::wrap(run - subs + j, bars) == place)
                    was = std::max(was, falls(figure, t + gap - double(j) / subs, t + gap, pace, subs, base, unit));
            }
        }
        else
        {
            now = falls(figure, t - pace * place, t, pace, 1, base, 1);
            was = gap < 4.0 ? falls(figure, t + gap - pace * place, t + gap, pace, 1, base, 1) : 0.0;
            if (t - pace * place < -0.02 && was > 0.0)
                b.run = run - 1;         // (a hair before the light the bar has the new one's colour)
        }
        const double most = std::max(now, was);
        b.on = most > 0.02 || (figure != TrackBars::Step && t - pace * place > -0.02 && t - pace * place < 0.05);
        b.level = std::max(most, clamp(t - standsAfter));        // the kick is gone: the row stands up again
        return b;
    }

    // the colour on one eye of it
    static int eye(int figure, int bars, int place, int at, const Bar &b, int colours, bool base, bool turned, bool same)
    {
        const bool three = figure == TrackBars::Packet;
        if (base)
        {
            const int stands = turned ? TrackBars::Other : TrackBars::One;
            if (b.on == false)
                return stands;
            return three && (at < 2 || at > 4) ? TrackBars::Dark : (same ? stands : (turned ? TrackBars::One : TrackBars::Other));
        }
        if (three && (at < 2 || at > 4))
            return TrackBars::Dark;
        const bool odd = (b.run & 1) != 0;
        switch (colours)
        {
            case EveryBar:  return place % 2 != 0 ? TrackBars::Other : TrackBars::One;
            case EveryKick: return odd ? TrackBars::Other : TrackBars::One;
            case Across:    return 3 * place < bars ? TrackBars::One : (3 * place < 2 * bars ? TrackBars::Between : TrackBars::Other);
            case Middle:    return (at == 3) != odd ? TrackBars::Other : TrackBars::One;
            default:        return TrackBars::One;
        }
    }

    // of a hundred of the bars' lit beats: his table of 12-29 (still / colours run / pump / chase, and how much of the chases the kick-chases are),
    // even along the slider. Under 45 % the roof alone; the chases come in from there to 55 %
    static double share(int part, double energy, int does)
    {
        static const double low[DoesCount] = { 35, 35, 30, 0, 0 };
        static const double mid[PartCount][DoesCount] = { { 35, 45, 10, 10, 0 }, { 5, 15, 45, 32, 3 }, { 10, 25, 35, 25, 5 }, { 5, 20, 40, 25, 10 } };
        static const double high[PartCount][DoesCount] = { { 35, 45, 10, 10, 0 }, { 5, 15, 45, 22, 13 }, { 5, 15, 35, 25, 20 }, { 0, 10, 35, 15, 40 } };
        static const double top[PartCount][DoesCount] = { { 35, 45, 10, 10, 0 }, { 5, 15, 45, 20, 15 }, { 5, 15, 35, 25, 20 }, { 0, 5, 25, 15, 55 } };
        if (energy < 0.45)
            return low[does];
        if (energy < 0.55)
            return low[does] + (mid[part][does] - low[does]) * line(energy, 0.45, 0.55);
        if (energy < 0.90)
            return mid[part][does] + (high[part][does] - mid[part][does]) * line(energy, 0.68, 0.78);
        return high[part][does] + (top[part][does] - high[part][does]) * line(energy, 0.91, 0.96);
    }

    // ... of which others have this many already: the drop forms (their own chases, the kick-chase drop), a break's ceiling, a build's sinking roof
    static double others(int part, double energy, int does)
    {
        if (energy < 0.55)
            return 0.0;
        const double high = line(energy, 0.68, 0.78), top = line(energy, 0.91, 0.96);
        if (part == Drop && does == Chases)
            return 5.0 + 3.0 * high + 7.0 * top;
        if (part == Drop && does == Kick)
            return 6.0 + 9.0 * high + 7.0 * top;
        if (part == Drop && does == Pumps)
            return 8.0;
        if (part == Break && does == Stands)
            return 20.0;
        return part == Build ? (does == Pumps ? 7.0 : (does == Runs ? 8.0 : 0.0)) : 0.0;
    }

    // steps a beat of what walks (0: one on two beats). There and back again (every other bar, one half and the other) goes half as quick: it blinks else
    static int steps(int figure, double energy)
    {
        const bool turns = figure == TrackBars::OddEven || figure == TrackBars::Swap || figure == TrackBars::Face;
        const int s = energy < 0.60 ? 0 : (energy < 0.80 ? 1 : (energy < 0.95 ? 2 : 4));
        return turns ? (s > 1 ? s / 2 : s) : s;
    }
};

#endif
