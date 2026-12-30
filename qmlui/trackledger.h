/*
  Q Light Controller Plus - TRACK
  trackledger.h: the end of trackengine.cpp (TRACK_APP_LEVELSLOG_R735)

  Tobias 12-30: "Kan du evt logge i "SEND TO CLAUDE" hvordan lys-niveauerne staar i loebet af aftenen?"
  lightlevels-<date>.csv beside the tracklog of the same date, and in the same zip: a row a bar while the show runs, one every 2 s where no bar comes. His faders as they
  stand, and what each lamp type really gave after all of them: the dimmers as they go out on the wire, read 25 times a second on this thread (some 25 bytes).
  The rows wait in memory and are written every 10 s, never on a beat's own time. No titles: the tracklog has them, beat and time join the two.
*/

#ifndef TRACKLEDGER_H
#define TRACKLEDGER_H

int TrackEngine::r735Type(const QString &key) const
{
    // bars, strobe lamps, heads, Minis, animation laser
    const TrackGroup &g = m_groups.value(key);
    return g.patternDevice ? 4 : g.lasers ? 0 : g.strobes ? 1 : smallWash(key) ? 3 : 2;
}

void TrackEngine::r735LedgerOn(bool showOn)
{
    // (every 200 ms: closingTick())
    R735Ledger &l = m_r735Ledger;
    const bool on = showOn && m_logEnabled && m_testTrack == false && m_doc != nullptr;
    if (l.timer == nullptr && on)
    {
        l.timer = new QTimer(this);
        l.timer->setTimerType(Qt::PreciseTimer);
        l.timer->setInterval(40);
        connect(l.timer, &QTimer::timeout, this, [this]() { r735LedgerTick(); });
    }
    if (l.timer == nullptr || on == l.timer->isActive())
        return;
    if (on)
    {
        l.clear();
        l.since = l.wrote = m_clock.elapsed();
        l.barAt = -100000;
        l.timer->start();
    }
    else
    {
        l.timer->stop();
        r735LedgerWrite();
    }
}

void TrackEngine::r735LedgerTick()
{
    R735Ledger &l = m_r735Ledger;
    if (m_docTimer.isActive() || m_doc->inputOutputMap() == nullptr)
        return;
    const QList<Universe *> all = m_doc->inputOutputMap()->universes();
    if (l.lamps.isEmpty() || l.lampsAt < 0 || m_clock.elapsed() - l.lampsAt > 30000)
    {
        l.lamps.clear();                 // (every half minute: the show file may be another)
        l.lampsAt = m_clock.elapsed();
        foreach (const QString &key, m_groupOrder)
            foreach (quint32 id, m_groups.value(key).fixtures)
            {
                Fixture *fxi = m_doc->fixture(id);
                const quint32 ch = fxi == nullptr ? QLCChannel::invalid() : dimmerChannel(fxi);
                if (ch != QLCChannel::invalid())
                    l.lamps << R735Ledger::Lamp{ r735Type(key), int(fxi->universe()), int(fxi->address() + ch) };
            }
        l.count.fill(0, 5);
        for (const R735Ledger::Lamp &one : std::as_const(l.lamps))
            l.count[one.type]++;
        l.light.fill(0.0, 5);
        l.lit.fill(0.0, 5);
        l.ticks = 0.0;
    }
    const qint64 now = m_clock.elapsed();
    const double stood = double(qBound(qint64(1), now - l.tickAt, qint64(200)));
    l.tickAt = now;
    for (const R735Ledger::Lamp &one : std::as_const(l.lamps))
    {
        if (one.universe >= int(all.count()) || all.at(one.universe) == nullptr)
            continue;
        const int out = int(uchar(all.at(one.universe)->postGMValue(one.address)));
        l.light[one.type] += stood * out / 255.0;
        l.lit[one.type] += out > 5 ? stood : 0.0;
    }
    l.ticks += stood;
    if (now - l.since < 2000 || now - l.barAt < 4000)
        return;                          // the bars come: r735LedgerBar()
    r735LedgerRow();
}

void TrackEngine::r735LedgerBar(int beatInBar)
{
    R735Ledger &l = m_r735Ledger;
    if (l.timer == nullptr || l.timer->isActive() == false || beatInBar != 0)
        return;
    const qint64 now = m_clock.elapsed();
    l.barAt = now;
    if (now - l.since > 600)
        r735LedgerRow();                 // (the bar that has gone)
}

