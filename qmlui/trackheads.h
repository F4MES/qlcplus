/*
  Q Light Controller Plus - TRACK
  trackheads.h

  Sends the rig's moving heads where trackfigures.h says (TRACK_APP_ROOMFIGURES_R712).

  The engine goes on as it was: it draws a position, a figure (its hidden EFX) or an aim programme, with its size, its
  beats, its dice and all its rules. This is only the last step, from "which figure" to pan and tilt: a DMX source on the
  MasterTimer's own thread, fifty times a second, right after the EFX has moved on, so the light is as smooth as QLC+'s own
  figures and no hitch of the page shows in it. The EFX is the clock: its round is read, its own pan and tilt (which know
  nothing of the room) lie under this layer.

  Nothing jumps with the lamps lit: when the target leaps (another position, another figure, a round that starts over) the
  light glides there from where it is, and no motor is asked for more than it can do or walked to its end stop.

  It lies where the engine's easing layer lies (Replace, over the playbacks): his flashes, the ball, CONTROL's finger, a
  VC slider and Simple Desk are above it. Only for a group whose every head the room knows; any other rig is as before.
*/

#ifndef TRACKHEADS_H
#define TRACKHEADS_H

#include <QList>
#include <QMap>
#include <QMutex>
#include <QSharedPointer>
#include <QVector>

#include "dmxsource.h"
#include "trackfigures.h"
#include "trackline.h"                   // TRACK_APP_CONTROL2_R713: the line his finger drew
#include "trackhop.h"                    // TRACK_APP_HOP_R733: the hop on the kick
#include "trackshows.h"                  // TRACK_APP_HEADSHOWS_R729: the programmes he chose

class Doc;
class EFX;
class GenericFader;
class Universe;

class TrackHeads final : public DMXSource
{
public:
    explicit TrackHeads(Doc *doc);
    ~TrackHeads() override;

    /** The group's heads. False: the room does not know them all, so this group stays with QLC+'s own figures. The same heads
     *  again (the table made anew in the middle of a show): nothing happens to them */
    bool build(const QList<quint32> &fixtures);
    bool knows() const { return m_known; }

