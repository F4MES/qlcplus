/*
  Q Light Controller Plus - TRACK
  trackspin.h

  SPIN (TRACK_APP_HANDS_R714, Tobias 12-25: "Alt er godkendt"): the room is a record. One finger turns it, holds it, scratches it;
  a flick and it runs in time; a flick backwards is the spin-back, and it ends with a bang on the 1. The mockup's own sums
  (r24/src9/hands.js), and what the real heads can do of them.

    - the record's hand has two arms, the room's colour and its partner's. A lamp lights as an arm passes it, with a tail
    - in time it points at the DJ on every 1; at half speed on every other, at twice the speed on the 1 and the 3
    - THE HEADS. In the mockup all seven beams point the way the hand points. A real head would have to turn its pan round and
      round for that, and a pan has one and a half turns: it would run into its stop after a bar and a half. So each head's
      light runs in a circle of its own BESIDE its lamp, never round it, all seven in step, and at the DJ's end of their circles
      when the hand points at him. That is steady for ever, at the most as fast as SPIN_PAN. The faster the record, the smaller
      the circles: they draw tight in the spin-back and open again as it brakes

  Angles are radians in the room's own shape: 0 to the right, a quarter turn = the back wall, minus a quarter = the DJ. Time is
  beats, a multiple of 4 is a 1. Plain C++, no Qt, one thread.
*/

#ifndef TRACKSPIN_H
#define TRACKSPIN_H

#include <cmath>
#include <vector>

#include "trackaim.h"
#include "trackfigures.h"

/* ---- what the rig may want turned ---- */
#define SPIN_PAN          162.0      // degrees a second a head's pan is asked for at the most (nine tenths of CONTROL_PAN_SPEED)
#define SPIN_PUSH         900.0      // ... and degrees a second, a second: how hard a head may be thrown to and fro (it shakes: lower)
#define SPIN_OUT          (3.15 * TRACK_FIG_METRE)           // the middle of a head's circle lies this far from its lamp (metres)
#define SPIN_WIDEST       (2.2 * TRACK_FIG_METRE)            // the widest circle, across from its middle
#define SPIN_LEAST        (0.37 * TRACK_FIG_METRE)           // the tightest: smaller cannot be seen turning
#define SPIN_OPENS        0.45       // seconds a circle takes to open ...
#define SPIN_CLOSES       0.12       // ... and to draw tight

/* ---- the mockup's own ---- */
#define SPIN_MIDDLE       0.05       // this near to the middle a finger turns nothing (depths of the room)
#define SPIN_STILL        0.05       // turns a beat: slower than this when he lets go = it stands
#define SPIN_MOST         1.7        // ... faster counts as this
#define SPIN_SLOW         0.20       // let go slower than this: once round in two bars ...
#define SPIN_FAST         0.75       // ... than this: once round a bar; faster: twice
#define SPIN_BACK         0.18       // against the way it runs, faster than this: the spin-back
#define SPIN_BACK_FAST    0.90       // ... which begins at least so fast
#define SPIN_BACK_LEAST   3.1        // ... and takes this many beats at least, to the 1
#define SPIN_CATCH        1.1        // beats it takes to find the beat again, at least

#define SPIN_TURN         6.283185307179586
#define SPIN_DJ           (-1.5707963267948966)

inline double trackSpinWrap(double a) { const double t = a / SPIN_TURN + 0.5; return (t - std::floor(t)) * SPIN_TURN - 3.141592653589793; }

/** How wide a head's circle may be when the record turns this fast (radians a second), by its pan's speed and its push */
inline double trackSpinWide(double speed)
{
    const double w = std::fabs(speed) * 57.29577951308232;                       // degrees a second
    double r = SPIN_OUT / (1.0 + w / SPIN_PAN);                                  // at its nearest to the lamp the pan has to go w x r / (out - r)
    const double most = SPIN_PUSH / std::fmax(1e-6, speed * speed) * 0.017453292519943295;       // ... thrown to and fro by this angle
    r = most < 1.2 ? std::fmin(r, SPIN_OUT * std::sin(most)) : r;
    return trackFigBound(SPIN_LEAST, r, SPIN_WIDEST);
}

/** The middle of each head's circle: SPIN_OUT from its lamp, where the whole of it lies in the room and nothing stands in the
 *  way, off the DJ's booth, and the seven well apart. Room widths both ways (y = the room's y x TRACK_AIM_ASPECT) */
