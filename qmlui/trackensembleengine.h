/*
  Q Light Controller Plus - TRACK
  trackensembleengine.h: the end of trackengine.cpp (TRACK_APP_ENSEMBLE_R735). trackensemble.h has the numbers; here is when.

  One picture of the room, every beat: who leads, who is beside it, who is the ground, who rests, and how much light there is against how full the song is.
    r735Decide()  before the lamps are chosen, where the music turns: is this part full (the heads get a row beside them: r734Cast())
    r735Look()    when everybody's figure is known: what the row takes of the room, and what is left for the others
    r735Level()   everybody's level goes through here; r735Alone(): this row is the only one, so it plays every kick
  Not under what r734Open() lists (his lamps, SOLO, a saved look, DROP HIT, the thunder ...), not in a break, not in a drop's landing.
    sig:room:lead=<who>/<figure>;partner=..;ground=..;rest=..;light=<%>;music=<%>;dj=<%>;mid=<%>;back=<%>@<beat>
*/

#ifndef TRACKENSEMBLEENGINE_H
#define TRACKENSEMBLEENGINE_H

#include "trackensemble.h"

bool TrackEngine::harmony() const
{
    if (m_r735Asked == false)
    {
        m_r735Asked = true;
        m_r735Wanted = QSettings().value(QStringLiteral("trackengine/harmony"), true).toBool();
    }
    return m_r735Wanted;
}

void TrackEngine::setHarmony(bool on)
{
    // his, and nobody else's: SHOW OFF, a restart, a new night and ALL AUTO leave it alone (Tobias 12-30). The light takes it on the next bar: r735Decide()
    if (on == harmony())
        return;
    m_r735Wanted = on;
    QSettings settings;
    settings.setValue(QStringLiteral("trackengine/harmony"), on);
    settings.sync();
    logSignal(QStringLiteral("sig:harmony:") + (on ? QStringLiteral("on") : QStringLiteral("off")));
    emit liveChanged();
}

double TrackEngine::r735Music(int from, int to)
{
    // how full the song is over these beats, against its own full parts
    R735Room &m = m_r735;
    const int n = int(m_audKick.count());
    if (n < 32 || m_audLevel.count() != n || m_audMid.count() != n || m_audHigh.count() != n)
        return -1.0;
    if (m.track != m_trackTitle || m.beats.count() != n)
    {
        m.track = m_trackTitle;
        const auto top = [n](const QVector<quint8> &v) {
            QVector<quint8> s = v;
            std::sort(s.begin(), s.end());
            return qMax(1.0, double(s.at(n * 9 / 10)));
        };
        const double k = top(m_audKick), l = top(m_audLevel), mi = top(m_audMid), h = top(m_audHigh);
        m.beats.resize(n);
        for (int i = 0; i < n; i++)
            m.beats[i] = TrackEnsemble::beat(m_audKick.at(i) >= 51, m_audKick.at(i) / k, m_audLevel.at(i) / l, m_audMid.at(i) / mi, m_audHigh.at(i) / h);
        QVector<double> bars;
        for (int i = 0; i + 4 <= n; i += 4)
            bars << (m.beats.at(i) + m.beats.at(i + 1) + m.beats.at(i + 2) + m.beats.at(i + 3)) / 4.0;
        std::sort(bars.begin(), bars.end());
        m.full = qMax(0.2, bars.at(int(bars.count()) * 9 / 10));
    }
    double sum = 0.0;
    int count = 0;
    for (int b = qMax(1, from); b < to && b <= n; b++, count++)
        sum += m.beats.at(b - 1);
    return count > 0 ? sum / count / m.full : -1.0;
}

