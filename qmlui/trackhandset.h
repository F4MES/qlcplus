/*
  Q Light Controller Plus - TRACK
  trackhandset.h

  TRACK_APP_HANDS_R714: the frame's rules, which are the same for every play of page 3: which key is chosen, whose finger is whose,
  what may run beside what, giving back (r23/GIVEBACK.md), the section, and what is lit when. Plain C++ as trackhands.h, so that
  the tests (r25/a/t) play the very code the app runs. trackcontrol3.cpp gives it the lamps and the clock and shows its frame.

  Licensed under the Apache License, Version 2.0 (the "License"), as the rest of QLC+: http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TRACKHANDSET_H
#define TRACKHANDSET_H


#include <algorithm>
#include <cmath>
#include <vector>
#include <string>
#include <memory>

#include "trackhands.h"

#define TRACK_HAND_FRESH    4.3      // beats: TRACK_APP_NEWPLAY_R725, a bar and a hair

class TrackHandSet
{
public:
    enum Phase { Down = 0, Move, Up, Cancel };
    struct Finger { int id = 0; TrackHand *play = nullptr; TrackHandFinger f; };

    std::vector<std::unique_ptr<TrackHand> > plays;
    TrackHandStage stage;
    std::string chosen;                  // the chosen key ("": none)
    std::vector<std::string> burstOf;    // whose stage.rings are
    bool hushed = false;                 // TRACK_APP_ONTOP_R717: light(): the breath before a bang, everything is black

    void add(TrackHand *play) { plays.push_back(std::unique_ptr<TrackHand>(play)); }
    TrackHand *play(const std::string &name) const
    {
        for (const std::unique_ptr<TrackHand> &p : plays)
            if (name == p->name())
                return p.get();
        return nullptr;
    }

    /* ---- the clock (beats, only forward; seconds) ---- */
    void clock(double b, double now)
    {
        // (somebody may ask what time it is between two ticks: what passed since the last TICK is tick()'s to say)
        stage.b = m_told ? std::max(stage.b, b) : b;
        if (m_told == false)
        {
            m_tickB = b;
            m_tickNow = now;
        }
        stage.now = now;
        m_told = true;
    }

    /* ---- the keys ---- */
    /** 0 off, 1 it runs, 2 it waits for the beat it is given back on */
    int state(const TrackHand *p) const { return p == nullptr || p->tool() || p->runs() == false ? 0 : p->back >= 0.0 ? 2 : 1; }
    void choose(const std::string &key)
    {
        const TrackHand *p = play(key);
        chosen = p != nullptr && p->key() ? key : std::string();
    }
    void tap(const std::string &key)
    {
        TrackHand *p = play(key);
        if (p == nullptr || p->key() == false)
            return;
        if (chosen == key)
        {
            letGoOf(p);
            chosen.clear();
            give(key);
        }
        else if (state(p) != 0)
            give(key);
        else
            chosen = key;
    }
    /** back on the 1; the same again while it waits: at once */
    void give(const std::string &key)
    {
        TrackHand *p = play(key);
        if (state(p) == 0)
            return;
        if (p->back >= 0.0 || stage.still)
            over(p, false);
        else if (p->waits() >= 0.0 && p->instead(with(p)))       // TRACK_APP_LANDDROP_R726: it waits for the drop: tapped again it comes now
            gather(p);
        else
            p->back = p->given(stage);           // (the next 1. TRACK_APP_THUNDER_R733: a storm: the next beat)
    }

    /* ---- his fingers. `id`: one number for every finger of every hand ---- */
    void finger(const std::string &key, int id, int phase, double u, double v)
    {
        if (std::isfinite(u) == false || std::isfinite(v) == false)
            return;
        TrackHandVec p;
        p.u = trackHandClamp(u, 0.0, TRACK_HAND_WIDE);
        p.v = trackHandClamp(v);
        if (phase == Down)
        {
            if (has(id))                 // TRACK_APP_FIX_R716: nobody said that it was lifted: what it held is let go of first
                finger(std::string(), id, Cancel, 0.0, 0.0);
            TrackHand *of = play(key);
            if (of == nullptr || (stage.still && of->tool() == false))
                return;
            Finger n;
            n.id = id;
            n.play = of;
            n.f.id = id;
            n.f.p = n.f.p0 = n.f.was = p;
            n.f.b0 = stage.b;
            n.f.way.push_back(here(p));
            m_fingers.push_back(n);
            took(of);
            of->back = -1.0;
            m_touched[of] = stage.b;
            of->down(m_fingers.back().f, with(of));
            gather(of);
            return;
        }
        Finger *g = nullptr;
        for (Finger &n : m_fingers)
            if (n.id == id)
                g = &n;
        if (g == nullptr)
            return;
        TrackHand *of = g->play;
        if (phase == Move)
        {
            if (p.u == g->f.p.u && p.v == g->f.p.v)
                return;
            g->f.was = g->f.p;
            g->f.p = p;
            TrackHandFinger::At at = here(p);
            at.b = std::max(at.b, g->f.way.back().b);
            g->f.way.push_back(at);
            while (g->f.way.size() > 2 && at.b - g->f.way.front().b > 0.25)
                g->f.way.erase(g->f.way.begin());
            if (of != nullptr)
            {
                m_touched[of] = stage.b;
                of->move(g->f, with(of));
                gather(of);
            }
            return;
        }
        TrackHandFinger f = g->f;
        drop(id);
        f.gone = phase == Cancel;
        const TrackHandFinger::At &a = f.way.front(), &z = f.way.back();
        if (f.gone == false && f.way.size() > 1 && stage.b - stage.ago - z.b <= 0.28)
        {
            const double d = std::max(0.03, z.b - a.b);
            f.speed.u = (z.u - a.u) / d;
            f.speed.v = (z.v - a.v) / d;
        }
        if (of != nullptr)
        {
            m_touched[of] = stage.b;
            of->up(f, with(of));
            gather(of);
        }
    }
    bool held(const TrackHand *p) const
    {
        return std::any_of(m_fingers.begin(), m_fingers.end(), [p](const Finger &n) { return n.play == p; });
    }
    bool has(int id) const
    {
        return std::any_of(m_fingers.begin(), m_fingers.end(), [id](const Finger &n) { return n.id == id; });
    }
    /** TRACK_APP_FIX_R716: ... and it holds something. (Its play may have ended by itself: the finger is there, and plays nothing) */
    bool holds(int id) const
    {
        return std::any_of(m_fingers.begin(), m_fingers.end(), [id](const Finger &n) { return n.id == id && n.play != nullptr; });
    }
    /** how far this place is from where that finger is, room lengths (9: there is no such finger) */
    double from(int id, double u, double v) const
    {
        for (const Finger &n : m_fingers)
            if (n.id == id)
                return std::hypot(u - n.f.p.u, v - n.f.p.v);
        return 9.0;
    }
    /** another light has the heads now (page 1's TOUCH): the plays that had them are over, at once */
    void took() { took(nullptr); }
    /** a play is touched by a button or a knob instead of a finger: the same rules */
    TrackHandStage &begins(TrackHand *p)
    {
        took(p);
        p->back = -1.0;
        m_touched[p] = stage.b;
        return with(p);
    }
    void said(TrackHand *p) { gather(p); }
    /** the stage as this play sees it, for its marks */
    const TrackHandStage &look(const TrackHand *p) { return with(p); }

    /* ---- time ---- */
    /** a new section begins on this beat. `on`: nothing of his ends (BLACKOUT is on, r23/BLACKOUT.md rule 9) */
    void section(bool on)
    {
        for (const std::unique_ptr<TrackHand> &p : plays)
        {
            if (p->lives() == false)
                continue;
            const bool was = p->runs();
            // TRACK_APP_NEWPLAY_R725 (the night of 12-26: BOUNCE, HARP, CROWD and SWING tapped on the drop were over 0.3 to 1.7 s later - seven
            // times): what he has touched within the last bar is meant for the section that begins. Not HARP (its chord rings on
            // this very beat) and not LASER (live: it is over when the finger is)
            const std::map<const TrackHand *, double>::const_iterator t = m_touched.find(p.get());
            const std::string name = p->name();
            stage.fresh = p->tool() == false && name != "HARP" && t != m_touched.end() && stage.b - t->second <= TRACK_HAND_FRESH;
            p->section(with(p.get()), on || held(p.get()) || stage.fresh || p->finishes());
            stage.fresh = false;
            if (was && p->runs() == false && p->tool() == false && stage.land == TrackHandStage::NoLanding)
                stage.land = TrackHandStage::RoomLanding;
            gather(p.get());
        }
    }
    void tick()
    {
        stage.db = trackHandClamp(stage.b - m_tickB, 0.0, 0.5);
        stage.dt = trackHandClamp(stage.now - m_tickNow, 0.0, 0.1);
        m_tickB = stage.b;
        m_tickNow = stage.now;
        for (const std::unique_ptr<TrackHand> &p : plays)
        {
            // (TRACK_APP_GAMES_R733: what has its own clock is not held back by a deck that stands still, or that was set back)
            if (p->back >= 0.0 && (p->runs() == false || stage.b >= p->back || (p->ownClock() && (stage.still || p->back > stage.b + 5.0))))
            {
                const bool runs = p->runs();
                p->back = -1.0;
                if (runs)
                    over(p.get(), true);
            }
            if (p->lives())
            {
                p->tick(with(p.get()));
                gather(p.get());
            }
        }
    }
    /** all of it over, at once (SHOW OFF, another track; `tools` false: a deck that stands still). `own` false: but for what has its own clock (R733) */
    void stop(bool tools = true, bool own = true)
    {
        for (const std::unique_ptr<TrackHand> &p : plays)
        {
            if (p->ownClock() && own == false)
                continue;
            p->back = -1.0;
            if (tools || p->tool() == false)
            {
                if (p->lives())
                    p->stop();
                forget(p.get());
            }
        }
        stage.land = TrackHandStage::NoLanding;
    }

    /* ---- the light ---- */
    bool lives() const
    {
        return std::any_of(plays.begin(), plays.end(), [](const std::unique_ptr<TrackHand> &p) { return p->lives(); });
    }
    /** one of them has the room (page 2's lights wait) */
    bool room() const
    {
        return std::any_of(plays.begin(), plays.end(), [](const std::unique_ptr<TrackHand> &p) { return p->runs() && (p->takes() & TrackHand::TakesRoom) != 0; });
    }
    /** every lamp of this frame. `dark`: DARK TO THE 1 is on since that beat (under 0: it is not): only what a finger is on, or was put on after it,
     *  is seen; `landing`: the first beat of a landing or a drop is the whole room's (but for a
     *  tool under his finger, and for what rings out: a bang, a chord) */
    void light(TrackHandFrame *f, double dark, bool landing)
    {
        f->assign(stage.lamps.size(), TrackHandLight());
        bool hush = false;
        for (const std::unique_ptr<TrackHand> &p : plays)
            hush = hush || (p->runs() && p->hushes(stage.b));
        for (int round = 0; round < 2; round++)          // LASER lies on top of the others
            for (const std::unique_ptr<TrackHand> &p : plays)
            {
                if (p->lives() == false || p->tool() != (round == 1))
                    continue;
                const TrackHandFrame before = *f;
                p->light(with(p.get()), *f);
                for (size_t i = 0; i < f->size(); i++)                       // TRACK_APP_WHITE_R718: whose light this lamp has now
                    if ((*f)[i].l > before[i].l || (*f)[i].l < before[i].l || std::equal((*f)[i].eyes, (*f)[i].eyes + 8, before[i].eyes) == false)
                        (*f)[i].heat = p->ownHeat();
                const std::map<const TrackHand *, double>::const_iterator t = m_touched.find(p.get());
                const bool his = held(p.get()) || (t != m_touched.end() && t->second >= dark);
                if ((dark >= 0.0 && his == false) || (landing && p->tool() == false && p->runs() && p->drops() == false && p->ownClock() == false))
                {
                    // not seen now, but its heads keep moving: they are where they shall be when it is
                    for (size_t i = 0; i < f->size(); i++)
                    {
                        TrackHandLight seen = before[i];
                        const TrackHandLight &own = (*f)[i];
                        seen.aim = own.aim; seen.at = own.at; seen.pan = own.pan; seen.tilt = own.tilt; seen.quick = own.quick;
                        seen.pool = own.pool; seen.way = own.way; seen.lit = own.lit; seen.clear = own.clear;
                        (*f)[i] = seen;
                    }
                }
            }
        hushed = hush && landing == false;
        if (hush && landing == false)
            for (TrackHandLight &p : *f)
            {
                p.m = p.l = 0.0;
                std::fill(p.eyes, p.eyes + 8, static_cast<unsigned char>(0));
            }
    }

