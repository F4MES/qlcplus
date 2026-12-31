// trackliveengine.h: TRACK_APP_LIVE_R732, the engine's side of tracklive.h. Included once, at the end of trackengine.cpp.
// A new number is taken over on the 1 of a bar, before anything of that beat is drawn: what runs is never cut, the next draw has it. Where it is a pace or a
// depth it begins at the top of a pump, so nothing jumps; the laser bars' mirrors have an ease of their own (trackbarways.h).
#ifndef TRACKLIVEENGINE_H
#define TRACKLIVEENGINE_H

void TrackEngine::r730Live(int beat, int beatInBar)
{
    TrackLive::Numbers &n = TrackLive::numbers();
    static QList<QByteArray> tests = qgetenv("QLC_TRACK_LIVE").split(';');       // (the simulator's: "bars.speed=0.3;bars.kick=0@200")
    for (qsizetype k = 0; k < tests.count() && beatInBar == 0; k++)
    {
        const QList<QByteArray> one = tests.at(k).trimmed().split('='), value = one.value(1).split('@');
        const int i = TrackLive::find(one.first().constData());
        if (one.count() == 2 && value.count() > 1 && beat < value.at(1).toInt())
            continue;
        if (TrackLive::fits(i, value.first().toDouble()))
        {
            n.want[i].store(value.first().toDouble());
            n.fresh.store(true);
        }
        tests.removeAt(k--);
    }
    if (beatInBar != 0 || n.fresh.exchange(false) == false)
        return;
    const int pace = r730Speed();
    bool any = false;
    for (int i = 0; i < TrackLive::Count; i++)
    {
        const double want = n.want[i].load(), was = n.now[i].load();
        any = any || std::isnan(want) == false;
        if ((std::isnan(want) && std::isnan(was)) || std::fabs(want - was) < 1e-12)
            continue;
        n.now[i].store(want);
        logSignal(QStringLiteral("sig:live:%1:%2@%3").arg(QString::fromLatin1(trackLiveRows[i].name),
                                                        std::isnan(want) ? QStringLiteral("as-built") : QString::number(want)).arg(beat));
    }
    n.any.store(any);
#ifdef TRACKBARWAYS_H
    // the list of the bars' movements, each as built where nobody has said anything
    m_r730Table = TrackBarWays::Table();
    for (TrackBarWays::Line &line : m_r730Table.line)
    {
        const QByteArray name = QByteArray("bars.") + line.name;
        line.on = TrackLive::value(TrackLive::find((name + ".on").constData()), line.on ? 1.0 : 0.0) > 0.5;
        line.from = TrackLive::value(TrackLive::find((name + ".from").constData()), line.from);
        line.to = TrackLive::value(TrackLive::find((name + ".to").constData()), line.to);
        line.often = TrackLive::value(TrackLive::find((name + ".often").constData()), line.often);
    }
#endif
    if (r730Speed() != pace)
    {
        // as his SPEED: a chase that runs keeps its old step until it begins again
        foreach (const QString &slot, m_active.keys())
        {
            if (slot.startsWith(QStringLiteral("mot:")) == false)
                continue;
            stopSlot(slot, true);
            const QString group = slotGroup(slot);
            if (m_motionDim.remove(group))
                setDimmer(group, m_moveLevel.value(group, 0.0));
        }
    }
}

// his SPEED, or where he has not touched it the pace all chases are asked for
int TrackEngine::r730Speed() const { return m_speed != 0 ? m_speed : int(LIVE("chase.pace")); }

// how much of a pump's way down is left of it
qreal TrackEngine::r730Pump(const QString &group, qreal light) const
{
    if (light >= 1.0)
        return light;
    const auto it = m_groups.constFind(group);
    if (it == m_groups.constEnd() || it->patternDevice)
        return light;                    // (an animation laser is on or off)
    const double much = it->strobes ? LIVE("pump.lamps") : it->lasers ? LIVE("pump.bars") : smallWash(group) ? LIVE("pump.minis") : LIVE("pump.heads");
    const qreal his = pumpShare(it->strobes ? 2 : it->lasers ? 1 : 0, m_clock.elapsed());      // TRACK_APP_PUMPOFF_R744
    if (much == 1.0 && his == 1.0)
        return light;
    return 1.0 - much * his * (1.0 - light);
}

// may this lamp type strobe in this burst? One answer for the whole burst
bool TrackEngine::r730Strobes(const QString &key, int beat, bool isBuild) const
{
    if (key == m_r712Group && m_r729.id == TrackShow::Orbit && r729On() && m_hitStrobeNow == false && hitBurstNow(beat) == false)
        return false;                    // TRACK_APP_BALL_R733: the run round the ball, and its landing, are no strobe
    if (key == m_r712Group && r742Runs(beat) && m_hitStrobeNow == false && hitBurstNow(beat) == false)
        return false;                    // TRACK_APP_ROUND_R740
    if (TrackLive::any() == false || m_hitStrobeNow || hitBurstNow(beat))
        return true;                     // (his DROP HIT is his)
    const auto it = m_groups.constFind(key);
    if (it == m_groups.constEnd())
        return true;
    const double much = it->strobes ? LIVE("strobe.lamps") : it->lasers ? LIVE("strobe.bars") : smallWash(key) ? LIVE("strobe.minis") : LIVE("strobe.heads");
    const quint32 h = (quint32(isBuild ? beat / 32 : m_strobeUntil) * 2654435761u) ^ (quint32(qHash(key)) * 40503u);
    return double(((h ^ (h >> 15)) * 2246822519u >> 12) % 100u) < 100.0 * much;
}

// the heads' programmes that go round by themselves may go quicker or slower; what lands on a beat (the hop, the flower, the propeller, a build's) may not
double TrackEngine::r730ShowSpeed(int id) const
{
    return id == TrackShow::One || id == TrackShow::Horizon || id == TrackShow::Ring || id == TrackShow::Snake || id == TrackShow::Two || id == TrackShow::Line || id == TrackShow::Net
         ? LIVE("heads.speed") : 1.0;
}

int TrackEngine::r730ShowWeight(int id, int weight) const
{
    const int i = TrackLive::any() ? TrackLive::find((QByteArray("show.") + trackShowName(id)).constData()) : -1;
    return i < 0 ? weight : qRound(100.0 * weight * TrackLive::value(i));
}

#endif