inline void trackSpinMiddles(const std::vector<int> &dmx, std::vector<TrackFigPlace> *middles)
{
    middles->clear();
    for (int d : dmx)
    {
        const TrackAimHead *h = trackAimHead(d);
        TrackFigPlace best = { 0.5, 0.8 };
        double least = 1e18;
        for (int k = 0; h != nullptr && k < 32; k++)
        {
            const double a = SPIN_TURN * k / 32.0, lx = h->x + h->dx, ly = (h->y + h->dy) * TRACK_AIM_ASPECT;
            const TrackFigPlace c = { lx + SPIN_OUT * std::cos(a), ly + SPIN_OUT * std::sin(a) };
            double cost = 0.35 * std::hypot(c.x - 0.5, c.y - TRACK_AIM_ASPECT / 2.0);        // (towards the middle of the room)
            for (int j = 0; j < 16; j++)
            {
                const double x = c.x + 1.68 * TRACK_FIG_METRE * std::cos(SPIN_TURN * j / 16.0), y = c.y + 1.68 * TRACK_FIG_METRE * std::sin(SPIN_TURN * j / 16.0);
                cost += x < TRACK_FIG_WALL ? 4.0 * (TRACK_FIG_WALL - x) + 0.05 : x > 1.0 - TRACK_FIG_WALL ? 4.0 * (x - 1.0 + TRACK_FIG_WALL) + 0.05 : 0.0;
                cost += y < TRACK_FIG_BOOTH ? 8.0 * (TRACK_FIG_BOOTH - y) + 0.10 : y > TRACK_AIM_ASPECT - TRACK_FIG_WALL ? 4.0 * (y - TRACK_AIM_ASPECT + TRACK_FIG_WALL) + 0.05 : 0.0;
                cost += trackAimSeesRoom(d, x, y / TRACK_AIM_ASPECT) ? 0.0 : 0.10;
            }
            for (const TrackFigPlace &m : *middles)
                cost += 0.9 * std::fmax(0.0, 3.15 * TRACK_FIG_METRE - std::hypot(m.x - c.x, m.y - c.y));
            if (cost < least)
            {
                least = cost;
                best = c;
            }
        }
        middles->push_back(best);
    }
}

/** Pan and tilt for a place on a head's circle. `pan` / `tilt` (0 .. 65535) are what it had for the place before, and it goes on
 *  from there; `first`: they are where it stands, and of the pans that reach the circle the nearest one is taken that has room
 *  for all of it before the stops */
inline bool trackSpinAim(int dmx, const TrackFigPlace &middle, double r, double angle, bool first, double *pan, double *tilt)
{
    const TrackAimHead *h = trackAimHead(dmx);
    if (h == nullptr)
        return false;
    const double lx = h->x + h->dx, ly = (h->y + h->dy) * TRACK_AIM_ASPECT;
    const double x = middle.x + r * std::cos(angle) - lx, y = middle.y + r * std::sin(angle) - ly;
    const double range = trackAimRange(*h), way = std::hypot(x, y), off = trackAimDeg(std::atan(way / trackAimDeep(*h)));
    const double bearing = trackAimDeg(std::atan2(y, x)) - h->turn - h->dTurn, lean = h->lean + h->dLean;
    const double mid = trackAimDeg(std::atan2(middle.y - ly, middle.x - lx)) - h->turn - h->dTurn;
    const double pNow = *pan / 65536.0 * TRACK_AIM_PAN, tNow = (*tilt / 256.0 - 128.0) * range / 256.0;
    const double room = trackAimDeg(std::asin(SPIN_WIDEST / SPIN_OUT)) + TRACK_AIM_STOP + 1.0;
    double best = 1e18, p = 0.0, t = 0.0;
    for (int side = 1; side >= -1; side -= 2)
        for (int k = -3; k <= 4; k++)
        {
            const double turn = (side < 0 ? 180.0 : 0.0) + 360.0 * k;
            const double m = trackAimWrap(mid) + turn, a = m + trackAimWrap(bearing - mid), o = side * off + lean;
            if (m < room || m > TRACK_AIM_PAN - room || std::fabs(o) > range / 2.0 - 0.5)
                continue;
            const double dp = std::fabs(a - pNow) / (first ? 180.0 : 1.0), dt = std::fabs(o - tNow) / (first ? 110.0 : 1.0);
            const double cost = dp > dt ? dp + 0.1 * dt : dt + 0.1 * dp;
            if (cost < best)
            {
                best = cost;
                p = a;
                t = o;
            }
        }
    if (best >= 1e18)
        return false;
    *pan = trackFigBound(0.0, p / TRACK_AIM_PAN * 65536.0, 65535.0);
    *tilt = trackFigBound(0.0, (t * 256.0 / range + 128.0) * 256.0, 65535.0);
    return true;
}