private:
    TrackHandFinger::At here(const TrackHandVec &p) const
    {
        TrackHandFinger::At a;
        a.b = stage.b - stage.ago;               // (TRACK_APP_PUSH_R716)
        a.now = stage.now;
        a.u = p.u;
        a.v = p.v;
        return a;
    }
    TrackHandStage &with(const TrackHand *p)
    {
        stage.fingers.clear();
        for (const Finger &n : m_fingers)
            if (n.play == p)
                stage.fingers.push_back(n.f);
        return stage;
    }
    void gather(const TrackHand *p)
    {
        while (burstOf.size() < stage.rings.size())
            burstOf.push_back(p->name());
    }
    void drop(int id)
    {
        m_fingers.erase(std::remove_if(m_fingers.begin(), m_fingers.end(), [id](const Finger &n) { return n.id == id; }), m_fingers.end());
    }
    void forget(const TrackHand *p)
    {
        // its fingers are still on the glass, but they hold nothing any more
        for (Finger &n : m_fingers)
            if (n.play == p)
                n.play = nullptr;
    }
    void letGoOf(const TrackHand *p)
    {
        std::vector<int> ids;
        for (const Finger &n : m_fingers)
            if (n.play == p)
                ids.push_back(n.id);
        for (int id : ids)
            finger(std::string(), id, Cancel, 0.0, 0.0);
    }
    void took(const TrackHand *of)
    {
        // what wants the same lamps takes over from the older one, at once. LASER is only the bars': it goes on under the others as
        // long as his finger is on it
        const int takes = of != nullptr ? of->takes() : int(TrackHand::TakesRoom);
        for (const std::unique_ptr<TrackHand> &p : plays)
        {
            if (p.get() == of || p->lives() == false)
                continue;
            if (p->tool())
            {
                if ((of != nullptr && (takes & TrackHand::TakesBars) != 0) || held(p.get()) == false)
                {
                    p->stop();
                    forget(p.get());
                }
            }
            else if ((takes & TrackHand::TakesRoom) != 0 && p->runs())
            {
                p->stop();
                p->back = -1.0;
                forget(p.get());
            }
            else if (of != nullptr && of->tool() && (p->takes() & TrackHand::TakesBars) != 0)
                p->robbed(with(p.get()));
        }
    }
    void over(TrackHand *p, bool lands)
    {
        const int land = p->landing();
        p->stop();
        p->back = -1.0;
        forget(p);
        if (lands)
            stage.land = std::max(stage.land, land);
        stage.logs.push_back(std::string("off:") + p->name());
    }
    bool m_told = false;
    double m_tickB = 0.0, m_tickNow = 0.0;
    std::vector<Finger> m_fingers;
    std::map<const TrackHand *, double> m_touched;       // when his hand was last on it, beats
};

#endif // TRACKHANDSET_H
