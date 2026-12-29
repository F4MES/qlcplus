/*
  Q Light Controller Plus - TRACK
  trackhop.h

  TRACK_APP_HOP_R733 (Tobias 12-29: "er ret fan af den hvor moving heads staar stille paa forskellige positioner og skiftes til at blinke paa beatet
  og er skiftet til en ny position naeste gang de blinker i de hoeje energier", and "den effekt maa ogsaa gerne vaere en effekt i control ogsaa").

  The seven heads in two or three teams, a place each. On every kick the next team is lit, standing still; the one that has just been
  lit goes to a new place in the dark and is there before it is its turn again. Never a head alone: two teams are 4 and 3, three are 3, 2 and 2.
  Where a team goes: a place its heads see (trackseen.h), nobody is on, that is not beside the last one, and not further than the slowest of its
  motors gets in the dark it has; where none is, the nearest. A head that does not see its team's place takes the nearest one it sees; the one
  behind the wine shelf (96) has only the front to the left, and places of its own there.

  Used by the engine's programme (TrackShow::Blink, trackheads.cpp) and by CONTROL's key HOP (trackhophand.h). Metres as trackshows.h. No Qt.
*/

#ifndef TRACKHOP_H
#define TRACKHOP_H


#include <utility>
#include <algorithm>
#include <cmath>
#include <initializer_list>

#include "trackfigures.h"
#include "trackseen.h"

#define TRACK_HOP_TEAMS    3
#define TRACK_HOP_PLACES   14
#define TRACK_HOP_PAN      142.0         // the motors, DMX units a second (trackheads.cpp's HEADS_PAN, HEADS_TILT) ...
#define TRACK_HOP_TILT     150.0
#define TRACK_HOP_SOFT     1.5           // ... and a soft move asks for so much more than an even one
#define TRACK_HOP_NEW      1.6           // metres: nearer than this is no new place

/** The team head `i` is in (from the left: 132 96 41 23 59 179 1) */
inline int trackHopTeam(int i, int teams)
{
    static const int three[TRACK_FIG_HEADS] = { 0, 1, 0, 1, 2, 0, 2 };
    return i < 0 || i >= TRACK_FIG_HEADS ? 0 : teams >= 3 ? three[i] : i < 4 ? 0 : 1;
}

class TrackHop
{
public:
    struct Place { double x, y; };

    int teams = 2;
    int lit = -1;                        // the team whose blink it is (-1: none yet)
    Place at[TRACK_HOP_TEAMS] = { { 7.1, 6.2 }, { 7.1, 6.2 }, { 7.1, 6.2 } };        // where each team stands, or is on its way to
    bool placed[TRACK_HOP_TEAMS] = { false, false, false };

    /** Where head `i` looks */
    Place of(int i) const { return i == Alone ? m_alone : sees(i, at[trackHopTeam(i, teams)]); }

    void clear(int count, unsigned seed)
    {
        *this = TrackHop();
        teams = count >= 3 ? 3 : 2;
        m_seed = seed | 1u;
    }

    /** A kick. The next team is lit; the one that was goes on. `now(i, &pan, &tilt)`: where head i stands (16 bit), false: it is not with us;
     *  `seconds`: from one kick to the next. The first time every team gets a place */
    template <typename Now> void kick(double seconds, Now now)
    {
        const int was = lit;
        lit = lit < 0 ? 0 : (lit + 1) % teams;
        for (int t = 0; t < teams; t++)
            if (placed[t] == false)
            {
                goes(t, t == lit ? 0.0 : seconds * 0.92 * ((t - lit + teams) % teams), now);
                placed[t] = true;
            }
            else if (t == was)
                goes(t, seconds * 0.92 * (teams - 1), now);
    }

    /** His finger: the team whose turn comes next goes there, and the one that has just been lit */
    void points(double x, double y)
    {
        for (int t : { (std::max(0, lit) + 1) % teams, (std::max(0, lit) + teams - 1) % teams })
            if (t != lit)
            {
                at[t] = Place{ x, y };
                placed[t] = true;
            }
    }

private:
    enum { Alone = 1 };                  // 96
    unsigned m_seed = 1;
    Place m_alone = { 3.4, 3.2 };
    int m_last[TRACK_HOP_TEAMS] = { -1, -1, -1 };

    double dice() { m_seed = m_seed * 1103515245u + 12345u; return double((m_seed >> 16) & 0x7FFFu) / 32768.0; }