void TrackEngine::r735LedgerRow()
{
    R735Ledger &l = m_r735Ledger;
    const qint64 now = m_clock.elapsed();
    if (l.ticks > 0.0 && l.count.count() == 5)
    {
        const auto pc = [](double v) { return QString::number(100.0 * v, 'f', 1); };
        const bool plays = now - l.barAt < 4000;
        QStringList row;
        row << QDateTime::currentDateTime().toString(Qt::ISODate) << (plays ? QString::number(l.beat) : QString()) << (plays ? l.section : QString())
            << pc(m_faderNow) << pc(masterOut());
        double trims[5] = { -1.0, -1.0, -1.0, -1.0, -1.0 };
        foreach (const QString &key, m_groupOrder)
            if (trims[r735Type(key)] < 0.0)
                trims[r735Type(key)] = trimOf(key);
        double room = 0.0;
        for (int t = 0; t < 5; t++)
            row << (trims[t] < 0.0 ? QString() : pc(trims[t]));
        for (int t = 0; t < 5; t++)
        {
            const double light = l.count.at(t) > 0 ? l.light.at(t) / l.ticks / l.count.at(t) : 0.0;
            row << pc(light) << QString::number(l.lit.at(t) / l.ticks, 'f', 1);
            room += light * TrackEnsemble::weight(t == 4 ? int(TrackEnsemble::Bars) : t);
        }
        const double song = plays ? r735Music(l.beat, l.beat + 4) : -1.0;
        QStringList his;
        if (lightsOut())
            his << QStringLiteral("BLACKOUT");
        if (hold())
            his << QStringLiteral("HOLD");
        if (m_r707On)
            his << QStringLiteral("SOLO");
        if (m_groupOff.isEmpty() == false)
            his << QStringLiteral("OFF");
        if (r711Over())
            his << QStringLiteral("CONTROL");
        if (m_hitKind != 0)
            his << QStringLiteral("DROPHIT");
        if (m_startScene)
            his << QStringLiteral("START");
        if (m_lastStage != 0)
            his << QStringLiteral("LAST");
        row << pc(room) << (song < 0.0 ? QString() : pc(song)) << (plays && m_r734.live ? (m_r734.both ? QStringLiteral("both") : m_r734.duty == 2 ? QStringLiteral("strobes")
                                                                                             : QStringLiteral("bars")) : QString())
            << (m_r735.on ? QStringLiteral("1") : QStringLiteral("0")) << his.join(QLatin1Char('+'));
        l.rows += row.join(QLatin1Char(',')) + QLatin1Char('\n');
    }
    l.light.fill(0.0, 5);
    l.lit.fill(0.0, 5);
    l.ticks = 0.0;
    l.since = now;
    l.beat = m_curBeat;
    l.section = m_lastState;
    if (now - l.wrote >= 10000)
        QTimer::singleShot(120, this, [this]() { r735LedgerWrite(); });  // (between two beats)
}

void TrackEngine::r735LedgerWrite()
{
    R735Ledger &l = m_r735Ledger;
    if (l.rows.isEmpty())
        return;
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + QDir::separator() + QStringLiteral("QLC+");
    QDir().mkpath(dir);
    QFile file(dir + QDir::separator() + QStringLiteral("lightlevels-") + QDate::currentDate().toString(QStringLiteral("yyyyMMdd")) + QStringLiteral(".csv"));
    l.wrote = m_clock.elapsed();
    if (file.open(QIODevice::Append | QIODevice::Text) == false)
    {
        if (l.rows.size() > 400000)
            l.rows.clear();              // (Excel has it: the rows wait, not for ever)
        return;
    }
    if (file.size() == 0)
        file.write("time,beat,section,energy,master,fader_bars,fader_strobes,fader_heads,fader_minis,fader_anilaser,bars,bars_lit,strobes,strobes_lit,heads,heads_lit,"
                   "minis,minis_lit,anilaser,anilaser_lit,room,music,leads,harmony,his\n");
    file.write(l.rows.toUtf8());
    l.rows.clear();
}

#endif // TRACKLEDGER_H
