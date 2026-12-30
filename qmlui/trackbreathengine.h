/*
  Q Light Controller Plus - TRACK
  trackbreathengine.h: the end of trackengine.cpp (TRACK_APP_STROBES_R738). trackbreath.h says what one sees; here is when.

  Where the calm lamp was (one strobe lamp lit and steady, handed on every two or four beats): it is gone everywhere.
    a break                        the lamps breathe, or rest: near a stab, a kick or a big hit, in a stab break, in the last bar before a build or a drop
    a part without a kick (or a drop that waits for its own)      they rest until it is back (a walk plays real kicks and nothing else)
    a drop in half time            the walk, on the real kicks (r734Plan())
  His own look, SOLO, his FLASH, DROP HIT, the labs, LAST TRACK: as they were. Lamps he has picked himself for a break breathe too, at any ENERGY.
    sig:breath:<lamp>:<other>@<beat>, sig:breath:off:<why>@<beat>
*/

#ifndef TRACKBREATHENGINE_H
#define TRACKBREATHENGINE_H

bool TrackEngine::r738Stabs() const
{
    // the break's stabs are played at this ENERGY (tick(): r536Want)
    return breakStabs() && m_faderReal >= (m_r536Silent || m_r694Own ? R536_SILENT_FADER : R536_FADER) - 1e-9;
}

bool TrackEngine::r738Hit(int beat) const
{
    // the break's own hits on the strobe lamps: a kick (R618), a big sound (R651), a stab
    return (m_r738.kicks && m_r618Kick.contains(beat)) || (m_r651Live && m_faderReal >= R665_BREAK_STROBE - 1e-9 && breakStabs() && m_r651Map.contains(beat))
        || (r738Stabs() && m_r536Map.contains(beat));
}