void TrackEngine::r735Decide(int beat, int beatInBar, int secStart, int secEnd, bool isDrop, bool isBreak, bool isBuild, int dropBar, qreal fader, bool hold,
                             bool quiet, bool next)
{
    R735Room &m = m_r735;
    m.kind = isBreak ? 0 : isBuild ? 2 : isDrop && dropBar >= 0 ? 3 : 1;
    // (r734Open() asks for 30 %, where the strobe lamps begin; the bars' roof is there from 10)
    if (beatInBar == 0 || m.beat < 0)
    {
        // his switch and LIVE TUNING's numbers: from the 1 of a bar
        R735Room::Tune &t = m.tune;
        t.all = LIVE("harmony.all");
        t.room = LIVE("harmony.room") * qMin(1.0, t.all);
        t.with = LIVE("harmony.with");
        t.low = LIVE("harmony.low");
        t.lowBars = LIVE("harmony.lowbars");
        t.give = LIVE("harmony.give") * t.all;
        t.mini = LIVE("harmony.mini");
        t.top = LIVE("harmony.top");
        t.walk = LIVE("strobe.walk");
        m.on = harmony() && t.all > 0.0;
    }
    m.open = m.on && TrackEnsemble::holds(fader, m.tune.top) > 0.0 && quiet == false && fader >= 0.10 - 1e-9 && r734Open(beat, qMax(fader, qreal(ENGINE_STROBE_ON)));
    const bool jumped = m.beat >= 0 && beat != m.beat && beat != m.beat + 1;
    m.beat = beat;
    if (m.open == false || m.kind == 0 || m.kind == 2)
    {
        m.pair = false;
        m.sec = -1;
        return;
    }
    if (hold || (m.sec == secStart && jumped == false && next == false && r733Cut(beat) == false))
        return;
    m.sec = secStart;
    const int until = qMin(beat + 32, m_r733On ? r733Next(beat) : secEnd);
    m.music = r735Music(beat, qMax(until, beat + 4));
    m.isFull = m.music >= 0.0 && TrackEnsemble::full(m.music, m.isFull);
    const int often = int(qBound(0.0, TrackEnsemble::partner(fader) * TrackEnsemble::holds(fader, m.tune.top) * m.tune.give, 100.0));
    m.pair = m.isFull && int((r728Dice(beat, 35, m_motionCursor, int(m_audKick.count()), 0x3956c25bu) >> 5) % 100u) < often;
}

void TrackEngine::r735Cast(QSet<QString> &castSet, const QStringList &eligible, const QString &state, qreal fader, bool hold)
{
    // the strobe lamps have the turn, one lamp at a time: the room is thin, the Minis come in with the kick
    if (m_r735.open && hold == false && m_r735.isFull && fader >= 0.45 && m_r734.live && m_r734.both == false && m_r734.duty == 2 && m_r735.tune.give > 0.0)
    {
        foreach (const QString &key, m_groupOrder)
            if (smallWash(key) && eligible.contains(key) && m_groupOff.contains(key) == false && tasteOut(state, key) == false
                && m_r730hRest != key)
                castSet.insert(key);
    }
    // under the strobe lamps' own line the bars are the only row there is
    const QString bars = dropFormBars();
    if (m_r735.open == false || m_r735.pair == false || hold || m_r734.open || fader >= ENGINE_STROBE_ON || bars.isEmpty() || eligible.contains(bars) == false
        || m_groupOff.contains(bars) || tasteOut(state, bars))
        return;
    foreach (const QString &key, castSet)
        if (m_groups.value(key).patternDevice)
            return;
    castSet.insert(bars);
}

void TrackEngine::r735Rest(QSet<QString> &darkGroups, qreal fader) const
{
    const R735Room &m = m_r735;
    // the low ENERGY: no strobe lamps and no Minis, whatever the song does
    if (m.open && TrackEnsemble::early(fader, m.tune.low))
    {
        foreach (const QString &key, m_groupOrder)
            if (((m_groups.value(key).strobes && r738Low() == false) || smallWash(key)) && dropFormOwns(key) == false && r536Owns(key) == false && r711Holds(key) == false)
                darkGroups.insert(key);
    }
}

bool TrackEngine::r735Alone(const QString &key) const
{
    // the one row beside the heads: it is no support, it plays every kick
    const R735Room &m = m_r735;
    if (m.open == false || m.tune.give <= 0.0 || (m.kind != 1 && m.kind != 3) || m.isFull == false || TrackEnsemble::holds(m_faderNow, m.tune.top) < 0.5)
        return false;
    const TrackGroup &g = m_groups.value(key);
    return g.lasers && g.patternDevice == false && (m_r734.live == false || r734Rests(m_r734.strobes));
}