    /** What the engine draws now. All from the GUI thread */
    struct Want
    {
        QByteArray position;             // "Fan", "Wide Wave" ... (empty: an aim programme)
        int prog = ProgNone;
        EFX *efx = nullptr;              // the running figure, or none: the heads stand on the position
        bool figure = false;             // (for fits(): a figure that is not started yet)
        int shape = 0, rotation = 0, fx = 2, fy = 3;
        double width = 0.0, height = 0.0;    // the size it is on its way to
        double dx = 0.0, dy = 0.0, out = 0.0;
        int spread = 0, fan = 0;
        bool mirror = false;
        double fader = 0.5;
        double roundMs = 0.0;            // one round of the figure, or of the programme
        double most = 1.0;               // a programme: how much of its size it is drawn (trackFigStep: the pace)
        bool same(const Want &o) const;
    };
    void want(const Want &w);
    /** An aim programme's place in its round now, and how fast it goes on (rounds a millisecond) */
    void phase(double at, double rate);
    /** Nobody of ours aims the heads (SHOW OFF, a position he holds, the start scene): let go at once */
    void off(bool waits = false);
    bool on() const { return m_on; }
    /** TRACK_APP_CONTROL2_R713, CONTROL's DRAW: the seven run his line, over whatever the engine draws, until lineOff(); then they
     *  glide back to it. `at` = the rounds so far, `rate` = rounds a millisecond (a deck that stands still: 0) */
    void line(const TrackLine &l, double at, double rate);
    void linePhase(double at, double rate);
    void lineOff();
    /** TRACK_APP_HEADSHOWS_R729: one of the programmes runs over whatever the engine draws, until showOff(). `at` = its own beat now, `rate` =
     *  beats of its own a millisecond, `span` = how many of them it is to play (for the way round), `part` =
     *  how much of the engine's light all seven have, `open` = his FLASH is on the heads: no
     *  light is taken from them, and nobody hops. Called on every frame; CONTROL's line goes before it. False: the room has not all seven */
    bool show(int id, double at, double rate, double way, double span, double part, bool open);
    void showOff();
    void setBeams(bool on);              // TRACK_APP_BEAMS_R740
    /** TRACK_APP_HOP_R733: the hop on the kick (TrackShow::Blink) begins with so many teams. show()'s `at` counts its kicks, `span` = ms between two */
    void showHop(int teams, unsigned seed);
    /** TRACK_APP_SMOOTH_R733: the next programme show() or showOff() asks for comes to each head after so many ms (from the left, as trackFigRow()): until then it
     *  goes on in the one that runs. Empty: no more of that, all of them go now */
    void pass(const QVector<double> &ms);
    /** TRACK_APP_PARTY_R731: where in the room (TrackParty::Place) the picture that show() is asked for next stands */
    void showSpot(int spot);
    int shows() const { return m_showOn ? m_show.id : int(TrackShow::None); }
    /** TRACK_APP_TEAMS_R733: the team a head is on in two, prop and hop, as the programme has shared them out: 1 or 2 (0: not one of the seven) */
    int showTeam(int id, int dmx);
    /** TRACK_APP_DRAMA_R732: a glide to the programme's place takes no longer than this, as far as the motors can (0: as calm as ENERGY has it) */
    void showBy(double ms);
    /** ... or his own aims at the pillar under the wine shelf ("Soejle stop", CENTER COLUMN) are the place: the heads go there in the dark, as fast as
     *  they can. pillarAims(): his show has them for all seven (looked up anew: his show may have changed) */
    void showPillar(bool on);
    bool pillarAims();
    /** TRACK_APP_BALL_R733 (trackballrun.h): how the light goes round the ball in the build that show() is asked for */
    void showOrbit(const TrackOrbit &o);
    void showRound(const TrackPillarRun &r);          // TRACK_APP_ROUND_R740
    /** ... the three stand on the ball while the others have the programme's place (the last bar before a drop) */
    void showBall(bool on);
    /** ... and a glint: these of the three (bits, by their places in the row) go up to the ball in the dark, are lit there in `ms`, fall over `fall` ms after
     *  they stood full for `full`, and are home in the dark. Again with the same lamps: only the time is set right. False: no time to get there */
    bool glint(int lamps, double ms, double full, double fall);
    void glintOff();
    /** What it asks of the motors (1 = all they can) when one of its beats takes so long */
    double showAsks(int id, double beatMs);
    /** A function is about to be deleted: never look at it again */
    void forget();

    /** How much of its size the motors can follow (1 = all of it) */
    double fits(const Want &w) const;
    /** The beats of a round for the engine's figure on its position (trackFigRound) */
    int round(const Want &w, double raw, int tier, double beatMs, int was) const;
    /** One of the engine's positions as one head's pan and tilt, with no figure on it, at 60 % ENERGY */
    bool aimOf(const char *position, quint32 fixture, int *pan16, int *tilt16) const;

    void writeDMX(MasterTimer *timer, QList<Universe *> universes) override;

private:
    struct Head
    {
        quint32 fixture = 0;
        quint32 pan = 0, panFine = 0, tilt = 0, tiltFine = 0;    // channels; fine: invalid when there is none
        int address = 0;
        int dmx = 0;
        // the timer's own
        double round = 0.0;              // the last round read off the figure
        bool started = false;
        bool leap = true;                // another picture: choose the way to turn, and glide over to it
        bool fresh = true;               // the target's way is not known yet
        TrackFigPlace raw = { 0.0, 0.0 }, rawWay = { 0.0, 0.0 };     // the target a tick ago, and its way in that tick
        double rawPan = 0.0, rawTilt = 0.0;                          // ... as pan and tilt (16 bit), always the same way round
        double pan16 = 0.0, tilt16 = 0.0, panWay = 0.0, tiltWay = 0.0;   // the head a tick ago, and its way
        double gapPan = 0.0, gapTilt = 0.0, gapPanWay = 0.0, gapTiltWay = 0.0;   // from the target to the head when it leapt
        double gapMs = 0.0, gapFor = 0.0;
        // TRACK_APP_HEADSHOWS_R729
        quint32 dimmer = 0;              // its channel (invalid: none)
        bool stands = false;             // the hop: it stays where it was, lit, until its team first goes dark
        bool turns = false;              // it has to turn over on its way ...
        double dims = 1.0;               // ... and its light goes out for that, in a fifth of a second
        double keeps = 1.0;              // how much of its light it has
        double waits = 0.0;              // TRACK_APP_SMOOTH_R733: ms it goes on in the old programme
        // TRACK_APP_BALL_R733
        quint32 zoom = 0;                // its channel (invalid: none) ...
        int zoomTight = 0;               // ... and its narrowest beam there
        bool glints = false, goes = false;       // it has a glint; it is on its way to the ball, there, or not yet let go
        bool tight = false;              // this layer has its zoom now
        bool home = false, slow = false;         // back in the dark; and its light comes up again softly
        double hitMs = 0.0, leadMs = 0.0, fullMs = 0.0, fallMs = 0.0;
    };