    static const Place *places()
    {
        // on the floor where people are: by the DJ, down the middle, along both sides, at the back
        static const Place all[TRACK_HOP_PLACES] = { { 6.6, 2.7 }, { 7.0, 8.4 }, { 9.4, 6.6 }, { 6.2, 5.4 }, { 7.2, 10.4 }, { 6.9, 3.8 }, { 9.3, 8.2 }, { 6.0, 9.2 },
                                                     { 8.6, 3.0 }, { 8.2, 5.4 }, { 5.7, 7.2 }, { 8.6, 10.0 }, { 5.2, 3.4 }, { 7.8, 7.0 } };
        return all;
    }

    static Place sees(int i, Place p)
    {
        if (trackSeen(trackFigRow(i), p.x, p.y) == false)
            trackSeenNearest(trackFigRow(i), &p.x, &p.y);
        return p;
    }

    static double takes(int i, const Place &p, double pan, double tilt)
    {
        int toPan = int(pan), toTilt = int(tilt);
        if (trackAimAtRoom(trackFigRow(i), p.x / TRACK_AIM_WIDE, p.y / TRACK_AIM_LONG, &toPan, &toTilt, int(pan), int(tilt)) == false)
            return 0.0;
        return std::fmax(std::fabs(toPan - pan) / TRACK_HOP_PAN, std::fabs(toTilt - tilt) / TRACK_HOP_TILT) / 256.0 * TRACK_HOP_SOFT;
    }

    /** Seconds the slowest of the team's motors takes */
    template <typename Now> double way(int team, const Place &p, Now now) const
    {
        double worst = 0.0;
        for (int i = 0; i < TRACK_FIG_HEADS; i++)
        {
            double pan = 0.0, tilt = 0.0;
            if (trackHopTeam(i, teams) != team || now(i, &pan, &tilt) == false)
                continue;
            if (i != Alone)
                worst = std::fmax(worst, takes(i, sees(i, p), pan, tilt));
        }
        return worst;
    }

    template <typename Now> void goes(int team, double seconds, Now now)
    {
        int order[TRACK_HOP_PLACES];
        for (int k = 0; k < TRACK_HOP_PLACES; k++)
            order[k] = k;
        for (int k = TRACK_HOP_PLACES - 1; k > 0; k--)
            std::swap(order[k], order[int(dice() * (k + 1)) % (k + 1)]);
        int best = -1;
        double least = 1e9;
        for (int k = 0; k < TRACK_HOP_PLACES; k++)
        {
            const Place &p = places()[order[k]];
            bool taken = order[k] == m_last[team] || (placed[team] && std::hypot(p.x - at[team].x, p.y - at[team].y) < TRACK_HOP_NEW);
            for (int t = 0; t < teams; t++)
                taken = taken || (t != team && placed[t] && std::hypot(p.x - at[t].x, p.y - at[t].y) < 1.2);
            // (a head that does not see it may end where it is: then that is no new place for it)
            for (int i = 0; i < TRACK_FIG_HEADS && taken == false; i++)
                if (i != Alone && placed[team] && trackHopTeam(i, teams) == team)
                {
                    const Place a = sees(i, p), b = sees(i, at[team]);
                    taken = std::hypot(a.x - b.x, a.y - b.y) < 0.8;
                }
            const double away = taken ? -1.0 : way(team, p, now);
            if (away < 0.0)
                continue;
            if (away <= seconds)
            {
                best = order[k];
                break;
            }
            if (away < least)
            {
                least = away;
                best = order[k];
            }
        }
        double pan = 0.0, tilt = 0.0;
        if (trackHopTeam(Alone, teams) == team && now(int(Alone), &pan, &tilt))
        {
            static const Place front[4] = { { 2.4, 2.1 }, { 4.0, 2.3 }, { 2.5, 4.2 }, { 3.5, 3.3 } };
            const int from = int(dice() * 4.0) % 4;
            for (int k = 0; k < 4; k++)
            {
                const Place &p = front[(from + k) % 4];
                if (std::hypot(p.x - m_alone.x, p.y - m_alone.y) < 0.8 || takes(Alone, p, pan, tilt) > seconds)
                    continue;
                m_alone = p;
                break;
            }
        }
        if (best < 0)
            return;                      // it blinks where it is
        m_last[team] = best;
        at[team] = places()[best];
    }
};

#endif // TRACKHOP_H
