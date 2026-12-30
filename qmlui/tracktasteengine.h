/*
  Q Light Controller Plus - TRACK
  tracktasteengine.h: the end of trackengine.cpp (TRACK_APP_TASTE_R743). tracktaste.h says what it is; here is what is lit, the votes and the settings.

  r743Taste(kind, name)   the weight of one thing in the draw it is in (1 without votes, and while the ratings are switched off)
  r743Weighs(...)         the same for a deck of whole numbers: untouched while nothing of its kind has a vote, so the light is the same to the byte
    sig:draw-taste:<+1|-1|next>:<key>=<weight>,...
*/
#ifndef TRACKTASTEENGINE_H
#define TRACKTASTEENGINE_H

#define TRACK_TASTE_KEY   QStringLiteral("trackengine/draw-taste")
#define TRACK_TASTE_NIGHT QStringLiteral("trackengine/draw-taste-night")

void TrackEngine::r743Load() const
{
    if (m_r743Loaded)
        return;
    m_r743Loaded = true;
    const auto takes = [this](const QString &key, const QString &votes) {
        TrackTaste t;
        t.up = votes.section(QLatin1Char('|'), 0, 0).toDouble();
        t.down = votes.section(QLatin1Char('|'), 1, 1).toDouble();
        if (std::isfinite(t.up) && std::isfinite(t.down) && t.up >= 0.0 && t.down >= 0.0 && t.up + t.down <= TrackTaste::Most + 1.0 && t.gone() == false)
            m_r743Votes.insert(key, t);
    };
    const QVariantMap raw = QSettings().value(TRACK_TASTE_KEY).toMap();
    for (auto it = raw.constBegin(); it != raw.constEnd(); ++it)
        takes(it.key(), it.value().toString());
    static const QStringList tests = qEnvironmentVariable("QLC_TRACK_TASTE").split(QLatin1Char(';'), Qt::SkipEmptyParts);      // (the simulator's: "show/hop=9|0;bar/clump=0|9")
    for (const QString &one : tests)
        takes(one.section(QLatin1Char('='), 0, 0), one.section(QLatin1Char('='), 1, 1));
}

void TrackEngine::r743Save() const
{
    QVariantMap out;
    for (auto it = m_r743Votes.constBegin(); it != m_r743Votes.constEnd(); ++it)
        out.insert(it.key(), QString::number(it.value().up, 'f', 3) + QLatin1Char('|') + QString::number(it.value().down, 'f', 3));
    QSettings().setValue(TRACK_TASTE_KEY, out);
}

double TrackEngine::r743Taste(const char *kind, const char *name) const
{
    r743Load();
    if (m_ratingOn == false || m_r743Votes.isEmpty())
        return 1.0;
    return m_r743Votes.value(QLatin1String(kind) + QLatin1Char('/') + QLatin1String(name)).weight(LIVE("taste.strength"));
}

int TrackEngine::r743Weighs(const char *kind, const char *name, int weight) const
{
    r743Load();
    if (weight <= 0 || m_ratingOn == false || m_r743Votes.isEmpty())
        return weight;
    const QString pre = QLatin1String(kind) + QLatin1Char('/');
    const auto first = m_r743Votes.lowerBound(pre);
    if (first == m_r743Votes.constEnd() || first.key().startsWith(pre) == false)
        return weight;                   // (nothing of this kind has a vote: the old draw exactly)
    return qMax(1, qRound(double(weight) * TrackTaste::Steps * r743Taste(kind, name)));
}

QByteArray TrackEngine::r743Bar(int what)
{
    // r728Draw's number: the figure, and in the thousands whether it pumps, runs or stands
    static const char *const does[4] = { "", "pump-", "", "still-" };
    return what == 0 ? QByteArray("own") : QByteArray(does[qBound(0, what / 1000, 3)]) + TrackBars::name(what % 1000);
}