/** The record: his finger on it, and the beat */
class TrackRecord
{
public:
    enum State { None = 0, Hand, Run, Back, Still };
    int state = None;
    double angle = SPIN_DJ;              // where the first arm points
    double rate = 0.0;                   // turns a beat when it runs in time: 0.125, 0.25, 0.5
    int way = 0;                         // +1 / -1: the way it runs (0: it has never run)
    double over = 0.0;                   // Back: the beat it lands on. Still: the beat the room has its light back on (0: none)
    double drop = 1e9;                   // TRACK_APP_LANDDROP_R726: the drop two bars ahead at most (the stage's; 1e9: none)
    double speed = 0.0;                  // now, radians a second (smoothed): what the heads' circles go by

    void clear() { *this = TrackRecord(); }

    /** (u, v): the finger from the record's middle, depths of the room */
    void down(double u, double v, double b)
    {
        if (state == None)
            angle = std::atan2(v, u);
        m_was = state;
        state = Hand;
        m_finger = std::atan2(v, u);
        m_moved = 0.0;
        m_down = b;
        over = 0.0;
        m_trail.clear();
        m_trail.push_back(At{ b, angle });
    }

    void move(double u, double v, double b)
    {
        if (state != Hand)
            return;
        const double a = std::atan2(v, u);
        if (std::hypot(u, v) < SPIN_MIDDLE)
        {
            m_finger = a;                                    // (over the middle a finger's angle means nothing)
            return;
        }
        const double d = trackSpinWrap(a - m_finger);
        m_finger = a;
        angle += d;
        m_moved += std::fabs(d);
        b = std::fmax(b, m_trail.back().b);                  // (TRACK_APP_PUSH_R716: b is when his finger was there; a phone's lines come later)
        m_trail.push_back(At{ b, angle });
        while (m_trail.size() > 2 && b - m_trail.front().b > 0.3)
            m_trail.erase(m_trail.begin());
    }

    /** He lets go. `end`: the beat the section ends on (1e9: nobody knows). `wheel`: a controller's, which only falls silent:
     *  the speed is the one it had last. `ago`: so many beats before b he did it */
    void up(double b, bool gone, double end, bool wheel = false, double ago = 0.0)
    {
        if (state != Hand)
            return;
        const At &a = m_trail.front(), &z = m_trail.back();
        double om = gone || (wheel == false && b - ago - z.b > 0.28) ? 0.0 : (z.a - a.a) / std::fmax(0.04, z.b - a.b) / SPIN_TURN;                 // turns a beat
        om = trackFigBound(-SPIN_MOST, om, SPIN_MOST);
        if (std::fabs(om) < SPIN_STILL)
        {
            if (way != 0 && (m_moved > 0.12 || b - ago - m_down > 0.6))
                return lock(b, 0.0);                         // held or scratched, and let go of: it takes up the beat again
            state = Still;                                   // a short tap: it stops
            over = std::ceil((b + 0.2) / 4.0) * 4.0;
            return;
        }
        if (way != 0 && om * way < 0.0 && std::fabs(om) > SPIN_BACK)
        {
            throwBack(b, om, end);
            return;
        }
        way = om > 0.0 ? 1 : -1;
        const double q = std::fabs(om);
        rate = q < SPIN_SLOW ? 0.125 : q < SPIN_FAST ? 0.25 : 0.5;
        lock(b, om);
    }

