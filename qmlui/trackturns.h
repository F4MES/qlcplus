/*
  Q Light Controller Plus - TRACK
  trackturns.h

  The moving heads and the laser bars together (TRACK_APP_TURNS_R733; Tobias 12-28 and 12-29, three of the ideas he said yes to).

    kicks   the bars' kick-chase runs on in the heads: "the moving heads running along with the kick through the laser bars". Each head swells in the moment
            the kick goes by it on the bars, from the DJ and out, never the other way; all seven stay lit, the swell is on top
    duel    heads against bars, two beats each: 1 and 2 are the heads', 3 and 4 the bars'. Both pump on the kick when it is theirs; the heads that rest keep
            a low glow, the bars their one per cent. The bars stand on their roof meanwhile
    net     a programme of the heads (trackshows.h, Net): the bars' beams lie across the room, the heads' along it, over everybody

  Only the times and the levels are here; when, is trackturnsengine.h's. Plain C++, no Qt, no state.
*/

#ifndef TRACKTURNS_H
#define TRACKTURNS_H

#define TRACK_TURNS_FROM   0.60      // ENERGY: from here
#define TRACK_TURNS_LOW    0.20      // kicks: the light a head has before the kick is there and after it
#define TRACK_TURNS_GLOW   0.13      // duel: the heads while the bars have it
#define TRACK_TURNS_ALONE  0.08      // ... and between two kicks of their own: nobody else has light then
#define TRACK_TURNS_LEAST  0.015     // ... and the bars while the heads have it
#define TRACK_TURNS_OTHERS 0.40      // ... and what else is lit, all the time
#define TRACK_TURNS_SHORT  16        // beats a duel lasts at least ...
#define TRACK_TURNS_LONG   48        // ... and at most

struct TrackTurns
{
    enum Mode { None = 0, Kicks, Duel };

    /** Which place in the bars' row a lamp hangs beside, `y` metres from the DJ's wall: 0 the first bar .. bars - 1 the last (the six: trackengine.cpp, r563) */
    static double beside(double y, const double *bars, int count)
    {
        if (count < 1 || y <= bars[0])
            return 0.0;
        for (int k = 1; k < count; k++)
            if (y < bars[k])
                return bars[k] > bars[k - 1] ? k - 1 + (y - bars[k - 1]) / (bars[k] - bars[k - 1]) : k;
        return count - 1;
    }

    /** Is it the heads' turn? `at`: beats since a bar line */
    static bool heads(double at)
    {
        const int beat = int(at < 0.0 ? 0.0 : at) % 4;
        return beat < 2;
    }

    /** What a lamp that pumps at `pump` shows in the duel */
    static double duel(bool head, bool bar, double at, double pump)
    {
        if (head)
            return heads(at) ? (pump > TRACK_TURNS_ALONE ? pump : TRACK_TURNS_ALONE) : TRACK_TURNS_GLOW;
        if (bar)
            return heads(at) ? TRACK_TURNS_LEAST : pump;
        return TRACK_TURNS_OTHERS * pump;
    }
};

#endif // TRACKTURNS_H
