/*
  Q Light Controller Plus - TRACK
  trackhandaim.h

  TRACK_APP_HANDS_R714: trackAimAt() (trackaim.h) for a place that is given as seen from the lamp, in room widths off it, also
  beyond a wall: a beam that leans out over the room's edge climbs the wall. The same sums, the same shortest way, the same slack
  under the lamp and the same distance to the end stops; r25/a/t/t_aim.cpp holds the two against each other.
  Plain C++17 / C++20, no Qt.
*/

#ifndef TRACKHANDAIM_H
#define TRACKHANDAIM_H

#include "trackaim.h"
#include "trackhands.h"

inline bool trackHandAimOff(int dmx, double ax, double ay, double panNow, double tiltNow, int *pan16, int *tilt16)
{
    const TrackAimHead *h = trackAimHead(dmx);
    if (h == nullptr)
        return false;
    const double turn = h->turn + h->dTurn, lean = h->lean + h->dLean, way = std::hypot(ax, ay), range = trackAimRange(*h);
    const double want = way > 1e-9 ? trackAimDeg(std::atan2(ay, ax)) - turn : 0.0;
    const double pan0 = panNow < 0.0 ? TRACK_AIM_PAN / 2.0 : panNow / 65536.0 * TRACK_AIM_PAN;
    const double tilt0 = tiltNow < 0.0 ? 0.0 : (tiltNow / 256.0 - 128.0) * range / 256.0;
    double lazy = TRACK_AIM_LAZY * (3.0 * TRACK_AIM_LAZY - way) / (2.0 * TRACK_AIM_LAZY);
    lazy = lazy < 0.0 ? 0.0 : lazy > TRACK_AIM_LAZY ? TRACK_AIM_LAZY : lazy;
    const double behind = way <= lazy ? 90.0 : trackAimDeg(std::asin(lazy / way)), tiltEnd = range / 2.0 - 1.0;
    double best = 1e9, bestPan = 0.0, bestTilt = 0.0;
    for (int side = 1; side >= -1; side -= 2)
        for (int k = -2; k <= 3; k++)
        {
            const double whole = want + (side < 0 ? 180.0 : 0.0) + 360.0 * k;
            double pan = pan0 >= whole - behind && pan0 <= whole + behind ? pan0 : pan0 < whole ? whole - behind : whole + behind;
            pan = trackHandClamp(pan, TRACK_AIM_STOP, TRACK_AIM_PAN - TRACK_AIM_STOP);
            if (std::fabs(pan - whole) > behind + 1e-6)
                continue;
            const double tilt = side * trackAimDeg(std::atan(way * std::cos(trackAimRad(pan - whole)) / trackAimDeep(*h))) + lean;
            if (std::fabs(tilt) > tiltEnd)
                continue;
            const double dPan = std::fabs(pan - pan0), dTilt = std::fabs(tilt - tilt0), end = std::min(pan, TRACK_AIM_PAN - pan);
            const double cost = (dPan > dTilt ? dPan + 0.1 * dTilt : dTilt + 0.1 * dPan) + (end < 45.0 ? 0.5 * (45.0 - end) : 0.0);
            if (cost < best)
            {
                best = cost;
                bestPan = pan;
                bestTilt = tilt;
            }
        }
    if (best >= 1e9)
        return false;
    *pan16 = int(trackHandClamp(bestPan / TRACK_AIM_PAN * 65536.0, 0.0, 65535.0) + 0.5);
    *tilt16 = int(trackHandClamp((bestTilt * 256.0 / range + 128.0) * 256.0, 0.0, 65535.0) + 0.5);
    return true;
}

#endif // TRACKHANDAIM_H
