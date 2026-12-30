/*
  Q Light Controller Plus - TRACK
  trackensemble.h

  The lamp types make room for each other (TRACK_APP_ENSEMBLE_R735; Tobias 12-29: "at lyset spiller sammen (de forskellige lampegrupper "forstaar" og foelger
  hinanden meget bedre) ... naar noget fylder, gaar en lampegruppe vaek, og naar rummet er "tyndt" er der mere taendt", "naar en lampegruppe laver kick-chase
  bliver der givet plads").

  Measured on R733 (ten songs, 30 to 100 %): others played across a kick-chase in nine of ten of its beats; in full music the heads had nobody beside them in
  half of the beats at 30-50 %, in one of five at 75-85 %; the Minis answered to nobody.

  Careful, on his word (12-30, "Jeg er bange for det bliver FOR tyndt"): only a kick-chase takes light from the others, and the early evening is calm. All the
  rest of it only gives light, where the music is full and the room is not. No lamp type goes down because another one fills much.

  Only the numbers are here: how full the song is, how much room a row takes, and what that leaves for the others. Plain C++, no Qt, no state.
*/

#ifndef TRACKENSEMBLE_H
#define TRACKENSEMBLE_H

#include <algorithm>

struct TrackEnsemble
{
    /** How much of the room a lamp type fills, all of it lit (Tobias 12-30: "Laserbars fylder mest. Dernaest strobe-lamper og dernaest moving heads", "minier
     *  taeller ikke med rigtigt, eller kun meget lidt"). The animation laser counts as the bars. The one place these stand */
    enum Type { Bars = 0, Strobes, Heads, Minis };
    static double weight(int type)
    {
        static const double of[] = { 0.45, 0.30, 0.20, 0.05 };
        return of[type < 0 || type > Minis ? int(Minis) : type];
    }

    /** From `top` (95 % ENERGY) it lets go, at 100 % it does nothing at all: there everybody plays */
    static double holds(double energy, double top) { return 1.0 - line(energy, std::min(top, 0.98), 0.995); }

    // what the row beside the heads takes of the room
    enum Room { Nothing = 0, Walk, Pumps, Whole, Chase };

    static const char *name(int room)
    {
        static const char *names[] = { "none", "walk", "pump", "whole", "kick-chase" };
        return names[room < 0 || room > Chase ? 0 : room];
    }

    static double line(double at, double from, double to) { return std::min(1.0, std::max(0.0, (at - from) / (to - from))); }

    /** One beat of the song, 0 .. about 1: each curve over its own 90 % point */
    static double beat(bool kick, double kicks, double level, double mids, double highs)
    {
        const auto cut = [](double v) { return std::min(1.1, std::max(0.0, v)); };
        return (kick ? 0.35 * cut(kicks) : 0.0) + 0.25 * cut(level) + 0.20 * cut(mids) + 0.20 * cut(highs);
    }

    static bool full(double music, bool was) { return music >= (was ? 0.62 : 0.72); }

    /** The party is on its way: the heads, and a little of the bars. No strobe lamps, the Minis rest (Tobias 12-30) */
    static bool early(double energy, double low) { return energy < low - 1e-9; }

    /** TRACK_APP_STROBES_R738 (Tobias 12-30: "En lampe pr. kick: fra 35 %"): ... but one strobe lamp a kick from `from`, weak there */
    static double walks(double energy, double from) { return energy < from - 1e-9 ? 0.0 : 0.85 + 0.15 * line(energy, from, from + 0.10); }

    /** ... and what the bars have of their level on the way up */
    static double bars(double energy, double low) { return low <= 0.11 ? 1.0 : 0.55 + 0.45 * line(energy, 0.10, low); }

    /** How many of a hundred full parts have a row beside the heads: the few lamp types of the early evening stay few */
    static int partner(double energy) { return int(35.0 + 25.0 * line(energy, 0.10, 0.30) + 40.0 * line(energy, 0.30, 0.60)); }

    /** What the heads have of their level. `with`: they run with the kick-chase; `lamps`: it is the strobe lamps', and there are no bars */
    static double heads(int room, bool with, bool lamps, bool fullMusic)
    {
        switch (room)
        {
            case Chase:   return with ? (lamps ? 1.40 : 1.10) : 0.35;    // (a glow: they are never out)
            case Walk:    return fullMusic ? 1.60 : 1.0;
            case Nothing: return fullMusic ? 1.40 : 1.0;
            default:      return 1.0;
        }
    }

    /** The light a full part of the song has at this ENERGY, by the weights above (measured on R734, with MASTER at 100 %): under it the lamps that are lit come up */
    static double enough(double energy)
    {
        return energy < 0.60 ? 0.180 + 0.026 * line(energy, 0.40, 0.60) : 0.206 + 0.080 * line(energy, 0.60, 0.95);
    }

    /** A level that is on its way: at once into a kick-chase and out of it, else over a bar or so */
    static double glide(double was, double to, bool now) { return now ? to : was < to ? std::min(to, was + 0.15) : std::max(to, was - 0.15); }
};

#endif // TRACKENSEMBLE_H
