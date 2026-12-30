/*
  Q Light Controller Plus - TRACK
  trackballrun.h

  The disco ball as a place the moving heads use (TRACK_APP_BALL_R733).

  Tobias 12-29: "Ligesom vi laver med soejlen hvor movingheads bruger den som et spot i builds og drops osv. Saa kan vi ogsaa godt bruge diskokuglen
  som et spot de kan pege paa en gang i mellem, eller blot give den nogle blink hist og her. Evt. kunne den maaske vaere fed at lave et build paa med de
  3 lamper der lyser kraftigt paa dem i rummets farve og saa chaser "rundt" om diskokuglen hurtigere og hurtigere?"

    orbit    a build: his three lamps on the ball (132, 23, 59), and the light goes ROUND it: one lamp strong at a time, the other two at a low glow.
             Seen from the ball 59 stands at 12 degrees, 23 at 114 and 132 at 189: in that order, or the other way round, for a whole build - never to and
             fro. So the glints wander round the walls. Two beats a step at first, then one, a half, a quarter, an eighth: each change on a bar's 1, how
             far it gets is ENERGY's. The last beat is a glimmer of 1 %. On the drop all three hit the ball for a beat, go down in the dark and open
             out over the floor. The other four come slowly in over the floor to the ball's end of the room, low, always lit
    spot     the last bar before some big drops: the three on the ball, the four on the pillar or the floor before the DJ (trackdrama.h)
    glint    one to three of the three slip up to the ball in the dark, flash it on an accent of the song, and are back

  Here is only where and how much; when is the engine's (trackballengine.h). Beats are the music's own, `left` = how many of them to the drop (under 0: after
  it). Plain C++, no Qt, no state.
*/

#ifndef TRACKBALLRUN_H
#define TRACKBALLRUN_H

#include <cmath>

#define TRACK_ORBIT_LOW     0.10     // the glow of the two that wait
#define TRACK_ORBIT_BREATH  0.012    // the last beat before the drop: 1 %, never out
#define TRACK_ORBIT_FROM    0.65     // ENERGY: from here (Tobias 12-29: "Taenker mere fra 65% energi"; a step of 1/2 at the end) ...
#define TRACK_ORBIT_QUARTER 0.75     // ... 1/4 from here ...
#define TRACK_ORBIT_EIGHTH  0.85     // ... and 1/8 from here
#define TRACK_ORBIT_LEAST   55.0     // ms: no step is shorter (three ticks of the output: a lamp comes every third step, under six times a second)
#define TRACK_ORBIT_HIT     1.0      // beats all three stand on the ball after the drop
#define TRACK_ORBIT_OUT     3.0      // ... and by here they are out over the floor

#define TRACK_GLINT_FADE    200.0    // ms: a lamp goes out before it leaves for the ball
#define TRACK_GLINT_WAIT    160.0    // ... and stands there so long before the hit
#define TRACK_GLINT_PAN     118.0    // the motors as they are reckoned with here (DMX units a second: a little under what they can)

struct TrackOrbit
{
    double glow = TRACK_ORBIT_LOW;       // of the two that wait (LIVE TUNING: ball.glow)
    int bars = 8;                    // of the build (what there is of it when it begins)
    int fast = 2;                    // the quickest step: 2 = 1/2, 3 = 1/4, 4 = 1/8
    int tight = 0;                   // bars before the drop where the song's own roll begins (0: not known)
    int way = 1, first = 0;          // which way round, and who begins
};

/** The three, by their places in the row 132 96 41 23 59 179 1: their place round the ball, or -1 */
inline int trackOrbitPlace(int i) { return i == 4 ? 0 : i == 3 ? 1 : i == 0 ? 2 : -1; }

/** Beats a step in this bar (1 = the last one before the drop) */
inline double trackOrbitStep(const TrackOrbit &o, int bar)
{
    static const double step[5] = { 2.0, 1.0, 0.5, 0.25, 0.125 };
    static const int slow[3][8] = { { 0, 0, 1, 1, 1, 2, 2, 2 }, { 0, 0, 1, 1, 2, 2, 3, 3 }, { 0, 1, 2, 2, 3, 3, 4, 4 } };      // 8 bars: steps back from the quickest
    const int fast = o.bars < 4 && o.fast > 3 ? 3 : o.fast < 2 ? 2 : o.fast > 4 ? 4 : o.fast;
    const int k = bar < 1 ? 0 : bar > 8 ? 7 : bar - 1;
    int at = fast - (o.bars >= 7 ? slow[fast - 2][k] : k);
    if (o.tight > 0 && o.tight <= 4 && fast > 2)                 // the song's roll: 1/4 from its bar on, and not before it
        at = bar <= o.tight ? (at < 3 ? 3 : at) : (at > 2 ? 2 : at);
    return step[at < 0 ? 0 : at];
}

