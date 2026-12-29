/*
  Q Light Controller Plus
  trackcontrolgames.h

  TRACK_APP_GAMES_R733: the GAMES' side of TrackControl (the end of trackcontrol3.cpp, and only there). The games are trackpong.h and trackgames.h; here
  one is opened (the QR code is up, the show plays on), begins when both ends have somebody or he says so, and ends; the players sit down, the desk's
  fingers play, and two colours are picked for them.

  It asks for no deck and no track, as MIDNIGHT: the show is on, that is all. What ends it: the last point, its key again (his phone's or the
  desk's), four minutes, everybody gone for ten seconds, SHOW OFF, LAST TRACK, the closing, MIDNIGHT, the gold, the start scene - and New Year's
  night, from four minutes before the bells: the count is never kept waiting for a ball.

  Licensed under the Apache License, Version 2.0 (the "License"), as the rest of QLC+: http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TRACKCONTROLGAMES_H
#define TRACKCONTROLGAMES_H


#include <cmath>
#include <string>
#include <QDateTime>

#include "trackguest.h"

#define GAME_OPEN_MS        180000   // nobody has come: the code is away again
#define GAME_BOTH_MS        1200     // both are there: so long until it begins

namespace
{
bool gameNewYear()
{
    const QDateTime t = QDateTime::currentDateTime();
    const int minute = 60 * t.time().hour() + t.time().minute();
    return (t.date().month() == 12 && t.date().day() == 31 && minute >= 23 * 60 + 56) || (t.date().month() == 1 && t.date().day() == 1 && minute < 2);
}
const char *const gameNames[] = { "PONG", "BOMB", "DUEL" };
}

QStringList TrackControl::games() const
{
    QStringList out;
    if (handKeys(false).contains(QLatin1String("GAMES")) && LIVE_SOON("pong.on") > 0.5)
        for (const char *name : gameNames)
            out << QLatin1String(name);
    return out;
}

TrackGame *TrackControl::game() const
{
    return m_hands.isNull() || m_game.isEmpty() ? nullptr : dynamic_cast<TrackGame *>(m_hands->set.play(m_game.toStdString()));
}

bool TrackControl::gameRuns() const { return game() != nullptr && game()->runs(); }

bool TrackControl::gameReady() const
{
    return LIVE_SOON("pong.on") > 0.5 && countReady() && counted() == false && e->m_startScene == false && e->r730Runs() == false && e->m_closingDim >= 1.0
        && gameNewYear() == false;
}

bool TrackControl::gameStays(const QString &why) const
{
    // stop(): the deck stands, another track, no track: the game has a beat of its own
    return gameRuns() && countReady() && (why == QLatin1String("track") || why == QLatin1String("idle") || why == QLatin1String("show"));
}

void TrackControl::gameOpen(const QString &name)
{
    if (e->m_doc == nullptr || lamps() == false)
        return;
    clock3(e->m_clock.elapsed());
    if (name.isEmpty() || gameRuns())
    {
        // (over on the 1; the same again: at once. While only the code is up: away with it)
        if (gameRuns() && name.isEmpty())
            m_hands->set.give(m_game.toStdString());
        else if (gameRuns() == false && game() != nullptr)
        {
            game()->stop();
            m_game.clear();
            TrackGuests::self().close();
        }
    }
    else if (games().contains(name) && gameReady())
    {
        if (game() != nullptr)
            game()->stop();
        m_game = name;
        m_gameMs = e->m_clock.elapsed();
        m_gameFull = -1;
        m_gameDown.clear();
        gameHues(game());
        TrackGuests::self().open();
        log(QStringLiteral("hand:game-open:") + name);
    }
    said3();
    frame();
    tell(true);
    tell(false);
}

void TrackControl::gameGo()
{
    TrackGame *p = game();
    if (p == nullptr || p->runs() || gameReady() == false)
        return;
    clock3(e->m_clock.elapsed());
    if (handBegins(p))
    {
        p->begin(m_hands->set.begins(p));
        m_hands->set.said(p);
        m_hands->set.choose(std::string());
    }
    said3();
    frame();
    tell(true);
    tell(false);
}

void TrackControl::gameHues(TrackGame *p) const
{
    // two that go together (engineMixesWith()) and that nobody takes for each other across a room. The one that is the room's now is among them; two
    // tiles of his that are such a pair are it. (BOMB: not orange, that is the bomb)
    static const char *const pairs[][2] = { { "red", "blue" }, { "orange", "blue" }, { "magenta", "cyan" }, { "magenta", "blue" }, { "green", "cyan" }, { "red", "magenta" } };
    const QStringList his = e->m_overrideSet;
    const QString room = roomHue(false);
    int best = 0, most = -1;
    for (int i = 0; i < int(sizeof(pairs) / sizeof(pairs[0])); i++)
    {
        const QString a = QLatin1String(pairs[i][0]), b = QLatin1String(pairs[i][1]);
        if (TrackEngine::r711Pairs(a).contains(b) == false && TrackEngine::r711Pairs(b).contains(a) == false)
            continue;
        bool made = TrackEngine::r711Banned(a) == false && TrackEngine::r711Banned(b) == false && (m_game != QLatin1String("BOMB") || i != 1);
        for (const Lamp &l : m_lamps)
            made = made && (l.kind == Laser || (e->colourFunction(l.group, a) != Function::invalidId() && e->colourFunction(l.group, b) != Function::invalidId()));
        if (made == false)
            continue;
        const int good = (his.contains(a) && his.contains(b) ? 100 : 0) + (room == a || room == b ? 50 : 0) - i;
        if (most < 0 || good > most)
        {
            most = qMax(0, good);
            best = i;
        }
    }
    const bool turned = room == QLatin1String(pairs[best][1]);           // the DJ's end has the room's colour
    p->hues[0] = pairs[best][turned ? 1 : 0];
    p->hues[1] = pairs[best][turned ? 0 : 1];
}

QString TrackControl::gameHue(int side) const { return game() != nullptr ? QString::fromStdString(game()->hues[side]) : roomHue(false); }

QVariantMap TrackControl::gameMarks() const
{
    QVariantMap out;
    TrackGame *p = game();
    if (p == nullptr)
        return out;
    const_cast<TrackControl *>(this)->clock3(e->m_clock.elapsed());
    TrackHandMarks m;
    p->marks(m_hands->set.look(p), &m);
    out = marksMap(m);
    out.insert(QStringLiteral("name"), m_game);
    out.insert(QStringLiteral("back"), p->back >= 0.0 ? 1 : 0);
    if (p->runs() == false)
        out.insert(QStringLiteral("state"), QStringLiteral("open"));
    return out;
}

/* ---- the players ---- */