QList<QPair<QString, QString> > TrackEngine::r743Stage() const
{
    // what the engine drew itself and is LIT now, with the lamp group it is on. Not where it is his: a look of his, SOLO, CONTROL, a flash, a mix
    QList<QPair<QString, QString> > is;
    if (m_fullAuto == false || m_blackout || m_flash || m_mixing || m_override.isEmpty() == false || m_testTrack || m_r707On || r711Over()
        || savedActive() || m_lastState.isEmpty())
        return is;
    const auto lit = [this](const QString &key) { return key.isEmpty() == false && m_cast.contains(key) && m_r743Dark.contains(key) == false && r734Rests(key) == false; };
    const auto put = [&is](const char *kind, const QByteArray &name, const QString &group) {
        if (name.isEmpty() == false)
            is << qMakePair(QLatin1String(kind) + QLatin1Char('/') + QString::fromLatin1(name), group);
    };
    if (r729On() && lit(m_r712Group) && m_r729.id != TrackShow::March)       // (along the floor to the DJ: one draw with the climb, which is not weighed)
        put(m_r729.id == TrackShow::Orbit ? "build" : trackShowLands(m_r729.id) ? "build" : "show",
            m_r729.id == TrackShow::Orbit ? QByteArray("ball") : QByteArray(trackShowName(m_r729.id)), m_r712Group);
    const QString bars = r730WaysKey();
    if (lit(bars))
    {
        if (m_r509BarsMode == 1)
            put("build", "count", bars);
        else
        {
            const R728Bars b = m_r728.value(bars);
            if (b.form == false && b.last >= 0 && (b.prog ? b.last == 0 : b.figure == b.last % 1000))
                put("bar", r743Bar(b.last), bars);
        }
        const int way = m_r730Pick.way;
        if (way >= 0 && way < TrackBarWays::Own && m_r730Pick.big == false && m_r730Table.line[way].often > 0.0)
            put("way", m_r730Table.line[way].name, bars);
    }
    const QString lamps = m_r734.strobes;
    if (lamps.isEmpty() == false && m_r734.takes && m_r734.lit && lit(lamps) && m_r734.figure > TrackDuet::None)
        put("strobe", TrackDuet::name(m_r734.figure), lamps);
    if (lamps.isEmpty() == false && m_r738.runs && m_r738.drawn && m_r738.ones.isEmpty() == false)
        put("break", "breath", lamps);
    if (m_r734.open && m_r734.kind == 3 && m_r734.lands == false && m_r734.pin == 0 && m_r734.rests.isEmpty() == false)
    {
        const QString leads = m_r734.duty == 2 ? lamps : m_r734.bars;
        if (lit(leads))
            put("lead", m_r734.duty == 2 ? "strobes" : "bars", leads);
    }
    return is;
}

QMap<QString, double> TrackEngine::r743Vote(int verdict, const QString &group, bool next)
{
    // a plain thumb is shared by all of them, an aimed one by the group's own. What NEXT took is given back by UNDO: it is returned
    QMap<QString, double> took;
    if (m_testTrack || m_r707On || r711Over())
        return took;
    const QList<QPair<QString, QString> > stage = m_verdictMs >= 0 && m_clock.elapsed() - m_verdictMs <= 20000 ? m_r743Point : r743Stage();
    QStringList keys, said;
    for (const auto &one : stage)
        if ((group.isEmpty() || one.second == group) && keys.contains(one.first) == false)
            keys << one.first;
    if (keys.isEmpty())
        return took;
    r743Load();
    const double each = (next ? TrackTaste::Next : group.isEmpty() ? 1.0 : TrackTaste::Aimed) / double(keys.count());
    for (const QString &key : std::as_const(keys))
    {
        TrackTaste &t = m_r743Votes[key];
        if (next == false || t.weight(1.0) > TrackTaste::NextLeast)
        {
            t.vote(verdict >= 0, each);
            took.insert(key, each);
        }
        said << key + QLatin1Char('=') + QString::number(t.weight(1.0), 'f', 2);
    }
    r743Save();
    logSignal(QStringLiteral("sig:draw-taste:") + (next ? QStringLiteral("next") : verdict >= 0 ? QStringLiteral("+1") : QStringLiteral("-1"))
              + QLatin1Char(':') + said.join(QLatin1Char(',')));
    return took;
}

void TrackEngine::r743Undo()
{
    r743Load();
    for (auto it = m_r743Next.constBegin(); it != m_r743Next.constEnd(); ++it)
    {
        const auto at = m_r743Votes.find(it.key());
        if (at == m_r743Votes.end())
            continue;
        at.value().down = qMax(0.0, at.value().down - it.value());
        if (at.value().gone())
            m_r743Votes.erase(at);
    }
    if (m_r743Next.isEmpty() == false)
        r743Save();
    m_r743Next.clear();
}

void TrackEngine::r743Night()
{
    // once a night he plays, on its first new track (a night runs to noon, as the other tastes')
    if (m_testTrack)
        return;
    const QString night = QDateTime::currentDateTime().addSecs(-12 * 3600).date().toString(Qt::ISODate);
    QSettings settings;
    const QString last = settings.value(TRACK_TASTE_NIGHT).toString();
    if (last == night)
        return;
    settings.setValue(TRACK_TASTE_NIGHT, night);
    r743Load();
    if (last.isEmpty() || m_r743Votes.isEmpty())
        return;
    for (auto it = m_r743Votes.begin(); it != m_r743Votes.end(); )
    {
        it.value().night();
        if (it.value().gone())
            it = m_r743Votes.erase(it);
        else
            ++it;
    }
    r743Save();
}

void TrackEngine::r743Reset()
{
    m_r743Loaded = true;
    m_r743Votes.clear();
    m_r743Next.clear();
    r743Save();
}

#endif