void TrackEngine::r735Look(const QSet<QString> &castSet, const QSet<QString> &darkGroups, int beat, int beatInBar)
{
    typedef TrackEnsemble E;
    R735Room &m = m_r735;
    m.alone = false;
    r735Fill(beat);
    if (m.open == false || m.kind == 0 || m.kind == 2)
    {
        for (auto it = m.gain.begin(); m.on == false && it != m.gain.end();)
        {
            it.value() = E::glide(it.value(), 1.0, false);       // he turned it off: back to their own light over a bar, no jump
            if (qAbs(it.value() - 1.0) < 1e-6)
                it = m.gain.erase(it);
            else
                ++it;
        }
        if (m.on)
            m.gain.clear();              // (a break and a build are as they were, to the byte)
        m.said.clear();
        m.chase = false;
        return;
    }
    const auto lit = [&](const QString &key) {
        return key.isEmpty() == false && castSet.contains(key) && darkGroups.contains(key) == false && m_groupOff.contains(key) == false; };
    const QString heads = m_r712Group, bars = dropFormBars(), lamps = dropFormStrobes();
    const bool barsLit = lit(bars), lampsLit = lit(lamps);
    // ---- what each row does
    int barsDo = E::Nothing, lampsDo = E::Nothing;
    QString barsAre = QStringLiteral("programme"), lampsAre = barsAre;
    if (barsLit)
    {
        const auto plan = m_r728.constFind(bars);
        barsDo = E::Pumps;
        if (plan != m_r728.constEnd() && plan->figure > 0 && plan->prog == false)
        {
            barsAre = QString::fromLatin1(TrackBars::name(plan->figure));
            barsDo = TrackBars::runs(plan->figure) && plan->figure != TrackBars::Step ? E::Chase
                   : TrackBars::allLit(plan->figure) && plan->pump == false ? E::Whole
                   : TrackBars::walks(plan->figure) || plan->figure == TrackBars::Step ? E::Walk : E::Pumps;
        }
    }
    if (lampsLit)
    {
        lampsDo = E::Walk;
        if (m_r734.takes)
        {
            lampsAre = QString::fromLatin1(TrackDuet::name(m_r734.shown));        // (beside the bars' run they run with it: r734Plan())
            lampsDo = m_r734.shown == TrackDuet::Run ? E::Chase : m_r734.shown == TrackDuet::Pump ? E::Pumps : E::Walk;
        }
    }
    bool ani = false;
    foreach (const QString &key, castSet)
        ani = ani || (m_groups.value(key).patternDevice && lit(key));
    if (m_r733Turns.mode == TrackTurns::Duel)
        barsDo = qMin(barsDo, int(E::Pumps));                    // they answer each other, two kicks each: nobody makes room, each has its own
    const int room = qMax(barsDo, lampsDo);
    const bool with = m_r733Turns.mode == TrackTurns::Kicks || r730WaveOn(heads) || m_r729.id == TrackShow::Columns;      // (TRACK_APP_LIFT_R739: seven columns)
    m.alone = lampsLit && barsLit == false && ani == false;
    // ---- what that leaves for the others. A landing has everything
    const bool lands = m.kind == 3 && m_r734.lands;
    const bool chase = room == E::Chase && lands == false;
    const bool now = lands || (chase && m_r736.from == beat);    // TRACK_APP_FLOW_R736: at once on a drop's 1 and with the kick that comes back; else on the looks' own ramp
    m.chase = chase;
    const double holds = E::holds(m_faderNow, m.tune.top);
    QHash<QString, double> wants;
    const auto to = [&](const QString &key, double want) {
        wants.insert(key, lands ? 1.0 : qBound(0.05, 1.0 + (want - 1.0) * (want < 1.0 ? m.tune.room : m.tune.give) * holds, 1.8));
    };
    const int takes = ani && room < E::Pumps ? int(E::Pumps) : room;
    const auto type = [&](const QString &key) {
        const TrackGroup &g = m_groups.value(key);
        return g.lasers || g.patternDevice ? int(E::Bars) : g.strobes ? int(E::Strobes) : smallWash(key) ? int(E::Minis) : int(E::Heads); };
    foreach (const QString &key, m_groupOrder)
    {
        if (key == heads)
            to(key, E::heads(takes, with, m.alone, m.isFull));
        else if (type(key) == E::Minis)
            to(key, takes == E::Chase ? 0.10 : 1.0);
        else if (type(key) == E::Heads)
            to(key, E::heads(takes, false, false, false));
        else if (key == bars)
            wants.insert(key, lands ? 1.0 : E::early(m_faderNow, m.tune.low) ? qBound(0.30, E::bars(m_faderNow, m.tune.low) * m.tune.lowBars, 1.5) : 1.0);
        else if (key == lamps)
            to(key, 1.0);
    }
    // the Minis are never stronger than the heads
    if (lit(heads) && lands == false)
        for (auto it = wants.begin(); it != wants.end(); ++it)
            if (type(it.key()) == E::Minis && m.raw.value(it.key(), 0.0) > 0.01 && m.raw.value(heads, 0.0) > 0.01)
                it.value() -= holds * qMax(0.0, it.value() - m.tune.mini * qMin(1.0, m.raw.value(heads) * wants.value(heads, 1.0)) / m.raw.value(it.key()));
    // ---- never too thin (Tobias 12-30: "Jeg er bange for det bliver FOR tyndt"). Only a thin song has a thin room, or the early evening: else what the others
    // give up is given back, by how much of the room each type fills. The row that leads first, then the heads
    if (lands == false && E::early(m_faderNow, m.tune.low) == false && m.tune.give > 0.0)
    {
        const auto fills = [&](const QString &key) { return E::weight(type(key)) * m.raw.value(key, 0.0); };
        double gone = 0.0;
        for (auto it = wants.constBegin(); it != wants.constEnd(); ++it)
            if (lit(it.key()))
                gone += fills(it.key()) - E::weight(type(it.key())) * qMin(1.0, m.raw.value(it.key(), 0.0) * it.value());
        const auto gives = [&](const QString &key) {
            const double has = m.raw.value(key, 0.0), was = wants.value(key, 1.0);
            if (gone <= 0.0 || has <= 0.01 || lit(key) == false)
                return;
            const double now = qBound(was, was + gone / fills(key), qMax(was, 1.0 / has));
            wants.insert(key, now);
            gone -= (qMin(1.0, has * now) - qMin(1.0, has * was)) * E::weight(type(key));
        };
        const bool lampsFirst = lampsLit && (barsLit == false || lampsDo > barsDo);
        gives(lampsFirst ? lamps : bars);
        gives(lampsFirst ? bars : lamps);
        gives(heads);
    }
    for (auto it = wants.constBegin(); it != wants.constEnd(); ++it)
    {
        // (not the Minis: they fill next to nothing. Not heads that make room for a kick-chase of others)
        const bool up = type(it.key()) != E::Minis && (it.key() != heads || chase == false || with);
        m.gain.insert(it.key(), E::glide(m.gain.value(it.key(), 1.0), it.value() * (up && lands == false ? m.fill : 1.0), now));
    }
    // ---- the picture, for the log: who does what, and the light there really was on the last beat
    if (m_testTrack)
        return;
    const QString headsDo = with ? QStringLiteral("kicks") : r729On() ? QString::fromLatin1(trackShowName(m_r729.id)) : QStringLiteral("figure");
    QStringList rest, ground;
    foreach (const QString &key, m_groupOrder)
        if (m_groupOff.contains(key) == false)
        {
            if (castSet.contains(key) && lit(key) == false)
                rest << key;
            else if (smallWash(key) && lit(key))
                ground << key;
        }
    const QString a = bars + QLatin1Char('/') + barsAre, b = lamps + QLatin1Char('/') + lampsAre, h = heads + QLatin1Char('/') + headsDo;
    const bool lampsLead = lampsLit && (barsLit == false || lampsDo > barsDo);
    const QString lead = room == E::Nothing ? h : lampsLead ? b : a;
    QStringList beside;
    if (room != E::Nothing)
        beside << h;
    if (barsLit && lampsLit)
        beside << (lampsLead ? a : b);
    const QString who = QStringLiteral("lead=%1;partner=%2;ground=%3;rest=%4").arg(lead, beside.isEmpty() ? QStringLiteral("-") : beside.join(QLatin1Char('+')),
                            ground.isEmpty() ? QStringLiteral("-") : ground.join(QLatin1Char('+')), rest.isEmpty() ? QStringLiteral("-") : rest.join(QLatin1Char('+')));
    if (who != m.said && (beatInBar == 0 || m.said.isEmpty()))
    {
        m.said = who;
        foreach (const QString &key, m_groupOrder)               // one of the show's own programmes has them: the level it was given
            if (lit(key) && m.seen.contains(key) == false && m.level.contains(key))
                m.seen.insert(key, QVector<float>(m_groups.value(key).fixtures.count(), float(m.level.value(key) * trimOf(key) * masterOut())));
        double all = 0.0, part[3] = { 0.0, 0.0, 0.0 };
        int count = 0, in[3] = { 0, 0, 0 };
        for (auto it = m.seen.constBegin(); it != m.seen.constEnd(); ++it)
        {
            const TrackGroup &g = m_groups.value(it.key());
            for (int i = 0; i < it->count(); i++)
            {
                qreal x = -1.0, y = -1.0;
                all += it->at(i);
                count++;
                const Fixture *fxi = m_doc != nullptr && i < g.fixtures.count() ? m_doc->fixture(g.fixtures.at(i)) : nullptr;
                bool there = fxi != nullptr && (hangsOf(fxi->id(), &x, &y) || roomOf(fxi->id(), &x, &y));
                for (int r = 0; r < r563UnplacedCount && fxi != nullptr && there == false; r++)
                    if (fxi->universe() == 0 && r563Unplaced[r].dmx == int(fxi->address()) + 1)
                    {
                        y = r563Unplaced[r].y;
                        there = true;
                    }
                if (there)
                {
                    const int third = qBound(0, int(y * 3.0), 2);
                    part[third] += it->at(i);
                    in[third]++;
                }
            }
        }
        const auto pc = [](double sum, int n) { return n > 0 ? int(100.0 * sum / n + 0.5) : 0; };
        logSignal(QStringLiteral("sig:room:%1;light=%2;music=%3;dj=%4;mid=%5;back=%6@%7").arg(who).arg(pc(all, count)).arg(int(100.0 * m.music + 0.5))
                      .arg(pc(part[0], in[0])).arg(pc(part[1], in[1])).arg(pc(part[2], in[2])).arg(beat));
    }
    m.seen.clear();
}

