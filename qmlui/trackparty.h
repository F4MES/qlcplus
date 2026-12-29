/*
  Q Light Controller Plus - TRACK
  trackparty.h

  Where in the room the heads' pictures have their middle (TRACK_APP_PARTY_R731).

  Tobias 12-28, of the ideas for the light: V, "the centre of the heads' pictures moves around the room (the DJ, the middle, the back)". Until now
  every picture of trackshows.h stood round the middle of the floor. Now the ring, the flower (its petals: it opens from the pillar wherever it
  stands), the two, the line, the propeller, the snake's way and the hop have three places: in front of the DJ, the middle, the back. The middle is the
  picture as it was, to the hair.

  The other two are that picture moved and made to fit: a place of it (x, y) goes to (its new middle) + (what it lay beside the old one) x (how much of
  its size is left), metres. The numbers were searched for (r45/heads/geo) with who has which place worked out anew each time: at every moment at least
  six of the seven beams reach their place - no pillar between -, nobody is asked for more of his motors than in the middle, and all of it lies on the
  open floor: 1.1 m from the DJ's wall to 11.4 m from it.

  Plain C++, no Qt, no state.
*/

#ifndef TRACKPARTY_H
#define TRACKPARTY_H

#include <vector>

struct TrackPartyFrame
{
    double fromX, fromY;             // the picture's own middle
    double x, y;                     // where it goes
    double wide, deep;               // how much is left of its size
};

struct TrackParty
{
    enum Place { Dj = 0, Middle = 1, Back = 2 };
    static const char *name(int place)
    {
        static const char *const names[3] = { "dj", "middle", "back" };
        return names[place < 0 || place > 2 ? 1 : place];
    }
};

inline void trackPartyMove(const TrackPartyFrame &f, double *x, double *y)
{
    *x = f.x + (*x - f.fromX) * f.wide;
    *y = f.y + (*y - f.fromY) * f.deep;
}

/** TRACK_APP_SNAKEWAKE_R731 (trackwake.h; here, so that the engine's header knows it): the snake's head goes by a lamp */
struct TrackWakePass
{
    int lamp;                        // which lamp
    double at;                       // the picture's beat the snake's head is nearest to it
    double part;                     // of the light: by how near it goes by
};

#endif // TRACKPARTY_H