int TrackControl::gameSits(const QString &who) { return game() != nullptr ? game()->sits(who.toStdString(), qreal(e->m_clock.elapsed()) / 1000.0) : -1; }

void TrackControl::gameDoes(const QString &who, qreal x, int act)
{
    TrackGame *p = game();
    if (p == nullptr)
        return;
    if (act == 0)
        return p->phone(who.toStdString(), std::isfinite(x) ? x : -1.0, qreal(e->m_clock.elapsed()) / 1000.0);
    p->phone(who.toStdString(), -1.0, qreal(e->m_clock.elapsed()) / 1000.0);
    if (p->runs() == false)
        return;
    clock3(e->m_clock.elapsed());
    const double back = p->back;                             // (begins() forgets that it was given back)
    p->acts(who.toStdString(), std::isfinite(x) ? int(qBound(-1.0, x, 60000.0)) : 0, m_hands->set.begins(p));
    p->back = back;
    m_hands->set.said(p);
    said3();
}

void TrackControl::gameLeaves(const QString &who)
{
    if (game() != nullptr)
        game()->leaves(who.toStdString());
}

void TrackControl::gameFinger(int id, int phase, qreal x, qreal y)
{
    TrackGame *p = game();
    if (p == nullptr || p->runs() == false)
        return;
    const qreal now = qreal(e->m_clock.elapsed()) / 1000.0;
    if (phase >= 2)
    {
        p->deskOff(id);
        m_gameDown.remove(id);
        return;
    }
    if (phase == 1 && p->deskHas(id) == false)
        return;
    p->desk(id, x, y, now);
    if (phase == 0)
        m_gameDown.insert(id, y);
    const int side = p->deskSide(id);
    // BOMB: a stroke away from his end. DUEL: at the touch
    const bool threw = m_game == QLatin1String("BOMB") && m_gameDown.contains(id) && (side == 0 ? y - m_gameDown.value(id) : m_gameDown.value(id) - y) > 0.06;
    if (threw || (m_game == QLatin1String("DUEL") && phase == 0))
    {
        if (threw)
            m_gameDown.remove(id);
        clock3(e->m_clock.elapsed());
        const double back = p->back;
        p->act(m_hands->set.begins(p), side, -2);
        p->back = back;
        m_hands->set.said(p);
        said3();
    }
}

void TrackControl::gameWatch()
{
    // closingTick(), five times a second, and every frame
    TrackGame *p = game();
    if (p == nullptr)
        return;
    const qint64 now = e->m_clock.elapsed();
    const bool can = gameReady();
    if (p->runs())
    {
        m_gameMs = -1;
        if (p->back < 0.0 && can == false)
        {
            log(QStringLiteral("hand:game:closed"));
            m_hands->set.give(p->name());
            said3();
        }
        return;
    }
    const bool over = m_gameMs < 0;                          // it has run, and has come to its end
    if (over || can == false || now - m_gameMs > GAME_OPEN_MS)
    {
        p->stop();
        m_game.clear();
        TrackGuests::self().close();                         // (a guest's key dies with the game)
        tell(true);
        tell(false);
        return;
    }
    const bool both = p->plays(0, qreal(now) / 1000.0) == TrackGame::Phone && p->plays(1, qreal(now) / 1000.0) == TrackGame::Phone;
    if (both == false)
        m_gameFull = -1;
    else if (m_gameFull < 0)
        m_gameFull = now;
    else if (now - m_gameFull > GAME_BOTH_MS)
        gameGo();
}

QStringList TrackEngine::controlGames() const { return m_control->games(); }
QVariantMap TrackEngine::controlGame() const { return m_control->gameMarks(); }
QVariantMap TrackEngine::controlGuest() const { return m_control->gameMarks().isEmpty() ? QVariantMap() : TrackGuests::self().card(); }
void TrackEngine::controlGameOpen(const QString &name) { m_control->gameOpen(name); }
void TrackEngine::controlGameGo() { m_control->gameGo(); }
int TrackEngine::controlGameSit(const QString &who) { return m_control->gameSits(who); }
void TrackEngine::controlGameDo(const QString &who, qreal x, int act) { m_control->gameDoes(who, x, act); }
void TrackEngine::controlGameLeave(const QString &who) { m_control->gameLeaves(who); }

#endif // TRACKCONTROLGAMES_H
