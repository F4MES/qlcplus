/*
  Q Light Controller Plus - TRACK
  trackrun.h

  TRACK_APP_COLOURRUN_R733 (Tobias 12-28: "en ny farve loeber gennem rummet i stedet for at klippe" - only with the colours on AUTO: "en manuelt valgt
  farve skal skifte brat, og CHASE og FADE med flere farver skal stadig virke").

  The engine changes the room's colour on a beat, as ever. For one bar from there this layer lies over it: a lamp the new colour has not come to
  yet goes on in the old one, and it comes from the DJ down through the room, lamp by lamp by its place. Only colour: whether a lamp is lit, how
  bright, its eyes, its aim and its strobe are the engine's, frame by frame.

  How it knows them: GenericFader says what the layers under it have written, just before it writes itself (preWriteData, in the universe's own
  thread). From that this one works out what it puts there in the same frame. A layer like this lies over the playbacks and under all that is
  flashed: CONTROL, FLASH and FREEZE go before it. When nothing runs there is nothing in it.

    - a lamp of red, green and blue: the hue is turned to the old or the new colour, the strength stays; white stays white (but where the look
      has white for its second colour). Over in under a third of a beat. While it runs there are two colours in the room: the look's partner comes
      on the 1 after it (one that is the old colour stays where it is)
    - a laser bar: hard. The eyes that are lit have the old colour's code until it is its turn; then they are the engine's own
    - an animation laser: hard, where the show has a code for both
*/

#ifndef TRACKRUN_H
#define TRACKRUN_H


#include <utility>
#include <QByteArray>
#include <QElapsedTimer>
#include <QMutex>
#include <QMutexLocker>
#include <QObject>
#include <QSharedPointer>
#include <QVector>
#include <algorithm>
#include <cmath>

#include "doc.h"
#include "fadechannel.h"
#include "genericfader.h"
#include "universe.h"

#define TRACK_RUN_BEATS   4.0            // a bar
#define TRACK_RUN_LAST    3.5            // the last lamp turns here
#define TRACK_RUN_SOFT    0.3            // beats a lamp of red, green and blue takes

/** When it comes to a lamp, 0 .. `last` (beats): by how far from the DJ it hangs, between the nearest and the farthest there are */
inline double trackRunTurn(double y, double first, double farthest, double last = TRACK_RUN_LAST)
{
    return farthest - first < 0.01 ? 0.0 : last * std::min(1.0, std::max(0.0, (y - first) / (farthest - first)));
}

class TrackRun
{
public:
    enum Kind { Rgb = 0, Bar, Laser };
    struct Lamp
    {
        int kind = Rgb;
        quint32 fixture = 0;
        int address = 0;                 // in the universe
        double y = 0.5;                  // 0 at the DJ .. 1 the back wall
        double turn = 0.0;               // the beat the new colour comes to it
        QVector<quint32> channels;       // red, green, blue (and white, where the lamp has it for a colour); or those that take a colour's code
        double from[3] = { 0.0, 0.0, 0.0 }, to[3] = { 0.0, 0.0, 0.0 };     // the two colours as the show has them on this lamp
        double old[3] = { 0.0, 0.0, 0.0 };       // the room's old one
        int codeFrom = 0, codeTo = 0, codeWhite = -1;
    };

    explicit TrackRun(Doc *doc) : m_doc(doc), s(new State) {}
    ~TrackRun()
    {
        stop();
        if (m_fader.isNull() == false)
            m_fader->requestDelete();
    }

    bool on() const { QMutexLocker locker(&s->lock); return s->on; }

    /** From now: `soft` = the beats a lamp takes (0: at once - between two colours that are not side by side lies a third one); `worn` = what is on the wire (a lamp that wears the new colour already keeps it) */
    void start(Universe *uni, const QByteArray &worn, QVector<Lamp> lamps, double beatMs, double soft)
    {
        stop();
        if (uni == nullptr || lamps.isEmpty() || beatMs <= 0.0)
            return;
        double first = 1.0, last = 0.0;
        for (const Lamp &l : std::as_const(lamps))
        {
            first = std::min(first, l.y);
            last = std::max(last, l.y);
        }
        for (Lamp &l : lamps)
        {
            l.turn = trackRunTurn(l.y, first, last);
            double c[3];
            std::copy(l.from, l.from + 3, l.old);
            if (l.kind == Rgb && read(l, worn, c) && alike(c, l.to) && alike(c, l.from) == false)
                std::copy(l.to, l.to + 3, l.from);
        }
        if (m_fader.isNull() || uni->faders().contains(m_fader) == false)
        {
            m_fader = uni->requestFader(Universe::Auto);
            m_fader->setBlendMode(Universe::ReplaceBlend);
            m_fader->setName(QStringLiteral("TRACK colour run"));
            const QSharedPointer<State> state = s;
            Doc *doc = m_doc;
            GenericFader *fader = m_fader.data();
            QObject::connect(fader, &GenericFader::preWriteData, fader,
                             [state, doc, fader](quint32, const QByteArray &under) { frame(state.data(), doc, fader, under); }, Qt::DirectConnection);
        }
        QMutexLocker locker(&s->lock);
        s->lamps = lamps;
        s->beatMs = beatMs;
        s->soft = soft;
        s->pale = false;
        s->clock.start();
        s->on = true;
        m_fader->setMonitoring(true);
        for (const Lamp &l : std::as_const(lamps))
            for (quint32 ch : l.channels)
                put(m_doc, m_fader.data(), l, ch, l.address + int(ch) < worn.size() ? uchar(worn.at(l.address + int(ch))) : 0);
    }

