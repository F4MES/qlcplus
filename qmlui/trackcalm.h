/*
  Q Light Controller Plus
  trackcalm.h

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
*/

#ifndef TRACKCALM_H
#define TRACKCALM_H

#include <cmath>
#include <vector>

/* =====================================================================
 * TRACK_APP_CALMDROP_R732 (Tobias 12-28, on drops that calm down and rise again: "det skal skifte musikalsk, ikke bare
 * halvvejs"). Where a drop gets thinner, and where it lifts again: read from the song's own curves, one value a beat.
 *
 * 74 whole songs, 223 drops: in 47 of 100 drops the song takes a clear step on some bar line (R657's measure, 0.25), in 65
 * a small one (0.12); at 0.20 the step is down in 82 places, in 67 drops, 32 beats or more into the drop most often, and
 * in 48 of them the song comes back before the drop ends - 16 beats later in the middle. The other 156 drops never thin:
 * nothing happens in them.
 *
 *  - It THINS on the bar line where the 8 beats from it have less in them than the 8 before: the kick (0.6 of it), the mids and
 *    the highs summed, by `least` or more, the biggest step within three bars either side (R657's peak), and it is not louder
 *    there. Or where the kick goes away, whatever the rest does. Not in the first 16 beats nor the last 8.
 *  - It LIFTS on the first bar line where most of what went is back - six tenths over the bar itself, half over the two bars
 *    from it. Never: it is thin to the drop's end. Under two bars in all it is a gap, not a part.
 * No state, no Qt: the same answer on every beat, through a DJ's loop and a jump.
 * ===================================================================== */
struct TrackCalmPart
{
    int from = -1;                       // the bar line it thins on
    int to = -1;                         // the bar line it lifts on, or the drop's end
    bool lifts = false;
};

class TrackCalm
{
public:
    TrackCalm(const unsigned char *level, const unsigned char *kick, const unsigned char *mids, const unsigned char *highs, int beats)
        : m_level(level), m_kick(kick), m_mids(mids), m_highs(highs), m_beats(beats) { }

    /** The thin parts of the drop on beats start .. end - 1 (1 = the song's first beat) */
    std::vector<TrackCalmPart> parts(int start, int end, double least) const
    {
        std::vector<TrackCalmPart> out;
        for (int beat = start + 16; beat <= end - 8; beat += 4)
        {
            if (peak(beat, least) == false)
                continue;
            const double kick = 0.6 * step(m_kick, beat), net = kick + step(m_mids, beat) + step(m_highs, beat);
            const double louder = step(m_level, beat);
            const bool thin = net <= -least && louder <= 0.05, gone = kick <= -0.33 && louder <= 0.02;
            if (thin == false && gone == false)
                continue;
            TrackCalmPart part;
            part.from = beat;
            part.to = end;
            const double was = thin ? full(beat - 8, 8) : mean(m_kick, beat - 8, 8);
            const double now = thin ? full(beat, 8) : mean(m_kick, beat, 8);
            for (int b = beat + 4; b < end && part.lifts == false; b += 4)
            {
                const bool back = thin ? full(b, 4) >= now + 0.6 * (was - now) && full(b, 8) >= now + 0.5 * (was - now)
                                       : mean(m_kick, b, 4) >= now + 0.6 * (was - now);
                if (back)
                {
                    part.to = b;
                    part.lifts = true;
                }
            }
            if (part.to - part.from < 8)
                continue;
            out.push_back(part);
            beat = part.to;              // (the loop's own bar comes on top: a lift is not a turn down too)
        }
        return out;
    }

private:
    double mean(const unsigned char *v, int from, int count) const
    {
        double sum = 0.0;
        int n = 0;
        for (int b = from; b < from + count && b <= m_beats; b++)
        {
            if (b < 1)
                continue;
            sum += v[b - 1];
            n++;
        }
        return n > 0 ? sum / (255.0 * n) : 0.0;
    }
    double full(int from, int count) const
    {
        return 0.6 * mean(m_kick, from, count) + mean(m_mids, from, count) + mean(m_highs, from, count);
    }
    double step(const unsigned char *v, int beat) const { return mean(v, beat, 8) - mean(v, beat - 8, 8); }
    double turn(int beat) const
    {
        // R657's: how big the step on this bar line is, whichever way; -1 past the ends
        if (beat < 9 || beat + 7 > m_beats)
            return -1.0;
        return std::fmax(std::fabs(step(m_highs, beat)), std::fmax(std::fabs(step(m_mids, beat)), 0.6 * std::fabs(step(m_kick, beat))));
    }
    bool peak(int beat, double least) const
    {
        const double d = turn(beat);
        if (d < least)
            return false;
        for (int k = 1; k <= 3; k++)
            if (turn(beat - 4 * k) >= d || turn(beat + 4 * k) > d)
                return false;
        return true;
    }

    const unsigned char *m_level, *m_kick, *m_mids, *m_highs;
    int m_beats;
};

#endif