double TrackEngine::r735Level(const QString &key, double level, qreal fader)
{
    // (one lamp of the strobe row at a time has to be seen: a fault of R734, with HARMONY on or off)
    if (r740Climbs(key) && level > 0.0)          // TRACK_APP_STROBES_R739
    {
        const double seen = qMin(1.0, qMax(level, TrackDuet::seen(fader)) * m_r735.tune.walk);
        m_r734.keeps = seen > level ? level / seen : 1.0;
        level = qMax(level, seen);
    }
    else if (key == m_r734.strobes && m_r734.takes && m_r734.lit && (m_r734.lands == false || m_r734.steps || m_r734.burst == 1) && m_r734.shown != TrackDuet::Pump && m_r734.shown < TrackDuet::Wave && m_r734.kind != 0 && level > 0.0)
        level = qMin(1.0, qMax(level, TrackDuet::seen(fader)) * m_r735.tune.walk) * (r738Low() ? TrackEnsemble::walks(fader, LIVE("strobe.walkfrom")) : 1.0);
    if (key == m_r734.strobes && m_r734.takes && m_r734.rush == false && m_r734.figure == TrackDuet::Breath)         // TRACK_APP_STROBES_R738
        return level > 0.0 ? qBound(0.0, TrackBreath::top(fader) * LIVE("strobe.breathtop"), 1.0) : 0.0;
    R735Room &m = m_r735;
    m.raw.insert(key, level);
    if (m.gain.isEmpty() == false)
        level = qMin(1.0, level * m.gain.value(key, 1.0));
    m.level.insert(key, level);
    return level;
}