/** Steps still to go to the drop */
inline double trackOrbitSteps(const TrackOrbit &o, double left)
{
    const int bar = left <= 0.0 ? 1 : int(std::ceil(left / 4.0 - 1e-9));
    double n = 0.0;
    for (int k = 1; k < bar; k++)
        n += 4.0 / trackOrbitStep(o, k);
    return n + (left - 4.0 * (bar - 1)) / trackOrbitStep(o, bar);
}

inline double trackOrbitSoft(double u) { u = u < 0.0 ? 0.0 : u > 1.0 ? 1.0 : u; return u * u * (3.0 - 2.0 * u); }

/** How much of its light the lamp in place `p` (0 .. 2) round the ball has */
inline double trackOrbitLight(const TrackOrbit &o, int p, double left)
{
    if (left <= 0.0)
    {
        const double b = -left;          // the drop: the ball, then dark on the way down, and up on the floor
        return b < TRACK_ORBIT_HIT ? 1.0 : b < TRACK_ORBIT_HIT + 0.15 ? 1.0 - (b - TRACK_ORBIT_HIT) / 0.15
             : b < TRACK_ORBIT_OUT - 0.5 ? 0.0 : trackOrbitSoft((b - TRACK_ORBIT_OUT + 0.5) / 0.5);
    }
    if (left <= 1.0)
        return TRACK_ORBIT_BREATH;
    const double steps = trackOrbitSteps(o, left), n = std::floor(-steps + 1e-6), u = -steps - n;
    const double step = trackOrbitStep(o, int(std::ceil(left / 4.0 - 1e-9)));
    const double comes = step >= 2.0 ? 0.25 : step >= 1.0 ? 0.12 : 0.0, goes = step >= 1.0 ? 0.6 : step >= 0.5 ? 0.2 : 0.0;       // beats
    const int now = ((int(n) * o.way + o.first) % 3 + 3) % 3, was = ((now - o.way) % 3 + 3) % 3;
    const double at = (u < 0.0 ? 0.0 : u) * step;
    const double lit = p == now ? (comes > 0.0 ? trackOrbitSoft(at / comes) : 1.0) : p == was && goes > 0.0 ? 1.0 - trackOrbitSoft(at / goes) : 0.0;
    return o.glow + (1.0 - o.glow) * lit;
}

/** Where head `i` looks on the floor, metres, and its light: the four through the build, all seven after the drop. (Each place is one its lamp sees,
 *  past the pillars and the wine shelf) */
inline void trackOrbitFloor(const TrackOrbit &o, int i, double left, double *x, double *y, double *light)
{
    static const double from[7][2] = { { 0, 0 }, { 3.0, 8.8 }, { 8.8, 10.0 }, { 0, 0 }, { 0, 0 }, { 6.0, 10.0 }, { 9.8, 7.4 } };
    static const double to[7][2] = { { 0, 0 }, { 3.0, 5.4 }, { 6.5, 4.6 }, { 0, 0 }, { 0, 0 }, { 7.5, 4.8 }, { 5.6, 4.7 } };
    static const double open[7][2] = { { 8.9, 5.9 }, { 3.0, 6.6 }, { 9.6, 8.6 }, { 7.2, 9.0 }, { 4.8, 9.0 }, { 6.2, 6.0 }, { 8.0, 4.6 } };
    const double beats = 4.0 * o.bars, u = left <= 0.0 ? 1.0 : trackOrbitSoft(1.0 - (left - 1.0) / (beats > 5.0 ? beats - 1.0 : 4.0));
    *x = from[i][0] + (to[i][0] - from[i][0]) * u;
    *y = from[i][1] + (to[i][1] - from[i][1]) * u;
    // (they end where the room still has people before the DJ: a beam that meets a face there lands a good metre nearer to him)
    *light = left > 1.0 ? 0.28 + 0.14 * u : left > 0.0 ? TRACK_ORBIT_BREATH : 1.0;
    if (left <= 0.0)
    {
        const double v = trackOrbitPlace(i) >= 0 ? 1.0 : trackOrbitSoft(-left / 2.2);
        *x += (open[i][0] - *x) * v;
        *y += (open[i][1] - *y) * v;
    }
}

/** A glint: how much of the light, `ms` after it begins to fall (under 0: it stands), over `fall` ms */
inline double trackGlintLight(double ms, double fall)
{
    const double u = ms < 0.0 ? 0.0 : ms / (fall > 100.0 ? fall : 100.0);
    return u >= 1.0 ? 0.0 : (1.0 - u) * (1.0 - u);
}

#endif // TRACKBALLRUN_H