    /** The spin-back by itself (a controller's button) */
    void throwBack(double b, double om, double end)
    {
        if (std::fabs(om) < SPIN_BACK_FAST)
            om = om < 0.0 ? -SPIN_BACK_FAST : SPIN_BACK_FAST;
        state = Back;
        over = std::ceil((b + SPIN_BACK_LEAST) / 4.0) * 4.0;
        if (end - b > 1.2)
            over = std::fmin(over, end);                     // a section that begins first is what it lands on
        if (drop < 1e8 && drop - b > 1.2)
            over = drop;
        m_from = b;
        m_angle = angle;
        const double time = over - b, v = om * SPIN_TURN;
        m_far = v * time / 2.0;
        m_far += trackSpinWrap(SPIN_DJ - (angle + m_far));   // it stops at the DJ
        m_brake = v * time / m_far;
    }

    /** It runs, `r` turns a beat, this way (a controller's button) */
    void run(double b, double r, int to)
    {
        way = to;
        rate = r;
        lock(b, r * to);
    }

    /** Once a frame. True: it is over on this one (Back: the bang; Still: the room again) */
    bool tick(double b, double seconds)
    {
        const double was = angle;
        if (state == Run)
        {
            if (m_last >= 0.0 && b - m_last > 0.75)
            {
                // the clock went on to another bar (the DJ's loop, a jump): it goes on from where it is and finds the 1 again
                lock(b, rate * way);
            }
            angle = b < m_till ? glide((b - m_from) / (m_till - m_from)) : m_to + m_then * (b - m_till);
        }
        else if (state == Back)
        {
            const double u = trackFigBound(0.0, (b - m_from) / (over - m_from), 1.0);
            angle = m_angle + m_far * (1.0 - std::pow(1.0 - u, m_brake));
        }
        m_last = b;
        if (seconds > 1e-4)
        {
            const double now = (angle - was) / seconds;
            speed += (now - speed) * (1.0 - std::exp(-seconds / 0.08));
        }
        return (state == Back || state == Still) && b >= over - 1e-6;
    }

    /** How far the spin-back has come, 0 .. 1 */
    double back(double b) const { return state == Back ? trackFigBound(0.0, (b - m_from) / (over - m_from), 1.0) : 0.0; }

    /** The light of a lamp at this angle from the middle: 0 .. 1 as an arm passes it, and which arm (0 the first, 1 the other).
     *  `tail`: how long it glows after, in radians */
    double arm(double at, double tail, int *which) const
    {
        const double to = state == Back ? (m_far < 0.0 ? -1.0 : 1.0) : way < 0 ? -1.0 : 1.0;
        double best = 0.0;
        *which = 0;
        for (int j = 0; j < 2; j++)
        {
            const double d = trackSpinWrap(at - angle - j * 3.141592653589793) * to;                 // behind it: minus
            const double v = (d > 0.0 ? std::exp(-(d / 0.16) * (d / 0.16)) : std::exp(d / tail)) * (j == 1 ? 0.85 : 1.0);
            if (v > best)
            {
                best = v;
                *which = j;
            }
        }
        return best;
    }

private:
    struct At { double b, a; };
    std::vector<At> m_trail;
    int m_was = None;
    double m_finger = 0.0, m_moved = 0.0, m_down = 0.0, m_last = -1.0;
    double m_from = 0.0, m_till = 0.0, m_angle = 0.0, m_v = 0.0, m_to = 0.0, m_then = 0.0;           // the way to the beat, and after it
    double m_far = 0.0, m_brake = 2.0;

    double glide(double s) const
    {
        const double s2 = s * s, s3 = s2 * s, time = m_till - m_from;
        return m_angle * (2 * s3 - 3 * s2 + 1) + m_v * time * (s3 - 2 * s2 + s) + m_to * (3 * s2 - 2 * s3) + m_then * time * (s3 - s2);
    }

    void lock(double b, double om)
    {
        // from here, with this speed, so that it points at the DJ on the 1s: real momentum, an exact landing
        const double till = std::ceil(b + SPIN_CATCH), time = till - b, v = om * SPIN_TURN, w = way * SPIN_TURN * rate;
        double to = SPIN_DJ + w * till;
        const double want = angle + (v + w) / 2.0 * time;
        to += std::round((want - to) / SPIN_TURN) * SPIN_TURN;
        if (way * (to - angle) < 0.0)
            to += way * SPIN_TURN;
        state = Run;
        m_from = b;
        m_till = till;
        m_angle = angle;
        m_v = v;
        m_to = to;
        m_then = w;
        m_last = b;
    }
};

#endif // TRACKSPIN_H
