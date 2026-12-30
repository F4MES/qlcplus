/*
  Q Light Controller Plus
  trackcolumns.h

  TRACK_APP_LIFT_R739 (Tobias 12-30: "bare aendre dem til at pege lige ned med skarp straale naar kick-chase koerer"): seven columns of light.
  Where each head's stands: straight under its lamp, or, where a pillar or the wine shelf is there, on the nearest free floor.
  Included by trackshows.h (it needs its TrackShowPlace). Plain C++17, no Qt.
*/

#ifndef TRACKCOLUMNS_H
#define TRACKCOLUMNS_H

#define TRACK_COLUMN_WIDE  0.30       // metres from a column's middle to a pillar's side

inline bool trackColumnFree(int dmx, double x, double y)       // metres
{
    const double a = TRACK_COLUMN_WIDE / TRACK_AIM_WIDE, b = TRACK_COLUMN_WIDE / TRACK_AIM_LONG;
    x /= TRACK_AIM_WIDE;
    y /= TRACK_AIM_LONG;
    for (int i = 0; i < 5; i++)
    {
        const double *box = i < 4 ? trackAimRoom().pillars[i] : trackSeenShelf();
        if (x >= box[0] - a && x <= box[1] + a && y >= box[2] - b && y <= box[3] + b)
            return false;
    }
    return x >= 0.0 && x <= 1.0 && y >= 0.0 && y * TRACK_AIM_LONG <= TRACK_AIM_WIDE * trackAimRoom().aspect && trackAimSeesRoom(dmx, x, y);
}

/** head `i` from the left, metres; z is the floor */
inline TrackShowPlace trackColumnAt(int i)
{
    struct Row
    {
        TrackShowPlace p[TRACK_FIG_HEADS];
        Row()
        {
            for (int k = 0; k < TRACK_FIG_HEADS; k++)
            {
                const int dmx = trackFigRow(k);
                const TrackAimHead *h = trackAimHead(dmx);
                p[k] = TrackShowPlace{ 0.0, 0.0, 0.0, 1.0 };
                if (h == nullptr)
                    continue;
                const double x = (h->x + h->dx) * TRACK_AIM_WIDE, y = (h->y + h->dy) * TRACK_AIM_LONG;
                p[k].x = x;
                p[k].y = y;
                bool found = trackColumnFree(dmx, x, y);
                for (int r = 1; found == false && r <= 30; r++)
                    for (int a = 0; found == false && a < 24; a++)
                    {
                        const double u = x + 0.1 * r * std::cos(trackAimRad(15.0 * a)), v = y + 0.1 * r * std::sin(trackAimRad(15.0 * a));
                        found = trackColumnFree(dmx, u, v);
                        if (found)
                        {
                            p[k].x = u;
                            p[k].y = v;
                        }
                    }
            }
        }
    };
    static const Row row;
    return row.p[i < 0 ? 0 : i >= TRACK_FIG_HEADS ? TRACK_FIG_HEADS - 1 : i];
}

#endif // TRACKCOLUMNS_H
