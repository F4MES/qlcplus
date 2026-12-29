// trackkickwave.h: TRACK_APP_KICKWAVE_R731 (Tobias 12-28: "blid ... paa hovederne i de lave energier ... ud fra dj'en og ud i rummet henover de 7
// heads ... en effekt en gang i mellem", "mere en boelge", "samme pumpen som den normale pumpe i de lave energier", "Maaske endda med flere typer
// lamper i de hoejere energier", "En boelge paa kicket selvfoelgelig").
// The pump itself is not here: every lamp shows what its group's pump was a moment ago, the longer ago the farther it hangs from the DJ's wall. So
// the depth, the fall, a soft kick, a beat without one are the pump's own, only later. One wave through the room: it goes as fast past the strobe
// lamps and the laser bars as past the heads. No Qt here: it can be tried on its own.
#ifndef TRACKKICKWAVE_H
#define TRACKKICKWAVE_H

#include <cmath>

struct TrackKickWave
{
    // his measures (trackaim.h): head 132 hangs 0.45 m from the DJ's wall and lights on the kick, head 1 hangs 9.22 m from it
    static double first() { return 0.45; }
    static double last() { return 9.22; }
    // beats from the first head to the last: seen as something that goes, and through the room before the next kick
    static double cross() { return 0.62; }
    // a lamp comes up in this part of a beat before its time: with seven steps of a frame each it was a chase, not a wave
    static double soft() { return 0.12; }

    /** beats after the kick a lamp so many metres from the DJ's wall has it */
    static double lag(double metres)
    {
        const double d = cross() * (metres - first()) / (last() - first());
        return d < 0.0 ? 0.0 : (d > 0.75 ? 0.75 : d);
    }

    /** What a group's pump was, frame by frame: a little over a second of it */
    struct Line
    {
        enum { Size = 72 };
        long long ms[Size];
        double level[Size];
        int count = 0, head = 0;

        void note(long long now, double value)
        {
            if (count > 0 && now < ms[head])
                count = 0;               // (another clock)
            if (count > 0 && ms[head] == now)
            {
                level[head] = value;
                return;
            }
            head = count > 0 ? (head + 1) % Size : 0;
            ms[head] = now;
            level[head] = value;
            if (count < Size)
                count++;
        }

        /** as it is `late` ms after it was so, and coming up over the `rise` ms before that; it never comes up before the kick itself */
        double at(double now, double late, double rise) const
        {
            if (count < 1)
                return 1.0;
            const double then = now - late, ahead = rise < late ? rise : late;
            double was = level[(head + Size - count + 1) % Size], up = 0.0;
            for (int k = count - 1; k >= 0; k--)             // from the oldest
            {
                const int i = (head + Size - k) % Size;
                if (double(ms[i]) <= then)
                    was = level[i];
                else if (double(ms[i]) <= then + ahead && ahead > 0.0)
                {
                    const double x = 1.0 - (double(ms[i]) - then) / ahead;
                    const double v = was + (level[i] - was) * x;
                    up = v > up ? v : up;
                }
                else
                    break;
            }
            return up > was ? up : was;
        }
    };
};

#endif