void TrackEngine::r738Plan(const QSet<QString> &castSet, const QSet<QString> &darkGroups, int beat, int beatInBar, int secStart, int secEnd, bool isBreak, bool isDrop, bool isBuild,
                           const QString &state, const QString &nextState, qreal fader, bool hold, bool quiet, bool stabs, bool kickHits)
{
    // after r734Plan(): what the strobe lamps have where they have no figure for the kick
    typedef TrackBreath B;
    R738Breath &r = m_r738;
    R734Duet &d = m_r734;
    const QString key = dropFormStrobes();
    const bool jumped = r.track != m_trackTitle || (r.beat >= 0 && beat != r.beat && beat != r.beat + 1);
    if (r.track != m_trackTitle)
    {
        const quint32 scene = r.scene;
        r = R738Breath();
        r.track = m_trackTitle;
        r.scene = scene;
    }
    if (jumped)
        r.ones.clear();                  // (what is lit goes out by itself: r738Lamp())
    if (beat != r.beat)
        r.beatMs = m_clock.elapsed();    // (m_beatStartMs is still the last beat's here)
    r.beat = beat;
    r.kicks = kickHits;
    r.runs = false;
    if (isDrop || isBuild || d.takes || quiet || key.isEmpty() || castSet.contains(key) == false || m_fullAuto == false || m_startScene || m_lastStage != 0 || savedActive()
        || m_r707On || m_hitKind != 0 || m_hitAmokFrom >= 0 || m_hitReturning || m_labActive || m_slabActive || m_clabActive || m_testTimer.isActive()
        || r707Away(key) || m_r498RushState != 0 || m_r730Snake.live)
    {
        r.ones.clear();
        r.sec = -1;
        return;
    }
    const TrackGroup &g = m_groups.value(key);
    const int n = int(g.parts.count());
    if (n < 4 || int(g.fixtures.count()) != n || g.hasDimmer == false || r734Row(key) == false)
        return;
    int kicks = 0;
    for (int b = beat; b < beat + 16; b++)
        kicks += r501KickAt(b, false) == 1 ? 1 : 0;
    const bool rests = isBreak || (state == QStringLiteral("break") && kicks < 2);
    if (rests == false && state != QStringLiteral("break") && kicks >= 8)
        return;                          // (a groove that has its kick, and lamps of his in it)
    d.strobes = key;
    d.lit = darkGroups.contains(key) == false;
    d.takes = true;
    d.two = false;
    if (rests == false)
    {
        // a kick or none: the walk plays it, and is dark without
        r.ones.clear();
        r.sec = -1;
        d.figure = TrackDuet::Walk;
        d.colours = TrackDuet::One;
        return;
    }
    d.figure = TrackDuet::Breath;
    d.colours = TrackDuet::One;
    if (r.shown.count() != n)
    {
        r.shown.fill(0.0, n);
        r.at.fill(0, n);
        r.x.fill(0.5, n);
        r.y.fill(0.5, n);
        for (int i = 0; i < n; i++)
        {
            qreal x = -1.0, y = -1.0;
            if (roomOf(g.fixtures.at(i), &x, &y))
            {
                r.x[i] = x;
                r.y[i] = y;
            }
        }
    }
    r.runs = true;
    const int song = int(m_audKick.count());
    const bool picked = m_forceOn || r705PickNow(beat);
    if (r.sec != secStart || jumped)
    {
        r.sec = secStart;
        r.next = beat;
        r.lastHit = -100;
        r.stabs = false;
        const double often = LIVE("strobe.breath") * r743Taste("break", "breath");         // TRACK_APP_TASTE_R743
        r.drawn = often > 0.0 && (picked || double((r728Dice(secStart, 81, m_motionCursor, song, 0x243185beu) >> 5) % 1000u) < 1000.0 * often);
    }
    r.stabs = r.stabs || stabs || (r738Stabs() && (m_r536Active || m_r694Own));
    if (m_r536Live)
    {
        // the beat that has gone was a hit's, whoever sent it: they were dark but for it, and begin anew
        r.ones.clear();
        r.shown.fill(0.0);
        r.lastHit = beat - 1;
    }
    if (r738Hit(beat))
    {
        r.lastHit = beat;
        r.ones.clear();                  // (they are out by now: r738Lamp())
        r.shown.fill(0.0);
    }
    // where it has to be over: the last bar before a build or a drop, the next hit
    const bool leads = nextState == QStringLiteral("build") || nextState == QStringLiteral("drop");
    r.end = secEnd > beat - 8 ? double(secEnd - (leads ? 4 : 0)) : 1.0e9;
    for (int b = beat + 1; b <= beat + 12; b++)
        if (r738Hit(b))
        {
            r.end = qMin(r.end, double(b));
            break;
        }
    for (int i = int(r.ones.count()) - 1; i >= 0; i--)
        if (beat >= r.ones.at(i).from + r.ones.at(i).rise + r.ones.at(i).fall)
            r.ones.removeAt(i);
    r.white = m_colour == QStringLiteral("white") && m_override.isEmpty() && m_overrideSet.isEmpty();      // (the engine's own white: they rest)
    const bool vocal = m_r729.id == TrackShow::One && m_vocalNow;
    const bool room = d.lit && state == QStringLiteral("break") && r.drawn && r.stabs == false && m_r730d.dark == false && (picked || fader >= TRACK_BREATH_FROM - 1e-9) && m_r493DiscoPhase == 0 && m_r733.on == false
                   && m_blackout == false && (m_r733.at < 0 || beat < m_r733.at - 4 || beat > m_r733.till);
    if (room == false && hold == false)
    {
        if (r.ones.isEmpty() == false && r.fades < 0)
            r.fades = beat;              // something else has the room: softly out
        if (r.fades >= 0 && beat >= r.fades + 2)
            r.ones.clear();
    }
    else
        r.fades = -1;
    if (beatInBar != 0 || room == false || vocal || r.white || beat - r.lastHit < 4 || (hold && r.ones.isEmpty()))
        return;
    const bool quick = B::quick(m_beatMs, m_halfTime);
    const int rise = quick ? 2 : 4, fall = quick ? 4 : 8, every = quick ? 4 : 8;
    const bool due = beat >= r.next, third = due == false && quick == false && int((r728Dice(beat, 82, m_motionCursor, song, 0x550c7dc3u) >> 6) % 100u) < B::third(fader);
    if ((due == false && third == false) || double(beat + rise) + 2.0 > r.end)
        return;
    // which lamp: not the last two, not one that is lit, by preference far from the last one
    QVector<int> from;
    QVector<double> weight;
    double all = 0.0;
    for (int i = 0; i < n; i++)
    {
        bool taken = i == r.last || i == r.before || r.shown.at(i) > 0.004;
        for (const R738Breath::One &one : std::as_const(r.ones))
            taken = taken || one.lamp == i;
        if (taken)
            continue;
        double w = 1.0;
        if (r.last >= 0 && r.last < n)
            w += ((r.x.at(i) < 0.5) != (r.x.at(r.last) < 0.5) ? 2.0 : 0.0) + 3.0 * qAbs(r.y.at(i) - r.y.at(r.last));
        from << i;
        weight << w;
        all += w;
    }
    if (from.isEmpty())
        return;
    const quint32 dice = r728Dice(beat, 83, m_motionCursor, song, 0x72be5d74u) >> 4;
    double at = double(dice % 4096u) / 4096.0 * all;
    int lamp = from.last();
    for (int k = 0; k < int(from.count()); k++)
    {
        at -= weight.at(k);
        if (at < 0.0)
        {
            lamp = from.at(k);
            break;
        }
    }
    R738Breath::One one;
    one.lamp = lamp;
    one.from = beat;
    one.rise = rise;
    one.fall = fall;
    one.other = ((dice >> 13) & 3u) == 0;
    r.ones << one;
    r.fresh << qMakePair(lamp, one.other);
    r.before = r.last;
    r.last = lamp;
    if (due)
        r.next = beat + every;
    if (m_testTrack == false)
        logSignal(QStringLiteral("sig:breath:%1:%2@%3").arg(lamp).arg(one.other ? 1 : 0).arg(beat));
}

bool TrackEngine::r738Lit() const
{
    for (double light : std::as_const(m_r738.shown))
        if (light > 0.004)
            return true;
    return false;
}

