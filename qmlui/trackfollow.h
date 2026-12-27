/*
  Q Light Controller Plus
  trackfollow.h

  TRACK_APP_FOLLOW_R728 (Tobias 12-27: "når jeg trækker gennem rummet og movingheads burde følge fingeren, at alle movingheads
  måske burde pre-aime, altså følge min finger på afstand i mørke, indtil fingeren kommer tæt på, så vi ikke får movingheads der
  først skal dreje en runde for at fange min finger"): the sums behind it. TrackControl::turns() does it.

    TrackFollowFinger    where his finger is, how fast it goes, and where it is a moment from now
    trackFollowAt()      trackAimAt() (trackaim.h) for a head that waits in the dark: it takes the one of its two or three answers that
                         leaves the pan room, so that it does not run into its end in the middle of his pull
    trackFollowLight()   how much light a head at his finger may have, by how far beside it it points

  Plain C++17 / C++20, no Qt.
*/

#ifndef TRACKFOLLOW_H
#define TRACKFOLLOW_H

#include <cmath>

#include "trackaim.h"

#define FOLLOW_QUICK      12.0         // how it brakes into the place (7 before: a seventh of a second behind his finger the whole way) ...
#define FOLLOW_LEAD       0.10         // ... and so many seconds ahead of him it aims, which makes up for that
#define FOLLOW_LEAD_MOST  0.45         // a head that has a long way to go meets him where he will be then: at most this far ahead ...
#define FOLLOW_LEAD_WAY   2.5          // ... and never more than this (metres): he may turn
#define FOLLOW_PAN        280.0        // degrees a second a dark head turns: all its motors have (trackheads.h: 300 and 115); a lit one goes as calmly ...
#define FOLLOW_TILT       112.0        // ... as ever (CONTROL_PAN_SPEED)
#define FOLLOW_STANDS     100.0        // ms: no word from his finger for so long: it stands
#define FOLLOW_ON         9.0          // degrees beside his finger: a dark head may light from here ...
#define FOLLOW_FULL       12.0         // ... it is full up to here ...
#define FOLLOW_OUT        26.0         // ... and dark from here
#define FOLLOW_COMES      0.16         // seconds a head at his finger takes to come up: quick, and not a blink ...
#define FOLLOW_GOES       0.14         // ... and to go out when another one has the place
#define FOLLOW_LATE       4.0          // metres dearer than it is: a head that does not stand right yet, or whose pan is about to end. Another one lights
                                       // meanwhile, that does: under a quick finger there is light on it nearly twice as often
#define FOLLOW_END        30.0         // degrees: that near its end
#define FOLLOW_ROOM       200.0        // degrees of pan a head that waits likes to have to both sides
#define FOLLOW_AWAY       3.2          // metres: a finger nearer than this is about to light it: it does not turn over any more

/* ON TOP: the show runs on, and only the next ones make ready */
#define FOLLOW_NEXT       2            // so many
#define FOLLOW_SEES       0.6          // seconds of his way they are chosen by ...
#define FOLLOW_SEES_WAY   3.5          // ... metres of it at most
#define FOLLOW_STAYS      2.5          // metres one that is making ready is nearer than it is
#define FOLLOW_LEAST_MS   700          // ... and so long a head that has been taken out of the show stays his at least, but ...
#define FOLLOW_MOST       5            // ... never more than so many together: two of the seven are always the show's
#define FOLLOW_NEW        3.0          // metres dearer: a head that is still in the show, to one that he has already
#define FOLLOW_WAITS_MS   200          // a tap takes no more heads out of the show than those that go to it
#define FOLLOW_HIDDEN     4.0          // metres dearer: a pillar stands between

class TrackFollowFinger
{
public:
    void off() { m_on = false; m_vx = m_vy = 0.0; }
    bool on() const { return m_on; }
    double since() const { return m_since; }