    bool planOf(const Want &w, TrackFigPlan *plan) const;
    void beamOf(Universe *uni, Head &h, bool narrow);        // TRACK_APP_BALL_R733
    void beamsOf(Universe *uni);         // TRACK_APP_BEAMS_R740
    bool m_beams = false;                // his button: the narrowest beam, whatever runs
    QSharedPointer<GenericFader> m_beam; // ... over everything else that writes these zooms
    void leaveBall();
    void letGo();
    TrackFigPlace target(int i, bool live);
    const TrackShow &shared(int id, int spot = TrackParty::Middle);     // TRACK_APP_HEADSHOWS_R729: with who has which place
    void lights(Universe *uni, bool own);

    Doc *m_doc;
    bool m_known = false;
    bool m_on = false;
    int m_closing = 0;                   // ticks left to stand still in, until the figure under this layer has stopped
    mutable QMutex m_lock;               // between the GUI's calls and writeDMX()
    Head m_heads[TRACK_FIG_HEADS];
    Want m_want;
    TrackFigPlan m_plan, m_goal;         // as it is on this tick, and what it is on its way to (the slider, the melody)
    double m_size = 1.0, m_goalSize = 1.0;
    double m_progAt = 0.0, m_progRate = 0.0, m_progNow = 0.0;
    bool m_progNew = true;
    bool m_first = true;
    uint m_efxElapsed = 0;
    TrackLine m_line;                    // R713
    bool m_lineOn = false, m_lineNew = false;
    double m_lineAt = 0.0, m_lineNow = 0.0, m_lineRate = 0.0;
    TrackShow m_show;                    // TRACK_APP_HEADSHOWS_R729
    QMap<int, TrackShow> m_shares;
    int m_spot = TrackParty::Middle;     // TRACK_APP_PARTY_R731
    bool m_showOn = false, m_showOpen = false;
    TrackHop m_hop;                      // TRACK_APP_HOP_R733
    double m_hopKick = -1.0;             // the kick it has heard
    QVector<double> m_pass;              // TRACK_APP_SMOOTH_R733: asked for, and not begun yet
    TrackShow m_was;                     // ... the programme the heads that wait go on in
    bool m_wasOn = false;
    double m_wasNow = 0.0, m_wasRate = 0.0, m_wasSpan = 500.0;
    void hopKick(double count, double ms);
    void passes(int next);
    double m_showAt = 0.0, m_showNow = 0.0, m_showRate = 0.0, m_showWay = 1.0, m_showSpan = 32.0;
    double m_showPart = 1.0, m_part = 1.0;
    double m_showBy = 0.0;               // TRACK_APP_DRAMA_R732
    bool m_showPillar = false;
    double m_pillar[TRACK_FIG_HEADS][2] = { };                // pan and tilt, 16 bit
    TrackPillarRun m_round;              // TRACK_APP_ROUND_R740
    TrackOrbit m_orbit;                  // TRACK_APP_BALL_R733
    bool m_showBall = false;
    QSharedPointer<GenericFader> m_light;    // ... takes light away from single heads (a filter over the playbacks), nothing else
    bool m_whole = true;                 // nothing of ours in that one
    QSharedPointer<GenericFader> m_fader;
    bool m_empty = true;                 // nothing of ours in it
};

#endif // TRACKHEADS_H