double TrackEngine::r738Lamp(int index) const
{
    // what this lamp has now. It is worked out from the song's own place, and never goes faster than the whole way in a beat: a jump, a new section, a
    // hand on something else, and it still goes out softly
    typedef TrackBreath B;
    const R738Breath &r = m_r738;
    if (index < 0 || index >= int(r.shown.count()) || m_beatMs <= 0.0)
        return 0.0;
    const qint64 now = m_clock.elapsed();
    const double pos = double(r.beat) + qBound(0.0, double(now - r.beatMs) / m_beatMs, 1.0);
    double want = 0.0;
    if (r.runs)
        for (const R738Breath::One &one : std::as_const(r.ones))
            if (one.lamp == index)
                want = qMax(want, B::light(pos - one.from, one.rise, one.fall));
    want *= B::before(r.end - pos);
    if (r.fades >= 0)
        want *= 1.0 - B::soft((pos - r.fades) / 1.5);
    const double was = r.shown.at(index), most = qBound(0.0, double(now - r.at.at(index)) / m_beatMs, 0.2);
    const double has = qBound(was - most, want, was + most);
    r.shown[index] = has < 0.0005 ? 0.0 : has;
    r.at[index] = now;
    return r.shown.at(index);
}

quint32 TrackEngine::r738Colour(const QString &key, const QString &colour, quint32 splitScene)
{
    // the room's colour, about each fourth breath the look's other one. A lamp takes its colour as it begins, and keeps it until it is dark again
    R738Breath &r = m_r738;
    const QString white = QStringLiteral("white");
    const bool his = m_override.isEmpty() == false || m_overrideSet.isEmpty() == false || layerGroup(key) || autoFadeGroup(key);
    if (splitScene != Function::invalidId() || m_doc == nullptr || (his && colour != white) || m_mixGlide || m_mixing)
    {
        r.fresh.clear();
        r.wears.clear();
        return splitScene;               // his colours are there at once
    }
    if (r.ones.isEmpty() && r738Lit() == false)
    {
        r.fresh.clear();
        r.wears.clear();
        return splitScene;               // nobody breathes: the room's own colour scene, for the stabs, the kicks and the big hits too
    }
    const TrackGroup &g = m_groups.value(key);
    const int n = int(g.fixtures.count());
    const QString name = QStringLiteral("TRACK R738: %1 breath").arg(key);
    Scene *scene = qobject_cast<Scene *>(m_doc->function(r.scene));
    if (scene == nullptr || scene->name() != name)
    {
        scene = nullptr;
        r.wears.clear();
        foreach (Function *func, m_doc->functions())
            if (func != nullptr && func->type() == Function::SceneType && func->name() == name)
                scene = qobject_cast<Scene *>(func);             // (one a night before left in the show)
        if (scene == nullptr)
        {
            scene = new Scene(m_doc);
            scene->setName(name);
            scene->setVisible(false);
            if (m_doc->addFunction(scene) == false)
            {
                delete scene;
                return splitScene;
            }
        }
        r.scene = scene->id();
    }
    QString other = colour != m_colour ? m_colour : m_r730Other.isEmpty() == false ? m_r730Other : r730LikedPartner(m_colour, key);
    if (other.isEmpty() || other == colour || other == white || engineBannedColour(other) || colourForGroup(key, other) != other || engineColoursPair(colour, other) == false)
        other = colour;
    if (r.wears.count() != n)
        r.wears.fill(QString(), n);
    QVector<QString> wants(n);
    for (int i = 0; i < n; i++)
        if (r.wears.at(i).isEmpty() || (his && r.wears.at(i) != colour))
            wants[i] = colour;
    for (const auto &one : std::as_const(r.fresh))
        if (one.first >= 0 && one.first < n)
            wants[one.first] = one.second && his == false ? other : colour;
    r.fresh.clear();
    for (int i = 0; i < n; i++)
    {
        if (wants.at(i).isEmpty() || wants.at(i) == r.wears.at(i))
            continue;
        const Scene *src = qobject_cast<Scene *>(m_doc->function(colourFunction(key, wants.at(i))));
        const Fixture *fxi = m_doc->fixture(g.fixtures.at(i));
        if (src == nullptr || fxi == nullptr)
            return splitScene;
        const quint32 dim = dimmerChannel(m_doc->fixture(g.fixtures.at(i)));
        foreach (const SceneValue &sv, src->values())
        {
            if (sv.fxi != g.fixtures.at(i) || sv.channel == dim)
                continue;
            SceneValue has = sv;
            const QLCChannel *qch = fxi->channel(sv.channel);
            if (wants.at(i) == white && qch != nullptr && qch->group() == QLCChannel::Intensity)      // never the white lamp: the three colours
            {
                const QLCChannel::PrimaryColour c = qch->colour();
                has.value = c == QLCChannel::Red || c == QLCChannel::Green || c == QLCChannel::Blue ? 255 : c == QLCChannel::White ? 0 : sv.value;
            }
            scene->setValue(has, false, false);
        }
        r.wears[i] = wants.at(i);
    }
    return scene->id();
}

#endif // TRACKBREATHENGINE_H
