// trackcolours.h: TRACK_APP_COLOURS_R733 (Tobias 12-28: "farve skal passe sammen hele vejen igennem ... ikke bare random farver sammen ...
// det maa ikke ligne et cirkus ... kun paa laser-bars er det tilladt"). The pairs themselves are engineMixesWith(); this is what lies between
// two colours when a lamp fades from the one to the other. No Qt here but the types.
#ifndef TRACKCOLOURS_H
#define TRACKCOLOURS_H

#include <QString>

struct TrackColours
{
    static int place(const QString &colour)              // round the circle: orange 0, red, magenta, blue, cyan, green 5; -1 = not on it
    {
        static const char *const names[] = { "orange", "red", "magenta", "blue", "cyan", "green" };
        for (int i = 0; i < 6; i++)
            if (colour == QLatin1String(names[i]))
                return i;
        return -1;
    }

    /** A slow fade between the two shows them and nothing else: side by side on the circle, or one of them white. Red to blue goes
     *  through magenta, orange to blue through a dull purple, cyan to magenta through grey, red to green through yellow */
    static bool blends(const QString &a, const QString &b)
    {
        if (a == b || a == QLatin1String("white") || b == QLatin1String("white"))
            return true;
        const int x = place(a), y = place(b);
        return x < 0 || y < 0 || x - y == 1 || y - x == 1;
    }

    /** Four levels (red, green, blue, white) of a lamp that is lit: is it another colour, whatever its strength? */
    static bool other(const int was[4], const int will[4])
    {
        int a = 0, b = 0;
        for (int i = 0; i < 4; i++)
        {
            a = was[i] > a ? was[i] : a;
            b = will[i] > b ? will[i] : b;
        }
        if (a < 6 || b < 1)
            return false;                                // it comes from the dark, in its own colour
        for (int i = 0; i < 4; i++)
        {
            const double d = double(was[i]) / a - double(will[i]) / b;
            if (d > 0.12 || d < -0.12)
                return true;
        }
        return false;
    }
};

#endif
