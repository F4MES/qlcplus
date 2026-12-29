/*
  Q Light Controller Plus
  trackcasambi.h

  TRACK_APP_BRIDGE_R730 (Tobias 12-28: "Casambi forbinder paa forhaand"): when LAST TRACK's Casambi helper is there before LAST TRACK is.

  The night of 26-27/12 it took 17 and 26 seconds from LAST TRACK to the restaurant's lamps: the network was looked for only then, and is seldom
  heard at the first try. So the helper starts half an hour before closing time (02:30; New Year's night 03:30) while the show is on, connects,
  and waits. It sends nothing to any lamp until LAST TRACK's own ramp begins, and reads the lamps' levels again right there. It looks for the
  network for as long as it takes, a minute apart in the end, and finds it again when it is lost.

  One Bluetooth connection at a time: ROOM LIGHT and SETUP > CASAMBI have it the moment he opens them, as ever, and the waiting helper comes
  back when they are done. LAST TRACK armed while no helper waits: as before.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TRACKCASAMBI_H
#define TRACKCASAMBI_H

#include <QtGlobal>

struct TrackCasambiAhead
{
    static constexpr qint64 BeforeSecs = 30 * 60;        // so long before closing time it starts ...
    static constexpr qint64 AfterSecs = 4 * 3600;        // ... and so long after it has gone home (LAST TRACK can be late; SHOW OFF ends it before)
    static constexpr qint64 AgainMs = 10 * 1000;         // after the page let go of the network
    static constexpr qint64 FailedMs = 5 * 60 * 1000;    // the helper ended by itself
    static constexpr qint64 RefusedMs = 6 * 3600 * 1000; // wrong password, no password: not again tonight
    static constexpr int GoneMs = 20 * 1000;             // told to go: it is ended when it has not (51 lamps are put back in some 5 s)

    bool waits = false;          // the helper that runs is not LAST TRACK's yet
    bool stays = false;          // ... it was started so that it stays connected when LAST TRACK is undone
    bool leaves = false;         // ... it has been told to go
    bool refused = false;        // it said the password is wrong
    qint64 nextMs = 0;           // not before this

    /** Is this the time of the night? secsToClose: real seconds to closing time, below 0 after it */
    static bool time(qint64 secsToClose) { return secsToClose <= BeforeSecs && secsToClose >= -AfterSecs; }

    void ended(qint64 now)
    {
        nextMs = now + (refused ? RefusedMs : (leaves ? AgainMs : FailedMs));
        waits = stays = leaves = refused = false;
    }
};

#endif