bool TrackEngine::r735With() const
{
    // do the heads run with this kick-chase (all of them do, till LIVE TUNING says less)
    const R735Room &m = m_r735;
    return m.on == false || m.tune.with >= 1.0
        || double((r728Dice(m_r734.from, 37, 0, int(m_audKick.count()), 0x59f111f1u) >> 5) % 1000u) < m.tune.with * 1000.0;
}

void TrackEngine::r735Fill(int beat)
{
    // once a beat: the light there was, by how much of the room each lamp type fills, against what a full part of the song has at this ENERGY
    typedef TrackEnsemble E;
    R735Room &m = m_r735;
    if (beat == m.flowBeat)
        return;
    const qint64 now = m_clock.elapsed(), took = m.flowFrom < 0 ? 0 : now - m.flowFrom;
    const bool follows = beat == m.flowBeat + 1 && took >= 200 && took <= 1500;
    double all = 0.0;
    for (auto it = m.flow.begin(); it != m.flow.end(); ++it)
    {
        const TrackGroup &g = m_groups.value(it.key());
        const int n = int(it->last.count());
        double part = 0.0, top = 0.0;
        for (int i = 0; i < n; i++)
        {
            const double sum = it->sum.at(i) + double(it->last.at(i)) * double(now - qMax(it->at.at(i), m.flowFrom));
            const double most = qMax(it->top.at(i), it->last.at(i));
            part += std::sqrt(most * qMin(1.0, took > 0 ? sum / double(took) : 0.0));
            top = qMax(top, most);
            it->sum[i] = 0.0;
            it->at[i] = now;
            it->top[i] = it->last.at(i);
        }
        const int type = g.lasers || g.patternDevice ? E::Bars : g.strobes ? E::Strobes : smallWash(it.key()) ? E::Minis : E::Heads;
        if (n > 0)
            all += E::weight(type) * (g.strobes ? ENGINE_STROBE_START : 1.0) * std::sqrt(top * part / n);
    }
    m.flowBeat = beat;
    m.flowFrom = now;
    m.light = follows == false ? -1.0 : m.light < 0.0 ? all : 0.75 * m.light + 0.25 * all;
    const double song = r735Music(beat - 1, beat + 3), wants = E::enough(m_faderNow);
    const bool may = m.open && (m.kind == 1 || (m.kind == 3 && m_r734.lands == false)) && E::early(m_faderNow, m.tune.low) == false && m.tune.give > 0.0 && song >= 0.65 && m.light >= 0.0;
    double to = 1.0;
    if (may)
        to = m.light < 0.92 * wants ? qMin(1.0 + E::holds(m_faderNow, m.tune.top) * qMin(1.5, m.tune.give), m.fill + 0.15) : m.light > 1.15 * wants ? qMax(1.0, m.fill - 0.10) : m.fill;
    m.fill = may ? to : E::glide(m.fill, 1.0, false);
}

void TrackEngine::r735Saw(const QString &group, int index, int count, double out)
{
    // what a lamp was sent: its brightest since the last beat
    if (m_r735.open == false || index < 0 || index >= count)
        return;
    QVector<float> &v = m_r735.seen[group];
    if (v.count() != count)
        v.fill(0.0f, count);
    v[index] = qMax(v.at(index), float(out));
    const double his = trimOf(group) * masterOut();              // (his faders are his: they are not made up for)
    const float own = his > 0.02 ? float(qMin(1.0, out / his)) : 0.0f;
    const qint64 now = m_clock.elapsed();
    R735Room::Flow &f = m_r735.flow[group];
    if (f.last.count() != count)
    {
        f.last.fill(0.0f, count);
        f.top.fill(0.0f, count);
        f.sum.fill(0.0, count);
        f.at.fill(now, count);
    }
    f.sum[index] += double(f.last.at(index)) * double(now - f.at.at(index));
    f.at[index] = now;
    f.last[index] = own;
    f.top[index] = qMax(f.top.at(index), own);
}

#endif // TRACKENSEMBLEENGINE_H
