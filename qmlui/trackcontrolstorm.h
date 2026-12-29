/*
  Q Light Controller Plus - TRACK
  trackcontrolstorm.h

  TRACK_APP_THUNDER_R733: CONTROL's side of trackthunder.h, a part of trackcontrol3.cpp (which includes it last): what the song does now, for both of
  them; the key THUNDER; and the engine's own STORM, which plays through the same lamps (trackstorm.h says when).
*/

#ifndef TRACKCONTROLSTORM_H
#define TRACKCONTROLSTORM_H

#if CONTROL_AIMS3

namespace
{
TrackThunder *stormOf(const TrackHandSet &set) { return static_cast<TrackThunder *>(set.play("STORM")); }
}

void TrackControl::stormMade()
{
    TrackHandSet &set = m_hands->set;
    set.add(new TrackThunder);
    set.add(new TrackThunder(true));
    set.stage.kicks = [this](int ahead) { return e->r501KickAt(m_beat + ahead, false); };
    set.stage.bigs = [this](int ahead) { return m_state == QLatin1String("drop") ? e->m_r653Hit.value(m_beat + ahead, 0) : 0; };
}

void TrackControl::stormStage()
{
    TrackHandStage &s = m_hands->set.stage;
    s.part = m_state == QLatin1String("drop") ? int(TrackThunder::Drop) : m_state == QLatin1String("build") ? int(TrackThunder::Build) : quiet() ? int(TrackThunder::Break) : int(TrackThunder::Groove);
    s.section = 4.0 * m_bar + m_inBar - qMax(0, m_beat - m_section);
    s.dark = e->m_autoDark;
    s.tiles = e->m_override.isEmpty() == false || e->m_overrideSet.isEmpty() == false;
    s.energy = energy2();
    s.held = m_storm.hit != 0 && e->m_positionMode.isEmpty() == false;   // TRACK_APP_HITSTORM_R734
    s.sounds = 0;
    if (s.part == TrackThunder::Break)
        s.sounds = e->m_r651Map.value(m_beat, 0) | e->m_r536Map.value(m_beat, 0) | (e->r501KickAt(m_beat, false) == 1 ? 1 : 0);
    else
        for (int q = 0; q < 4; q++)
            s.sounds |= e->onsetHigh(m_beat, q) >= 4 ? 1 << q : 0;
}

bool TrackControl::stormBars() const
{
    const TrackHandSet &set = m_hands->set;
    return stormOf(set)->holds(set.stage) || static_cast<const TrackThunder *>(set.play("THUNDER"))->holds(set.stage);
}

bool TrackControl::stormy() const
{
    return m_hands.isNull() == false && (stormOf(m_hands->set)->runs() || m_hands->set.play("THUNDER")->runs());
}

void TrackControl::thunderTapped(const QString &key)
{
    // the key is chosen: the storm is on, no finger has to come first
    TrackHandSet &set = m_hands->set;
    TrackThunder *p = static_cast<TrackThunder *>(set.play("THUNDER"));
    if (key != QLatin1String("THUNDER") || set.chosen != "THUNDER" || p->runs() || handBegins(p) == false)
        return;
    p->go(set.begins(p));
    set.said(p);
}

/* ---- the engine's own ---- */

bool TrackControl::stormMay() const { return ready() && runs() == false && busy() == false && onTop() == false; }

void TrackControl::stormOff()
{
    m_storm = Storm();
    if (m_hands.isNull() == false)
        stormOf(m_hands->set)->stop();
}

void TrackControl::storm(int from, int till, bool stands, int hit)
{
    m_storm.hit = hit;
    m_storm.from = from;
    m_storm.till = till;
    m_storm.stands = stands;
}

void TrackControl::stormBeat()
{
    // the beat is drawn: it begins, goes on to where the engine wants it, or is over
    if (m_storm.from < 0 && (m_hands.isNull() || stormOf(m_hands->set)->runs() == false))
        return;
    TrackThunder *p = stormOf(hands()->set);
    TrackHandSet &set = m_hands->set;
    if (m_storm.from < 0)
    {
        p->stop();
        return;
    }
    const qreal here = 4.0 * m_bar + m_inBar, from = here + (m_storm.from - m_beat), till = here + (m_storm.till - m_beat);
    if (p->runs() == false)
    {
        // (once: he has taken the room from it, or the show's lamps are others now)
        if (m_beat > m_storm.from || (m_beat == m_storm.from && m_storm.hit != 2) || ready() == false || runs() || busy())
            m_storm.from = -1;
        else
        {
            wake();
            if (m_awake)
            {
                clock3(e->m_clock.elapsed());
                p->storm(set.begins(p), from, till, m_storm.stands, m_storm.hit != 0);
            }
            else
                m_storm.from = -1;
        }
        return;
    }
    p->till(till);
    if (m_storm.hit != 0)
        p->hits(m_beat >= m_storm.from ? from : p->from());      // TRACK_APP_HITSTORM_R734 (the kick came on another bar)
    if (m_beat < m_storm.from && qAbs(p->from() - from) > 0.5)
    {
        m_storm.from = -1;                       // the DJ's loop or jump
        p->stop();
    }
}

#else

void TrackControl::stormMade() {}
void TrackControl::stormStage() {}
bool TrackControl::stormBars() const { return false; }
bool TrackControl::stormy() const { return false; }
void TrackControl::thunderTapped(const QString &) {}
void TrackControl::storm(int, int, bool, int) {}
bool TrackControl::stormMay() const { return false; }
void TrackControl::stormOff() {}
void TrackControl::stormBeat() {}

#endif
#endif // TRACKCONTROLSTORM_H