    /** The look's second colour is white: then white is a colour like the others, else it is a hit and stays */
    void pale(bool on) { QMutexLocker locker(&s->lock); s->pale = on; }

    void stop()
    {
        QMutexLocker locker(&s->lock);
        s->on = false;
        s->lamps.clear();
        if (m_fader.isNull())
            return;
        m_fader->setMonitoring(false);
        m_fader->removeAll();
    }

private:
    struct State
    {
        QMutex lock;
        bool on = false, pale = false;
        double beatMs = 500.0, soft = TRACK_RUN_SOFT;
        QElapsedTimer clock;
        QVector<Lamp> lamps;
    };
    Doc *m_doc;
    QSharedPointer<State> s;             // (the universe's thread may be in the middle of a frame when the engine goes)
    QSharedPointer<GenericFader> m_fader;

    static bool read(const Lamp &l, const QByteArray &data, double *c)
    {
        for (int i = 0; i < 3; i++)
        {
            const int at = l.address + int(l.channels.value(i));
            if (at >= data.size())
                return false;
            c[i] = double(uchar(data.at(at)));
        }
        return true;
    }
    /** The same hue, whatever the strength */
    static bool alike(const double *a, const double *b)
    {
        const double aa = a[0] * a[0] + a[1] * a[1] + a[2] * a[2], bb = b[0] * b[0] + b[1] * b[1] + b[2] * b[2];
        return aa > 0.0 && bb > 0.0 && (a[0] * b[0] + a[1] * b[1] + a[2] * b[2]) / std::sqrt(aa * bb) > 0.995;
    }
    /** What stands there, in the colour `want`: as strong as it is of `is` (the engine's own), and the white in it stays */
    static void paint(const double *c, const double *is, const double *want, bool pale, double *out)
    {
        const double high = std::max(c[0], std::max(c[1], c[2])), low = std::min(c[0], std::min(c[1], c[2]));
        const double isLow = std::min(is[0], std::min(is[1], is[2])), span = std::max(is[0], std::max(is[1], is[2])) - isLow;
        std::copy(c, c + 3, out);
        if (high <= 0.0 || span <= 0.0 || alike(c, want) || (high - low < 0.15 * high && pale == false))
            return;                      // dark, white, or that colour already
        if (high - low < 0.15 * high)
        {
            for (int i = 0; i < 3; i++)
                out[i] = want[i] * high / 255.0;
            return;
        }
        const double part = std::min(1.0, (high - low) / span), white = std::max(0.0, low - isLow * part);
        for (int i = 0; i < 3; i++)
            out[i] = std::min(255.0, white + want[i] * part);
    }

    static void put(Doc *doc, GenericFader *fader, const Lamp &l, quint32 channel, uchar value)
    {
        fader->updateChannel(doc, nullptr, l.fixture, channel, [value](FadeChannel &fc) {
            fc.setStart(value);
            fc.setCurrent(value);
            fc.setTarget(value);
            fc.setElapsed(0);
            fc.setReady(false);
            fc.setFadeTime(0);
        });
    }

    static void frame(State *s, Doc *doc, GenericFader *fader, const QByteArray &under)
    {
        QMutexLocker locker(&s->lock);
        if (s->on == false)
            return;
        const double at = double(s->clock.nsecsElapsed()) / 1e6 / s->beatMs;
        const bool over = at >= TRACK_RUN_BEATS + 2.0;       // (the deck stands still: nobody has said that the bar is over)
        for (const Lamp &l : std::as_const(s->lamps))
        {
            if (l.kind == Rgb)
            {
                double c[3], a[3], b[3];
                if (read(l, under, c) == false)
                    continue;
                const double come = s->soft > 0.0 ? std::min(1.0, std::max(0.0, (at - l.turn) / s->soft)) : (at >= l.turn ? 1.0 : 0.0);
                const int whiteAt = l.channels.size() > 3 ? l.address + int(l.channels.at(3)) : -1;
                const double white = whiteAt >= 0 && whiteAt < under.size() ? double(uchar(under.at(whiteAt))) : 0.0;
                if (s->pale && white > 0.0 && c[0] + c[1] + c[2] <= 0.0 && over == false)
                {
                    // the look's second colour is white, and this lamp has it from its white one: the old colour until it is its turn
                    for (int i = 0; i < 3; i++)
                        put(doc, fader, l, l.channels.at(i), uchar(std::lround(l.from[i] * white / 255.0 * (1.0 - come))));
                    put(doc, fader, l, l.channels.at(3), uchar(std::lround(white * come)));
                    continue;
                }
                if (whiteAt >= 0)
                    put(doc, fader, l, l.channels.at(3), uchar(std::lround(white)));
                paint(c, l.to, l.from, s->pale, a);
                if (alike(c, l.old))
                    std::copy(c, c + 3, b);          // the old colour is the new one's partner here: it has nothing to turn to
                else
                    paint(c, l.to, l.to, s->pale, b);
                for (int i = 0; i < 3; i++)
                    put(doc, fader, l, l.channels.at(i), uchar(std::lround(over ? c[i] : a[i] + (b[i] - a[i]) * come)));
                continue;
            }
            for (quint32 ch : l.channels)
            {
                const int where = l.address + int(ch), code = where < under.size() ? int(uchar(under.at(where))) : 0;
                const bool old = at < l.turn && code > 0 && code != l.codeWhite && (l.kind == Bar || code == l.codeTo);
                put(doc, fader, l, ch, uchar(old ? l.codeFrom : code));
            }
        }
    }
};

#endif // TRACKRUN_H
