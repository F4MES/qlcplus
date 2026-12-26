/*
  Q Light Controller Plus - TRACK
  trackbeam.h

  How wide a moving head's beam is, and which zoom makes a pool of light of a certain size on the floor (TRACK_APP_BEAM_R712).

  Tobias 12-25: "husk at moving heads har zoom ... det er mere ift. om der er nogle af de andre ting i control vi har lavet,
  som skal vide det." No key for it and no fader: it follows from what his hand does. Three pins side by side look like a
  mistake (the aim is reckoned, usually 25 cm off), one round pool looks like a follow spot.

  ONE PLACE FOR THE ANGLE. The fixture file (Showtec Shark Zoom Wash, <Lens>) says 6 to 36 degrees across; the ROOM drawing
  reckoned with 8 to 56 and named no source. Nothing else about it is on this machine, so the file's stand here, for the
  drawing, the ball and CONTROL alike. One look at the rig decides: a head straight down makes a pool of 1.8 m on the floor
  at zoom 255 if this is right, 3.0 m if it was the drawing (at zoom 0: 0.3 or 0.4 m).

  Widths are metres on the floor ACROSS the beam (the pool is longer the way the beam goes, as every slanting beam's).
  `way` = how far the head hangs from the place, in room widths, as trackAimAway() says it: the place is where the beam
  passes a person's height, and it goes on to the floor from there. Plain C++, no Qt, no state of its own.
*/

#ifndef TRACKBEAM_H
#define TRACKBEAM_H

#include "trackaim.h"

#define TRACK_BEAM_SHARP    6.0      // degrees across at zoom 0 ...
#define TRACK_BEAM_WIDE     36.0     // ... and at 255
#define TRACK_BEAM_ROOM     10.5     // metres over the room's width (give or take a fifth, r21/FIGURES.md)
#define TRACK_BEAM_HEIGHT   2.8      // metres from the lamps to the floor

#define TRACK_BEAM_SPOT     1.3      // the pool under his finger
#define TRACK_BEAM_TABLE    1.1      // ... on a place he has kept: a table
#define TRACK_BEAM_LINE     0.8      // ... that runs his line: narrow enough to be seen as a line
#define TRACK_BEAM_OPENS    2.0      // the finger runs: at most this much wider ...
#define TRACK_BEAM_STILL    0.05     // ... from this speed (room widths a second) ...
#define TRACK_BEAM_RUNS     0.60     // ... all of it at this one
#define TRACK_BEAM_SLACK    5.0      // zoom units: a smaller difference than this moves nothing (it must never flutter)
#define TRACK_BEAM_PACE     320.0    // zoom units a second: evenly, no jerk (the lamp itself does about 500)

/** Degrees across for a zoom value (0 .. 255; 0 the sharp end), and the other way round */
inline double trackBeamAngle(double zoom)
{
    zoom = zoom < 0.0 ? 0.0 : (zoom > 255.0 ? 255.0 : zoom);
    return TRACK_BEAM_SHARP + (TRACK_BEAM_WIDE - TRACK_BEAM_SHARP) * zoom / 255.0;
}

inline double trackBeamZoom(double degrees)
{
    const double z = 255.0 * (degrees - TRACK_BEAM_SHARP) / (TRACK_BEAM_WIDE - TRACK_BEAM_SHARP);
    return z < 0.0 ? 0.0 : (z > 255.0 ? 255.0 : z);
}

/** Metres the light goes from a head to the floor, when it is sent to a place `way` room widths off */
inline double trackBeamLong(double way)
{
    // (at a person's height it is `way` off; on the floor that much further as the floor is deeper)
    const double floor = way * TRACK_BEAM_HEIGHT / (TRACK_AIM_DEEP * TRACK_BEAM_ROOM);
    return std::hypot(floor * TRACK_BEAM_ROOM, TRACK_BEAM_HEIGHT);
}

/** The pool on the floor, metres across, and the zoom that makes one of `metres` (the nearest the lamp can do) */
inline double trackBeamWidth(double way, double zoom)
{
    return 2.0 * trackBeamLong(way) * std::tan(trackAimRad(trackBeamAngle(zoom) / 2.0));
}

inline double trackBeamFor(double way, double metres)
{
    return trackBeamZoom(2.0 * trackAimDeg(std::atan(metres / 2.0 / trackBeamLong(way))));
}

/** The finger runs, the pool opens evenly; it stands, and the pool closes within a beat. `open` 0 .. 1 is kept by the caller */
inline double trackBeamOpen(double open, double speed, double dt, double beatSeconds)
{
    double goal = (speed - TRACK_BEAM_STILL) / (TRACK_BEAM_RUNS - TRACK_BEAM_STILL);
    goal = goal < 0.0 ? 0.0 : (goal > 1.0 ? 1.0 : goal);
    const double up = 2.5 * dt, down = dt / (beatSeconds > 0.25 ? beatSeconds : 0.25);
    return goal > open ? (goal - open > up ? open + up : goal) : (open - goal > down ? open - down : goal);
}

/** One step of a head's zoom towards `want`: evenly, and with slack - it sets out for a difference that can be seen and goes
 *  all the way. `moves` is kept by the caller */
inline double trackBeamStep(double now, double want, double dt, bool *moves)
{
    const double off = want - now;
    if (std::fabs(off) > TRACK_BEAM_SLACK)
        *moves = true;
    if (*moves == false)
        return now;
    const double most = TRACK_BEAM_PACE * dt;
    if (std::fabs(off) <= most)
    {
        *moves = false;
        return want;
    }
    return now + (off > 0.0 ? most : -most);
}

#endif // TRACKBEAM_H