    /** Every frame while there is one, ms on a clock that goes on: x, y on the map */
    void at(double x, double y, double ms)
    {
        if (m_on == false)
        {
            m_on = true;
            m_vx = m_vy = 0.0;
            m_since = m_ms = ms;
        }
        else if (x != m_x || y != m_y)
        {
            // it says where it is now and then: the way since the last word, over the time that took. (After a stand: over a frame or two)
            const double dt = std::fmin(std::fmax(ms - m_ms, 8.0), FOLLOW_STANDS) / 1000.0, part = 1.0 - std::exp(-dt / 0.05);
            m_vx += ((x - m_x) / dt - m_vx) * part;
            m_vy += ((y - m_y) / dt - m_vy) * part;
            m_ms = ms;
        }
        else if (ms - m_ms > FOLLOW_STANDS)
            m_vx = m_vy = 0.0;
        m_x = x;
        m_y = y;
        m_now = ms;
    }
    /** Metres a second */
    double speed() const { return std::hypot(m_vx * TRACK_AIM_WIDE, m_vy * TRACK_AIM_LONG); }
    /** Where it is in so many seconds, at the most so many metres from where it is now */
    void soon(double seconds, double most, double *x, double *y) const
    {
        const double t = seconds + std::fmin(m_now - m_ms, 60.0) / 1000.0, way = speed() * t, part = way > most ? most / way : 1.0;
        *x = std::fmin(std::fmax(m_x + m_vx * t * part, 0.0), 1.0);
        *y = std::fmin(std::fmax(m_y + m_vy * t * part, 0.0), 1.0);
    }

private:
    bool m_on = false;
    double m_x = 0.5, m_y = 0.5, m_vx = 0.0, m_vy = 0.0;     // (map lengths a second)
    double m_ms = 0.0, m_now = 0.0, m_since = 0.0;
};

/** Its place on the map, straight below or beside it: pan and tilt, the answer with the best mix of a short way and room for the pan */
inline bool trackFollowAt(int dmx, double x, double y, double panNow, double tiltNow, int *pan16, int *tilt16)
{
    // the shortest way from three places: from where it is, and from the same look with the pan half a turn to either side. The
    // nearest answer to each of them is one of the two or three there are
    int pan = 0, tilt = 0;
    if (trackAimAt(dmx, x, y, &pan, &tilt, int(panNow), int(tiltNow)) == false)
        return false;
    *pan16 = pan;
    *tilt16 = tilt;
    const auto cost = [panNow](int p) {
        const double at = p / 65536.0 * TRACK_AIM_PAN, end = std::fmin(at, TRACK_AIM_PAN - at);
        return std::fabs(p - panNow) / 65536.0 * TRACK_AIM_PAN + 2.5 * std::fmax(0.0, FOLLOW_ROOM - end);
    };
    double best = cost(pan);
    const double half = 180.0 / TRACK_AIM_PAN * 65536.0;
    for (int k = -2; k <= 2; k++)
    {
        const double from = pan + k * half;
        int p = 0, t = 0;
        if (k == 0 || from < 0.0 || from > 65535.0
            || trackAimAt(dmx, x, y, &p, &t, int(from), k % 2 == 0 ? tilt : 65535 - tilt) == false || cost(p) >= best - 5.0)
            continue;
        best = cost(p);
        *pan16 = p;
        *tilt16 = t;
    }
    return true;
}

/** Its pan is about to run into its end */
inline bool trackFollowEnds(double pan16) { return std::fmin(pan16, 65536.0 - pan16) / 65536.0 * TRACK_AIM_PAN < FOLLOW_END; }

/** 0 .. 1 by the degrees between its beam and his finger */
inline double trackFollowLight(double off)
{
    return off <= FOLLOW_FULL ? 1.0 : off >= FOLLOW_OUT ? 0.0 : (FOLLOW_OUT - off) / (FOLLOW_OUT - FOLLOW_FULL);
}

#endif // TRACKFOLLOW_H
