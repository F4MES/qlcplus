/*
  Q Light Controller Plus
  trackengine.h

  The automatic busker behind the Track page.

  A palette and a cast, not five roles running at once:

    * ONE colour at a time, put on every lit group through the scenes that
      share its name (Lasergreen + AniGreen + StrobesGreen ...). It changes
      only when a break or a drop starts, or every 32 bars. Drops may add one
      accent colour on a single group. Never three.

    * An ENERGY-budgeted CAST: the base plus up to three effects in a
      groove or four in a drop; breaks normally use the base alone.
      Groups outside the cast sit at zero.

    * Each group keeps its character: a static colour in the groove, its
      chases and patterns in a drop, flashes on the hits. Laser positions
      are sticky and only change inside a one-beat dark gap at a break.

    * Intensity lives on the groups' master dimmers - the same channels the
      Group Dimmer sliders move - through one hidden scene per FIXTURE. That
      split is what lets the engine move light without a single chaser:
      chases, ping-pong, odd/even, sparkle and fill run across a group's
      fixtures in whatever colour the palette holds, and a 40 ms timer lets
      the dimmers breathe on the beat.

    * Every section draws a fresh MOVE per group at random - pattern, step
      length, pulse depth and accent rhythm - from a menu that grows with
      the energy: low energy gets a static look, the middle gets colour
      changes and a soft pulse, high energy gets everything. Two sections
      never look quite the same.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TRACKENGINE_H
#define TRACKENGINE_H

#include <QElapsedTimer>
#include "trackstagepolicy.h"
#include "tracklive.h"   // TRACK_APP_LIVE_R732
#include "trackballrun.h"                // TRACK_APP_BALL_R733
#include "trackpillarrun.h"              // TRACK_APP_ROUND_R740
#include "trackbars.h"   // TRACK_APP_BARS_R728
#include "trackcalm.h"   // TRACK_APP_CALMDROP_R732
#include "trackbarways.h"   // TRACK_APP_BARWAYS_R731
#include "trackkickwave.h"   // TRACK_APP_KICKWAVE_R731
#include "trackturns.h"      // TRACK_APP_TURNS_R733
#include "trackduet.h"       // TRACK_APP_DUET_R734
#include "trackbreath.h"     // TRACK_APP_STROBES_R738
#include "trackflow.h"       // TRACK_APP_FLOW_R736
#include "tracklift.h"       // TRACK_APP_LIFT_R739
#include "tracktaste.h"              // TRACK_APP_TASTE_R743
#include "trackparty.h"  // TRACK_APP_PARTY_R731 (not trackshows.h: its TrackShow and trackshow.h's are two)
#include "trackbarsink.h"   // TRACK_APP_BARS_R731
#include "trackbarkick.h"   // TRACK_APP_BARS_R731
class TrackThrough;                      // TRACK_APP_SMOOTH_R733 (tracksmooth.h)
#include "trackcasambi.h"                // TRACK_APP_BRIDGE_R730
#include "barcoverage.h" // C20261020: actual per-bar eye counts
#include "showphrases.h"
#include "programlottery.h"
#include "scenevalue.h"      // B23 H3
#include <QVariantList>
#include <QPoint>
#include <QStringList>
#include <QVector>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QHash>
#include <QList>
#include <QFile>
#include <QByteArray>
#include <QMap>
#include <QSet>
#include <QJsonObject>       // R410_LAB: the lab's store

class Function;
class Fixture;
class Scene;
class Doc;
class TrackControl;                // TRACK_APP_CONTROL_R711 (trackcontrol.h)
struct R711Beat                    // ... inside a beat the engine's own calls are not his hand
{
    explicit R711Beat(TrackControl *c);
    ~R711Beat();
    R711Beat(const R711Beat &) = delete;
    R711Beat &operator=(const R711Beat &) = delete;
    TrackControl *control;
};
class TrackHeads;                  // TRACK_APP_ROOMFIGURES_R712 (trackheads.h)
class TrackBlinder;                // TRACK_APP_BLINDER_R745 (trackblinder.h)
class TrackSlowMo;                 // TRACK_APP_SLOWMO_R742 (trackslowmo.h)
class TrackBarMirrors;             // TRACK_APP_BARWAYS_R731 (trackbarmirrors.h)
struct MicTap;                     // R467_MIC_CHECK (track_runtime/miccheck.inc.cpp)
class QSettings;
class QRandomGenerator;

#define ENGINE_ROLE_COLOR     0
#define ENGINE_ROLE_MOTION    1
#define ENGINE_ROLE_POSITION  2
#define ENGINE_ROLE_FLASH     3
#define ENGINE_ROLE_IDLE      4
#define ENGINE_ROLE_COUNT     5

/* generated dimmer patterns, run across a group's fixtures */
#define ENGINE_PAT_STATIC     0
#define ENGINE_PAT_CHASE      1
#define ENGINE_PAT_PINGPONG   2
#define ENGINE_PAT_ODDEVEN    3
#define ENGINE_PAT_HALVES     4
#define ENGINE_PAT_SPARKLE    5
#define ENGINE_PAT_FILL       6
#define ENGINE_PAT_COUNT      7

#define SETTINGS_ENGINE_ROLES     QStringLiteral("trackengine/roles")
#define SETTINGS_ENGINE_GROUPOFF  QStringLiteral("trackengine/groupoff")
#define SETTINGS_ENGINE_MASTER    QStringLiteral("trackengine/master")
// R519_FIXB_MASTER_KEY (night 10-30): tonight's MASTER, "<night>;<level>" - back after a restart the same
// night (noon to noon, as the RIG faders); another night starts at 100 % as before
#define SETTINGS_ENGINE_MASTER_NIGHT QStringLiteral("trackengine/master-night")
#define SETTINGS_ENGINE_ACCENT    QStringLiteral("trackengine/accent")
#define SETTINGS_ENGINE_PUNCH     QStringLiteral("trackengine/punchdrops")   // runde 322: kick/bass of the last 60 DROPS (317/318: "trackengine/punch", per track - not read)
#define SETTINGS_ENGINE_HOLDBARS  QStringLiteral("trackengine/holdbars")
#define SETTINGS_ENGINE_HOLDAUTO  QStringLiteral("trackengine/holdauto")  // runde 189: the fader picks the hold
#define SETTINGS_ENGINE_CLOCKCURVE QStringLiteral("trackengine/clockcurve")   // 28 percents: 20:00, 20:15 ... 02:45 (runde 211; six hourly ones before, still read)
#define ENGINE_CLOCK_POINTS 28
// runde 211 (Tobias): the closing sequence - the last five minutes to closing
// time bring the room down to dark, and the hazer off - can be switched off
#define SETTINGS_ENGINE_CLOSING   QStringLiteral("trackengine/closing-v2")   // R458_CLOSING_OFF: off until switched on (a new key)
#define SETTINGS_ENGINE_STUTTER   QStringLiteral("trackengine/stutterRate")   // R420_STUTTER
#define ENGINE_CLOSING_SECS       300
// R458_LAST_TRACK (track_runtime/lasttrack.inc.cpp)
#define ENGINE_LAST_SHOW_MIN      10        // the button shows this many minutes before closing
#define ENGINE_LAST_WAIT_MIN      60        // the clock's closing waits this long for the last track
#define ENGINE_LAST_OUTRO_BEATS   32        // no OUTRO flag: the last 32 beats are the outro
#define ENGINE_LAST_END_LID       0.25      // the closing lid at the track's last beat
#define ENGINE_HOUSE_LEVEL        1.00      // R479_LAST_WHITE_DEFS (10-17): full - "rammer 100%" (was 0.40, the soft white)
#define ENGINE_HOUSE_IN_MS        8000      // the haze down
#define ENGINE_HOUSE_RISE_MS      2000      // the white the rest of the way up (fader down, deck stopped)
#define ENGINE_LAST_AIR_MS        500       // the deck off air this long in the outro: the end
#define ENGINE_LAST_AIR_MID_MS    4000      // ... before the outro (a cut for the crowd to sing is no end)
#define ENGINE_LAST_AUTO_MS       3000      // R484_LF_DEFS (10-19): every fader down MORE than this, not armed: LAST TRACK ("i mere 3 sekunder")
#define ENGINE_LAST_LOUD          26        // a beat with music: a tenth of the track's own top (m_audLevel)
#define ENGINE_HOUSE_HOLD_MS      300000    // five minutes of white
#define ENGINE_HOUSE_OUT_MS       30000     // then down to nought
// R467_HAZE_NAG (track_runtime/hazenag.inc.cpp)
#define ENGINE_HAZE_NAG_MIN       10        // the haze at 0 this long ...
#define ENGINE_HAZE_NAG_FROM_H    22        // ... from 22:00 ...
#define ENGINE_HAZE_NAG_TO_H      8         // ... to 08:00
#define ENGINE_HAZE_NAG_LATER_MIN 30        // LATER: quiet this long
// R484_HZ_DEFS (Tobias 10-20: "haze +70 procent ikke vaere en knap ... faderen bliver 'elastisk' ... ryger tilbage til 70 naar man slipper faderen";
// 10-20: "lav
// AUTO knappen til haze" / "Det samme princip skal gaelde for haze (husk at haze baade skal huske
// baade fan og haze output)")
#define ENGINE_HAZE_REST          0.70      // default only; hazeLimit() is the saved elastic threshold
#define ENGINE_HAZE_AUTO_STEP_MS  1200      // AUTO moves haze and fan 1 % at most this often (under the log's 1.5 s)
#define SETTINGS_ENGINE_ATMOSROW  QStringLiteral("trackengine/atmos-row")       // HAZE & FAN BY CLOCK: "h:f,h:f,..." (-1 = none)
#define SETTINGS_ENGINE_ATMOSOWN  QStringLiteral("trackengine/atmos-row-own")   // his points: "12,20"
#define SETTINGS_ENGINE_ATMOSVIEW QStringLiteral("trackengine/atmos-view")      // the nights the row learns from
// R469_GROUP_FLASH (track_runtime/padflash.inc.cpp)
#define ENGINE_PAD_FLASH_MS       3000      // a held pad nobody refreshed lets go
// R470_SYNC (track_runtime/sync.inc.cpp)
#define ENGINE_SYNC_MAX_MS        150       // the light moved at most this, either way
#define ENGINE_SYNC_TAPS          16        // taps in a round
#define ENGINE_SYNC_FAR_MS        200       // a tap further off the beat is left out
#define ENGINE_SYNC_BLINK_MS      90        // round 2: the strobes' blink
// R470_CLOCK_HAND (track_runtime/clockhand.inc.cpp)
#define ENGINE_HAND_MIN_SAMPLES   150       // 30 s of his hand in a quarter hour before it counts
// R473_ATMOS (track_runtime/clockhand.inc.cpp): his hand on the hazer, kept - not used
#define ENGINE_ATMOS_CELLS        96        // the night's quarter hours, noon to noon
#define ENGINE_ATMOS_NIGHTS       120       // nights kept (about four months)
#define ENGINE_COOLDOWN_MS        (12 * 60 * 1000)   // a programme that ran is drawn again reluctantly for this long
// The ceiling on WHITE on a strobe - 70 % of full (Tobias, 2026-09-22).
// Those lamps at a full white are painful to stand in front of, and it
// applies whether the white comes from a real white channel or is made from
// red, green and blue on the two models here that have no white channel.
#define ENGINE_STROBE_WHITE       178
#define R541_FAV_PCT              50     // R541_FAV_DEFINE: the strobes' draws from his GOOD programmes, in %
#define SETTINGS_ENGINE_BASE      QStringLiteral("trackengine/base")
#define SETTINGS_ENGINE_LOG       QStringLiteral("trackengine/log")
#define SETTINGS_ENGINE_STARS     QStringLiteral("trackengine/stars")
#define SETTINGS_ENGINE_FULLAUTO  QStringLiteral("trackengine/fullauto")
#define SETTINGS_ENGINE_RATING    QStringLiteral("trackengine/rating")
#define SETTINGS_ENGINE_BANNED    QStringLiteral("trackengine/banned")
#define SETTINGS_ENGINE_AUTORATING QStringLiteral("trackengine/auto-rating-v1")
#define SETTINGS_ENGINE_RATINGON  QStringLiteral("trackengine/ratingon")
#define SETTINGS_ENGINE_SEEN      QStringLiteral("trackengine/seen")
// runde 184: what one night remembers across a restart (see nightKey())
#define SETTINGS_ENGINE_NIGHT     QStringLiteral("trackengine/night")
#define SETTINGS_ENGINE_ROOMAUTO  QStringLiteral("trackengine/roomauto")
#define SETTINGS_ENGINE_GROUPTRIM QStringLiteral("trackengine/grouptrim")

/** Beats of stage time that count as one "showing". A section is 32-64 beats,
 *  so 64 is roughly "it was up for a section". Exposure is measured in these,
 *  because a verdict has to be read against how much of the night the program
 *  was actually on: three thumbs down on something that ran all night is
 *  nothing, three on something that appeared twice is a verdict. */
#define ENGINE_RATE_EXPOSURE 64.0

/** What one thumb UP is worth against one thumb DOWN.
 *
 *  They are not the same act. A look he likes simply plays on - there is
 *  nothing to do, and no reason to reach for the screen. A look he dislikes
 *  is in his face until he changes it, so a thumb down is the reflex and a
 *  thumb up is a deliberate detour. Counting them one for one would read the
 *  rare deliberate act as the weaker signal, which is backwards. */
#define ENGINE_RATE_UPVOTE 3.0
#define ENGINE_NEXT_SALVO_MS 2000        // R428_NEXT_SALVO: a NEXT this soon after the last is a search, no verdict

/** What an AIMED verdict is worth against a spread one.
 *
 *  A tap on a thumb lands on every program on stage and is a guess about
 *  which of them was the point. A long press followed by a tap on a group is
 *  not a guess - he stopped, looked at the list and pointed. It costs him a
 *  second he does not always have, so when he spends it, it should be worth
 *  spending. Three spread taps' worth. */
#define ENGINE_RATE_AIMED 3

/** Which bucket a verdict lands in. A look that is wrong in a break can be
 *  the best thing in the room on a drop, so one number per program would
 *  average the two into "meh". Four is the same split the engine already
 *  picks by, so nothing new has to be decided. */
#define ENGINE_RATE_BREAK   0
#define ENGINE_RATE_BUILD   1
#define ENGINE_RATE_DROP    2
#define ENGINE_RATE_NORMAL  3
#define ENGINE_RATE_BUCKETS 4

/** Everything the engine needs to know about one function, derived once. */
struct TrackFuncInfo
{
    quint32 id = 0;
    QString name;
    QString path;
    int type = 0;
    int role = -1;            // assigned role, -1 = not used
    int guess = -1;           // what the classifier would say
    QSet<QString> groups;     // fixture groups it touches
    QString colour;           // canonical colour name, or empty
    bool step = false;        // sits inside a chaser or sequence
    bool setsColour = true;   // writes a colour channel of its own (a colourless
                              // dimmer chase does not, and may run under any colour)
    bool aims = false;        // writes a pan or tilt channel in some step: it steers
                              // the heads itself, so the engine's sweep steps aside.
                              // A dimmer walk does not, and the sweep runs under it.
    QString family;           // the figure, not the name: "Row", "Eyes", "Span" ...
    QString partner;          // runde 243: the partner of a two-colour programme
                              // (its name's tag: Fire, Ice, Deep ...), or empty
    quint32 scatter = 0;      // nameScatter(name): the ORDER candidates() sorts by.
                              // Not the id - see candidates() for why that was
                              // the reason every section looked like the last
    bool coversColour = false; // paints a colour on EVERY fixture of its group, in
                              // every step - so the group's own colour scene under
                              // it is not just redundant, it is HTP-added on top
    bool frozen = false;      // a chaser that can never step: nothing to run
    bool junk = false;        // blackout / reset / test / copy ...
    bool dimmer = false;      // sets a master dimmer itself (HTP beats the group dimmer)
    int tier = -1;            // tagged for break (0) / groove (1) / drop (2), or any
    bool sweep = false;       // continuous movement (EFX / chaser of positions)
    uint durationMs = 0;      // a chaser's step (or an EFX cycle) in ms, 0 = unknown
    qreal beats = 0.0;        // ... or in beats, when the chaser runs in Beats tempo
    bool oneShot = false;     // runs once and stops: retriggered on the beat
    bool generated = false;   // made by the engine (a palette colour the group lacked)
    // R410_LAB: a LASER LAB look (AUTO Programs/Laser Lab) and what the
    // operator said about it - the ENERGY window it may run in, CALM
    bool lab = false;
    bool labCalm = false;
    qreal labMin = 0.0;
    qreal labMax = 1.0;
    int stars = 0;            // energy 1..3: when this may run (0 = not applicable)
    int starsGuess = 0;       // what the engine would say, from tempo and name
    int fixtureCount = 0;     // how many fixtures it touches - a full look beats a part
    qreal litShare = 1.0;     // how much of what it touches is lit, averaged over its steps
    qreal minLit = 0.0;       // the lowest master dimmer any step leaves any of its lamps
    qreal peakLit = 0.0;      // runde 259: the BRIGHTEST lamp in its darkest step - "at
                              // least one lamp on" (Tobias), 0..1
    TrackBarCoverage barCoverage; // C20261020: measured steps, never a name heuristic
    QByteArray outputKey;    // C20261020_FRESH: exact static output/timing; empty for opaque effects
    QByteArray drawKey;      // R504_GEN_DJ_KEY: a front/back wave draws on its sibling wave's ticket (empty = outputKey)
    qreal beamShare = 1.0;    // runde 338: litShare counted in BEAMS - a laser bar's eight
                              // eyes each count, so "one eye per bar" is 1/8, not 1
    bool fullBank = false;    // runde 338: some step has 3/4 or more of the lamps it touches
                              // at 200+ on their dimmer (3 lamps or more) - a bank at full
    int strobeLit = 0;        // TRACK_APP_STROBEROW_R670: the most lamps of a strobe group one step lights (0 = not measured)
    int strobeWalk = 0;       // ... 1 = the lit lamp(s) walk the row to and fro, 2 = any other walk or a still picture
                              // at (0..1); 0 = can promise nothing (runde 231)

    /* ---- the operator's verdict, per section kind ---- */
    /** Verdict POINTS, not taps. A spread thumb is worth 1, an aimed one
     *  (long press onto a group) ENGINE_RATE_AIMED. The distinction lives
     *  here rather than in a fifth counter, so nothing downstream - not the
     *  weight, not the SETUP row, not rebuild_ratings.py - has to know which
     *  kind a verdict was. The cost is that "5" no longer means five taps,
     *  which is why it says so on this line. */
    int up[ENGINE_RATE_BUCKETS] = { 0, 0, 0, 0 };
    int down[ENGINE_RATE_BUCKETS] = { 0, 0, 0, 0 };
    /** Beats this program has spent on stage, per section kind. The
     *  denominator: a verdict counts for as much as the program is rare. */
    int seen[ENGINE_RATE_BUCKETS] = { 0, 0, 0, 0 };
    /** Never again, whatever the counts say. A hard flag on purpose: it is
     *  the one thing the operator wants to be certain of, and it must not be
     *  at the mercy of a score that can drift back up on one good night. */
    bool banned = false;
};

/** How one group moves inside a section. Drawn at random when the section
 *  starts, from a menu that depends on the section type and the energy. */
struct TrackMove
{
    int pattern = ENGINE_PAT_STATIC;
    int rhythm = 0;           // C20261022: 0 straight, 1 tresillo, 2 offbeat, 3 paired steps
    int stepBeats = 4;        // beats per pattern step: 1 = every beat, 4 = every bar
    qreal pulse = 0.0;        // how deep the dimmers breathe on the beat, 0..1
    int pulseOn = 0;          // 0 every beat, 1 beats 1+3, 2 beats 2+4, 3 downbeat only
    int colourBars = 0;       // accent group: swap palette/accent every N bars (0 = hold)
    bool flashBar = false;    // a hit on the downbeat of every second bar
    bool ownChaser = false;   // run one of the user's chases/EFX instead of a pattern
    int breatheBars = 0;      // slow sine on the level over this many bars (breaks)
    int phase = 0;            // random start offset into the pattern
    int subSteps = 1;         // pattern steps per beat: 1, 2 = eighths, 4 = sixteenths (stepBeats 1 only)
    qreal texture = 0.0;      // per-fixture level spread among the lit ones, 0..0.3 - a flat group looks static
    bool bare = false;        // strobes: blink one at a time with nothing lit behind them
    int width = 1;            // chase / pingpong: how many neighbours are lit together (runde 338)
    int formMask = 0;         // R488_DX_MASK_FIELD: a drop form's own picture (dropforms.inc.cpp), 0 none
    qreal drawnE = -1.0;      // the energy this move was drawn at (-1 = m_movesEnergy's) - runde 264
    bool r671Up = false;      // TRACK_APP_STROBEDROP_R671: a drop's strobe walk brought up to a lamp a beat (not kept in a saved look)
    qreal sway = 0.0;        // R675: live soft halves/odd-even contrast, independent of pulse depth
    int r730m = 0;           // TRACK_APP_BARWAYS_R731: how the laser bars' mirrors move under it (TrackBarWays::Way + 1), 0 not at all
    int r728 = 0;            // TRACK_APP_BARS_R728: the laser bars' picture (trackbars.h), 0 none; r728u: beats a step
    int r728u = 1;
    bool r728p = false;      // ... and it pumps on the kick
    int r730 = 0;            // TRACK_APP_BARS_R731: a kick-chase's colours, its soft row, its steps a beat; or colours that stand
};

/** A figure for a group of moving heads: a hidden EFX run RELATIVE to the
 *  aimed position, so it rides on whatever position scene holds the heads.
 *  Drawn per section from the energy, like the moves. */
struct TrackSweep
{
    int shape = -1;           // EFX::Algorithm, -1 = none: the heads hold their aim
    int width = 0;            // pan reach, 0..127
    int height = 0;           // tilt reach, 0..127
    int rotation = 0;         // degrees
    int beats = 8;            // one figure per this many beats
    int spread = 0;           // 0 in unison, 1 a wave across the heads, 2 one after another
    bool mirror = false;      // every second head runs the figure backwards
    int fan = 0;              // start offset per head, degrees (0 = all at the same point)
    int fx = 2;               // lissajous frequencies
    int fy = 3;
    int dx = 0;               // aim jitter: the figure's centre off the aimed position, pan / tilt
    int dy = 0;
    // What the figure was drawn FOR, so applySweep() can rescale it live:
    // width, height and beats above are the size and pace at `drawnE`; the
    // fader is read every beat and the running EFX is stretched or shrunk
    // by the ratio of the tier's reach and pace curves at the two energies.
    // Until 2026-09-18 a figure kept the size it was born with for the whole
    // section, and the fader did nothing visible until the next one.
    int tier = 1;             // 0 break, 1 groove / build, 2 drop
    bool drive = false;       // a groove high in the track's own range: the
                              // curves are read half way towards the drop's
    qreal drawnE = 0.5;       // the energy the size and pace were drawn at
    // The draw's FLOOR on the pace, kept apart from `beats` (runde 271).
    // `beats` is the curve's value (sweepPace x dice) and is what the live
    // ratio in applySweep() scales; the floors - FULL AUTO's 16/24 beats on
    // the heads, a drop style's 8 or 16 - are applied after the scaling. They
    // used to be written INTO `beats`, and the ratio then scaled the floor:
    // a base drawn at 100 % in a drop (curve 4, floor 16) pulled to 81 %
    // ran 16 x 1.95 = 31 beats, and the next draw at 81 % gave 16 again - a
    // sawtooth on the heads' pace; pushed from 60 to 79 % it quickened to 12,
    // under its own floor. The closing's slow fall sped the support heads up
    // at every redraw.
    int minBeats = 3;
    // FULL AUTO's role floor (runde 290, Tobias: "alt skal skalere efter
    // energi-slideren"): 0 none, 1 the base, 2 a support group. applySweep()
    // reads the floor off the SLIDER on every beat - the base 16 -> 8 beats a
    // figure over 50-100 %, support 24 -> 12 over 40-100 %. It was a flat 16 /
    // 24 frozen at the draw: a drop's base at 40 % and at 100 % ran the same
    // 16-beat figure, and the support heads ran 24 beats at every fader.
    int paceRole = 0;
    // the SLIDER a laser bar figure was drawn at (runde 293): its height
    // follows the slider live from there (applySweep), -1 = not a bar figure
    qreal drawnF = -1.0;
    // R383_LASER_FAST: how the bars relate at the top of the slider - 0 the wave
    // down the row, 1 the row in unison, 2 from the middle out, 3 the wave back
    int laserForm = 0;
    // R385_BARS_FULL: the bars' slow lift in their alone break - never under
    // the home aim, whatever the slider allows a drop
    bool upOnly = false;
    // R504_MIRROR_FIELD (runde 504, Tobias 10-25: the heads' figures mirrored left/right): the
    // left side of the room (map x < 0.5) runs the pan mirror of its own figure, so the two sides
    // move towards and away from each other (r504_mirror.inc.cpp); false = today's relation
    bool roomMirror = false;
    bool operator==(const TrackSweep &o) const
    {
        return shape == o.shape && width == o.width && height == o.height && rotation == o.rotation
            && roomMirror == o.roomMirror   // R504_MIRROR_EQ
            && beats == o.beats && spread == o.spread && mirror == o.mirror && fan == o.fan
            && fx == o.fx && fy == o.fy && dx == o.dx && dy == o.dy && minBeats == o.minBeats
            && paceRole == o.paceRole && laserForm == o.laserForm && upOnly == o.upOnly;
    }
};

/** The deterministic half of drawSweep()'s size and pace - the part the
 *  fader decides - kept out here so applySweep() can follow the fader live
 *  with the same curves. The dice multiply on top, once, at draw time.
 *  Reach is pan units (0..127 is the whole travel); pace is beats per figure. */
inline qreal sweepReach(int tier, qreal e, bool drive = false)
{
    // A straight line from bottom to top in every tier, and a long one: at
    // the bottom of the fader a groove figure is a nudge of 10 units, at the
    // top it is 44 - more than four times the travel - and a drop goes from
    // 14 to 60, nearly half the pan range either side of the aim. It used
    // to be 16..30 and 24..42 with a 0.5..1.0 dice on top, so half a fader
    // moved the figure less than the dice did (Tobias, 2026-09-18: "det er
    // svaert at se den store forskel paa energi-slideren").
    e = qBound(0.0, e, 1.0);
    if (tier == 0)
        return 30.0 + 22.0 * e;              // a break: big and very slow, as before
    if (tier == 2)
        return 14.0 + 46.0 * e;
    // A DRIVE sits half way between the groove and the drop - at BOTH ends.
    // Raising the groove floor to 20 (below) without moving this left a drive
    // and a groove identical at the bottom of the fader; 17 -> 52 is the real
    // midpoint of groove 20 -> 44 and drop 14 -> 60.
    if (drive)
        return 17.0 + 35.0 * e;
    // A groove starts at TWENTY units, not ten. Tobias, 2026-09-20: "synes
    // ikke der er nok bevaegelse paa movingheads foer man kommer op i 100 %
    // energi". The straight line is what makes the fader readable, but the
    // bottom of it has to be a figure you can SEE: ten units is a nudge,
    // twenty is a movement. The top is unchanged.
    return 20.0 + 24.0 * e;
}

inline qreal sweepPace(int tier, qreal e, bool drive = false)
{
    // beats per figure. A drop at the top of the fader draws a whole circle
    // in four beats - one bar - which is as quick as a head this size can be
    // asked to travel a figure this big and still read as a figure.
    e = qBound(0.0, e, 1.0);
    if (tier == 0)
        return 128.0 - 96.0 * e;             // a break: a minute down to a quarter of it
    if (tier == 2)
        return 24.0 - 20.0 * e;              // a drop: 24 -> 4
    if (drive)
        return 26.0 - 20.0 * e;              // a drive: 26 -> 6, between 28 -> 8 and 24 -> 4
    // ... and quicker at the bottom too: 28 beats a figure, not 40. Same
    // reason - a 20-unit figure over 40 beats still reads as a still head.
    return 28.0 - 20.0 * e;                  // a groove: 28 -> 8
}

/** One fixture group as the engine sees it. */
struct TrackGroup
{
    QString key;              // stable name
    QList<quint32> fixtures;
    QList<quint32> parts;     // hidden scene per fixture holding its master dimmer, or invalid
    bool hasDimmer = false;
    bool strobes = false;     // this is the strobe/blinder group
    bool lasers = false;      // beams that must not move while lit
    bool heads = false;       // pan + tilt and not a laser: a moving head

    /* what the engine can make from the DMX channels alone */
    bool rgb = false;             // red, green and blue intensity channels
    bool patternDevice = false;   // an animation laser: its patterns live in its own scenes
    /* learned from the user's colour scenes: channels that change with the
     * colour (a macro, or the laser bars' eight per-eye channels) and what
     * each colour sets them to; and channels every colour scene sets alike */
    QMap<quint32, QMap<quint32, QMap<QString, uchar> > > colourValue;  // fixture -> channel -> colour -> value
    QMap<quint32, QMap<quint32, uchar> > baseValue;                     // fixture -> channel -> value
    bool perEye = false;          // several per-eye colour channels: two colours on one lamp
    /* where these heads really point, learned from 'TRACK Home: <group>' and
     * 'TRACK Home B: <group>' scenes (lr_import.py writes them from a Light
     * Rider show). home is the aim the operator lives in; the line home->homeB
     * is a direction the operator has already used, so it is safe to move
     * along. Empty: the engine falls back to the middle of the range. */
    QMap<quint32, QPoint> home;    // fixture -> pan/tilt of its home aim
    QMap<quint32, QPoint> homeB;   // fixture -> a second aim of the operator's
    bool generatable() const { return patternDevice == false && (rgb || colourValue.isEmpty() == false); }
};

class TrackEngine : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY(TrackEngine)

    Q_PROPERTY(int roleCount READ roleCount CONSTANT)
    Q_PROPERTY(QVariantList groups READ groups NOTIFY tableChanged)
    /** R431_DROP_PICK: the groups of the next drop (dropMode 1) or this one (2) */
    Q_PROPERTY(QStringList dropSet READ dropSet NOTIFY dropSetChanged)
    Q_PROPERTY(int dropMode READ dropMode NOTIFY dropSetChanged)
    /** R432_NEXT_SECTION: the section the plan (dropSet) is for */
    Q_PROPERTY(QString planSection READ planSection NOTIFY dropSetChanged)
    Q_PROPERTY(bool planRemembered READ planRemembered NOTIFY dropSetChanged)   // R439_TRACK_MEMORY
    /** TRACK_APP_PICKBACK_R705: whose the next section's lamps are - "" no next section, "engine", "his" (tapped),
     *  "mem" (his from last time), "saved" (a saved look is queued there) */
    Q_PROPERTY(QString planBy READ planBy NOTIFY dropSetChanged)
    /** ... and the kind of the section running on his set now ("" = the engine's) */
    Q_PROPERTY(QString sectionHis READ sectionHis NOTIFY dropSetChanged)
    /** TRACK_APP_SOLO_R707: one lamp type alone on the stage until the section that plays is over. The types this rig has, in
     *  the page's order ("bars", "strobes", "heads", "laser"); those that can be tapped now; the one that is alone ("" none);
     *  and the kind of the section that ends it ("" = the end of the track) */
    Q_PROPERTY(QStringList soloTypes READ soloTypes NOTIFY tableChanged)
    Q_PROPERTY(QStringList soloReady READ soloReady NOTIFY soloChanged)
    Q_PROPERTY(QString solo READ solo NOTIFY soloChanged)
    // TRACK_APP_SOLO_R712: ... and all of them: every tile is its own on and off (`solo`: the one tapped last, for a page that knows one)
    Q_PROPERTY(QStringList soloOn READ soloOn NOTIFY soloChanged)
    Q_PROPERTY(QString soloUntil READ soloUntil NOTIFY soloChanged)
    /** TRACK_APP_CONTROL_R711: the light played by hand on top of the show (trackcontrol.h). What each says: CONTROL.md; what
     *  moves by itself has a NOTIFY of its own, 20 a second at most */
    Q_PROPERTY(bool controlReady READ controlReady NOTIFY controlChanged)
    Q_PROPERTY(bool freezing READ freezing NOTIFY freezeChanged)                      // TRACK_APP_FREEZE_R727
    Q_PROPERTY(bool freezeReady READ freezeReady NOTIFY freezeChanged)
    Q_PROPERTY(QString controlWhy READ controlWhy NOTIFY controlChanged)             // TRACK_APP_CONTROLSTART_R719: why it is not, "" when it is
    Q_PROPERTY(QStringList controlTypes READ controlTypes NOTIFY controlChanged)
    Q_PROPERTY(QStringList controlOn READ controlOn NOTIFY controlChanged)
    Q_PROPERTY(QStringList controlHeld READ controlHeld NOTIFY controlChanged)
    Q_PROPERTY(bool controlShown READ controlShown WRITE setControlShown NOTIFY controlChanged)
    Q_PROPERTY(bool controlRuns READ controlRuns NOTIFY controlChanged)
    Q_PROPERTY(bool controlBlinderOn READ controlBlinderOn NOTIFY controlChanged)    // TRACK_APP_BLINDER_R745
    Q_PROPERTY(bool controlSlowOn READ controlSlowOn NOTIFY controlChanged)          // TRACK_APP_SLOWMO_R742
    Q_PROPERTY(int controlDarkBeats READ controlDarkBeats NOTIFY controlChanged)
    Q_PROPERTY(bool controlDarkDrop READ controlDarkDrop NOTIFY controlChanged)      // TRACK_APP_LANDDROP_R726
    Q_PROPERTY(int controlAgainBars READ controlAgainBars NOTIFY controlChanged)
    Q_PROPERTY(bool controlAgainOn READ controlAgainOn NOTIFY controlChanged)
    Q_PROPERTY(QVariantList controlAgainMarks READ controlAgainMarks NOTIFY controlChanged)
    Q_PROPERTY(qreal controlAgainPos READ controlAgainPos NOTIFY controlMoved)
    Q_PROPERTY(QVariantMap controlSpot READ controlSpot NOTIFY controlMoved)
    Q_PROPERTY(bool controlWindOn READ controlWindOn NOTIFY controlChanged)
    Q_PROPERTY(int controlWindBeats READ controlWindBeats NOTIFY controlChanged)
    Q_PROPERTY(QString controlWindTo READ controlWindTo NOTIFY controlChanged)
    Q_PROPERTY(qreal controlWindPos READ controlWindPos NOTIFY controlMoved)
    Q_PROPERTY(int controlBallState READ controlBallState NOTIFY controlChanged)
    Q_PROPERTY(bool controlWaiting READ controlWaiting NOTIFY controlChanged)
    Q_PROPERTY(QString controlWaitFor READ controlWaitFor NOTIFY controlChanged)
    Q_PROPERTY(int controlWaitCount READ controlWaitCount NOTIFY controlChanged)
    Q_PROPERTY(QStringList controlWaitKeys READ controlWaitKeys NOTIFY controlChanged)
    Q_PROPERTY(bool controlWaitOnOne READ controlWaitOnOne NOTIFY controlChanged)
    /** TRACK_APP_CONTROL2_R713: page 2 and the phone (trackcontrol2.cpp; what each says: CONTROL2.md, r23/CONTRACT.md) */
    Q_PROPERTY(QStringList controlPlaces READ controlPlaces NOTIFY controlChanged)
    Q_PROPERTY(QStringList controlPlacesOn READ controlPlacesOn NOTIFY controlChanged)
    Q_PROPERTY(int controlTapMs READ controlTapMs NOTIFY controlChanged)
    Q_PROPERTY(QVariantList controlSpots READ controlSpots NOTIFY controlChanged)
    Q_PROPERTY(QVariantMap controlFigure READ controlFigure NOTIFY controlChanged)
    Q_PROPERTY(qreal controlFigurePos READ controlFigurePos NOTIFY controlMoved)
    Q_PROPERTY(qreal controlLiftAt READ controlLiftAt NOTIFY controlMoved)
    Q_PROPERTY(int controlLiftState READ controlLiftState NOTIFY controlChanged)
    Q_PROPERTY(QVariantList controlPours READ controlPours NOTIFY controlMoved)
    Q_PROPERTY(int controlCrowdState READ controlCrowdState NOTIFY controlChanged)
    Q_PROPERTY(int controlRoofState READ controlRoofState NOTIFY controlChanged)
    Q_PROPERTY(int controlFlipState READ controlFlipState NOTIFY controlChanged)
    Q_PROPERTY(bool controlFlipped READ controlFlipped NOTIFY controlChanged)
    Q_PROPERTY(bool controlRoofHas READ controlRoofHas NOTIFY controlChanged)
    Q_PROPERTY(QString controlRunning READ controlRunning NOTIFY controlChanged)
    Q_PROPERTY(QVariantList controlGoing READ controlGoing NOTIFY controlChanged)
    Q_PROPERTY(qreal controlBar READ controlBar NOTIFY controlMoved)
    /** TRACK_APP_HANDS_R714: page 3, HANDS (trackcontrol3.cpp; what each says: r25/CONTRACT.md) */
    Q_PROPERTY(QStringList controlKeys READ controlKeys NOTIFY controlChanged)
    Q_PROPERTY(QStringList controlKeysOn READ controlKeysOn NOTIFY controlChanged)
    Q_PROPERTY(QString controlKey READ controlKey NOTIFY controlChanged)
    Q_PROPERTY(QVariantMap controlHands READ controlHands NOTIFY controlMoved)
    Q_PROPERTY(QVariantList controlStrings READ controlStrings NOTIFY controlChanged)
    Q_PROPERTY(QVariantList controlRing READ controlRing NOTIFY controlChanged)
    Q_PROPERTY(int controlBeatMs READ controlBeatMs NOTIFY controlChanged)
    Q_PROPERTY(QString controlNext READ controlNext NOTIFY controlChanged)
    Q_PROPERTY(int controlNextBeats READ controlNextBeats NOTIFY controlMoved)
    Q_PROPERTY(QString controlHue READ controlHue NOTIFY liveChanged)
    Q_PROPERTY(QString controlPartner READ controlPartner NOTIFY liveChanged)
    // TRACK_APP_NEXT_R714: the strip beside the room (r25/CONTRACT.md)
    Q_PROPERTY(QVariantMap controlNextLook READ controlNextLook NOTIFY controlChanged)
    Q_PROPERTY(QVariantMap controlNextAt READ controlNextAt NOTIFY controlMoved)
    // TRACK_APP_MIDNIGHT_R717, TRACK_APP_ONTOP_R717 (trackcontrol5.cpp): the ten seconds, and the room that plays on under what he plays
    Q_PROPERTY(QVariantMap controlCount READ controlCount NOTIFY controlMoved)
    Q_PROPERTY(bool controlMidnightReady READ controlMidnightReady NOTIFY controlChanged)
    Q_PROPERTY(bool controlOnTop READ controlOnTop WRITE setControlOnTop NOTIFY controlChanged)
    // TRACK_APP_WHITE_R718 (trackcontrol5.cpp): everything he plays in CONTROL is white
    Q_PROPERTY(bool controlWhite READ controlWhite WRITE setControlWhite NOTIFY controlChanged)
    /** R443_PLAN_LANE: the plan lane on the track (PLAN beside MARKERS) */
    Q_PROPERTY(bool planLane READ planLane WRITE setPlanLane NOTIFY planLaneChanged)
    /** R445_DROP_HIT: 0 off, 1 FLASH, 2 STROBE, 3 DARK -> BANG, 4 THUNDER (TRACK_APP_HITSTORM_R734) on the next drop */
    Q_PROPERTY(int hitKind READ hitKind WRITE setHitKind NOTIFY hitChanged)
    Q_PROPERTY(int hitLast READ hitLast NOTIFY hitChanged)
    Q_PROPERTY(QVariantList palette READ palette NOTIFY tableChanged)
    Q_PROPERTY(bool showAll READ showAll WRITE setShowAll NOTIFY tableChanged)
    /** The engine makes everything itself from the fixtures' channels -
     *  colours, head positions and movement, patterns, the flash - and the
     *  user's scenes step aside. Pattern devices (animation lasers) keep
     *  their scenes, and so do laser positions: a generated tilt is not
     *  a safe tilt. */
    Q_PROPERTY(bool fullAuto READ fullAuto WRITE setFullAuto NOTIFY tableChanged)
    Q_PROPERTY(bool accent READ accent WRITE setAccent NOTIFY tableChanged)
    Q_PROPERTY(int holdBars READ holdBars WRITE setHoldBars NOTIFY tableChanged)
    /** The ENERGY fader picks how long a colour holds - gliding from 64 bars
     *  at the bottom to 8 at the top, through 64/32/16/8 at the middle of each
     *  quarter (Tobias, 2026-09-23; smooth since runde 291). A holdBars tile
     *  sets a fixed hold instead and turns this off; tapping it again turns
     *  it on. */
    Q_PROPERTY(bool holdAuto READ holdAuto WRITE setHoldAuto NOTIFY tableChanged)
    /** ENERGY by clock: percent at 21, 22, 23, 00, 01 and 02 h (flat to 05, then 0). */
    Q_PROPERTY(QVariantList clockCurve READ clockCurve NOTIFY tableChanged)   // 28 points, 20:00..02:45 (r211)

    Q_PROPERTY(QString colourOverride READ colourOverride WRITE setColourOverride NOTIFY liveChanged)
    /** Runde 304 (Tobias): the colour tiles may be MORE than one - "trykker man
     *  paa blaa og lilla og saa bruger den begge 2 i mix". The chosen colours,
     *  in the order they were tapped; colourOverride is the one leading now. */
    Q_PROPERTY(QStringList colourOverrides READ colourOverrides NOTIFY liveChanged)
    /** R370_COLOUR_MODE (Tobias 10-06): 0 AUTO, 1 FADE, 2 CHASE - how the tiles
     *  in colourOverrides take turns. AUTO with two or more: the engine picks. */
    Q_PROPERTY(int colourMode READ colourMode NOTIFY liveChanged)
    /** the way the tiles take turns right now: 0 none, 1 fade, 2 chase */
    Q_PROPERTY(int colourStyle READ colourStyle NOTIFY liveChanged)
    /** R374_FADE_SHOWN: how far the base's fade is (0-1) and its two colours */
    Q_PROPERTY(qreal colourFadeT READ colourFadeT NOTIFY colourFadeChanged)
    Q_PROPERTY(QString colourFadeFrom READ colourFadeFrom NOTIFY colourFadeChanged)
    Q_PROPERTY(QString colourFadeTo READ colourFadeTo NOTIFY colourFadeChanged)
    Q_PROPERTY(QString currentColour READ currentColour NOTIFY liveChanged)
    Q_PROPERTY(QStringList cast READ cast NOTIFY liveChanged)
    /** The DJ's fader per group, 0..1, on top of everything the engine does.
     *  Not remembered between nights. */
    Q_PROPERTY(QVariantMap trims READ trims NOTIFY liveChanged)
    Q_PROPERTY(qreal master READ master WRITE setMaster NOTIFY liveChanged)
    /** The DJ's tempo for everything the engine moves: -1 half speed, 0 as
     *  the music says, +1 double. Patterns, the user's chases, the heads'
     *  walk - all of it. Not remembered between nights. */
    Q_PROPERTY(int speed READ speed WRITE setSpeed NOTIFY liveChanged)
    Q_PROPERTY(bool flashing READ flashing NOTIFY liveChanged)
    /** TRACK_APP_FLASHCOLOUR_R610: FLASH COLOUR - held, and the colour it flashes (the look's partner, else the room's) */
    Q_PROPERTY(bool flashingColour READ flashingColour NOTIFY liveChanged)
    Q_PROPERTY(bool glitch READ glitch NOTIFY liveChanged)   // TRACK_APP_GLITCH_R614
    Q_PROPERTY(QString flashHue READ flashHue NOTIFY liveChanged)
    /** Everything the engine drives at zero - colours, chases, parts - while
     *  the engine keeps following the track underneath, so releasing it
     *  lands on the right look. A toggle, not a hold. */
    Q_PROPERTY(bool blackout READ blackout WRITE setBlackout NOTIFY liveChanged)
    // R420_STUTTER: held = dark on every 1/4 (1), 1/8 (2) or 1/16 (3) of the beat
    Q_PROPERTY(bool stutter READ stutter WRITE setStutter NOTIFY liveChanged)
    /** R536_PROP: SETUP > ADVANCED > BREAK STABS (default off) */
    Q_PROPERTY(bool breakStabs READ breakStabs WRITE setBreakStabs NOTIFY liveChanged)
    Q_PROPERTY(bool harmony READ harmony WRITE setHarmony NOTIFY liveChanged)
    Q_PROPERTY(int stutterRate READ stutterRate WRITE setStutterRate NOTIFY liveChanged)
    /** Two decks on air (from BLT): a transition. The colour holds and the
     *  engine stays at groove level until the outgoing track is gone. */
    Q_PROPERTY(bool mixing READ mixing NOTIFY liveChanged)
    Q_PROPERTY(QString report READ report NOTIFY liveChanged)
    /** SETUP > SELF TEST is running: every group's colour scenes, 2 s each. */
    Q_PROPERTY(bool testing READ testing NOTIFY liveChanged)

    /** R410_LAB: SETUP > LASER LAB (runde 410) - the animation laser's looks
     *  one by one: ATLAS (pass 0), VARIANTS (1), APPROVED (2). */
    Q_PROPERTY(bool labAvailable READ labAvailable NOTIFY labChanged)
    Q_PROPERTY(bool labActive READ labActive NOTIFY labChanged)
    Q_PROPERTY(QString labGroup READ labGroup NOTIFY labChanged)
    Q_PROPERTY(int labLampCount READ labLampCount NOTIFY labChanged)
    Q_PROPERTY(int labPass READ labPass NOTIFY labChanged)
    Q_PROPERTY(int labIndex READ labIndex NOTIFY labChanged)
    Q_PROPERTY(int labCount READ labCount NOTIFY labChanged)
    Q_PROPERTY(QString labKey READ labKey NOTIFY labChanged)
    Q_PROPERTY(QString labTitle READ labTitle NOTIFY labChanged)
    Q_PROPERTY(QString labDetail READ labDetail NOTIFY labChanged)
    Q_PROPERTY(QStringList labLocked READ labLocked NOTIFY labChanged)
    Q_PROPERTY(QVariantList labStrip READ labStrip NOTIFY labChanged)
    Q_PROPERTY(int labGood READ labGood NOTIFY labChanged)
    Q_PROPERTY(int labNo READ labNo NOTIFY labChanged)
    Q_PROPERTY(int labSame READ labSame NOTIFY labChanged)
    Q_PROPERTY(int labVerdict READ labVerdict NOTIFY labChanged)
    Q_PROPERTY(QString labTagTitle READ labTagTitle NOTIFY labChanged)
    Q_PROPERTY(QStringList labSections READ labSections NOTIFY labChanged)
    Q_PROPERTY(QStringList labEnergy READ labEnergy NOTIFY labChanged)
    Q_PROPERTY(QStringList labCharacter READ labCharacter NOTIFY labChanged)
    Q_PROPERTY(int labStars READ labStars NOTIFY labChanged)
    Q_PROPERTY(QString labNote READ labNote NOTIFY labChanged)
    Q_PROPERTY(int labAuto READ labAuto NOTIFY labChanged)
    Q_PROPERTY(QString labColour READ labColour NOTIFY labChanged)
    Q_PROPERTY(QStringList labColours READ labColours NOTIFY labChanged)
    Q_PROPERTY(int labLamps READ labLamps NOTIFY labChanged)
    Q_PROPERTY(bool labHold READ labHold NOTIFY labChanged)
    Q_PROPERTY(bool labDark READ labDark NOTIFY labChanged)
    Q_PROPERTY(bool labSlower READ labSlower NOTIFY labChanged)
    Q_PROPERTY(int labApprovedCount READ labApprovedCount NOTIFY labChanged)
    Q_PROPERTY(QVariantList labApprovedList READ labApprovedList NOTIFY labChanged)
    Q_PROPERTY(QString labMessage READ labMessage NOTIFY labChanged)
    /** R436_LEARNED: SETUP > LEARNED - per group { key, base, cells[break, build, normal, drop] } */
    Q_PROPERTY(QVariantList tasteTable READ sectionTasteTable NOTIFY tasteChanged)
    Q_PROPERTY(QString tasteNight READ tasteNight NOTIFY tasteChanged)
    /** R436_SHOW_CHECK: what the build counts on and the show file lacks */
    Q_PROPERTY(QVariantList showMissing READ showMissing NOTIFY showCheckChanged)
    Q_PROPERTY(int showWants READ showWants NOTIFY showCheckChanged)
    Q_PROPERTY(bool showAcked READ showAcked NOTIFY showCheckChanged)
    /** R436_STROBE_LAB: SETUP > LAB > STROBE LAB */
    Q_PROPERTY(bool slabAvailable READ slabAvailable NOTIFY slabChanged)
    Q_PROPERTY(bool slabActive READ slabActive NOTIFY slabChanged)
    Q_PROPERTY(QString slabGroup READ slabGroup NOTIFY slabChanged)
    Q_PROPERTY(int slabLampCount READ slabLampCount NOTIFY slabChanged)
    Q_PROPERTY(int slabTab READ slabTab NOTIFY slabChanged)
    Q_PROPERTY(int slabIndex READ slabIndex NOTIFY slabChanged)
    Q_PROPERTY(int slabCount READ slabCount NOTIFY slabChanged)
    Q_PROPERTY(QString slabTitle READ slabTitle NOTIFY slabChanged)
    Q_PROPERTY(QString slabDetail READ slabDetail NOTIFY slabChanged)
    Q_PROPERTY(QStringList slabChips READ slabChips NOTIFY slabChanged)
    Q_PROPERTY(int slabVerdict READ slabVerdict NOTIFY slabChanged)
    Q_PROPERTY(QVariantList slabStrip READ slabStrip NOTIFY slabChanged)
    Q_PROPERTY(int slabGood READ slabGood NOTIFY slabChanged)
    Q_PROPERTY(int slabNo READ slabNo NOTIFY slabChanged)
    Q_PROPERTY(QVariantList slabTabCounts READ slabTabCounts NOTIFY slabChanged)
    Q_PROPERTY(int slabGoodAll READ slabGoodAll NOTIFY slabChanged)
    Q_PROPERTY(int slabNoAll READ slabNoAll NOTIFY slabChanged)
    Q_PROPERTY(int slabAuto READ slabAuto NOTIFY slabChanged)
    Q_PROPERTY(QString slabColour READ slabColour NOTIFY slabChanged)
    Q_PROPERTY(bool slabOwnColour READ slabOwnColour NOTIFY slabChanged)
    Q_PROPERTY(int slabSpeed READ slabSpeed NOTIFY slabChanged)
    Q_PROPERTY(bool slabCanSpeed READ slabCanSpeed NOTIFY slabChanged)
    Q_PROPERTY(bool slabHold READ slabHold NOTIFY slabChanged)
    Q_PROPERTY(bool slabDark READ slabDark NOTIFY slabChanged)
    Q_PROPERTY(bool slabTest READ slabTest NOTIFY slabChanged)
    Q_PROPERTY(QString slabMessage READ slabMessage NOTIFY slabChanged)
    /** R440_BARS_LAB: 0 STROBE LAB, 1 BARS LAB - one page, one engine half */
    Q_PROPERTY(int slabKind READ slabKind NOTIFY slabChanged)
    Q_PROPERTY(int slabOrder READ slabOrder NOTIFY slabChanged)
    Q_PROPERTY(QStringList slabColours READ slabColours NOTIFY slabChanged)
    Q_PROPERTY(QVariantList slabSummaries READ slabSummaries NOTIFY slabChanged)
    /** R440_COLOUR_LAB: SETUP > LAB > COLOUR LAB */
    Q_PROPERTY(bool clabActive READ clabActive NOTIFY clabChanged)
    Q_PROPERTY(QString clabColour READ clabColour NOTIFY clabChanged)
    Q_PROPERTY(QStringList clabColours READ clabColours NOTIFY clabChanged)
    Q_PROPERTY(QVariantList clabRows READ clabRows NOTIFY clabChanged)
    Q_PROPERTY(QVariantList clabMatrix READ clabMatrix NOTIFY clabChanged)
    Q_PROPERTY(QString clabSolo READ clabSolo NOTIFY clabChanged)
    Q_PROPERTY(bool clabDark READ clabDark NOTIFY clabChanged)
    Q_PROPERTY(qreal clabTest READ clabTest NOTIFY clabChanged)
    Q_PROPERTY(QString clabMessage READ clabMessage NOTIFY clabChanged)
    Q_PROPERTY(int clabChanges READ clabChanges NOTIFY clabChanged)
    /** R440_SEND: SETUP > ADVANCED > SEND TO CLAUDE */
    Q_PROPERTY(int sendState READ sendState NOTIFY sendChanged)
    Q_PROPERTY(QString sendResult READ sendResult NOTIFY sendChanged)

    Q_PROPERTY(QStringList warnings READ warnings NOTIFY liveChanged)
    Q_PROPERTY(int calmBarsLeft READ calmBarsLeft NOTIFY liveChanged)
    Q_PROPERTY(bool logEnabled READ logEnabled WRITE setLogEnabled NOTIFY tableChanged)
    /** Whether the thumbs steer what the engine picks. OFF by default: the
     *  verdicts are still recorded, they just do not count, so a night can
     *  never go wrong because of a score nobody has looked at yet. */
    Q_PROPERTY(bool ratingEnabled READ ratingEnabled WRITE setRatingEnabled NOTIFY tableChanged)

    /** Kept for scripts: 0 empty, 1 warming, 2 full, 3 peak - a preset for
     *  the ENERGY slider. The page itself only has the slider. */
    Q_PROPERTY(int room READ room WRITE setRoom NOTIFY liveChanged)
    /** Let the clock move the ENERGY slider through the night. A hand on
     *  the slider turns it off. */
    Q_PROPERTY(bool roomAuto READ roomAuto WRITE setRoomAuto NOTIFY liveChanged)
    Q_PROPERTY(bool closingSequence READ closingSequence WRITE setClosingSequence NOTIFY liveChanged)
    // R458_LAST_TRACK: 0 off, 1 armed, 2 outro, 3 house light, 4 dark
    Q_PROPERTY(int lastTrack READ lastTrack NOTIFY lastTrackChanged)
    Q_PROPERTY(bool lastTrackShown READ lastTrackShown NOTIFY lastTrackChanged)
    // TRACK_APP_HAZECLOSE_R626: the "hazer is off" warning 2 min after closing (no LAST TRACK ran), the minutes to
    // its own SHOW OFF, and the hazer's level CONTINUE gives back
    Q_PROPERTY(bool hazeCloseWarn READ hazeCloseWarn NOTIFY liveChanged)
    Q_PROPERTY(int hazeCloseLeftMin READ hazeCloseLeftMin NOTIFY liveChanged)
    Q_PROPERTY(int hazeCloseFrom READ hazeCloseFrom NOTIFY liveChanged)
    Q_PROPERTY(int lastTrackLeft READ lastTrackLeft NOTIFY lastTrackChanged)
    // TRACK_APP_CASAMBIPAGE_R632: SETUP > CASAMBI - LAST TRACK LIGHTS on / off, the page's connection and lamps
    Q_PROPERTY(bool casambiOn READ casambiOn WRITE setCasambiOn NOTIFY casambiChanged)
    Q_PROPERTY(QVariantMap casambiPage READ casambiPage NOTIFY casambiChanged)
    // TRACK_APP_ROOMLIGHT_R637: ROOM LIGHT - the Casambi scenes for the DJ (cached), the level, what it says
    Q_PROPERTY(QVariantMap casambiRoom READ casambiRoom NOTIFY casambiChanged)
    // TRACK_APP_CASDELAY_R639: SHOW DELAY (how early a show programme's Casambi command leaves) and the delay test
    Q_PROPERTY(int casambiShowDelay READ casambiShowDelay WRITE setCasambiShowDelay NOTIFY casambiChanged)
    Q_PROPERTY(QVariantMap casambiTest READ casambiTest NOTIFY casambiTestChanged)
    Q_PROPERTY(int lastTrackCloseMin READ lastTrackCloseMin NOTIFY lastTrackChanged)
    Q_PROPERTY(QString lastTrackCloseAt READ lastTrackCloseAt NOTIFY lastTrackChanged)
    Q_PROPERTY(int lastTrackEnd READ lastTrackEndBeat NOTIFY lastTrackChanged)   // R479_LAST_WHITE_PROP: the music's end
    // R467_HAZE_NAG: minutes the haze has stood at 0 (0 = nothing to say)
    Q_PROPERTY(int hazeNag READ hazeNag NOTIFY hazeNagChanged)
    // R484_HZ_PROP: AUTO = haze AND fan from HAZE & FAN BY CLOCK (off at every start-up; a hand on
    // HAZE or FAN SPEED ends it)
    Q_PROPERTY(bool hazeAuto READ hazeAuto WRITE setHazeAuto NOTIFY liveChanged)
    Q_PROPERTY(int hazeLimit READ hazeLimit WRITE setHazeLimit NOTIFY liveChanged)
    // R469_GROUP_FLASH: the groups a flash pad holds at full white now
    Q_PROPERTY(QStringList flashGroups READ flashGroups NOTIFY flashGroupsChanged)
    // R470_SYNC: SETUP > LAB > SYNC - is the light on time with the sound
    Q_PROPERTY(bool syncActive READ syncActive NOTIFY syncChanged)
    Q_PROPERTY(int syncStep READ syncStep NOTIFY syncChanged)
    Q_PROPERTY(int syncTaps READ syncTaps NOTIFY syncChanged)
    Q_PROPERTY(QVariantList syncSound READ syncSound NOTIFY syncChanged)
    Q_PROPERTY(QVariantList syncLight READ syncLight NOTIFY syncChanged)
    Q_PROPERTY(int syncResult READ syncResult NOTIFY syncChanged)
    Q_PROPERTY(int syncSpread READ syncSpread NOTIFY syncChanged)
    Q_PROPERTY(int syncOffset READ syncOffset NOTIFY syncChanged)
    // R470_CLOCK_HAND: his hand's ENERGY per quarter hour, the last nights
    Q_PROPERTY(QVariantList clockHand READ clockHand NOTIFY clockHandChanged)
    Q_PROPERTY(QStringList clockHandNights READ clockHandNights NOTIFY clockHandChanged)
    // R484_EH_PROP: per clock point, where its value comes from - 0 the clock, 1 learned from his hand, 2 his own
    Q_PROPERTY(QVariantList clockSource READ clockSource NOTIFY tableChanged)
    // R484_EH_VIEW (Tobias 10-20: "energi skal have samme valg som haze"): the nights the row learns
    // from - 0 the last 2 weekends, 1 every Fri + Sat, 2 the other nights (as atmosView)
    Q_PROPERTY(int clockView READ clockView WRITE setClockView NOTIFY clockHandChanged)
    // R473_ATMOS: HAZE & FAN BY HAND - 20:00-03:00, { h, f } per quarter (-1 = nothing yet)
    Q_PROPERTY(QVariantList atmosHand READ atmosHand NOTIFY atmosChanged)
    Q_PROPERTY(QStringList atmosNights READ atmosNights NOTIFY atmosChanged)
    Q_PROPERTY(bool atmosKnown READ atmosKnown NOTIFY atmosChanged)
    Q_PROPERTY(int atmosView READ atmosView WRITE setAtmosView NOTIFY atmosChanged)
    // R484_HZ_ROW_PROP: HAZE & FAN BY CLOCK, 20:00 - 02:45: { h, f, src } per point (-1 = none;
    // src 0 nothing, 1 learned from his hand, 2 his own)
    Q_PROPERTY(QVariantList atmosCurve READ atmosCurve NOTIFY atmosChanged)
    // R467_MIC_CHECK: SETUP > LAB > MIC CHECK - it only listens
    Q_PROPERTY(bool micActive READ micActive NOTIFY micChanged)
    Q_PROPERTY(QString micDevice READ micDevice NOTIFY micChanged)
    Q_PROPERTY(int micDeviceIndex READ micDeviceIndex NOTIFY micChanged)
    Q_PROPERTY(int micDeviceCount READ micDeviceCount NOTIFY micChanged)
    Q_PROPERTY(QString micProblem READ micProblem NOTIFY micChanged)
    Q_PROPERTY(qreal micLevel READ micLevel NOTIFY micChanged)
    Q_PROPERTY(qreal micPeak READ micPeak NOTIFY micChanged)
    Q_PROPERTY(bool micClip READ micClip NOTIFY micChanged)
    Q_PROPERTY(bool micSilent READ micSilent NOTIFY micChanged)
    Q_PROPERTY(QVariantList micBands READ micBands NOTIFY micChanged)
    Q_PROPERTY(QVariantList micRoom READ micRoom NOTIFY micChanged)
    Q_PROPERTY(QVariantList micTrack READ micTrack NOTIFY micChanged)
    Q_PROPERTY(int micBeatTick READ micBeatTick NOTIFY micChanged)
    Q_PROPERTY(int micAgree READ micAgree NOTIFY micChanged)
    Q_PROPERTY(int micRecLeft READ micRecLeft NOTIFY micRecChanged)
    Q_PROPERTY(bool micAuto READ micAuto NOTIFY micRecChanged)
    Q_PROPERTY(QVariantList micRecs READ micRecs NOTIFY micRecChanged)
    /** The evening's opening picture: the IDLE functions (the START scene)
     *  held on their own, with the engine standing still. The first SHOW ON
     *  of the night with ENERGY at 0 puts it up, and ENERGY above 0 takes
     *  that one down again (TrackManager, runde 184); by hand it stays until
     *  the tile is tapped again or the show is switched. */
    Q_PROPERTY(bool startScene READ startScene WRITE setStartScene NOTIFY liveChanged)
    /** R378_POSITIONS: "" AUTO, "start", "column" (Soejle midt), "down" (lige ned) */
    /** TRACK_APP_BEAMS_R740: every head on its narrowest beam, over everything, until he turns it off */
    Q_PROPERTY(bool beams READ beams WRITE setBeams NOTIFY liveChanged)
    /** TRACK_APP_PUMPOFF_R744: LIVE's PUMP: true = the lamp types he has chosen do not pump. pumpWho: 1 heads (and Minis), 2 laser bars, 4 strobe lamps */
    Q_PROPERTY(bool pumpOff READ pumpOff WRITE setPumpOff NOTIFY liveChanged)
    Q_PROPERTY(int pumpWho READ pumpWho WRITE setPumpWho NOTIFY liveChanged)
    Q_PROPERTY(QString positionMode READ positionMode WRITE setPositionMode NOTIFY liveChanged)
    /** TRACK_APP_BARS_R552: the laser bars by hand (the TRACK app's POSITION row, BARS page) -
     *  aim "" AUTO / "home" / "under" / "down", ON (lit, still), CHASE (all bars to 40 %, then the engine's) */
    Q_PROPERTY(QString barsAim READ barsAim WRITE setBarsAim NOTIFY barsHandChanged)
    Q_PROPERTY(bool barsOn READ barsOn WRITE setBarsOn NOTIFY barsHandChanged)
    Q_PROPERTY(bool barsChase READ barsChase WRITE setBarsChase NOTIFY barsHandChanged)
    Q_PROPERTY(QString barsNote READ barsNote NOTIFY barsHandChanged)
    /** TRACK_APP_ANI_R561: the animation lasers by hand (the TRACK app's POSITION row, LASER page) -
     *  ON (on stage until AUTO), a programme from the list (with ON: now, for this section; without: the
     *  next section), ENGINE'S */
    Q_PROPERTY(bool aniHand READ aniHand NOTIFY aniHandChanged)
    Q_PROPERTY(bool aniOn READ aniOn WRITE setAniOn NOTIFY aniHandChanged)
    Q_PROPERTY(QString aniProgram READ aniProgram NOTIFY aniHandChanged)
    Q_PROPERTY(bool aniPicked READ aniPicked NOTIFY aniHandChanged)
    Q_PROPERTY(bool aniQueued READ aniQueued NOTIFY aniHandChanged)
    Q_PROPERTY(QString aniSection READ aniSection NOTIFY aniHandChanged)
    Q_PROPERTY(int aniIndex READ aniIndex NOTIFY aniHandChanged)
    Q_PROPERTY(int aniCount READ aniCount NOTIFY aniHandChanged)
    Q_PROPERTY(QString aniNote READ aniNote NOTIFY aniHandChanged)
    /** TRACK_APP_LASERSWITCH_R712 (Tobias 12-25: "Animations-laseren skal have en motor off og en control off, saadan at man f.eks.
     *  kan slaa dem til, og kun bruge animationslaserne til control, men uden at motoren selv vaelger dem. Default er begge off
     *  naar man aabner programmet"): ENGINE - may the engine choose it; CONTROL - may he play it by hand; aniHandOn - either */
    Q_PROPERTY(bool aniEngineOn READ aniEngineOn WRITE setAniEngine NOTIFY aniSwitchChanged)
    Q_PROPERTY(bool aniControlOn READ aniControlOn WRITE setAniControl NOTIFY aniSwitchChanged)
    Q_PROPERTY(bool aniHandOn READ aniHandOn NOTIFY aniSwitchChanged)

    /** Freeze the look: no colour, cast or move changes until released. */
    Q_PROPERTY(bool hold READ hold WRITE setHold NOTIFY liveChanged)

    Q_PROPERTY(bool hazeAvailable READ hazeAvailable NOTIFY tableChanged)
    Q_PROPERTY(qreal haze READ haze WRITE setHaze NOTIFY liveChanged)
    Q_PROPERTY(qreal fan READ fan WRITE setFan NOTIFY liveChanged)

public:
    TrackEngine(Doc *doc, QObject *parent = nullptr);
    ~TrackEngine();

    /* ---- table ---- */
    int roleCount() const;
    Q_INVOKABLE QString roleName(int role) const;
    Q_INVOKABLE QString roleHint(int role) const;

    /** Rows: { id, name, path, role, guess, group, colour, hidden }. */
    Q_INVOKABLE QVariantList table();
    Q_INVOKABLE void assignRole(quint32 fid, int role);
    /** Energy 1..3 for a motion: 1 may run anywhere, 3 only in a full-energy drop. */
    Q_INVOKABLE void setStars(quint32 fid, int stars);
    Q_INVOKABLE void autoAssign(bool force);
    Q_INVOKABLE void rebuild();
    /** Run every enabled group's colour scenes one after the other, two
     *  seconds each, without a track - so "the bars do not light" is seen
     *  on a Monday in SETUP and not on a Saturday at 23:00. A second tap,
     *  or a track starting, stops it. */
    Q_INVOKABLE void selfTest();
    bool testing() const;
    void testDark();

    /* ---- R410_LAB: LASER LAB (track_runtime/tracklab.inc.cpp) ---- */
    /** Opens with SHOW OFF only (the tile asks); false, and the reason in
     *  the report line, when it cannot. */
    Q_INVOKABLE bool labOpen();
    Q_INVOKABLE void labClose();
    Q_INVOKABLE void labSetPass(int pass);
    Q_INVOKABLE void labNext();
    Q_INVOKABLE void labBack();
    Q_INVOKABLE void labGoto(int index);
    /** 1 GOOD, -1 NO, 2 SAME AS LAST (the atlas only) */
    Q_INVOKABLE void labDecide(int verdict);
    /** kind "sec" (break groove build drop any), "en" (low mid high top),
     *  "ch" (calm busy hard wide tight) - for the look just kept */
    Q_INVOKABLE void labToggleTag(const QString &kind, const QString &tag);
    Q_INVOKABLE void labSetStars(int stars);
    Q_INVOKABLE void labSetNote(const QString &note);
    /** 0 off, 1 two seconds, 2 four seconds, 3 eight beats */
    Q_INVOKABLE void labSetAuto(int mode);
    Q_INVOKABLE void labSetColour(const QString &colour);
    /** 0 both, 1 the first by address, 2 the last */
    Q_INVOKABLE void labSetLamps(int lamps);
    Q_INVOKABLE void labToggleHold();
    Q_INVOKABLE void labToggleSlower();
    Q_INVOKABLE void labStop();
    /** TOO LOW / AUDIENCE: dark at once, filed as never */
    Q_INVOKABLE void labBan();
    Q_INVOKABLE void labRemove(const QString &key);
    bool labAvailable() const;
    bool labActive() const { return m_labActive; }
    QString labGroup() const { return m_labGroup; }
    int labLampCount() const { return int(m_labFixtures.count()); }
    int labPass() const { return m_labPass; }
    int labIndex() const { return m_labIndex; }
    int labCount() const { return int(m_labList.count()); }
    QString labKey() const { return labCurrentKey(); }
    QString labTitle() const;
    QString labDetail() const;
    QStringList labLocked() const;
    QVariantList labStrip() const;
    int labGood() const { return labCountOf(1); }
    int labNo() const { return labCountOf(-1); }
    int labSame() const { return labCountOf(2); }
    int labVerdict() const { return labVerdictOf(labCurrentKey()); }
    QString labTagTitle() const;
    QStringList labSections() const;
    QStringList labEnergy() const;
    QStringList labCharacter() const;
    int labStars() const;
    QString labNote() const;
    int labAuto() const { return m_labAuto; }
    QString labColour() const { return m_labColour; }
    QStringList labColours() const { return m_labColours; }
    int labLamps() const { return m_labLamps; }
    bool labHold() const { return m_labHold; }
    bool labDark() const { return m_labDark; }
    bool labSlower() const;
    int labApprovedCount() const;
    QVariantList labApprovedList() const;
    QString labMessage() const { return m_labMessage; }
    /* ---- R436_LEARNED ---- */
    QVariantList sectionTasteTable() const;
    QString tasteNight() const;
    /** one box back to neutral; both empty = all of it */
    Q_INVOKABLE void resetSectionTaste(const QString &section, const QString &key);
    /* ---- R436_SHOW_CHECK ---- */
    QVariantList showMissing() const { return m_showMissing; }
    int showWants() const { return m_showWants; }
    bool showAcked() const;
    /** CONTINUE ANYWAY: this show file, as it is, for this run */
    Q_INVOKABLE void showContinue();
    /* ---- R436_STROBE_LAB (track_runtime/strobelab.inc.cpp) ---- */
    Q_INVOKABLE bool slabOpen();
    Q_INVOKABLE void slabClose();
    Q_INVOKABLE void slabSetTab(int tab);
    Q_INVOKABLE void slabNext();
    Q_INVOKABLE void slabBack();
    Q_INVOKABLE void slabGoto(int index);
    /** -1 NO (ban), 0 SKIP, 1 GOOD (up-votes) - the same verdict again takes it back */
    Q_INVOKABLE void slabDecide(int verdict);
    /** 0 off, 1 two seconds, 2 four seconds, 3 eight beats */
    Q_INVOKABLE void slabSetAuto(int mode);
    /** room, red, blue, white - under a colourless programme */
    Q_INVOKABLE void slabSetColour(const QString &colour);
    /** 0 as made, 1 half the pace, 2 double */
    Q_INVOKABLE void slabSetSpeed(int speed);
    Q_INVOKABLE void slabToggleHold();
    /** STOP, and PLAY: the lab opens dark */
    Q_INVOKABLE void slabStop();
    /** ALL LAMPS ON - TEST */
    Q_INVOKABLE void slabToggleTest();
    /** R440_BARS_LAB: open STROBE LAB (0) or BARS LAB (1) */
    Q_INVOKABLE bool slabOpenKind(int kind);
    /** R440_ORDER: 0 ALL (A-Z), 1 MOST SEEN, 2 NOT JUDGED */
    Q_INVOKABLE void slabSetOrder(int order);
    /* ---- R440_COLOUR_LAB (track_runtime/colourlab.inc.cpp) ---- */
    Q_INVOKABLE bool clabOpen();
    Q_INVOKABLE void clabClose();
    Q_INVOKABLE void clabSetColour(const QString &colour);
    /** how bright this group is IN the lab's colour, 0.10-1.00 (1 = as made) */
    Q_INVOKABLE void clabSetLevel(const QString &key, qreal level);
    Q_INVOKABLE void clabResetColour(const QString &key);
    Q_INVOKABLE void clabCopyToAll(const QString &key);
    Q_INVOKABLE void clabSetTest(qreal level);
    /** tap a name: only that group lit - again: all of them */
    Q_INVOKABLE void clabSoloGroup(const QString &key);
    /** 0 ALL SIDE BY SIDE, 1 ONE BY ONE */
    Q_INVOKABLE void clabCompare(int mode);
    /** ALL ON / ALL OFF: the lab opens dark */
    Q_INVOKABLE void clabToggleDark();
    /* ---- R458_LAST_TRACK (track_runtime/lasttrack.inc.cpp) ---- */
    int lastTrack() const;
    bool lastTrackShown() const;
    int lastTrackLeft() const;
    void stoodStill(const QString &line) { if (m_showOnNow) logSignal(line); }       // TRACK_APP_STOODSTILL_R725
    int lastTrackCloseMin() const;
    QString lastTrackCloseAt() const;
    /** a tap (after SURE? on the page): arm, or undo at any stage */
    Q_INVOKABLE void toggleLastTrack();
    /** TRACK_APP_HAZECLOSE_R626: the closing warning - CONTINUE gives the hazer back where it was for the rest of
     *  the night; STOP SHOW is the page's SHOW OFF */
    bool hazeCloseWarn() const { return m_r626Warn == 1; }
    int hazeCloseLeftMin() const;
    int hazeCloseFrom() const { return qRound(qMax(0, m_r626From) * 100.0 / 255.0); }
    Q_INVOKABLE void hazeCloseContinue();
    /** TRACK_APP_CASAMBIPAGE_R632: SETUP > CASAMBI. casambiPage(): state (unset / idle / connecting / connected /
     *  error / lasttrack), text, network, lamps [{id, name, model, level 0..1 or -1, online, failed}], connected,
     *  running, lastRun */
    bool casambiOn() const;
    void setCasambiOn(bool on);
    QVariantMap casambiPage() const;
    Q_INVOKABLE void casambiPageOpen();
    Q_INVOKABLE void casambiPageClose();
    Q_INVOKABLE void casambiScan();
    Q_INVOKABLE void casambiDisconnect();
    Q_INVOKABLE void casambiSet(int id, qreal level);
    Q_INVOKABLE void casambiAll();
    Q_INVOKABLE void casambiBack();
    /** TRACK_APP_ROOMLIGHT_R637: casambiRoom(): available, state, network, connected, scenes [{id, name, current,
     *  setAt, pending}], level 0..1, text */
    QVariantMap casambiRoom() const;
    Q_INVOKABLE void casambiRoomOpen();
    Q_INVOKABLE void casambiRoomClose();
    Q_INVOKABLE void casambiScene(int id, const QString &name);
    Q_INVOKABLE qreal casambiRoomLevel() const;
    Q_INVOKABLE void setCasambiRoomLevel(qreal level);
    /** TRACK_APP_CASDELAY_R639: casambiTest(): mode ("" / measure / tap / preview), running, dot, delay, picked,
     *  result (ms or -1), resultMode, taps, text, lamps [{name, n, timeouts, median, min, max}] */
    int casambiShowDelay() const;
    void setCasambiShowDelay(int ms);
    QVariantMap casambiTest() const;
    Q_INVOKABLE void casambiPick(int id);
    Q_INVOKABLE void casambiTestStart(const QString &mode);
    Q_INVOKABLE void casambiTestStop();
    Q_INVOKABLE void casambiTap();
    Q_INVOKABLE void casambiTestUse();
    /** the SHOW's way to Casambi: those lamps at that level (0-255) at atMs (the engine's clock) - the command
     *  leaves SHOW DELAY early. Manual changes never come this way */
    void casambiShowLevel(const QList<int> &ids, int level, qint64 atMs);
    /** TRACK_APP_HAZECLOSE_R626: TrackManager asks every 200 ms - the engine wants SHOW OFF (the warning's 30 min
     *  without an answer, LAST TRACK dark for 15 min). Taken once */
    bool r626TakeShowOff() { const bool w = m_r626WantOff; m_r626WantOff = false; return w; }
    /** every 200 ms from closingTick(): the window, the house fade, the haze */
    void lastTrackTick(bool showOn);
    /* ---- R467_HAZE_NAG (track_runtime/hazenag.inc.cpp) ---- */
    int hazeNag() const;
    /** LATER: quiet for 30 minutes */
    Q_INVOKABLE void hazeLater();
    /** every 200 ms from closingTick() */
    void hazeNagTick(bool showOn);
    /* ---- R484_HZ_API: haze AUTO (track_runtime/hazenag.inc.cpp), its row in clockhand.inc.cpp ---- */
    bool hazeAuto() const;
    void setHazeAuto(bool on);
    /** every 200 ms (from hazeNagTick): haze and fan toward the row's point, a step at a time */
    void hazeAutoTick(bool showOn);
    QVariantList atmosCurve() const;
    /** a tap on a point's H (which 0) or F (which 1): +10 - the point is his from then on */
    Q_INVOKABLE void cycleAtmosPoint(int index, int which);
    /** his point given back to the learning (LEARN) */
    Q_INVOKABLE void learnAtmosPoint(int index);
    /* ---- R469_GROUP_FLASH (track_runtime/padflash.inc.cpp) ---- */
    QStringList flashGroups() const;
    /** the group's flash pad: on = held (again every second), off = let go */
    Q_INVOKABLE void flashGroup(const QString &key, bool on);
    /** every 200 ms from closingTick(): a hold nobody refreshed lets go */
    void padFlashTick();
    /* ---- R470_SYNC (track_runtime/sync.inc.cpp) ---- */
    bool syncActive() const;
    int syncStep() const;
    int syncTaps() const;
    QVariantList syncSound() const;
    QVariantList syncLight() const;
    int syncResult() const;
    int syncSpread() const;
    /** what the light is moved by, ms (+ later): TrackManager runs the beat by it */
    int syncOffset() const;
    Q_INVOKABLE void syncOpen();
    Q_INVOKABLE void syncClose();
    Q_INVOKABLE void syncTap();
    Q_INVOKABLE void syncRestart();
    Q_INVOKABLE void syncUse();
    Q_INVOKABLE void syncNudge(int ms);
    Q_INVOKABLE void syncReset();
    /* ---- R470_CLOCK_HAND (track_runtime/clockhand.inc.cpp) ---- */
    QVariantList clockHand() const;
    QStringList clockHandNights() const;
    /* ---- R484_EH_API (Tobias 10-20: "energi skal saette by hand i advanced ... men vi kan 'override'") ---- */
    QVariantList clockSource() const;
    /** a point of his own (a tap on it) given back to the learning */
    Q_INVOKABLE void learnClockPoint(int index);
    int clockView() const;
    void setClockView(int view);
    /** a tile of YOUR HAND (-1: USE YOURS) into ENERGY by clock */
    Q_INVOKABLE void useClockHand(int index);
    /* ---- R473_ATMOS (track_runtime/clockhand.inc.cpp) ---- */
    QVariantList atmosHand() const;
    QStringList atmosNights() const;
    bool atmosKnown() const;
    int atmosView() const;               // 0 the last 2 weekends, 1 every Fri + Sat, 2 the other nights
    Q_INVOKABLE void setAtmosView(int view);
    /* ---- R467_MIC_CHECK (track_runtime/miccheck.inc.cpp) ---- */
    bool micActive() const;
    QString micDevice() const;
    int micDeviceIndex() const;
    int micDeviceCount() const;
    QString micProblem() const;
    qreal micLevel() const;
    qreal micPeak() const;
    bool micClip() const;
    bool micSilent() const;
    QVariantList micBands() const;
    QVariantList micRoom() const;
    QVariantList micTrack() const;
    int micBeatTick() const;
    int micAgree() const;
    int micRecLeft() const;
    bool micAuto() const;
    QVariantList micRecs() const;
    Q_INVOKABLE void micOpen();
    Q_INVOKABLE void micClose();
    Q_INVOKABLE void micNextDevice();
    /** RECORD 30 s - a tap while it runs stops it (and keeps what is there) */
    Q_INVOKABLE void micRecord();
    /** EVERY SECTION TONIGHT - holds for this night only */
    Q_INVOKABLE void micSetAuto(bool on);
    /** every 200 ms from closingTick(): the capture only when something wants it */
    void micTick(bool showOn);
    /** from tick(): the link's beat, and EVERY SECTION TONIGHT */
    void micBeat(const QString &state, bool sectionChanged, qreal bpm);
    void micShutdown();
    /* ---- R445_DROP_HIT (track_runtime/drophit.inc.cpp) ---- */
    int hitKind() const;
    bool hitZero() const { return m_hitZero; }   // R513_LIVE_HIT_ZERO_GET: DROP HIT has the room from ENERGY 0's start scene
    int hitLast() const;
    void setHitKind(int kind);
    /* ---- R443_PLAN_LANE (track_runtime/planlane.inc.cpp) ---- */
    bool planLane() const;
    void setPlanLane(bool on);
    /** sections: [{beat, end, type}] - per section {beat, end, type, mode, next, chips} */
    Q_INVOKABLE QVariantList planLaneOf(const QVariantList &sections, int cur);
    /** the next section's card: {key, in, base, note} per group of the night */
    Q_INVOKABLE QVariantList planRows();
    Q_INVOKABLE void planEngineDecides();
    Q_INVOKABLE void planForgetTrack();
    /** R484_PL_API (Tobias 10-19: "gennem hele tracket fremad"): a LATER section's card -
     *  its rows, a name in / out, ENGINE DECIDES. The next section's boundary goes to the
     *  RIG's plan (planRows / toggleDropGroup / planEngineDecides) as before */
    Q_INVOKABLE QVariantList planRowsAt(int boundary, const QString &section);
    Q_INVOKABLE void togglePlanAt(int boundary, const QString &section, const QString &key);
    Q_INVOKABLE void planEngineDecidesAt(int boundary, const QString &section);
    /** TRACK_APP_PICKBACK_R705: ENGINE PICKS for the section that runs on his set now */
    Q_INVOKABLE void sectionEngineDecides();
    // TRACK_APP_ANSWERS_R709: ALL AUTO - every lamp he has picked is the engine's again: the section that plays, the next one
    // and the ones he made in PLAN. planHisAhead: how many of those wait there (the next section's is planBy's)
    Q_INVOKABLE void lampsBack();
    Q_PROPERTY(int planHisAhead READ planHisAhead NOTIFY planLaneChanged)
    int planHisAhead() const;
    /* ---- R440_SEND (track_runtime/sendclaude.inc.cpp) ---- */
    Q_INVOKABLE QVariantList sendItems();
    Q_INVOKABLE bool sendMake(const QStringList &ids);
    Q_INVOKABLE void sendReset();
    bool slabAvailable() const;
    bool slabActive() const { return m_slabActive; }
    QString slabGroup() const;
    int slabLampCount() const;
    int slabTab() const { return m_slabTab; }
    int slabIndex() const { return m_slabIndex; }
    int slabCount() const { return int(m_slabList.count()); }
    QString slabTitle() const;
    QString slabDetail() const;
    QStringList slabChips() const;
    int slabVerdict() const;
    QVariantList slabStrip() const;
    int slabGood() const { return slabCountOf(1); }
    int slabNo() const { return slabCountOf(-1); }
    QVariantList slabTabCounts() const;
    int slabGoodAll() const { return slabAllOf(1); }
    int slabNoAll() const { return slabAllOf(-1); }
    int slabAuto() const { return m_slabAuto; }
    QString slabColour() const { return m_slabColour; }
    bool slabOwnColour() const;
    int slabSpeed() const { return m_slabSpeed; }
    bool slabCanSpeed() const;
    bool slabHold() const { return m_slabHold; }
    bool slabDark() const { return m_slabDark; }
    bool slabTest() const { return m_slabTest; }
    QString slabMessage() const { return m_slabMessage; }
    int slabKind() const { return m_slabKind; }               // R440_BARS_LAB
    int slabOrder() const { return m_slabOrder; }
    QStringList slabColours() const;
    QVariantList slabSummaries() const;
    bool clabActive() const { return m_clabActive; }           // R440_COLOUR_LAB
    QString clabColour() const { return m_clabColour; }
    QStringList clabColours() const;
    QVariantList clabRows() const;
    QVariantList clabMatrix() const;
    QString clabSolo() const { return m_clabSolo; }
    bool clabDark() const { return m_clabDark; }
    qreal clabTest() const { return m_clabTest; }
    QString clabMessage() const { return m_clabMessage; }
    int clabChanges() const { clabLoad(); return int(m_colourLevel.count() + m_r541Old.count()); }   // R541_CHANGES
    int sendState() const { return m_sendState; }              // R440_SEND
    QString sendResult() const { return m_sendResult; }
    /** kill a pending or running bar echo - AUTO off, blackout, a new track */
    void stopEcho();

    QVariantList groups();
    Q_INVOKABLE void setGroupEnabled(QString key, bool enable);      // (the animation laser: its ENGINE switch)
    // TRACK_APP_LASERSWITCH_R712: the animation laser's two switches (laserSet, below)
    bool aniEngineOn() const { return m_laserEngine; }
    bool aniControlOn() const { return m_laserControl; }
    bool aniHandOn() const { return m_laserEngine || m_laserControl; }
    Q_INVOKABLE void setAniEngine(bool on) { laserSet(on, m_laserControl); }
    Q_INVOKABLE void setAniControl(bool on) { laserSet(m_laserEngine, on); }
    bool aniGroup(const QString &key) const;         // an animation laser: its switches are these two
    Q_INVOKABLE bool groupEnabled(QString key) const;
    /** ON -> BASE -> OFF -> ON. The base group is always lit; the others
     *  are effects added on top as the evening's energy rises. */
    Q_INVOKABLE void cycleGroup(QString key);
    Q_INVOKABLE void toggleDropGroup(QString key);   // R431_DROP_PICK: a name in RIG
    QStringList planCast(const QString &section, qreal fader);   // R432_NEXT_SECTION, TRACK_APP_PLANHOLDS_R706
    Q_INVOKABLE void toggleBase(QString key);
    QVariantMap trims() const;
    Q_INVOKABLE qreal groupTrim(QString key) const;
    /** R437_STROBE_START: where a new night starts this group's fader - the
     *  strobes at ENGINE_STROBE_START (R418_STROBE_HALF), the rest at 100 % */
    qreal startTrim(const QString &key) const;
    Q_INVOKABLE void setGroupTrim(QString key, qreal level);
    Q_INVOKABLE QString baseGroup() const;
    /** R430: a small LED wash - not the base, no movement, strobe, laser or
     *  pattern (the Mini 4 Eyes). Never the lead, never a budget place. */
    bool smallWash(const QString &key) const;
    /** R531_MINI_DECL: a small wash that uses no budget place - only from 70 % on the slider */
    bool r531MiniFree(const QString &key, qreal fader) const;
    /** R532_CAP_DECL: the drop budget's ceiling by the drop's size (r509_drama.inc.cpp) */
    int r532BigDropAt() const;
    bool r532LeanDraw(int s) const;
    int r532DropCap(int s, qreal fader) const;
    /** R533_DECL: the base out of a break / a drop now and then (r509_drama.inc.cpp) */
    bool r533Draw(int s, quint32 salt) const;
    bool r533DropBaseOut(int s, qreal fader) const;
    bool r533BreakBaseOut(int s, int len, qreal fader) const;
    /** R534_DECL: the chases follow the music (r534MusicBeat: kick or bass, in a build also the snare/claps) */
    int r534MusicBeat(int beat, bool build) const;
    int r534BuildHit(int beat) const;
    bool r669StrongHit(int beat) const;  // TRACK_APP_STRONGHIT_R669: a strong hit on a beat the kick leaves, inside the kick's line
    // TRACK_APP_BUILDBASS_R580: a build with a bottom (kick or bass on 5 of the last 8 beats) - its pump and blinks
    // follow the kick and the bass; -1 without the curves
    int r580BuildBottom(int beat) const;
    int r581BuildBottom(int beat, int secStart, int until = -1) const;   // TRACK_APP_BUILDWIN_R581 (until: TRACK_APP_LASTBAR_R696)
    bool r580QuarterHit(int beat, int quarter) const;
    bool m_r580Bottom = false;
    // TRACK_APP_WHITETOP_R592: the look's partner is white by the 90 % rule - the wash and the lasers only
    bool m_r592WhiteTop = false;
    QString r592PartnerFor(const QString &group) const;
    bool m_r590DropDrawn = false;
    // TRACK_APP_MUSIC_R597 (Tobias 11-13: 1, 2, 3, 6, 8, 9, 10, 11 of the "follow the music" list):
    // this drop's pulse programme at 90 %+ (0 none, 1 the strobe lamps on the kick, 3 call and answer) and the
    // last one drawn; where the answers fall (0 the clap on 2 and 4, 1 the off-beat hat); the drop's layers run
    // this beat / the programme does; the drop's wave (1.0 or 0.6 by its 8-bar halves); the clock at this beat, at
    // the last beat with a kick, this beat's answer quarter and the clock at the last answer before it; the
    // groove's melody lift (this beat's notes by quarter, the clock at the last note before it); the heads' pace by
    // how busy the music is; the fill's last beat; the colour fade's step a beat; the section's start for it
    int m_r597Prog = 0;
    int m_r597ProgLast = -1;
    bool m_r597Shown = false;
    int m_r597ShownBeats = 0;
    int m_r597ShownBeat = -99;
    int m_r597ClapBeat = -99;
    int m_r597AnsFor = -1;
    int m_r597AnsParity = 1;
    int m_r597AnsMode = 0;
    bool m_r597Drop = false;
    bool m_r597ProgOn = false;
    qreal m_r597Wave = 1.0;
    qreal m_r692WashWave = 1.0; // fixed wave only when the wash has no measured phrase
    qint64 m_r597BeatAt = -1;
    qint64 m_r597KickAt = -1;
    qint64 m_r669AndAt = -1;             // TRACK_APP_ANDBASS_R669: the base's hit on the bass on the "and" - for the drop's own kick pump
    qreal m_r669AndSt = 0.0;             // ... and its strength (55-80 % of the kick's)
    int m_r597AnsQ = -1;
    qint64 m_r597AnsAt = -1;
    bool m_r597Melody = false;
    int m_r597NoteMask = 0;
    qint64 m_r597NoteAt = -1;
    qreal m_r597Pace = 1.0;
    QString m_r597DensFor;
    qreal m_r597DensAvg = 0.0;
    int m_r597FillUntil = -1;
    qreal m_r597FadeRate = 0.125;
    int m_r597SecStart = -1;
    mutable bool m_r597FillGuard = false;
    qreal r597Pulse(const QString &group, qint64 now) const;
    bool r597Live(const QString &group) const;
    qreal r597Lift(const QString &group, qint64 now) const;
    int r597HeadBeats(int beats) const;
    int r597Hits(int from, int count) const;
    void r597Beat(int beat, int bar, int beatInBar, bool isDrop, bool isBuild, int dropBar, bool quietHand);
    // TRACK_APP_KEEP_R596: the last run did not end clean; ENERGY as last told; what the crashed run stood at
    // (-1: nothing to bring back); the write that follows a move by a second
    bool m_r596Crashed = false;
    int m_r596Energy = -1;
    int m_r596KeptEnergy = -1;
    qreal m_r596KeptHaze = -1.0;
    qreal m_r596KeptFan = -1.0;
    QString m_r596Written;
    QTimer m_r596KeepTimer;
    bool m_r596KeepHooked = false;
    void r596Keep();
    void r596KeepWrite();
    void r596CrashRestore();
    // TRACK_APP_FIX_R594: the queued saved look that waits for HOLD / CALM to let go (its flag beat, its section's start)
    int m_r594SavedWait = -1;
    int m_r594SavedWaitAt = -1;
    mutable int m_r594NoGate = 0;        // the animation laser's hand-pick menu is being built: every figure, at any fader
    // TRACK_APP_FIX_R593 (#58): the programmes a repeated build got back, and the beat they were put in on
    QHash<QString, quint32> m_r593Reused;
    int m_r593ReusedBeat = -1;
    bool m_r591FadePartner = false;      // TRACK_APP_FIX_R591 (#19): the partner is the colour fade's outgoing hue        // TRACK_APP_FIX_R590 (#18): this drop's once-a-drop draws are made
    // TRACK_APP_FIX_R588: the broad round of 11-10 - laser-lab.json read again when it could not be read at the
    // start, the day's backup, and where a backup export is written (empty: track-settings.json)
    void r588LabRetry();
    // TRACK_APP_FADERS_R598 (Tobias 11-14: "man kan ikke styre meget af lyset paa gruppe-faderne"): is the group's
    // colour scene running at full UNDER its programme (the clock when it last was, per group), and the level of a
    // programme that paints its own colour - the root only where the programme's colour is the lamp's colour
    bool r598ColourUnder(const QString &group) const;
    qreal r598Root(const QString &slot, quint32 fid, qreal out) const;
    mutable QHash<QString, qint64> m_r598ColSeen;
    // ... and "man kan ikke faa hvid vaek som makkerfarve": NEXT on a look with a white partner or accent - no
    // white again in this section
    bool m_r598NoWhite = false;
    // TRACK_APP_BUILDTAPS_R606 (Tobias 11-14, forslag 4): his BLACKOUT taps in a build set the build's roll - the
    // taps of this build (ms), the rate they gave (4 / 8 / 16, -1 none), when the last came, which track
    QList<qint64> m_r606Taps;
    // TRACK_APP_WHITEBUDGET_R607 (Tobias 11-14, forslag 6): the engine's own white, counted - (ms, ms of white) per
    // beat over the last 10 minutes; over the budget its white rests until it is well under again
    QList<QPair<qint64, qint64> > m_r607Spent;
    // TRACK_APP_NEXTTASTE_R608 (Tobias 11-14, forslag 2): what NEXT throws away, remembered over the nights -
    // "<section>|f|<group>|<family>" and "<section>|p|<group>|<pattern>" -> a weight (1 = no opinion)
    QVariantMap m_r608Taste;
    bool m_r608Loaded = false;
    QString m_r608State;
    bool m_r608Watch = false;
    int m_r608LandAt = -1;
    QString m_r608LandTitle;
    QString m_r608LandState;
    void r608Load();
    void r608Nudge(qreal factor, const QString &why);
    void r608Beat(const QString &state, int beat);
    bool r608Skip(const QString &key) const;
    QString r608PatKey(const QString &group, int pattern) const;
    qint64 m_r607LastMs = -1;
    int m_r607LastBeat = -1;
    bool m_r607Over = false;
    void r607WhiteBeat(int beat);
    bool r607WhiteOk() const { return m_r607Over == false; }
    int m_r606Tier = -1;
    qint64 m_r606LastMs = -1;
    QString m_r606Title;
    void r606Tap();
    int r606Chop(int chop, bool chopOk, bool isBuild, int toDrop, qreal fader);
    void r588Backup();
    int m_r588LabTries = 0;
    bool m_r588LabWait = false;
    qint64 m_r588BackupMs = 0;
    bool m_r588OtherSaid = false;
    QString m_r588ExportPath;
    // TRACK_APP_STROBECAP_R587: the strobe lamps' hard ceiling - the cap each strobe group has now (0-255), the
    // values the universes had cut at the last beat, and when it was last logged
    void r587StrobeCap(const QString &group, bool force);
    void r587StrobeCaps(bool force);
    // TRACK_APP_WASHWATCH_R645: every 2 s with the show ON - foreign functions and unexplained White/CT/macro/auto
    // on the moving heads, logged (sig:wash-foreign / sig:wash-dmx); nothing is changed
    void r645WashWatchArm();
    void r645WashWatch();
    QTimer *m_r645Timer = nullptr;
    QMap<quint32, QString> m_r645Foreign;
    QMap<quint32, qint64> m_r645ForeignSince;
    QMap<QString, QString> m_r645Dmx;
    QMap<QString, qint64> m_r645DmxAt;
    QMap<QString, int> m_r645DmxClean;
    // TRACK_APP_STUCKFADER_R648: QLC+ faders left behind by a function that stopped (fading out for ever, or
    // paused): seen since (wall clock), let go after a while - the light no fader could touch until a restart
    void r648FaderWatch();
    QHash<quintptr, qint64> m_r648Since;
    int m_r648Healed = 0;
    // TRACK_APP_BREAKLIFE_R651: the break's hits from 85 % - quarter bits per beat, strength and the big ones
    // (key beat * 4 + quarter); live this beat, the strobes on this beat, the heads' 4-bar round; the last hit fired
    void r651Section(int secStart, int secEnd);
    void r651Fire(qint64 now);
    QHash<int, int> m_r651Map;
    QHash<int, qreal> m_r651Str;
    QSet<int> m_r651BigQ;
    bool m_r651Live = false;
    bool m_r651StrobeOn = false;
    bool m_r651BreakHigh = false;
    int m_r651For = -1;
    qint64 m_r651HitAt = -1;
    qreal m_r651HitStr = 0.0;
    bool m_r651HitBig = false;
    int m_r651FiredBeat = -1;
    int m_r651Fired = 0;
    QHash<QString, qint64> m_r651BarSeen;
    // TRACK_APP_DROPHITS_R653: the drop's hits (beat -> strength 1-3), read per section; a burst the bar line drew,
    // held for the bar's hit (its beat, length, rate, the heads' own); the beat a burst started on a hit (the log)
    void r653Section(int secStart, int secEnd);
    int r653HitIn(int beat, int span) const;
    QHash<int, int> m_r653Hit;
    int m_r653For = -1;
    int m_r653At = -1;
    int m_r653Beats = 0;
    int m_r653Rate = -1;
    bool m_r653Heads = false;
    int m_r653FiredBeat = -1;
    // TRACK_APP_DEEPPUMP_R655: the moving heads' pump the whole way down beside another lamp type - when one was
    // last lit beside them, each head group's share for this beat (and when tick() wrote it), the section it was
    // logged for
    void r655Company(const QSet<QString> &castSet, const QSet<QString> &darkGroups);
    qreal r655Want(const QString &key, bool off) const;
    qreal r655Now(const QString &group, qint64 now, qreal since, int gap = 0) const;
    // TRACK_APP_STROBEFREE_R660: each group's "shutter open" scene, the groups whose str: slot stopped (when the open
    // scene was run, -1 = not yet), the service that runs and stops it; TRACK_APP_HEADSWIDE_R660: a chase's width
    QHash<QString, quint32> m_r660Open;
    QHash<QString, qint64> m_r660Owed;
    void r660ShutterTick();
    int r660Width(const QString &group, int width, int n) const;   // TRACK_APP_FIXROUND_R659: the hits' spacing in beats, 0 = the group's own move
    qint64 m_r655SeenMs = -1;
    QHash<QString, qreal> m_r655K;
    QHash<QString, qint64> m_r655At;
    QHash<QString, int> m_r655Logged;
    // TRACK_APP_TURNS_R657: the look and the colour turn where the music turns - the step at a bar line, whether it
    // is a turn's own line, the beats to the next one; the beat a turn drew the look / changed the colour (the log)
    qreal r657TurnD(int beat) const;
    bool r657TurnPeak(int beat, int secStart, int secEnd, qreal least = 0.25) const;   // R701: the voices' own line
    int r657TurnAhead(int beat, int secStart, int secEnd, int beats) const;
    int m_r657TurnBeat = -1;
    int m_r657ColourBeat = -1;
    // TRACK_APP_FIXROUND_R658: the beat's own hit per group (the hole is counted from it), the pulse's spacing in
    // beats (1, or 2 for a pulse on every other beat), when sig:deep-pump was last written
    QHash<QString, qint64> m_r658HitAt;
    QHash<QString, int> m_r658Gap;
    QHash<QString, qint64> m_r658LogMs;
    QHash<QString, int> m_r587Cap;
    int m_r587Hits = 0;
    qint64 m_r587LogMs = -100000;
    // TRACK_APP_DROPSTAB_R584: the drop's own stabs (BREAK STABS' switch) - beat -> quarters, the drop measured,
    // the stab running, the last one fired
    QHash<int, int> m_r584Map;
    int m_r584For = -1;
    bool m_r584Live = false;
    qint64 m_r584Start = -1;
    int m_r584Fired = -1;
    qreal m_r584Strength = 0.0;
    void r584Section(int secStart, int secEnd);
    bool r584Frame(qint64 now);
    QHash<QString, int> m_r580Seen;      // the quarter a group last re-hit on (the bass between the beats)
    /** R535_DECL: the music profile, only logged (r535BeatClass / r535Profile / r535DropType) */
    QChar r535BeatClass(int beat) const;
    QString r535Profile(int from, int n) const;
    QString r535DropType(int from, int to) const;
    /** R536_DECL: break stabs - the strobes on the sharp sounds of a quiet break (r536 functions below) */
    bool breakStabs() const;
    void setBreakStabs(bool on);
    bool harmony() const;                // TRACK_APP_ENSEMBLE_R735
    void setHarmony(bool on);
    QString r536StrobeKey() const;
    void r536Section(int secStart, int secEnd);
    void r678BreakRiff(int secStart, int secEnd);
    /** TRACK_APP_LEVELSTABS_R694: a break's stabs by the sudden differences in level (the bridge's levelJump) */
    void r694Section(int secStart, int secEnd);
    bool r694LatchPart() const;          // Positive x Latch (and Jamback's Positive): R536's own map, untouched
    int levelJump(int beat, int quarter) const;   // 0-15 (15 = the track's top), -1 not known
    QVector<quint16> m_r694Jump;         // four nibbles per beat
    bool m_r694Own = false;              // this break's stabs are picked here
    int m_r694Count = 0;                 // ... how many
    QSet<int> m_r694Beats;               // ... the beats of its stab passages (the strobe lamps are the stabs' there)
    QHash<int, int> m_r694Str;           // ... beat * 4 + quarter -> the jump
    /** TRACK_APP_SIXSTAB_R694: the bar's own stab on a sixteenth (quarter 1 or 3), its strength, 0 none */
    int r694SixStab(int beat, bool midsOnly, int *quarter) const;
    int m_r694Six = 0;
    int m_r694SixQ = 0;
    QHash<QString, int> m_r694SixSeen;
    QString m_r694LowKey;                // TRACK_APP_LOWGROOVE_R694: the wash plays every kick on this beat (pulseFactor's floor)
    /** TRACK_APP_QUIETPLAYS_R698: a quiet beat of a passage that plays (its mids, a clear note) is not silence */
    bool r698Plays(int beat, int secStart) const;
    /** TRACK_APP_NOTEWAIT_R698: how far the light may come back up before the song's next note (1.0 = all the way) */
    qreal r698Wait(const QString &group, qint64 now) const;
    /** TRACK_APP_DIP_R697: the song suddenly quieter - its level on `beat` against the bar before the hole (1.0 = no hole) */
    qreal r697Quiet(int beat, int secStart) const;
    qreal r697Dip(const QString &group, qint64 now) const;   // ... what a group keeps of its light right now
    int m_r697Beat = -1;                 // the beat it is for
    qreal m_r697Gain = 1.0;
    qreal m_r697Was = 1.0;               // ... and the beat before it
    /** TRACK_APP_LASTBAR_R696: the breath before the landing - how much of its light a group keeps right now (1.0 = all) */
    qreal r696Breath(const QString &group, qint64 now) const;
    int m_r696Beat = -1;                 // the beat right before the landing, -1 not one
    qreal m_r696Depth = 0.0;             // ... how far the wash falls over it
    /** TRACK_APP_NOTES_R695: the song's own notes in a break and a kickless build, played by the wash heads and the Minis */
    void r695Section(int secStart, int secEnd);
    qreal r695Note(const QString &group, int beat, int quarter) const;   // the hit's strength, 0 = none
    int m_r695For = -1;                  // the section start the notes were read for
    QHash<int, qreal> m_r695Heads;       // beat * 4 + quarter -> how strong the note is among its two bars (0.5-1)
    QHash<int, qreal> m_r695Tops;        // ... the same with the highs (the Minis)
    QSet<QString> m_r695Keys;            // the groups that play them on this beat
    QHash<QString, int> m_r695Seen;      // ... the last quarter each has looked at
    bool r536Owns(const QString &key) const { return (m_r536Live && key == m_r536Key && heldFull(key) == false)   // TRACK_APP_FIX_R574
                                                   || r730SnakeHas(key); }   // TRACK_APP_SNAKEWAKE_R731
    qreal r536PartOut(const QString &group, int index) const;
    bool r536StabFrame(qint64 now);
    int r534ChaseAt(int idx) const { return qMax(0, idx - m_r534Lag); }
    void r534ChaseHold(const QString &key, quint32 mf, bool freeze);
    int r533PlanAt() const { return m_r533PlanAt >= 0 ? m_r533PlanAt : m_dropPlanFor; }

    QVariantList palette();
    bool showAll() const;
    void setShowAll(bool on);
    bool fullAuto() const;
    void setFullAuto(bool on);
    bool accent() const;
    void setAccent(bool on);
    int holdBars() const;
    bool holdAuto() const;
    void setHoldAuto(bool on);
    QVariantList clockCurve() const;
    /** one of the six clock points, in steps of ten: 0 -> 10 -> ... -> 90 -> 0 */
    Q_INVOKABLE void cycleClockPoint(int index);
    void setHoldBars(int bars);

    /* ---- live ---- */
    QString colourOverride() const;
    void setColourOverride(QString colour);
    QStringList colourOverrides() const;
    /** A tile tapped: in the set, it leaves it; not, it joins (runde 304). */
    Q_INVOKABLE void toggleColourOverride(const QString &colour);
    /** R370_COLOUR_MODE: FADE (1) or CHASE (2) with fewer than two tiles fills
     *  in the colour leading now and its partner; AUTO (0) keeps the tiles and
     *  hands fade/chase back to the engine (the AUTO tile clears them). */
    Q_INVOKABLE void setColourMode(int mode);
    int colourMode() const;                  // TRACK_APP_CONTROL_R711 (trackcontrol.cpp)
    int colourStyle() const { return m_layerStyle; }
    qreal colourFadeT() const;
    QString colourFadeFrom() const;
    QString colourFadeTo() const;
    /** the tiles' partner for the lead at leadIdx (review 305) */
    QString setPartnerOf(int leadIdx) const;
    QString currentColour() const;
    QStringList cast() const;
    qreal master() const;
    void setMaster(qreal level);
    int speed() const;
    void setSpeed(int speed);
    bool flashing() const;
    Q_INVOKABLE void setFlash(bool pressed);
    bool flashingColour() const { return m_flash && m_r610On; }     // TRACK_APP_FLASHCOLOUR_R610
    bool flashColourHeld() const { return m_r612Colour; }          // TRACK_APP_BUGROUND_R612: a hand on it
    QString flashHue() const;
    Q_INVOKABLE void setFlashColour(bool pressed);
    bool blackout() const;
    void setBlackout(bool on);
    /** R450_TEST_TRACK: the Track page's made-up track is playing - nothing
     *  is learned from it and nothing is written to the tracklog */
    // R511_OLD_TEST_TITLE (bug, harness r511 OLD): STOP TEST emptied the page but the engine kept the made-up
    // track's title - the LAST TRACK button stood over the empty page from 02:50, and BLT's "every fader down"
    // fallback (R484_LF_AUTO) could arm it on the stopped test track and put the house light up (haze and fan
    // to 0, haze AUTO off). The test track going off forgets it, as before any track; a real track that takes
    // over is loaded after the stop (R450_TT_BLT), so it is never the one forgotten
    void setTestTrack(bool on) { if (m_testTrack && on == false) m_trackTitle.clear(); m_testTrack = on; }
    bool testTrackOn() const { return m_testTrack; }
    bool stutter() const { return m_stutter; }          // R420_STUTTER
    void setStutter(bool on);
    int stutterRate() const { return m_stutterRate; }
    void setStutterRate(int rate);
    bool mixing() const;
    void setMixing(bool on);
    /** Every trackengine/ and trackmanager/ setting to and from
     *  Documents/QLC+/track-settings.json. Returns a message for the page. */
    Q_INVOKABLE QString exportSettings();
    Q_INVOKABLE QString importSettings();
    QString report() const;

    /** Everything that is not right at the moment: a slider overriding the
     *  engine, a group without a dimmer ... shown on the Track page. */
    QStringList warnings() const;
    /** The evening's opening picture, held by hand. */
    bool startScene() const;
    void setStartScene(bool on);
    /** R379_ZERO_START: keepTiles - the DJ's own tiles stay (red only without) */
    void setStartScene(bool on, bool keepTiles);
    QString positionMode() const;            // TRACK_APP_CONTROL_R711 (trackcontrol.cpp)
    void setPositionMode(const QString &mode);
    bool beams() const { return m_beams; }   // TRACK_APP_BEAMS_R740
    void setBeams(bool on);
    bool pumpOff() const { return m_pumpOff; }     // TRACK_APP_PUMPOFF_R744
    void setPumpOff(bool off);
    int pumpWho() const { return m_pumpWho; }
    void setPumpWho(int who);
    /** Draw the opening picture: the IDLE functions for the aim, every group
     *  lit in one colour, no motion. Follows the colour tiles, MASTER and the
     *  cast faders live. */
    void startLook();
    /** A trim on the opening picture, 1.0 by default: MASTER and the cast
     *  faders are what the operator turns. */
    Q_PROPERTY(qreal startLevel READ startLevel WRITE setStartLevel NOTIFY liveChanged)
    qreal startLevel() const;
    void setStartLevel(qreal level);

    /** Panic: base group only, one colour, no motion, for this many bars. */
    Q_INVOKABLE void calm(int bars);
    int calmBarsLeft() const;
    /** New colour, new cast, new moves - now. */
    // SAVED_LOOKS_API: complete recipes, independent of temporary function IDs.
    Q_PROPERTY(bool canUndoLook READ canUndoLook NOTIFY savedLooksChanged)
    Q_PROPERTY(QVariantList savedLooks READ savedLooks NOTIFY savedLooksChanged)
    Q_PROPERTY(QVariantList recentSavedLooks READ recentSavedLooks NOTIFY savedLooksChanged)
    Q_PROPERTY(QString savedFeedback READ savedFeedback NOTIFY savedLooksChanged)
    bool canUndoLook() const;
    QVariantList savedLooks() const;
    QVariantList recentSavedLooks() const;
    QString savedFeedback() const { return m_savedFeedback; }
    Q_INVOKABLE void undoLook();
    Q_INVOKABLE void queueSavedLook(const QString &id);
    Q_INVOKABLE void removeSavedLook(const QString &id);
    void savedTrackContext(const QString &title, const QVariantList &markers, int beat);
    Q_INVOKABLE void next();
    void advanceLook();                  // R424_NEXT_RATES: NEXT without its verdict (a thumb down's)
    bool creditVerdict(int verdict);     // R424_NEXT_RATES: the counting rate() always did

    /** Called the moment a finger lands on a thumb: freezes what is on stage
     *  so the verdict that follows - however long it takes him to aim it -
     *  lands on what he was actually looking at. */
    Q_INVOKABLE void markVerdictPoint();

    /** The operator's verdict on what is on stage right now: +1 or -1.
     *  Counted once per program on stage (up[]/down[] per section bucket),
     *  written to the tracklog when the log is on, and - only with
     *  ratingEnabled - weighed by pickWeighted(). A -1 also calls next(). */
    Q_INVOKABLE void rate(int verdict);

    /** The same verdict, but on one group's program alone. A long press opens
     *  the list; this is what a tap in it does. */
    Q_INVOKABLE void rateGroup(int verdict, const QString &group);

    /** What is on stage right now, one entry per group that has a look:
     *  { group, name }. For the long-press list - the operator points at a
     *  group, not at a function id. */
    Q_INVOKABLE QVariantList onStage() const;

    /** m_active as it was when the finger landed, or the live one if that was
     *  too long ago. Everything a verdict touches goes through these two. */
    const QMap<QString, quint32> &verdictStage() const;
    int verdictBucket() const;

    /** Never pick this one again, whatever it scores. */
    Q_INVOKABLE void setBanned(quint32 fid, bool on);
    Q_INVOKABLE bool banned(quint32 fid) const;

    /** How often this one should come up, 1..3, from its verdicts in the
     *  section kind we are in. 1 when it is unrated or the switch is off,
     *  so the rotation is exactly what it is today. */
    int rateWeight(const TrackFuncInfo &info) const;
    /** break / build / drop / normal as an index into up[] and down[]. */
    int rateBucket() const;
    QMap<QString, QString> autoLookKeys(const QSet<QString> &cast, qreal energy) const;
    int autoLookWeight(const QMap<QString, QString> &keys, const QString &group) const;
    bool rateAutoLook(int verdict, const QString &group = QString());
    const QMap<QString, QString> &verdictAutoKeys() const;
    /** One from the shortlist, the cursor walking it as it always has - but
     *  the better-rated standing in it more than once. */
    quint32 pickWeighted(const QList<TrackFuncInfo *> &ok, int cursor) const;
    QByteArray programmeOutputKey(Function *function) const;
    quint32 pickMotionWeighted(const QList<TrackFuncInfo *> &pool, int cursor) const;
    int room() const;
    void setRoom(int room);
    bool roomAuto() const;
    void setRoomAuto(bool on);
    /** minutes past 20:00 when the house closes: 03:00, 05:00 on New Year's night */
    static int closingMinutes();
    bool closingSequence() const;
    void setClosingSequence(bool on);
    /** called every 200 ms by TrackManager: the closing sequence runs to the
     *  minute with or without beats (the light's dim, the hazer, the slider).
     *  showOn: with SHOW OFF the light is the operator's - nothing is dimmed */
    void closingTick(bool showOn);
    /** 1.0 all night, sliding to 0 over the last five minutes before closing (the
     *  closing sequence, runde 211), 0 after until 06:00 */
    qreal closingCap() const;
    /** TRACK_APP_HAZECLOSE_R626: the evening a moment belongs to (its 20:00 - before 20:00 it is yesterday's), and
     *  the night's closing moment: that 20:00 plus the hours the house is open (7, New Year's night 8), in REAL
     *  seconds - the same hours open on the nights the clocks change */
    static QDateTime r626Evening(const QDateTime &now);
    static QDateTime r626CloseAt(const QDateTime &now);
    qreal masterOut() const;
    /** The ENERGY percent the clock last handed to TrackManager. */
    Q_INVOKABLE int roomPercent() const;
    /** ENERGY by the clock: 28 quarter-hour points 20:00-02:45 (SETUP >
     *  ADVANCED), a straight line between them; by default still until 22:30,
     *  20 % at 23:00, 45 % at midnight, 70 % at 01:00, 85 % from 02:00. The DJ
     *  pushes the slider when the floor actually opens. */
    int clockPercent() const;
    void loadClockCurve(const QSettings &settings);
    static int keyBiasOf(const QString &key);
    static QString dropStyleName(int style);
    void announceRoom();
    /** The laser bars measured against the ENERGY slider (0..1) NOW, with no
     *  beat to wait for: an aim the slider no longer allows goes home in the
     *  dark, and a figure stops under 40 %. TrackManager calls it on a fader
     *  move while no beats arrive (link lost, deck stopped). (runde 190) */
    void laserFaderCheck(qreal slider);
    /** Which night it is, for what is remembered across a restart: the
     *  date, turning at noon - 20:00 is a new evening, 01:00 is still
     *  last night. (runde 184) */
    static QString nightKey();
    /** ENERGY by clock and the group faders, stamped with nightKey(). */
    void saveNight() const;
    bool hold() const;
    void setHold(bool on);
    bool logEnabled() const;
    bool ratingEnabled() const;
    void setRatingEnabled(bool on);
    void setLogEnabled(bool on);

    /* ---- atmosphere: the hazer's fan and output, straight from two sliders ---- */
    bool hazeAvailable();
    qreal haze() const;
    void setHaze(qreal level);
    int hazeLimit() const;
    void setHazeLimit(int percent);
    qreal hazeRest() const;
    qreal fan() const;
    void setFan(qreal level);

    /* ---- driven by TrackManager ---- */
    /** kick / high: what the analysis heard on this beat, 0..1, or -1 when
     *  BLT did not send the curves. The pulse follows the kick; a hats-only
     *  passage sparkles.
     *  turn: this beat is a musical turn read in the curves (the kick comes
     *  back after a gap, a crash on the highs, the bass jumps) - colour and
     *  accent changes land on one of these rather than on a timer.
     *  riser: how far the highs have climbed over the last eight bars, 0..1
     *  - with a drop ahead, that is a build whatever the flag says.
     *  hats: the highs over the last two bars, 0..1 or -1 - the strobes are
     *  the hi-hats' lamps and sit out when there are none.
     *  bass: the lows over the last two bars, 0..1 or -1 - a heavy sub makes
     *  the pulse fall deeper between two beats, a thin one lighter. */
    void tick(const QString &state, int beat, int secStart, int secEnd,
              qreal energy, qreal sectionEnergy, int division, bool sectionChanged,
              const QString &nextState, int beatsToNext, qreal bpm, qreal levelScale,
              qreal kick = -1.0, qreal high = -1.0,
              bool turn = false, qreal riser = 0.0, qreal hats = -1.0,
              qreal bass = -1.0, qreal kickAhead = -1.0,
              int rawGap = -1, int rawQuiet = -1);
    // rawGap / rawQuiet (runde 324): from the RAW per-beat curves (BLT 323+),
    // -1 without them. rawGap 1: no kick on this beat nor the one before (a
    // fill, a drop-out); rawQuiet 1: neither kick nor highs on this beat.
    /** $title is the track TrackManager just loaded. Defaulted so an
     *  un-patched trackmanager.cpp still compiles; the patch passes it. */
    void trackLoaded(const QString &title = QString(), const QString &key = QString());
    /** the key of the track on the other deck (BLT "next"), for the mix */
    /** SHOW ON, once: stop everything the Virtual Console started and have
     *  its Level sliders let go of their channels, so nothing left over from
     *  busking gets in the way of the show. Locks nothing. (Runde 166.) */
    void resetConsole();
    void setNextKey(const QString &key);
    void setIncomingProfile(const QString &title, const QString &state, qreal energy);
    /** runde 317: how hard this track's kick and bass are in absolute terms
     *  (BLT's kickRef / lowRef, the numbers its curves were divided by) - the
     *  curves themselves are relative to the track, so a drop reads full in
     *  every track. -1: BLT did not send them. */
    void setTrackPunch(const QString &title, qreal kickRef, qreal lowRef);
    /** Runde 356 (R356_MUSIC_DARK): the track's own sound, beat by beat, as
     *  BLT measured it - the waveform's level (0-255, relative to the
     *  track's own top) and, when BLT sends them, the unsmoothed kick and
     *  highs. The engine reads silence ahead in it. */
    void setTrackAudio(const QVariantList &level, const QVariantList &kickRaw, const QVariantList &highRaw);
    /** Runde 357 (R357_FILLS): rekordbox' fill-ins, [first beat, end beat)
     *  per phrase that has one - the drum fill into the next phrase. */
    void setTrackFills(const QVariantList &fills);
    /** R526_ENGINE_DECL: the fine events BLT's model hears (AI DETAILS) - [beat, length, "pre"|"dip"|"out"]
     *  per event, 1-based beats; an empty list when AI DETAILS is off. */
    void setTrackEvents(const QVariantList &events);
    /** R528_SURE_DECL: how sure the learnt sections are per bar, [first beat, 0..1] (only on the learnt set) */
    void setTrackConfidence(const QVariantList &bars);
    bool r528AiSure(int beat) const;        // the bar's certainty 0.60+ (or not known)
    QVector<QPair<int, qreal> > m_aiConf;
    qreal r528DropSize(int s) const;        // R528_BIG_SIZE (r509_drama.inc.cpp)
    /** Runde 358 (R358_RHYTHM): per beat the mid band unsmoothed (0-255,
     *  the track's own 90th percentile = 255) and the highs' onset in each
     *  quarter of the beat, four nibbles (quarter q in bits 4q..4q+3, 0-15). */
    void setTrackRhythm(const QVariantList &midRaw, const QVariantList &onsetHigh);
    /** R461_ONSETS: the bass's and the mids' onsets per quarter beat (BLT, 4 nibbles) */
    void setTrackOnsets(const QVariantList &onsetLow, const QVariantList &onsetMid);
    /** Runde 359 (R359_PUMP): per beat how far the sound falls between two
     *  kicks - 1 - (the quietest stretch after the first quarter of the beat
     *  / the beat's attack), 0-255. */
    void setTrackJumps(const QVariantList &levelJump);   // TRACK_APP_LEVELSTABS_R694: after setTrackAudio()
    void setTrackPump(const QVariantList &pumpRaw, const QVariantList &kickTail = QVariantList(),
                      const QVariantList &kickBody = QVariantList());
    /** Runde 358 (R358_BRAKE): the deck's effective tempo from every status
     *  BLT sends - a brake shows as the tempo falling away under the grid's. */
    void setDeckTempo(qreal bpm);
    /** R479_LAST_WHITE_API: the followed deck's on-air from the DJM (BLT's "air" in its
     *  "pos", only when it has seen a mixer): 1 on air, 0 off air, -1 not known */
    void setDeckAir(int air);
    /** LAST_TRACK_FRESH_MIXER: source time of the actual DJM status, not a repeated pos. */
    void setDeckMixerTime(qint64 sourceMs);
    /** R484_LF_API: how many players' channels the DJM has on air (BLT's "faders" in its
     *  "pos", only when it has seen a mixer): 0 every fader down, -1 not known */
    void setDeckFaders(int onAir);
    void setDropForced(bool on) { m_dropForced = on; }   // R361_DROP_FORCED
    /** runde 322: one drop's absolute kick and bass into the history */
    void rememberDropPunch(qreal kick, qreal low);
    /** runde 335: the operator forced a section on the Track page (or let it
     *  go: state empty) - a sig: line in the tracklog, so a night's presses
     *  can be read as corrections of the analysis. Log only. */
    void noteSectionOverride(const QString &state, const QString &analysed);
    /** runde 429: a SECTION press let go by the analysis' next section
     *  (R429_SECTION_ONCE) - a sig: line, not a press. Log only. */
    void noteSectionRelease(const QString &held, const QString &now);
    /** R479_PRESS_KEEP_DECL: an analysis change right after a SECTION press kept it
     *  (the section he pressed for) - a sig: line, not a press. Log only. */
    void noteSectionKeep(const QString &held, const QString &now);
    /** R521_LOUDBREAK_DECL: one of BLT's breaks played as a drop or a groove (TrackManager::runEngine
     *  decides, from the curves) - "sig:loudbreak:<drop|normal|off>:<why>". Log only. */
    void noteLoudBreak(const QString &to, const QString &why);
    void noteUpdate(const QString &script);   // R474_UPDATE: "sig:update:..." in the tracklog
    // R482_LOG_HAND_DECL (night review r478: "Telefon-, SHOW ON/OFF- og ENERGY-handlinger
    // logges ikke"): sig: lines in the tracklog - log only, nothing on stage changes
    void noteShow(bool on);                              // sig:show-on / sig:show-off
    void noteEnergyHand(int from, int to);               // sig:energy:<from>><to>, once it has settled
    void noteRemote(const QString &cmd, const QString &args);   // sig:remote:<cmd>[:<args>], a drag once
    // R486_MI_LOG: sig:midi:<what> - a pad, a fader taking over, LEARN (track_runtime/midimap.inc.cpp)
    void noteMidi(const QString &tag) { logSignal(QStringLiteral("sig:midi:") + tag); }
    void noteLink(const QString &tag) { logSignal(QStringLiteral("sig:link:") + tag); }   // TRACK_APP_FIX_R595: the CDJ link's health
    // TRACK_APP_KEEP_R596: after a crash the faders come back where they stood (the same night)
    int r596KeptEnergy() const { return m_r596KeptEnergy; }
    // TRACK_APP_DECKBEAT_R706: the light plays the music's beats, not the deck's numbers. TrackManager::handlePosition() asks:
    //   r706Between  the number came between two beats (a BEAT JUMP, a loop's status): the light goes there on the next beat
    //                (cue: it is a section's first beat - a hot cue on the beat, which only the next status can say)
    //   r706Stands   the deck loops and says one beat for longer than a beat: a loop of one beat
    //   r706Wrap     ... and its wrap: 1 = the loop's beat plays again now, 0 = nothing plays, -1 = no such loop
    //   r706Beat     a beat plays: true = the music plays the light's last beat again
    bool r706Between(int beat, int current, qint64 now, qreal beatLen, bool looping, bool cue);
    void r706Stands(int beat, qint64 now, qreal beatLen, bool looping);
    int r706Wrap(int beat, int current, qint64 now, qreal beatLen, bool looping);
    bool r706Beat(int beat, qint64 now);
    void r706Again(int beat);
    void r706Early(qint64 now) { m_r706Deck.beatAt = now; }          // SYNC ran the beat early, or BLT says that beat now
    bool r706NotLooping(bool looping) const { return m_r706Deck.says && looping == false; }     // this deck says when it loops, and it does not
    bool r706Pick() const { return r707His(); }                      // TRACK_APP_DROPAGAIN_R706: the section runs on his own set
    void r596Energy(int percent);
    void r596ShowOn();
    // TRACK_APP_MASTERWHY_R572 (Tobias 11-07: "master-faderen kunne nogle gange ikke styre lysstyrken"): when
    // MASTER moves, what is lit past it right now and why - logged (sig:master-free), at most every 2 s
    QString r572MasterFree() const;
    qint64 m_r572MasterLogMs = -100000;
    QString m_r572MasterLast;
    // R475_ENGINE_PUBLIC: the section's own start before R236 shifts it (the colour memory), the
    // SECTION press held now (the pick's end - noteSectionOverride() only logs, R335), and who
    // the next setHaze() / setFan() is (the atmos log - "hand" when nobody says)
    void setSectionStart(int beat) { m_realSecStart = beat; }
    void setPressHeld(const QString &state) { m_pressHeld = state; }   // the SECTION press held, from the manager
    void setPressWas(const QString &state) { m_pressWas = state; }     // R479_BUILD_STROBE_2: the analysis' section under it
    void atmosNext(const QString &by) { m_atmosNextBy = by; }
    /** Nothing is playing but AUTO is on: run the start scene(s). */
    void idle();
    /** R463_LINK_IDLE: the link went quiet or BLT left - idle(), but an armed LAST
     *  TRACK is not over (only the deck stopping ends it). */
    void linkIdle();
    /** AUTO switched off: fade everything out over a bar, then let go. */
    void release();
    void stopAll();

signals:
    void settingsImported();             // MIDI_EDIT_IMPORT: consumers reload after successful import
    void tableChanged();
    void lastTrackChanged();             // R458_LAST_TRACK
    void casambiChanged();               // TRACK_APP_CASAMBIPAGE_R632
    void casambiTestChanged();           // TRACK_APP_CASDELAY_R639
    void hazeNagChanged();               // R467_HAZE_NAG
    void flashGroupsChanged();           // R469_GROUP_FLASH
    void syncChanged();                  // R470_SYNC
    void barsHandChanged();              // TRACK_APP_BARS_R552
    void aniHandChanged();               // TRACK_APP_ANI_R561
    void aniSwitchChanged();             // TRACK_APP_LASERSWITCH_R712
    void clockHandChanged();             // R470_CLOCK_HAND
    void atmosChanged();                 // R473_ATMOS
    void micChanged();                   // R467_MIC_CHECK
    void micRecChanged();
    void dropSetChanged();               // R431_DROP_PICK
    void soloChanged();                  // TRACK_APP_SOLO_R707
    // TRACK_APP_CONTROL_R711
    void controlChanged();
    void controlBurst(const QString &what, qreal x, qreal y, int ms);        // TRACK_APP_HANDS_R714: a ring runs out from x, y
    void controlMoved();                 // what runs by itself: AGAIN's line, the light under his finger, the wall of WIND UP
    void controlHit(const QString &type, bool loop, int ms);     // a hit went out now; its light falls to a tenth in ms
    void controlWave(qreal x, qreal y, qreal x2, qreal y2, int ms, bool loop);     // a throw runs from here to there
    void controlLanded(int count);       // what waited has fallen
    void controlPoured(const QString &colour, qreal x, qreal y, qreal reach, int ms);    // R713: a colour runs out from here
    void controlSpotsFull();             // ... and he has six places already
    void controlEnergyShown();           // TrackManager: the ENERGY his tile shows is another (it waits, or waits no more)
    void liveChanged();
    void freezeChanged();                          // TRACK_APP_FREEZE_R727
    void labChanged();                   // R410_LAB
    void tasteChanged();                 // R436_LEARNED
    void showCheckChanged();             // R436_SHOW_CHECK
    void slabChanged();                  // R436_STROBE_LAB
    void clabChanged();                  // R440_COLOUR_LAB
    void sendChanged();                  // R440_SEND
    void planLaneChanged();
    void savedLooksChanged();              // R443_PLAN_LANE
    void hitChanged();                   // R445_DROP_HIT
    /** a colour tile was pressed but the colour cannot be used (not in the
     *  palette any more, banned): the tile blinks (runde 313, B27/Tobias) */
    void colourRejected(const QString &colour);
    void colourFadeChanged();            // runde 374: the FADE tile's progress
    /** ROOM in percent of energy (55 / 80 / 100 / 125): TrackManager puts it
     *  on the ENERGY trim, so ROOM and the ENERGY slider are one dial. */
    void roomChanged(int percent);

protected slots:
    void slotDocChanged();
    void slotDocSettled();
    /** runde 345: the start picture's watchdog (see the definition) */
    void slotFunctionStopped(quint32 fid);
    void slotStartWatch();
    void slotFadeTimer();
    void slotLayerTimer();               // R370_COLOUR_LAYER: the fade between two beats
    void slotPulseTimer();
    void slotChopTimer();                // runde 356: the stabs inside a beat
    void slotSelfTestStep();
    void slotEchoOn();
    void slotEchoOff();
    void slotBeatWatch();     // runde 302: the beat did not come - one-beat events end


protected:
    /* table building */
    void ensureTable();
    QSet<quint32> fixturesOf(Function *func, int depth) const;
    /** B23 H3: Scene::values(), copied once per scene while a build reads */
    QList<SceneValue> valuesOf(const Scene *scene) const;
    QString groupOfFixture(quint32 fid) const;
    QString colourOf(const QString &text) const;
    bool hasWord(const QString &text, const QStringList &words) const;
    int classify(const TrackFuncInfo &info) const;
    void loadRoles();
    void saveRoles();
    void ensureDimmerScenes();
    void learnGroups();
    void ensureColourScenes();
    void ensureStrobeScenes();
    void ensureOffScenes();
    void applyGroupOff();
    // TRACK_APP_LASERSWITCH_R712: m_groupOff is "the engine does not choose it" and goes on being asked wherever the engine
    // chooses. Where his hand does, and where a group is masked, groupShut() is asked: "nothing may light it". The two are the
    // same but for the animation laser with ENGINE off and CONTROL on
    bool groupShut(const QString &key) const;
    bool lookShut(const QVariantMap &look, const QString &key) const;      // ... for a saved look: his own, or UNDO's
    void groupSwitch(QString key, bool enable);
    void laserSet(bool engine, bool control);
    void laserSync();                    // the table is new: the animation laser's place in m_groupOff is its ENGINE switch
    void laserStart();                   // the program opens: both off - after a crash the same night as they stood
    void laserLeave(const QString &key); // ENGINE goes off, CONTROL is on: what the engine had put it into lets go of it
    bool laserHis(const QString &key) const;         // his hand has it on the stage now
    bool m_laserEngine = false, m_laserControl = false;
    QStringList m_laserSaw;              // what the engine had planned for the section that runs on his lamps, before his tap
    /** runde 352: the bars' move this section lights more than one eye at a time */
    bool barsWide(const QString &group) const;
    void driveStrobe(const QSet<QString> &cast, int beat, qreal energy, bool isDrop, bool isBuild,
                     qreal prog, int bar, int beatInBar, bool quiet);
    void learnHome();
    void ensurePositionScenes();
    void ensureSweeps();
    void ensureZoomScenes();
    QVector<qreal> patternMask(const QString &group, const TrackMove &move, int step, qreal prog) const;
    QVector<qreal> livePatternMask(const QString &group, const TrackMove &move, qreal beat, qreal prog) const;
    /** drive: a groove high in the track's own range - the size and pace curves
     *  are read half way towards the drop's. See tick(), isDrive. */
    TrackSweep drawSweep(int tier, bool build, qreal prog, qreal energy, int heads,
                         bool laser, bool drive = false) const;
    /** true when a running laser bar figure was lifted by 2 units or more
     *  (runde 303: the caller darkens the bars for that beat) */
    bool applySweep(const QString &group, const TrackSweep &sweep, qreal bpm, qreal energy);
    /** The floor under a figure's pace: the draw's minBeats and FULL AUTO's
     *  role floor off the slider (runde 290). */
    int sweepFloor(const TrackSweep &sweep) const;
    QString sweepName(const TrackSweep &sweep) const;
    // R504_MIRROR_DECL (runde 504): the heads' figures mirror left/right by the room (track_runtime/r504_mirror.inc.cpp)
    static bool r504MirrorOf(int shape, int rotation, int fx, int fy, bool *backward, int *c);
    void r504MirrorDraw(TrackSweep &sw, int heads, bool laser) const;
    bool r504MirrorWanted(const TrackSweep &sw) const;
    QVector<int> r504MirrorPlan(const QString &group, Function *func, const TrackSweep &sw, bool *backward, int *c);
    static void r504MirrorHead(int startOffset, bool backward, int c, bool &runBackward, int &offset);
    QHash<QString, TrackSweep> m_r504MirrorLogged;   // the figure sig:mirror was logged for, per group
    // R507_INF_DECL (runde 507): one marker per feature, each replaced by its owner
    // R507_DECL_WAVE
    // R507_WAVE_DECL (runde 507, WAVE): the kick wave - "each kick hits the lamps by the DJ first and
    // rolls out towards the back wall" (r507_wave.inc.cpp)
    QString r507WaveWash() const;                       // the wash it rolls on ("" none: no wave)
    bool r507WavePhases(const QString &key, QVector<qreal> *phase) const;   // 0 by the DJ .. 1 the back wall
    bool r507WaveReady() const;                         // dropFormDecide: the map knows the wash whole
    bool r507WaveFree(const QString &key) const;        // his picks and the room's other owners: no wave
    bool r507WaveLand(int beat, qreal fader);           // the drop forms' landing: the kick-wave drop
    bool r507WaveHis() const;                           // his hand took the section: the wave ends
    bool r507WaveTakes(const QString &key) const;       // the kick-wave drop draws this wash itself
    void r507WaveMove(const QString &key, TrackMove &mv) const;   // ... every head lit, a pulse a kick
    void r507WaveBeat(int beat, bool isDrop, int beatInBar, qreal fader, bool hold, bool isCalm, bool still,
                      bool forceNext);
    int r507WavePartOf(const QString &slot) const;      // a dimmer part's index from its slot
    void r507WaveStop(const QString &why);
    int m_r507WaveFor = -1;                     // the kick-wave drop's landing beat (-1 none)
    QString m_r507WaveTitle;                    // ... of this track
    QString m_r507WaveKey;                      // the wash it rolls on
    bool m_r507WaveOn = false;                  // it rolls on this beat's hit
    bool m_r507WaveLogged = false;
    QVector<qreal> m_r507WavePhase;             // per part: 0 the row by the DJ .. 1 the back wall
    // R507_DECL_SUCK
    // R507_SUCK_DECL (runde 507, SUCK): the build sucks the room in - "in the build's last 8 bars the
    // room goes dark from the back wall forwards ... then the drop lands on everything at once" (r507_suck.inc.cpp)
    bool r507SuckPlanOk(int at) const;                  // the drop's plan and his picks allow it
    bool r507SuckFree() const;                          // his hand and the room's other owners: no suck
    bool r507SuckLamps(qreal fader);                    // the wash + strobes, their y, the dark masks
    void r507SuckBeat(int beat, bool isDrop, bool isBuild, const QString &nextState, int beatsToNext,
                      qreal fader, bool hold, bool isCalm, bool still, bool forceNext);
    void r507SuckStart();                               // tick(), the beat drawn: this beat's wall
    bool r507SuckFrame(qint64 now);                     // the pulse timer and reapplyLevels
    void r507SuckApply();                               // the masks for the beat it is in
    void r507SuckStop(const QString &why);              // every mask let go
    int m_r507SuckFor = -1;                     // the drop it runs into (-1 none)
    int m_r507SuckDecidedFor = -1;              // the drop the draw was made for (once a drop)
    QString m_r507SuckTitle;
    bool m_r507SuckPrev = false;                // the last build drawn in this track was sucked
    bool m_r507SuckDrawn = false;               // drawn for m_r507SuckDecidedFor, not started yet
    int m_r507SuckFrom = -1;                    // the window's first beat ...
    int m_r507SuckLast = -1;                    // ... and its last lit beat (the front row alone)
    int m_r507SuckBeatNow = -1;                 // the beat it is in
    qint64 m_r507SuckMs = -1;                   // ... that beat's start, once tick() has drawn it
    bool m_r507SuckPaused = false;              // a hit scene of his show this beat: masks off for it
    QString m_r507SuckWash;
    QString m_r507SuckStrobeKey;                // "" the wash alone
    qreal m_r507SuckFront = 0.20;               // the front row's edge (y)
    QVector<quint32> m_r507SuckFx;              // the lamps: the wash, then the strobes
    QVector<qreal> m_r507SuckY;                 // ... where they hang (0 the DJ .. 1 the back wall)
    QVector<int> m_r507SuckDarkAt;              // ... the beat each goes dark (-1 never: the front row)
    QVector<quint32> m_r507SuckDark;            // ... its dark mask (hidden scene, flashed)
    QVector<bool> m_r507SuckShown;
    QString m_r507SuckCache;                    // the lamps the masks were made for
    // R507_DECL_DUEL
    // R509_INF_DECL (runde 509): one marker per feature, each replaced by its owner
    // R509_DECL_PAUSE
    // R509_PAUSE_DECL (runde 509, PAUSE): the pause hit - the room dark on an abrupt stop inside a drop or
    // a groove, the first beat back a full-room hit, "ikke altid hvid, ogsaa i rummets farve" (r509_pause.inc.cpp)
    bool r509PauseStopAt(int s, int *back, int *before) const;   // a stop starts on s: its comeback beat
    int r509PauseFind(int beat, int *from, int *back) const;     // 1 a stop beat, 2 its comeback, 0 neither
    QString r509PauseWash() const;                      // the wash the hit lands on
    QString r509PauseStrobes() const;                   // the strobe bank ("" none)
    bool r509PauseFree() const;                         // his hand and the room's other owners: no pause
    bool r509PauseOn() const;                           // R509_PAUSE_QUERY: a pause's dark or hit is running
    QString r509PauseAccent(int beat) const;            // the room's accent (a harmony partner)
    bool r509PauseBeat(int beat, const QString &state, const QString &nextState, int beatsToNext, qreal fader,
                       bool hold, bool isCalm, bool still, bool musicDarkOk);   // tick(): this beat dark? (the hit armed)
    void r509PauseArm(int beat, const QString &state, qreal fader);   // the comeback's colour
    void r509PausePlan();                               // tick()'s stabs: the beat before a stop darkens its line
    void r509PauseLamps();                              // the wash + strobes
    bool r509PauseMasks(const QString &washHue, const QString &strobeHue);   // the per-lamp masks
    Scene *r509PauseScene(const QHash<QString, quint32> &named, quint32 id, const QString &name);   // one mask
    void r509PauseStart();                              // tick(), the beat drawn: the hit's first frame
    void r509PauseStrobe(int beat, bool quiet, bool affordable, bool burst);  // driveStrobe: one blink, one burst
    bool r509PauseFrame(qint64 now);                    // the pulse timer and reapplyLevels
    void r509PauseStop();                               // every mask let go
    void r509PauseReset();                              // SHOW OFF, idle, stopAll
    QString m_r509PauseTitle;                        // the track the stops were read for
    int m_r509PauseState = 0;                        // 0 none, 1 the hit armed, 2 the hit lit
    int m_r509PauseFrom = -1;                        // the stop being darkened: its first beat ...
    int m_r509PauseBack = -1;                        // ... its comeback beat
    int m_r509PauseBefore = 0;                       // ... and the level of the 8 beats before it
    bool m_r509PauseInDrop = false;                  // ... which was in a drop
    int m_r509PauseDarkLast = -1;                    // the last beat a pause darkened
    int m_r509PausePreFor = -1;                      // the stop the chop plan darkens into (its first beat)
    int m_r509PauseHitBeat = -1;                     // the comeback beat the hit is for
    qint64 m_r509PauseMs = -1;                       // ... its start, once tick() has drawn it
    qreal m_r509PauseFader = 0.0;
    QString m_r509PauseHue;                          // the hit's colour
    QString m_r509PauseHueKind;                      // accent, white, tile, room
    bool m_r509PauseHitWhite = false;
    int m_r509PauseHits = 0;                         // pause hits this night ...
    int m_r509PauseWhiteAt = -100;                   // ... the last white one's number
    qint64 m_r509PauseWhiteMs = -1;                  // ... and its clock
    bool m_r509PauseWithStrobes = false;             // the strobes blink with this hit
    bool m_r509PauseStrobeAsked = false;
    bool m_r509PauseStrobeMasks = false;             // the strobes have masks in the hit's colour
    QString m_r509PauseWashKey;
    QString m_r509PauseStrobeKey;
    QVector<quint32> m_r509PauseFx;                  // the lamps: the wash, then the strobes
    QVector<bool> m_r509PauseIsStrobe;
    QVector<quint32> m_r509PauseLit;                 // per lamp: its colour mask ...
    QVector<quint32> m_r509PauseDim;                 // ... its dimmer mask (carries the level) ...
    QVector<quint32> m_r509PauseDark;                // ... and a strobe's dark one
    QVector<int> m_r509PauseShown;                   // 0 none, 1 dark, 2 lit
    QString m_r509PauseCache;                        // what the masks were filled for
    // R509_DECL_BARS
    // R509_BARS_DECL (runde 509, BARS): the laser bars count down to the drop and follow the
    // arpeggio - "kun som et program motoren kan traekke" (r509_bars.inc.cpp)
    QString r509BarsKey() const;                        // the laser bars ("" none)
    QList<int> r509BarsOrder(const QString &key) const; // their parts from the back wall to the DJ
    QString r509BarsBusy(const QString &key) const;     // who else has the bars: "his" / "room" / "" (ours may)
    bool r509BarsCountPlanOk(int at) const;                 // the drop's plan allows a countdown
    int r509BarsArpNotes(int beat) const;                   // the quarters of a beat with a note (-1 unknown)
    bool r509BarsArpLine(int from) const;                   // a sixteenth line over the coming 8 beats
    bool r509BarsLive() const;                          // a countdown / an arpeggio holds the bars now
    bool r509BarsWhole(const QString &key) const;       // tick(): no AUTO programme on them
    void r509BarsMove(const QString &key, TrackMove &mv) const;   // tick(): their still picture, our mask
    int r509BarsCountLit(int beat) const;                   // the countdown's bars lit on a beat
    int r509BarsArpStep(qint64 now) const;                  // the arpeggio's step at this moment
    QVector<qreal> r509BarsMask(const QString &group) const;      // patternMask: the parts lit
    bool r509BarsArpScenes();                               // the eye pairs' hidden scenes (from 75 %)
    void r509BarsArpEyes(int pos);                          // the pair flashed (-1 none)
    bool r509BarsFrame(qint64 now);                     // the pulse timer
    void r509BarsStart();                               // tick(), the beat drawn
    void r509BarsStop(const QString &why);
    // TRACK_APP_BARSFORMS_R621 (Tobias 11-17: "Lav 4, 2, 5"): the laser bars' HELIX and SCISSOR drop figures and
    // the CEILING (lysloftet) that lifts in a break and comes down through the build
    void r621DropBeat(int beat, int secStart, bool isDrop, int dropBar, qreal fader, bool hold, bool isCalm, bool still);
    bool r621Whole(const QString &key) const;           // no AUTO programme on the bars while ours holds them
    void r621Move(const QString &key, TrackMove &mv) const;   // ... the still, whole picture under it
    bool r621ShelfBar(quint32 fxi) const;               // a bar on the wine shelf (turned, facing the wall)
    bool r621EyeScenes();                               // the helix's eye scenes in the bars' colour
    void r621ShowEyes(int pos);                         // the helix's eye picture on show (-1: none)
    bool r621EyesFrame(qint64 now);                     // the pulse timer: the eyes step on the music
    void r621EyesStart();                               // the beat drawn: the colour checked, the timer
    void r621EyesStop(const QString &why);
    void r621CeilCast(QSet<QString> &castSet, const QStringList &eligible);   // the ceiling keeps the bars on stage
    bool r621CeilAim(const QString &key, QSet<QString> &darkGroups, bool inCast, bool isBreak, bool isBuild,
                     bool isDrop, int beat, int secStart, qreal fader, bool isCalm, bool still,
                     const QString &nextState);
    QString r621Busy(const QString &key, bool running) const;   // TRACK_APP_REVIEWFIX_R622: who else has the bars
    quint32 r621CeilScene(const QString &key, quint32 home, int units);
    void r621Reset();
    void r509BarsBeat(QSet<QString> &castSet, const QStringList &eligible, const QString &state, int beat,
                      int secStart, int secEnd, bool isDrop, bool isBuild, const QString &nextState,
                      int beatsToNext, qreal fader, qreal kick, bool hold, bool isCalm, bool still,
                      bool silent, bool forceNext);
    static constexpr int r509BarsMaskCount = 509;           // TrackMove::formMask: the countdown ...
    static constexpr int r509BarsMaskArp = 510;             // ... and the arpeggio (over the drop forms' 1-3)
    int m_r509BarsMode = 0;                         // 0 none, 1 the countdown, 2 the arpeggio
    QString m_r509BarsKey;                          // the bars it holds
    QString m_r509BarsTitle;                        // ... in this track
    int m_r509BarsBeat = -1;                        // the beat it was last asked on
    int m_r509BarsPre = -1;                         // the first beat it holds the bars (dark before the first step)
    int m_r509BarsAt = -1;                          // the countdown: the drop it counts to
    int m_r509BarsFirst = -1;                       // ... its first lit step
    int m_r509BarsSteps = 0;                        // ... its steps
    int m_r509BarsPeriod = 1;                       // ... beats a step
    bool m_r509BarsTwo = false;                     // ... from 75 %: the two back bars to start
    int m_r509BarsCountFor = -1;                    // the drop the countdown was drawn for (once a drop)
    bool m_r509BarsCountPrev = false;               // the last build drawn counted down (never two running)
    int m_r509BarsArpSec = -1;                      // the break the arpeggio was drawn for (once a break)
    bool m_r509BarsCountWon = false;                // the countdown's ticket won, waiting for the room
    bool m_r509BarsArpWon = false;                  // the arpeggio's ticket won, waiting for the room
    QString m_r509BarsWhy;                          // the last reason a won ticket waited (the crumb once)
    int m_r509BarsArpFrom = -1;                     // its first beat
    int m_r509BarsArpBase = 0;                      // the steps before this beat
    int m_r509BarsArpMask = 0;                      // this beat's steps (quarter bits)
    int m_r509BarsArpLastQ = -100;                  // the last step (beat * 4 + quarter)
    int m_r509BarsArpQuiet = 0;                     // beats in a row without a line
    int m_r509BarsKicks = 0;                        // kick beats in a row (the raw kick)
    bool m_r509BarsEyes = false;                    // the arpeggio's eye pairs (from 75 %)
    bool m_r509BarsEyeOk = false;                   // ... their scenes are made
    QList<int> m_r509BarsOrder;                     // the bars' parts from the back wall
    QVector<quint32> m_r509BarsEyeIds;              // the 7 pair scenes
    QString m_r509BarsEyeCache;                     // ... made for this colour scene
    int m_r509BarsEyeShown = -1;                    // the pair flashed (-1 none)
    // R509_DECL_SPLIT
    // R509_SPLIT_DECL (runde 509, SPLIT): the mix in two halves, "men kun nogle gange" (r509_split.inc.cpp)
    bool r509SplitActive() const;                       // the room is split between two decks now
    bool r509SplitOwns(const QString &key) const;       // the split paints this strobe bank's colour
    void r509SplitStop(const QString &why);             // lets go (logged when it ran)
    int r509SplitTarget(const QString &key, int target, int n, int beat, bool frozen);   // the curtain's border
    void r509SplitBeat();                               // every beat, after the curtain's
    quint32 r509SplitColour(const QString &key, const QString &colour);   // the strobes by the border
    bool m_r509SplitOn = false;                 // this mix is a split
    QString m_r509SplitKey;                     // the curtain's group it rides on
    QString m_r509SplitTitle;                   // the outgoing track it was drawn in
    int m_r509SplitMixes = 0;                   // mixes counted in that track (the dice)
    int m_r509SplitStrobesIn = -1;              // strobe heads in the new colour, last logged
    // R510_MASKS_SPLIT_DECL (runde 510, MASKS; Tobias 10-28: "HOLD skal springe tilbage")
    bool r509SplitHeld() const;                         // HOLD on a split: the outgoing colour shown whole
    bool m_r509SplitHeldLog = false;            // ... as last logged (sig:split:hold-back / hold-off)
    // R509_DECL_DRAMA
    // R509_DRAMA_DECL (runde 509, DRAMA): the night's budget of big moments, the last drop is biggest
    // (r509_drama.inc.cpp) - weights on the existing draws, no new effects
public:
    void r509DramaFlags(const QVector<int> &drops);     // trackmanager, every tick: the track's drop starts
protected:
    void r509DramaBeat(int beat, qreal fader);          // tick(): every beat, before the drop's form is decided
    int r509DramaAhead(int pos) const;                  // drops still ahead of pos (-1 unknown)
    qreal r509DramaWeight(int pos) const;               // night x the drops ahead of pos (< 0: night only): suck, duel, rush
    qreal r509DramaForm(int at, bool his, bool *firstDrop);   // dropFormDecide: the big tickets
    bool r509DramaWhiteOk() const;                      // the white landing's gap, longer in the warm-up
    qint64 r509DramaSecs() const;                       // real seconds since the evening's 20:00, -1 outside
    qreal r509DramaClockShare(qint64 secs) const;       // ENERGY by clock then over its top, -1 unknown
    void r509DramaSpend(const QString &what);           // a big moment played: one token
    void r509DramaOut(const QString &title, int ahead); // the DJ left a track: early or after its last drop
    QVector<int> m_r509Drops;                   // the current track's drop starts (trackmanager)
    QString m_r509Night;                        // the night the budget is for (nightKey)
    qreal m_r509Tokens = 2.0;                   // big moments in hand
    qint64 m_r509TokMs = -1;                    // the last refill (m_clock)
    qreal m_r509Peak = 1.0;                     // this beat's peak, 0 warm-up .. 1
    qreal m_r509NightW = 1.0;                   // this beat's night weight (1 = the draws as before)
    int m_r509Quarter = -1;                     // the quarter hour last logged
    int m_r509Tracks = 0;                       // tracks left tonight after a heard drop ...
    int m_r509Early = 0;                        // ... with a drop still ahead (a mix-out before the last drop)
    QString m_r509Counted;                      // the track already counted
    QString m_r509Title;                        // the track the beat belongs to
    bool m_r509Landed = false;                  // ... landed a drop
    bool m_r509Mix = false;                     // a mix was on last beat
    int m_r509AheadNow = -1;                    // drops ahead of the last beat
    int m_r509LandSeen = -1;                    // the moments already spent: a form landing,
    QString m_r509LandTitle;
    int m_r509SuckSeen = -1;                    // ... a suck,
    int m_r509DuelSeen = -1;                    // ... a duel,
    QString m_r509DuelTitle;
    int m_r509RushSeen = -100000;               // ... a phrase rush,
    qint64 m_r509WhiteSeen = -1;                // ... a white landing
    // R509_DECL_COLOUR
    // R509_COLOUR_DECL (runde 509, COLOUR): the white kick on the wash and colour follows the theme
    // (r509_colour.inc.cpp)
    QString r509ColourKickWash() const;
    bool r509ColourKickFree(const QString &key) const;
    quint32 r509ColourKickScene(const QString &key);
    void r509ColourKickStop(const QString &why);
    void r509ColourKickBeat(int beat, bool isDrop, int dropBar, int beatInBar, qreal fader, bool hold,
                            bool isCalm, bool still);
    bool r509ColourKickFrame(qint64 now);
    QString m_r509KickKey;                      // the wash being tinted ("" none)
    quint32 m_r509KickScene = 0xFFFFFFFFu;      // the hidden tint scene (Function::invalidId())
    QString m_r509KickSceneFor;                 // ... made for this wash and these heads
    qint64 m_r509KickMs = -1;                   // the tint now falling (m_clock), -1 none
    int m_r509KickBeat = -100;                  // the last tinted beat
    int m_r509KickCount = 0;                    // tints in this drop
    int m_r509KickTop = 255;                    // the track's loudest beat
    QString m_r509KickTopFor;
    int m_r509KickTopN = -1;
    bool r509ThemeAuto() const;
    bool r509ThemeOk(const QString &colour) const;
    void r509ThemeSeen(const QString &section, int from, const QVector<qreal> &sig);
    QString r509ThemeWant() const;
    bool r509ThemeForce(int beat, bool sectionChanged, bool forceNext, bool isCalm, bool sectionSoon,
                        bool isDrop, int secStart);
    void r509ThemePool(QStringList &pool) const;
    QString r509ThemeDrawn(const QString &drawn, bool forceNext);
    void r509ThemeBeat(int beat, bool changeColour, bool forceNext);
    QString r509ThemeAccent() const;            // R513_COLOUR_DECL_THEME: a returning drop theme's colour as the accent
    QString r509HeldAccent(const QString &accent) const;   // ... and the accent HOLD keeps through a track change
    QString m_r509ThemeTitle;                   // the track the themes' colours belong to
    QHash<QString, QString> m_r509ThemeColours; // "<section>#<n>" -> its colour
    QHash<QString, QList<QVector<qreal> > > m_r509ThemeSigs;   // per section type: each theme's sound
    QHash<QString, QList<QList<int> > > m_r509ThemeFroms;      // ... and the section starts it played at
    QString m_r509ThemeKey, m_r509ThemeCtx;     // the theme arriving now (its motif context)
    QString m_r509ThemeCurKey, m_r509ThemeCurCtx;   // the theme playing (NEXT inside it)
    bool m_r509ThemeBack = false;               // ... returning (heard before in this track)
    bool m_r509ThemePending = false;            // seen this beat, not yet recorded
    // R509_DECL_WANDER
    // R514_INF_DECL (runde 514)
    // R514_DECL_ANI
    // R514_ANI_DECL (runde 514, ANI; Tobias: "rotationen i tempo, stoerrelsen vokser gennem et build og springer paa
    // droppet"): the animation laser's CH10 turns in tempo / its CH8 follows the build and the drop - only on a
    // picture whose turn or size pump he kept in LASER LAB (r514_ani.inc.cpp)
    int r514AniApproval(const QString &key, QString &look, QHash<quint32, QPoint> &own) const;   // 0 / 1 turn / 2 size / 3
    Scene *r514AniScene(const QString &key);            // the hidden CH8/CH10 scene (Replace)
    void r514AniWrite(const QString &key, const QHash<quint32, QPoint> &want);   // x CH8, y CH10 per laser
    void r514AniRelease(const QString &why);            // back to the picture's own values, then the scene stops
    void r514AniFinish(int gen);                        // ... R514_ANI_LETGO_MS later
    void r514AniOut(const QString &slot);               // run() / stopSlot(): the picture changes - let go now
    void r514AniBeatStart(int beat);                    // tick(): out of the cast, a new track
    void r514AniBeat(const QString &key, const QString &state, int beat, int secStart, int beatsToNext,
                     const QString &nextState, bool isDrop, int dropBar, qreal bpm, bool hold, bool isCalm,
                     bool still);                       // tick(), the cast loop: this beat's turn and size
    quint32 m_r514AniScene = 0xFFFFFFFFu;       // the hidden scene (Function::invalidId())
    bool m_r514AniOn = false;                   // the motion runs
    bool m_r514AniDirty = false;                // the scene holds values of ours (running, or letting go)
    QString m_r514AniKey;                       // the group
    QString m_r514AniLook;                      // the lab look it moves (K)
    QString m_r514AniTitle;                     // ... in this track
    int m_r514AniMode = 0;                      // 1 turn, 2 size
    int m_r514AniSeen = -100;                   // the last beat the group was in the cast
    int m_r514AniGen = 0;                       // a let-go's stop is for this generation only
    QHash<quint32, QPoint> m_r514AniOwn;        // per laser: the picture's own CH8 (x) and CH10 (y)
    QHash<quint32, QPoint> m_r514AniVals;       // ... and what the scene writes now
    int m_r514AniLogSec = -1;                   // sig:ani-motion once a section and mode
    QString m_r514AniLogTitle;
    int m_r514AniLogMode = 0;
    // R515_INF_DECL (runde 515)
    // R515_DECL_MELBARS
    // R515_MELBARS_DECL (runde 515, MELBARS - Tobias 10-30: "Melodien vandrer hen over barene"): in a kickless
    // melodic break the lit laser bars are a window of two whole bars walking with the melody's arc
    // (r515_melbars.inc.cpp)
    QString r515MelbarsBusy(const QString &key, const QSet<QString> &castSet) const;  // who has the bars ("" ours may)
    bool r515MelbarsFrozen(int beat, bool hold) const;     // HOLD / BLACKOUT / FLASH / the dark: no step
    bool r515MelbarsWhole(const QString &key) const;       // tick(): no AUTO programme on them
    void r515MelbarsMove(const QString &key, TrackMove &mv) const;   // tick(): their still picture, our mask
    QVector<qreal> r515MelbarsMask(const QString &group) const;      // patternMask: the window's whole bars
    bool r515MelbarsLegal(int n, qreal fader) const;       // barcoverage.h on the window
    qreal r515MelbarsPlace(int i, int n) const;            // where the arc asks the window to be
    void r515MelbarsStop(const QString &why);
    void r515MelbarsBeat(const QSet<QString> &castSet, const QString &state, int beat, int secStart, qreal fader,
                         bool hold, bool isCalm, bool still, bool forceNext);
    static constexpr int r515MelbarsMaskId = 1515;         // TrackMove::formMask: the window (its own value)
    bool m_r515MbOn = false;                     // the window holds the bars now
    QString m_r515MbKey;                         // ... these bars
    QString m_r515MbTitle;                       // the track the draws are for
    int m_r515MbBeat = -1;                       // the beat it was last asked on
    int m_r515MbSec = -1;                        // the break drawn for (once a break)
    bool m_r515MbWon = false;                    // ... its ticket
    bool m_r515MbLogged = false;                 // sig:melody-bars logged for that break
    int m_r515MbNext = -1;                       // the break NEXT ended it in (not again there)
    QString m_r515MbWhy;                         // the last reason a won ticket waited (the crumb once)
    QList<int> m_r515MbOrder;                    // the bars' parts from the DJ to the back wall
    int m_r515MbPos = 0;                         // the window's first place in that order
    int m_r515MbDir = 0;                         // its last step: +1 back, -1 towards the DJ
    int m_r515MbSince = 0;                       // steps since that step
    qreal m_r515MbLo = 0.0;                      // the arc's low in this break
    qreal m_r515MbHi = 1.0;                      // ... and its top
    // R514_DECL_GRAD
    // R514_GRAD_DECL (runde 514, GRAD - Tobias 10-29: "en glidende gradient over de 8 oejne, fra rummets
    // farve til accentfarven, som 'loeber' langs baren paa slaget"): r514_grad.inc.cpp
    QStringList r514GradBands(const QString &room, const QString &accent) const;   // the 8 eyes' colours
    QString r514GradBusy(const QString &key, quint32 splitScene, quint32 mf, bool calm, bool ours = false) const;     // ours: r728Colour() asks
    void r514GradEnd(const QString &why);
    quint32 r514GradScene(const QString &key, const QStringList &bands, int off, const QString &room,
                          const QString &accent);                // the col: scene of one step
    quint32 r514GradColour(const QString &key, const QString &colour, quint32 splitScene, quint32 mf,
                           int beat, int secStart, bool isDrop, qreal fader, bool hold, bool calm);
    bool r514GradRan() const;                   // R514_GRAD_SAVED: the bars wear it now (a saved look records it)
    // R519_FIXA_DECL (runde 519, FIXA - Tobias 10-31 "Gaa den igennem og forbedre showet"): his short BLACKOUT
    // tap pauses GRAD / the white kick / the build suck / the bar countdown, GRAD keeps the bars through a
    // whole-bar programme change, the arpeggio gives up and draws once more (r514_grad.inc.cpp, at its end)
    bool r519BlackoutTap() const;               // BLACKOUT on for less than R519_FIXA_TAP_MS: his tap
    bool r519HisPicksTap() const;               // r493HisPicks() with such a tap left out (a running feature)
    bool r519GradCarry(const QString &key, quint32 mf, int beat, int secStart) const;   // GRAD keeps the bars whole
    qint64 m_r519BoMs = -1;                     // when BLACKOUT went on (-1: off)
    int m_r519ArpWonAt = -1;                    // the beat the arpeggio's ticket was won (-1: none waits)
    int m_r519ArpRedraw = -1;                   // a ticket gave up: the beat of its one new draw (-2 spent)
    QString m_r514GradKey;                      // the bar group that carries it
    quint32 m_r514GradMot = 0xFFFFFFFFu;        // the bars' last programme (its fade-out is waited for)
    QString m_r514GradTitle;                    // the track its tickets belong to
    QString m_r514GradWhy;                      // the last reason a won ticket waited (one crumb a reason)
    QString m_r514GradPair;                     // "<room>><accent>" on show
    int m_r514GradSec = -1;                     // the section its ticket was drawn for
    int m_r514GradBeat = -1;                    // the last beat seen
    int m_r514GradShownBeat = -100;             // the last beat it was worn
    int m_r514GradOff = 0;                      // the slide: eyes moved so far (0..7)
    int m_r514GradDir = 1;                      // ... and which way (drawn with the ticket)
    bool m_r514GradWon = false;                 // this section's ticket
    bool m_r514GradShowing = false;             // the bars wear it now
    QHash<QString, quint32> m_r514GradScenes;   // name -> its scene, made this night
    QHash<QString, quint32> m_r514GradNamed;    // name -> id from ONE pass over the show
    QHash<QString, int> m_r514GradCount;        // name -> its values when filled
    QHash<QString, QPair<quint32, quint32> > m_r514GradProbe;   // name -> a (fixture, eye) it set non-zero
    // R509_WANDER_DECL (runde 509, WANDER): a warm spot wanders round the room in long grooves,
    // "men kun nogle gange" (r509_wander.inc.cpp)
    QString r509WanderWash() const;                     // the wash it runs on ("" none / no map)
    bool r509WanderFree(const QString &key) const;      // his hand and the room's other owners: no wander
    bool r509WanderActive() const;                      // R509_WANDER_QUERY: a spot wanders now
    bool r509WanderScenes(const QString &key);          // one hidden FILTER scene per head
    bool r509WanderStart(const QString &key, int beat); // the path from the map, the scenes on
    void r509WanderBeat(const QString &state, int beat, int secStart, int secEnd, bool hold, bool isCalm,
                        bool still, bool forceNext);     // tick(): the draw, his hand, the section's end
    bool r509WanderFrame(qint64 now);                   // the pulse timer: each head's level now
    void r509WanderStop(const QString &why);            // every scene let go (logged when it ran)
    bool m_r509WanderOn = false;                // a spot wanders now
    bool m_r509WanderWon = false;               // this section's dice said yes
    bool m_r509WanderNoMore = false;            // NEXT ended it: not again in this section
    bool m_r509WanderFirst = false;             // still coming in (2 bars), not back (1 bar)
    QString m_r509WanderTitle;                  // the track the section's draw belongs to
    int m_r509WanderSec = -1;                   // the section drawn (its first beat)
    int m_r509WanderBeat = -1;                  // this tick's beat
    int m_r509WanderFrom = -1;                  // the beat it started on (the spot's clock)
    int m_r509WanderPause = -1;                 // a beat of the music's stop or its comeback
    int m_r509WanderLap = 12;                   // bars a lap
    int m_r509WanderDir = 1;                    // 1 clockwise seen from the DJ, -1 the other way
    int m_r509WanderHot = -1;                   // the head at full, last logged
    qreal m_r509WanderOff = 0.0;                // where it starts (0, .25, .5, .75 of a lap)
    qreal m_r509WanderPresence = 0.0;           // 0 the engine's own picture .. 1 the spot at full depth
    qint64 m_r509WanderMs = -1;                 // the last frame
    qreal m_r509WanderBox[4] = { 0.0, 0.0, 1.0, 1.0 };   // x0, y0, x1, y1 of the heads
    QString m_r509WanderKey;                    // the wash
    QString m_r509WanderAside;                  // what it stands aside for now ("" nothing)
    QList<quint32> m_r509WanderFx;              // the wash's fixtures, in the group's order
    QVector<qreal> m_r509WanderX;               // their place on the map
    QVector<qreal> m_r509WanderY;
    QVector<quint32> m_r509WanderScene;         // the filter scene per head
    QVector<int> m_r509WanderAttr;              // its intensity override
    QVector<qreal> m_r509WanderShown;           // the level it has now
    // R507_DUEL_DECL (runde 507, DUEL): the animation lasers answer each other - "one plays a bar/phrase,
    // the other answers, and on the phrase's climax both" (r507_duel.inc.cpp)
    QString r507DuelGroup() const;                      // the animation laser group of two ("" none)
    bool r507DuelHis() const;                           // his hand took the section: no duel
    bool r507DuelFree(const QString &key) const;        // FLASH, pads, BLACKOUT, his programme: a pause
    void r507DuelSet(int side, int beat);               // one change of side
    void r507DuelBeat(int beat);                        // a duel whose laser left the cast ends
    void r507DuelWake(const QString &key, int beat);    // a laser lit again: dark before move
    void r507DuelMove(const QString &key, TrackMove &mv, const QString &state, int beat, int secStart,
                      int beatsToNext, bool isDrop, int dropBar, int beatInBar, qreal fader, bool hold,
                      bool isCalm, bool still, bool forceNext);
    void r507DuelStatic(TrackMove &mv) const;           // the group's own mask static while it duels
    int r507DuelPartOf(const QString &slot) const;      // a dimmer part's index from its slot
    bool r507DuelDark(const QString &group, int index) const;   // the answering laser: dark
    void r507DuelStop(const QString &why, int softAt);
    bool m_r507DuelOn = false;                  // a duel plays in this section
    QString m_r507DuelKey;                      // the animation laser group
    QString m_r507DuelTitle;                    // ... of this track
    int m_r507DuelSec = -1;                     // the section it plays in
    int m_r507DuelFrom = -1;                    // its first beat
    int m_r507DuelSide = 2;                     // 0 the first laser lit, 1 the second, 2 both (the engine's)
    int m_r507DuelSpan = 2;                     // bars a turn
    int m_r507DuelFirst = 0;                    // the laser that opens the first phrase
    int m_r507DuelEndAt = -1;                   // a soft end: the beat it ended (the dark laser back on a hit)
    int m_r507DuelSwaps = 0;
    int m_r507DuelDrawn = -1;                   // the section last drawn for ...
    QString m_r507DuelDrawnTitle;               // ... in this track
    int m_r507DuelRanSec = -1;                  // the section it last played ...
    QString m_r507DuelRanTitle;                 // ... in this track (never two sections running)
    int m_r507DuelSeen = -1;                    // the last beat the group was in the cast
    bool m_r507DuelHit = false;                 // that beat had the animation laser's strict hit
    int m_r507DuelWake = -1;                    // a laser a change lights again, still dark (-1 none)
    int m_r507DuelWakeLog = -1;
    QString m_r507DuelFids;                     // the group's mot:/col:/pos: on ...
    int m_r507DuelFidsBeat = -1;                // ... this beat
    void stopSweeps();
    bool userAllowed(const TrackFuncInfo &info, const QString &group = QString()) const;
    void genFlash(bool on, const QString &colour = QString());
    quint32 dimmerChannel(Fixture *fxi) const;
    /** How much of `touched` a function lights, averaged over its steps: 1.0
     *  for a scene that lights all of them, 1/7 for a chase that walks one
     *  head of seven. Measured once, when the table is built. */
    qreal litShareOf(Function *func, const QSet<quint32> &touched) const;
    qreal minLitOf(Function *func, const QSet<quint32> &touched) const;
    qreal peakLitOf(Function *func, const QSet<quint32> &touched) const;
    qreal beamShareOf(Function *func, const QSet<quint32> &touched) const;
    TrackBarCoverage barCoverageOf(Function *func, const QSet<quint32> &touched) const;
    bool fullBankOf(Function *func, const QSet<quint32> &touched) const;
    void r670StrobeShape(Function *func, const QString &group, int *lit, int *walk) const;   // TRACK_APP_STROBEROW_R670
    bool r670StrobeOut(const QString &group, const TrackFuncInfo &info, int tier) const;
    void r670StrobeMove(const QString &key, TrackMove &mv, int tier, bool isDrop) const;
    bool m_r670Loose = false;            // this drop drew the other walks (one way round, a random lamp)
    // TRACK_APP_ANDANSWER_R671: the strobe lamps answer the "and" where the cast is lean
    bool m_r671Answer = false;           // this part drew it
    bool m_r671Line = false;             // the track is inside a steady line on the "and" (latched, read ahead)
    int m_r671LineHold = 0;              // beats the line still holds whatever the track does (two bars from its start)
    int m_r671AnsBeat = -1;              // the beat whose "and" they answer (tick() chose it, slotPulseTimer fires it once)
    int m_r671RestBeat = -1;             // ... or the beat they rest on: the row answers, and this beat's "and" is silent
    int m_r671RowBeat = -1;              // the last beat the row was over on the "and" (it starts with two bars of line ahead)
    qint64 m_r671AnsStart = -1;          // that beat's own start on the clock (a loop brings the same beat number again)
    QString m_r671AnsKey;                // the strobe group that answers
    bool r671AndPlays(int beat) const;
    int r671AndCount(int from, int count) const;
    bool r671AndStands(int from, int count) const;
    bool r671AndStays(int beat) const;
    // TRACK_APP_BARAND_R672: the effects play the bar's own "and" - a stab or a hat on the half beat that the track
    // repeats bar after bar (the mids or the highs, read around the beat; R358's slot is the highs' average)
    int m_r672And = 0;                   // this beat's "and" is played: its strength (the onset, 0-15), 0 none
    // TRACK_APP_BARAMOK_R703: at 100 % in a drop the laser bars hit on every sixteenth the music plays, four bars at a time
    bool m_r703Amok = false;             // these four bars
    int m_r703Bars = 0;                  // the quarters of this beat they hit on (bits 1-3)
    QHash<QString, int> m_r703BarSeen;   // ... and the last one each group has passed
    QHash<QString, int> m_r672AndSeen;   // ... the groups that have passed it this beat
    bool r672Bars(int band, int beat, int quarter, int line) const;   // the quarter is the bar's own (0 low, 1 mid, 2 high)
    int r672AndHit(int beat) const;
    qreal r689BuildAccent(int beat, int bar, int end, qreal fader) const;
    qreal m_r689BuildMix = 0.0;          // measured offbeat on a build's main wash
    int m_r680Early = 0;                 // repeated bass on the second sixteenth, main wash only
    qreal m_r682Shape = 0.0;             // measured kick decay, current beat only
    qreal m_r686Body = 0.0;              // initial sustain, current beat only
    qreal m_r706Fall = 1.0;              // TRACK_APP_KICKFALL_R706: the fall after a kick against the drawn one, by the song's own
    int m_r706Said = 0;                  // ... as logged: -1 dry, 0 even, 1 long
    // TRACK_APP_PICKUP_R672: the base and the Minis hit again on the bass's pick-up note (the last sixteenth)
    int m_r672Pick = 0;                  // this beat has it: its strength (the onset, 0-15), 0 none
    QHash<QString, int> m_r672PickSeen;  // ... the groups that have passed it this beat
    struct PickupPulse
    {
        qint64 at;
        qreal tau;
    };
    QHash<QString, PickupPulse> m_r672PickHit;   // R688: decay belongs to the hit, even across a beat
    qint64 m_r672PickAt = -1;            // the base's hit on it - for the drop's own kick pump (r597Pulse)
    qreal m_r688PickTau = 20.0;          // same decay for the drop's own pump
    qreal m_r672PickSt = 0.0;            // ... and its strength
    int r672Pickup(int beat) const;
    bool canOwnDimmers(const TrackFuncInfo &info, bool onBase) const;
    bool baseCovered() const;                // runde 260: another lit lamp group runs beside the base
    /** Does this function write a colour of its own? A chase that only moves
     *  dimmers takes whatever colour the room is in, so it can run under all
     *  of them; one that writes red is a red programme. */
    bool setsColourOf(Function *func) const;
    /** Does this function write a pan or tilt channel in any of its steps? */
    bool aimsOf(Function *func) const;
    bool coversColourOf(Function *func, const QSet<QString> &groups) const;
    int guessStars(const TrackFuncInfo &info) const;
    qreal stepBeats(const TrackFuncInfo &info, qreal bpm) const;
    /** runde 313: the fastest a strobe chase may step, in beats, on the
     *  slider - 2 under 50 %, 1 from 50 %, an eighth from 75 % in a drop */
    qreal strobePaceFloor(int tier) const;
    int divisionFor(const TrackFuncInfo &info, qreal bpm, int division) const;
    void ensureAtmosScenes();
    void applyAtmos(quint32 sceneId, const QList<QPair<quint32, quint32> > &channels, qreal level);

    /* choosing */
    QList<TrackFuncInfo *> candidates(int role, const QString &group) const;
    /** candidates()' table-wide part, kept per (role, group) in m_candIndex
     *  until invalidateCandidates(). "dryp" and "climb" are read off the name
     *  here, once; candidateGate() says per call which of them may pass. */
    struct CandEntry { TrackFuncInfo *info = nullptr; bool dryp = false; bool climb = false; bool climbLong = false; };
    QList<CandEntry> buildCandidates(int role, const QString &group) const;
    /** bit 0: the fader holds "dryp" back; bit 1: a 16-beat climb fits the
     *  build; bit 2: a 32-beat ("Long") one does */
    int candidateGate() const;
    /** Drops every cache over m_funcs (the candidates index, the laser homes,
     *  the shared-look count). On a rebuild, a Doc change, a ban, FULL AUTO. */
    void invalidateCandidates();
    /** homePosition()'s search; homePosition() keeps its answer */
    quint32 findHomePosition(const QString &group) const;
    quint32 colourFunction(const QString &group, const QString &colour) const;
    /** true when the group has a scene of its own in exactly this colour */
    bool groupHasColour(const QString &group, const QString &colour) const;
    /** The colour this group can actually show: the room's, or the nearest
     *  one it owns. A colour wheel has seven colours, the palette has more. */
    QString colourForGroup(const QString &group, const QString &colour) const;
    /** A hidden scene with colour a on the even eyes and b on the odd ones,
     *  for groups whose colour lives on per-eye channels. Made on demand. */
    quint32 splitColourFunction(const QString &group, const QString &a, const QString &b);
    quint32 motionFunction(const QString &group, const QString &colour,
                           const QSet<QString> &cast, int cursor) const;
    quint32 motionFor(const QString &group, const QString &colour,
                      const QSet<QString> &cast, int cursor, int tier,
                      qreal bpm, int division, bool staticOnly, int maxStars,
                      qreal litFloor = 0.0) const;
    /** fader: the slider as the operator reads it (tick() recovers it), not the section-scaled energy */
    quint32 positionFunction(const QString &group, int cursor, int tier, qreal fader) const;
    quint32 drawAim(const QString &group, const QList<TrackFuncInfo *> &pool) const;   // R405_AIM_DRAW
    /** True if this scene switches a fixture's own effect/movement macro on. */
    bool macroPosition(quint32 fid) const;
    /** A function (a scene, or a chaser's step scenes) writes a non-zero
     *  value on a channel of the fixture's own effect engine (runde 303). */
    bool ownEffectOf(quint32 fid, const QString &group) const;
    /** A laser aim (scene or chaser) that never leaves the group's home aim
     *  by more than ENGINE_AIM_REACH, and never writes anything but pan and
     *  tilt. Safe to run without the operator having promised it by name. */
    /** downAllowed: how far BELOW the home aim (a bigger tilt value) a step
     *  may go, in units; -1 = the same reach as upward. */
    bool laserAimSafe(quint32 fid, const QString &group, int downAllowed = -1) const;
    /** How far below the home aim the laser bars may point at this energy:
     *  nothing under 60 %, then a straight line up to ENGINE_AIM_REACH at 100 %. */
    static int laserDownAllowed(qreal energy);
    /** The same question for an EFX: does its tilt travel stay within the
     *  reach upward and within downAllowed downward, on every bar it drives? */
    bool laserSweepSafe(quint32 fid, const QString &group, int downAllowed) const;
    quint32 homePosition(const QString &group) const;
    quint32 flashFunction(const QSet<QString> &cast, const QString &colour) const;
    int tierOf(const QString &text) const;
    /** The FIGURE a programme belongs to - "Row", "Eyes", "Span" ...
        Two names from the same family look the same on the rig. */
    static QString familyOf(const QString &name);
    QString firstRoomColour() const;      // the palette's first entry that is not white
    QString accentFor(const QString &colour, bool allowWhite) const;
    QString drawColour(const QStringList &pool, int keyBias, QRandomGenerator *rng) const;
    qreal tempoScore(const TrackFuncInfo &info, qreal bpm) const;
    void checkConflicts(const QSet<QString> &cast);
    void logBeat(const QString &state, int beat, qreal level, qreal energy, qreal sectionEnergy);
    QByteArray logSettings(QByteArray *steady = nullptr, bool withLearned = true) const;   // TRACK_APP_FIX_R590: false = the cheap look   // R519_FIXB_SNAP_DECL: steady = without the momentary states
    TrackMove composeMove(const QString &group, TrackMove move, int tier) const;
    /** A marker line in the tracklog at the numbers of the last beat: the
     *  operator did something. Same columns as a beat, so one parser reads
     *  both, and the funcs column already says what was on stage. */
    void logSignal(const QString &tag);
    /* TRACK_APP_LIVE_R732: LIVE TUNING (tracklive.h, trackliveengine.h) */
    void r730Live(int beat, int beatInBar);
    int r730Speed() const;
    qreal r730Pump(const QString &group, qreal light) const;
    bool r730Strobes(const QString &key, int beat, bool isBuild) const;
    double r730ShowSpeed(int id) const;
    int r730ShowWeight(int id, int weight) const;
    /* TRACK_APP_BALL_R733: the disco ball as a place the heads use (trackballrun.h, trackballengine.h) */
    struct R733Ball
    {
        int drop = -1;                   // the drop the build round the ball runs to
        TrackOrbit orbit;
        bool breath = false;             // this beat (its last one, or the song is silent): the room is black, and the heads are never out
        int hit = -1, lamps = 0;         // the glint that comes, or the last one; its lamps
        int before = -1;                 // ... the one before that
        int looked = 0;                  // the beats up to here have been looked at
        QString track;
    };
    R733Ball m_r733Ball;
    bool r733BallKnown() const;          // his three, the ball, and nobody else's room
    bool r733BallRuns(int beat) const;   // the light goes round it on this beat
    bool r733BallBuild(int drop, int left, int before, qreal fader, bool next, bool mayBe) const;       // is this build its
    bool r733BallSpot(int drop) const;   // the three on it in the last bar before this drop
    void r733BallStart(int drop, int left, qreal fader);
    double r733BallLevel(const QString &key, int beat, qreal fader) const;   // what the heads give then (under 0: the engine's)
    qreal r733BallUnder(const QString &key) const;           // the strobe lamps and the Minis are thinner under it
    void r733BallBeat(int beat, int secStart, int secEnd, const QString &nextState, bool isDrop, bool isBuild, bool isBreak, qreal fader, bool quiet, bool hold,
                      bool stays);       // the glints
    int r733Accent(int beat, int secStart, int secEnd, const QString &nextState) const;        // 0: none on it; 1 .. 3
    void qualityBeat();
    void qualitySignal(const QString &tag);
    void qualityFinish(const QString &reason);

    /* running */
    void run(const QString &slot, quint32 fid, qreal level, int division, bool hard);
    void startFunction(Function *func, int division, bool glide = false);
    /** A head FIGURE's step (an AUTO chaser of aims, runde 254) on the slider,
     *  in beats: x1.5 at 30 % -> x0.75 at 100 %, never under two (runde 293).
     *  0 for anything else. */
    int figureBeats(quint32 fid) const;
    void stopSlot(const QString &slot, bool hard);
    void tickFades();
    /** TRACK_APP_LEAVE_R703: a lamp type that leaves the stage - its dimmers go down last, and nothing comes up again */
    struct R703Left
    {
        QList<quint32> parts;            // the dimmer scenes, held at nought until the rest is gone
        QList<quint32> rest;             // the programme and the colour scene(s) under them
        qint64 cutMs = -1;               // when the rest was stopped, then swept (-1: still going down)
        bool swept = false;
    };
    QMap<QString, R703Left> m_r703Left;
    void r703Leave(const QString &key, bool cut);
    void r703Back(const QString &key);
    void r703Step();
    void r703Sweep(const QString &key);
    void r703NoTail(quint32 fid);
    qreal r703Shown(quint32 part) const;
    void setDimmer(const QString &group, qreal level);

    /* generated motion */
    TrackMove drawMove(const QString &group, int tier, bool build, qreal energy, bool isBase,
                       qreal prog = 0.0) const;
    void applyMove(const QString &group, qreal level, int beat, int secStart, qreal prog,
                   const TrackMove &move, bool patterned);
    void setPart(const QString &group, int index, qreal level);
    QString partSlot(const QString &group, int index) const;
    QString slotGroup(const QString &slot) const;
    bool lightsGroup(quint32 fid, const QString &group) const;
    qreal slotScale(const QString &slot, quint32 fid) const;
    void reapplyLevels();
    qreal pulseFactor(const QString &group) const;
    bool ambientBase(const QString &group) const;
    QString moveName(const TrackMove &move) const;

private:
    Doc *m_doc;

    bool m_dirty;
    bool m_building;          // ensureTable() is mid-rebuild: do not re-enter
    mutable QHash<quint32, QList<SceneValue> > m_valuesCache;   // B23 H3: scene id -> values, during a build
    bool m_valuesCacheOn = false;
    QHash<quint32, TrackFuncInfo> m_funcs;
    /* caches over m_funcs - see invalidateCandidates(). The index holds
     * POINTERS into m_funcs: never keep it across anything that inserts. */
    mutable QHash<QString, QList<CandEntry> > m_candIndex;   // "role|group"
    mutable QHash<QString, quint32> m_homeCache;              // "group|gate" -> homePosition()
    int m_sharedLooks = -1;                                   // checkConflicts(); -1 = not counted
    QMap<QString, TrackGroup> m_groups;
    QStringList m_groupOrder;
    QSet<QString> m_groupOff;
    QString m_base;           // the always-on group, or empty for automatic

    /* atmosphere */
    QList<QPair<quint32, quint32> > m_hazeChannels;   // fixture, channel
    QList<QPair<quint32, quint32> > m_fanChannels;
    quint32 m_hazeScene;
    quint32 m_fanScene;
    qreal m_haze;
    qreal m_fan;
    QStringList m_palette;
    bool m_showAll;
    bool m_accent;
    int m_holdBars;

    /* live state */
    QString m_override;
    QStringList m_overrideSet;   // runde 304: the tiles lit; m_override leads, the next is the partner
    int m_overrideIdx = 0;       // which of them leads now (turns at every colour change)
    void applyOverride(const QString &colour);   // a tile's side effects (was setColourOverride's body)
    QString m_colour;
    QString m_leftColour;        // runde 236: the room colour before this one - not drawn straight back
    // R460: 7 the fall after a groove, 8 a vocal over a drop, 9 the section's timbre
    int m_fallFrom = -1;                 // R460_FALL: the first beat of the fall, -1 none
    int m_fallLen = 0;
    qreal m_fallH0 = 0.0;                // the highs where it began
    qreal m_fallAheadMul = 1.0;          // ... and the groove's own last beats when it starts before the line
    int m_dropVocalBeat = -1;            // R460_DROP_VOCAL
    int m_dropVocalSec = -1;             // the drop its median is of
    qreal m_dropVocalMed = 0.0;
    int m_dropVocalRun = 0;
    bool m_dropVocal = false;
    int m_timbreBias = -1;               // R460_TIMBRE: the last room draw's section - -1 none, 0 dark, 1 bright
    int m_timbreDraw = -1;               // ... read by drawColour() during the room draw only
    qreal m_timbreMed = -1.0;            // the track's own median (highs / mids), -1 not yet
    qreal audHighN(int beat) const;
    int fallLength(int beat, qreal *h0, int *peakAt = nullptr) const;   // R463_FALL_AHEAD: and where the peak was
    int sectionTimbre(int from, int to);
    int m_colourBar;          // -1: a fresh track, hold the colour until a break or drop
    int m_colourSince;        // beat of the last colour change
    bool m_colourMixHeld = false;   // R479_MIX_COLOUR: a break or drop ended the fresh-track hold while a mix blocked it
    int m_holdNow;            // bars this colour holds - drawn each change around holdBars
    bool m_holdAuto = true;   // runde 189: the fader picks the hold (64/32/16/8 bars)
    qreal m_holdStretch = 1.0;  // this colour's random stretch of it, drawn at each change
    QString m_accentPick;     // the accent drawn for this section
    QString m_partnerPick;    // runde 243: the ONE partner colour this look may show
    bool m_partnerSolo = false; // runde 292: this look was drawn with no partner - one colour
    QString m_accentGroup;    // the group carrying it - rotates, never the same twice running
    int m_keyBias;            // this track's key: -1 unknown, 0 minor (cold side), 1 major (warm side)
    int m_nextKeyBias;        // the next track's, from BLT "next"
    QString m_nextColour;     // drawn when a mix begins: the colour the incoming track arrives in
    QList<int> m_clockCurve;  // ENGINE_CLOCK_POINTS percents, see SETTINGS_ENGINE_CLOCKCURVE
    QHash<quint32, qint64> m_recentUse;   // programme -> clock ms it last ran (the cooldown)
    QHash<QByteArray, qint64> m_recentOutput; // identical outputs share their cooldown
    qint64 m_cooldownMs;      // the clock reading the cooldown is judged against: frozen per section
    bool m_accentWasWhite;    // the last accent was white: the next one is not
    bool m_hatsOut;           // the strobes sit out: no hi-hats in the music right now
    bool m_strobesPooled = false; // the last bar line let the strobes into the cast pool (fejljagt 2)
    bool m_aniPooled = false;     // ... and the animation lasers, from ENGINE_ANI_ON (runde 344)
    bool m_dropShown = true;      // the last bar line had the fader at the drop line (ENGINE_DROP_SHOW, runde 279)
    bool m_oneLaser = true;       // the last bar line had the fader under the one-laser line (0.85, runde 279)
    bool m_curveBreak = false;   // runde 192: a groove flag with no kick in the next two bars plays as a break
    bool m_curveGroove = false;  // runde 192: a break flag with a solid kick in the next two bars plays as a groove
    int m_curveTurnBeat = -100;  // runde 193: the beat of the last such turn - four bars between turns
    bool m_barsLead;          // this section: the laser bars take the first effect place
    bool m_r519AniLead = false;   // R519_TASTE_ANI_DECL: this drop the animation laser leads in the bars' place
    QString r519AniKey() const;   // ... the animation laser group (dropforms.inc.cpp)
    QHash<QString, quint32> m_r519BreakLast;   // R519_TASTE_BREAK_DECL: the scene an animation laser showed in the last break
    bool r519AniLeadDraw(int secStart) const;   // ... drawn by his learned drop taste for it
    int m_castCursor;
    int m_motionCursor;
    QSet<QString> m_cast;
    QMap<QString, quint32> m_position;   // sticky position pick per group
    // the beat each group's aim was last set on. A guard, nothing else:
    // without it a section change could swing a head that had just moved
    // (runde 158). Cleared with the rest in trackLoaded().
    QMap<QString, int> m_aimSince;
    // R479_AIM_MS (night review 10-17): the same stamp on the wall clock
    // (m_clock ms). Never cleared: a deck handover resets the beat numbers.
    QHash<QString, qint64> m_aimMs;
    QHash<QString, int> m_darkUntil;     // group -> last beat of a planned dark stretch
    // R503_SAFE_AIM_MS (runde 503, SAFE): when a laser bar group's mirror last moved (m_clock ms) and the
    // aim it moved to (its pos: fid; none for a figure's stop or lift). tick() keeps the group dark 150 ms
    // after it, and until the MasterTimer has written that aim twice (at most 1 s). Never cleared: a stamp
    // older than a second does nothing.
    QHash<QString, qint64> m_r503AimMs;
    QHash<QString, quint32> m_r503AimFid;
    // R507_SAFE_DECL (runde 507, SAFE; Tobias: "never the laser bars and an animation laser lit together",
    // "never move a lit laser - the light goes off BEFORE a mirror moves"). A laser group held dark on the
    // wall clock, as R503_SAFE_DARK holds the bars after a re-aim: 150 ms, and until what had to go is
    // provably off the DMX (its functions stopped, then two MasterTimer frames) and, on an animation laser,
    // its new picture (col:/mot: scene) has been written twice. At most 1 s. Only ever darkens.
    struct R507SafeGate
    {
        qint64 ms = 0;                   // m_clock ms of the last reason
        qint64 clearMs = -1;             // first ms every function in `gone` was seen stopped
        QList<quint32> gone;             // what must be off the DMX first (the other laser type, an old picture)
        bool hit = false;                // the gate kept light off: relight when it opens
        bool quick = false;              // TRACK_APP_LASERKICK_R693: a section's first kick - the proofs alone, no 150 ms on top
    };
    bool m_r693Sec = false;              // ... this tick starts a section on a kick (R673's sections)
    qint64 m_r693TickMs = 0;             // ... when this tick began (m_clock ms)
    int m_r693Beat = -1;                 // ... the beat a laser type came in so (the event column)
    QHash<QString, R507SafeGate> m_r507Safe;
    void r507SafeHold(const QString &group, quint32 gone);       // a reason: dark from NOW
    bool r507SafeClosed(const QString &group);                    // still held?
    bool r507SafeDark(const QString &group);                      // the level hooks: true = write 0
    // R519_FIXB_ANI_DECL: the engine's lit animation laser under the 70 % line goes dark at once
    QSet<QString> m_r519AniLow;          // the pattern-device groups held dark until the bar line
    bool r519AniHis(const QString &key) const;
    bool r519AniLowDark(const QString &group) const;
    void r519AniLine(qreal fader, bool barLine);
    bool r507SafeFrame();                                         // the pulse timer: open, relight
    void r507SafeOut(const QString &slot, quint32 fid);           // stopSlot(): a laser function goes
    void r507SafeHandover(const QSet<QString> &castSet);          // tick(): the outgoing laser type first
    void r503SafeAim(const QString &group, quint32 aim)
    {
        if (group.isEmpty() || m_groups.contains(group) == false)
            return;
        const TrackGroup &g = m_groups[group];
        if (g.lasers == false || g.patternDevice)
            return;                          // the bars only: the animation laser has no aim to move
        r711Mirrors(group, aim);             // TRACK_APP_CONTROL_R711: what his hand has lit there: dark first, if they are too low
        m_r503AimMs.insert(group, m_clock.elapsed());
        m_r503AimFid.insert(group, aim);
    }
    qreal m_master;
    bool m_blackout;
    bool m_mixing;
    int m_mixBeat;                        // the beat a mix began DURING this track (-1: none) - the base's turn to the next colour counts from it
    bool m_mixTurnLatched = false;        // runde 270: the base has turned to m_nextColour in this mix (tick)
    QMap<QString, quint32> m_splitScenes;  // "group|a|b" -> hidden two-colour scene
    /* R370_COLOUR_LAYER (runde 370): the tiles fading or chasing */
    int m_colourMode = 0;                  // 0 AUTO, 1 FADE, 2 CHASE (the tiles)
    int m_layerStyle = 0;                  // what runs: 0 none, 1 fade, 2 chase
    int m_layerPattern = 0;                // chase: 0 the whole group, 1 halves, 2 a walk
    qreal m_layerPos = 0.0;                // colour steps taken (fade: pair + how far into it)
    qreal m_layerRate = 0.0;               // steps per beat, this beat
    int m_layerBeat = -1;
    int m_layerLeadAge = 0;                // beats since the lead (lasers, accent) last turned
    bool m_layerFirst = false;             // R419_FIRST_STEP: a FADE/CHASE press not yet answered
    qreal m_layerFirstFrom = -1.0;         // R419_FIRST_STEP: the step it was pressed on
    QString m_layerBaseKey;
    QSet<QString> m_layerOwned;            // groups the layer painted this beat
    QHash<QString, qreal> m_layerLevel;    // their colour scenes' level (a scene with a dimmer)
    QMap<QString, quint32> m_chaseScenes;  // R371_CHASE_PAIR: "group|0" / "group|1" -> the two per-lamp scenes
    QHash<QString, QString> m_chaseShown;  // ... and what each holds: "group|n" -> "c0,c1,..."
    QHash<QString, int> m_chaseSide;       // group -> the one showing now
    QHash<QString, QList<quint32> > m_layerFids;   // R371_LAYER_FIDS: group -> its tiles' colour scenes, this beat
    void applyColourLayer(const QString &key, bool frame);
    /* R374_MIX_GLIDE: the base gliding into the next track's colour over a mix */
    bool m_mixGlide = false;
    qreal m_mixGlideP = 0.0;               // 0 the room's colour .. 1 the next track's
    qreal m_mixGlideRate = 0.0;            // per beat
    int m_mixGlideBeat = -1;
    int m_mixGlideEnd = -1;                // R375_GLIDE_END: the beat the mix ended on
    bool m_mixGlideFinish = false;         // R376_GLIDE_FINISH: adopted at the handover, finishing
    QString m_mixGlideFrom, m_mixGlideTo, m_mixGlideKey;
    void applyMixGlide(bool frame);
    /* R378_POSITIONS: a position chosen on the page holds the moving heads */
    QString m_positionMode;
    bool m_beams = false;                // TRACK_APP_BEAMS_R740
    bool m_pumpOff = false;              // TRACK_APP_PUMPOFF_R744
    int m_pumpWho = 7;
    qreal m_pumpFrom[3] = { 1.0, 1.0, 1.0 };       // how much of the pump each type had when he last touched it ...
    qint64 m_pumpAt = -1000000;                    // ... and when
    qreal pumpShare(int type, qint64 now) const;
    void pumpTouched();
    QHash<QString, quint32> m_holdScenes;  // "group|mode" -> the hold scene
    /* R383_BARS_ALONE: this beat's break has the laser bars alone */
    // C20261022_IDENTITY: a musical motif, not a forced old programme/energy.
    struct TrackMotif {
        int from = -1, rhythm = 0, visits = 0;
        QVector<qreal> sig;
        QHash<QString, int> shapes;
        QHash<QString, QString> families;
    };
    QHash<QString, QVector<TrackMotif>> m_motifs;
    QHash<QString, int> m_motifShapes;
    QHash<QString, QString> m_motifFamilies;
    QString m_motifContext;
    int m_motifPick = -1, m_motifVariation = 0, m_chaseRhythm = 0;
    bool m_motifAllowed = false;
    void motifStart(int from, const QString &section, bool allowed, bool force);
    TrackMove motifMove(const QString &group, TrackMove move) const;
    void motifRecord(int beat, const QString &section);
    bool m_autoFade = false, m_autoFadePrevious = false;
    QString m_autoFadeFrom, m_autoFadeTo;
    QSet<QString> m_autoFadeOwned;
    int m_autoFadeBeat = -1;
    qreal m_autoFadeP = 0.0, m_autoFadeRate = 0.0;
    bool autoFadeGroup(const QString &key) const;
    void autoFadeStop();
    void autoFadeTick(int beat, const QString &previous, bool soft, bool frozen, bool hard);
    void applyAutoFade(const QString &key, bool frame);
    int m_dropFlow = 0; // C20261020: attack/breadth, chase, later climax
    int m_previousFlow = -1;
    int m_previousStyle = -1;
    QString m_previousFlowTrack;
    QString m_dropLastColour;
    QHash<QString, QString> m_dropLastFamilies;
    bool m_quietSpatial = false;
    qreal m_quietSpatialBeat = 0.0;
    bool m_hitReturning = false;
    QString m_strobeFocus; // one automatic burst's principal group
    bool m_barSingleDraw = false; // C20261020: single eyes are a minority of full-energy drops
    bool m_barDetailDraw = false; // one class draw per section / energy redraw
    bool m_barStrobeDraw = false; // C20261020_MUSICAL: rare, only a fully lit bank
    int m_softRedrawBeat = -1;    // a small figure change follows colour by a bar
    int m_dialogueStart = -1;
    int m_dialogueBeat = -1;
    bool m_dialoguePrevious = false; // never two neighbouring sections
    QString m_dialogueCall, m_dialogueAnswer;
    qreal dialogueGain(const QString &group) const;
    bool m_barsAloneNow = false;
    // R533_MEMBERS: the base out of this section (drawn on its first beat), the section it was drawn
    // for, whether the last break had it out, and the boundary a plan is being drawn for
    bool m_r533BaseOutNow = false;
    int m_r533OutFor = -1;
    bool m_r533LastBreakOut = false;
    int m_r533PlanAt = -1;
    // R534_MEMBERS: the chase clock held back by the empty beats of this section, the empty beats in a
    // row, whether this beat holds the chases, and the programmes held (paused) per group
    int m_r534Lag = 0;
    int m_r534Empty = 0;
    bool m_r534Frozen = false;
    QHash<QString, quint32> m_r534Held;
    // R535_MEMBERS: the profile of the bar now and the drop type of this section (log only)
    QString m_r535Prof;
    // R536_MEMBERS: break stabs - the switch, this break's stab quarters (beat -> bits 0-3), whether the
    // break has them, whether the strobes are ours now, the lit head and its blink
    mutable bool m_r536Loaded = false;
    mutable bool m_r536On = false;
    QString m_r536Key;
    QHash<int, int> m_r536Map;
    int m_r536For = -1;
    bool m_r536Active = false;
    // TRACK_APP_STABRIFF_R646: NEXT teaches only once per look that stood (the time of the last NEXT); a mix
    // with a quiet incoming deck keeps the break's stabs
    qint64 m_r646NextMs = -1;
    bool r646MixQuietIn() const;
    bool m_r536Silent = false;           // TRACK_APP_STABSILENT_R616: a DEAD-silent stab break (isolated hits in true silence - Latch x Positive)
    QHash<int, int> m_r618Kick;          // TRACK_APP_BREAKKICK_R618: a break's lone kicks, beat -> the kick's quarter bit
    bool m_r618On = false;               // ... the kick hits fire this beat (slider, switch, cast)
    bool m_r618StabsOk = true;           // ... R536's own stabs fire this beat (the strobes may stand in for the kicks alone)
    // TRACK_APP_BARSFORMS_R621: the bars' helix / scissor (drawn per drop) and the ceiling (drawn per break)
    int m_r621Form = 0;                  // this drop's bar figure: 0 none, 1 helix, 2 scissor
    int m_r621For = -1;                  // ... the drop it was drawn for
    int m_r621Last = 0;                  // ... the last drop's (never the same twice running)
    bool m_r621Live = false;             // ... it shapes the bars' figure on this beat (drawSweep)
    QString m_r621Track;
    bool m_r621Eyes = false;             // the helix's eye chase holds the bars on this beat
    bool m_r621Scissor = false;          // the scissor holds the bars whole on this beat (all six lit, the kick's pulse)
    QVector<quint32> m_r621EyeIds;
    QString m_r621EyeCache;
    int m_r621EyeShown = -1;
    int m_r621Step = 0;
    int m_r621StepBeat = -1;
    int m_r621StepBits = 0;
    int m_r621CeilStage = 0;             // 0 none, 1 up / holding, 2 coming down, 4 abort (dark), 5 home (dark beat)
    int m_r621CeilMiss = 0;              // TRACK_APP_REVIEWFIX_R622: beats the aim loop has not come by the ceiling's bars
    bool m_r621BarsOk = false;           // ... the bars may be cast tonight (eligible), read every beat
    int m_r621CeilFor = -1;
    int m_r621CeilUnits = 0;
    int m_r621CeilBeat = -1;
    qint64 m_r621CeilMs = 0;
    qint64 m_r621CeilStartMs = 0;
    QString m_r621CeilKey;
    QString m_r621CeilTrack;
    bool m_r536Live = false;
    int m_r536Head = -1;
    qint64 m_r536Start = -1;
    int m_r536FiredBeat = -1;
    int m_r536Fired = 0;
    qreal m_r536Strength = 0.0;
    QString m_r535Type;
    /* R384_ALONE_LATCH: the section started at 90 % on the slider */
    bool m_aloneArmed = false;
    /* R385_BARS_FULL: this alone break is the full-light one (every second) */
    bool m_aloneFull = false;
    int m_aloneBreaks = 0;
    // R401_CAST_DRAW / R401_SPECIAL_DRAW / R401_ALONE_KIND: drawn per section
    QStringList m_castOrder;              // the effect groups' order this section
    QMap<QString, int> m_castRest;        // sections each group has been off stage
    bool m_drawAlone = false;             // this break may be the bars alone
    bool m_drawHome = false;              // this section the bars may hold home
    bool m_drawGrooveStrobes = false;     // this groove the strobes may lead
    int m_aloneWait = 0;                  // occasions missed since the last one
    // R405_AIM_DRAW: per head group, how many aims it has taken, when (in that
    // count) each aim was last taken, and the aim it took last
    QHash<QString, int> m_aimSeq;
    QHash<QString, QHash<quint32, int>> m_aimTakenAt;
    QHash<QString, quint32> m_aimLast;
    int m_homeWait = 0;
    int m_grooveWait = 0;
    bool m_aloneFullLast = false;         // the kind of the last alone break
    bool m_dropStrobesOnly = false;       // R401_DROP_LEAD: this drop has shown the strobes alone beside the base
    bool m_lastDropStrobesOnly = false;   // ... and the drop before it did
    bool m_dropLeadYields = false;        // this drop the strobes do not take the first place
    bool varietyDraw(int &wait, QRandomGenerator *rng) const;
    bool positionHeld(const QString &key) const;
    quint32 headHoldFunction(const QString &key);
    bool heldAimBlocks(const QString &key, const TrackFuncInfo &info) const;   // R400_HOLD_AIM
    void applyHeadHold(bool restart);
    /* R378_START_LAYER: the opening picture's fade/chase runs on a clock */
    qint64 m_startLayerMs = 0;
    QTimer m_layerTimer;
    void updateColourLayer(int beat, const QString &base, bool isBreak, bool isBuild, bool isDrop,
                           qreal prog, qreal fader, bool frozen, bool jump, qreal kick);
    bool layerGroup(const QString &key) const;
    QStringList layerColours(const QString &key) const;
    void applyColourLayer(const QString &key);
    quint32 chaseColourFunction(const QString &group, const QStringList &perLamp);
    int m_speed;                          // -1 half, 0 as the music, +1 double
    // TRACK_APP_ANSWERS_R709: 2x is twice what 1x shows, put on after every rule about pace
    void r709Twice(const QString &key, TrackMove &mv, bool isDrop) const;
    int r709Half(const QString &key, const TrackFuncInfo &info, int division, bool support) const;
    void r709Fades(Function *func, int division) const;
    QSet<QString> m_r709Eighths;          // strobe lamps on a programme that steps between the beats under it
    bool r709Halves() const { return m_layerStyle == 2 && m_layerRate > 1.0 + 1e-9; }   // a colour chase on the half beats
    bool m_r709Held = false;              // ... this beat has no kick: they stand (R374)
    int m_r709OverKick = -1;              // the section (a break flag) that played as a groove when he pressed BREAK
    int m_r709Ahead = 0;                  // planHisAhead(), as the page was last told
    qreal m_faderNow = 0.0;               // this beat's FADER (the slider, before the section scaled it),
                                          // for the hard thresholds and the paths tick() does not hand it to
    QMap<QString, qreal> m_groupTrim;     // the DJ's fader per group, 1.0 when untouched
    bool m_flash;
    // TRACK_APP_FLASHCOLOUR_R610: the hand's flash in a colour - the hue while it is held ("" = FLASH WHITE)
    QString m_r610Hue;
    bool m_r610On = false;
    // TRACK_APP_BUGROUND_R612: who holds the flash - FLASH WHITE, FLASH COLOUR (a DROP HIT's own white is
    // m_hitFlashOwn); m_r612Inner while the engine itself presses or lets go
    bool m_r612White = false;
    bool m_r612Colour = false;
    bool m_r612Inner = false;
    void r612Swap(bool colour);
    QString m_lastState;
    QString m_report;
    QStringList m_warnings;
    QMap<QString, int> m_conflictBeats;   // how long a group has read lit while held dark
    QMap<quint32, int> m_lastPan;         // last pan reading per head, for the Light Rider check
    QMap<QString, int> m_headMoveBeats;   // beats in a row a head group moved without us
    int m_effects;            // effect groups this section (locked, hysteresis)
    int m_effectsBefore;      // what the section before a build had
    // the beat the cast budget last moved. A dwell, so the analysis curve
    // cannot drift a group on and off stage every bar (runde 159). In-class
    // default, deliberately: out of the constructor's list, out of -Wreorder.
    int m_effectsBeat = -1;
    // the one extra group a break may show, rolled when the part turns into
    // a break (runde 263): one break in three, whatever came before it.
    // In-class default, out of the constructor's list as m_effectsBeat.
    int m_breakExtra = 0;
    // runde 275: the moves on stage were drawn BY this build (tick). A build
    // is drawn once, where it starts, and climbs live on every beat - an
    // inner flag, the kick wait and the 8-bar roll keep what it drew.
    bool m_buildDrawn = false;
    int m_starCeil;          // hottest star allowed this section (drawn from the energy)
    int m_lastBeat;
    int m_calmUntil;          // beat until which the panic look holds
    QTimer m_fadeTimer;       // keeps fades ticking after a release
    QTimer m_docTimer;        // coalesces a burst of document signals into one rebuild
    bool m_logEnabled;
    QFile m_log;
    struct TrackWireLog *m_r726 = nullptr;         // TRACK_APP_WIRELOG_R726 (trackcontrol6.cpp): what went out on the wire, a row a bar
    void r726Beat(const QString &state, int beat, bool one);
    void r726End();
    struct TrackGoldHand *m_r730 = nullptr;        // TRACK_APP_NEWYEAR_R730 (trackcontrol5.cpp): the gold after midnight. Nothing of it exists on another night
    void r730Beat(int beatInBar, int secStart, const QString &state);
    void r730Watch();                    // does it step aside, and which colours are the room's?
    void r730His();                      // ... and which lamps he has in a colour of his own
    void r730Bang();                     // MIDNIGHT has gone off
    void r730End();
    bool r730Runs() const;
    bool r730Ball();                     // a break that may have the disco ball
    struct TrackFreezeHand *m_r727 = nullptr;      // TRACK_APP_FREEZE_R727 (trackcontrol6.cpp): his finger on FREEZE, and the last beat's frames
    void r727Watch();                              // five times a second: the wire is listened to, the key told
    void r727Beat(int beat);                       // the beat is drawn: his finger is off, the light is back
    void r727Levels();                             // MASTER, a fader, BLACKOUT, OFF, his FLASH, his STUTTER: over what stands
    void r727Off(const QString &why);
    void r727End(bool last);                       // last: the program ends
    QByteArray m_logSettingsLast;
    int m_logSampledBeat = -1;           // TRACK_APP_FIX_R574: the 16-beat window's snapshot is taken once
    QString m_logSampledTitle;
    QByteArray m_logSettingsSteady;      // R519_FIXB_SNAP_MEMBER: the last snapshot without BLACKOUT, STUTTER, MASTER
    QString m_logSettingsId;
    // The context of the last line written, so a rating can be logged with the
    // same numbers the beat had. Inline-initialised on purpose: added to the
    // constructor's list they would have to sit in declaration order too, and
    // -Wreorder is an error in CI.
    QString m_trackTitle;     // what is playing, for the log's track column
    QString m_qualityTrack;
    QMap<QString, int> m_qualityCounts;
    QMap<QString, QByteArray> m_qualityLast;
    QMap<QString, QSet<QByteArray>> m_qualitySeen;
    QByteArray m_qualityLook;
    QSet<QString> m_qualitySingle;
    QMap<QString, qint64> m_qualityGestureAt;
    bool m_qualityWriting = false;
    QHash<QString, int> m_trimLogged;   // group -> beat: one trim line per beat
    bool m_ratingOn = false;            // do the verdicts count? OFF by default
    /** The section the look on stage was CHOSEN for. Not the same as
     *  m_lastState once HOLD is on: the look freezes, the track does not. */
    QString m_lookState;

    /* ---- what was on stage when the finger went down ----
     * A verdict has to land on what he was looking at when he pressed, not on
     * what is there when he lets go. Between the two: a long press is 800 ms,
     * picking a group in the list takes a second or two more, and a thumb
     * down now changes the look immediately - so by the time the verdict is
     * cast, the stage can easily be showing something else entirely. */
    QMap<QString, quint32> m_verdictActive;
    int m_verdictBucket = -1;
    qint64 m_verdictMs = -1;
    qint64 m_lastNextMs = -1;            // R428_NEXT_SALVO: when NEXT was last pressed (m_clock)
    int   m_logBeatNo = 0;
    qreal m_logLevel = 0.0;
    qreal m_logEnergy = 0.0;
    qreal m_logSection = 0.0;

    /* generated motion */
    QMap<QString, TrackMove> m_moves;      // this section's move per group
    // TRACK_APP_MOTIF_R585: what the music played at each phrase line of this section (its fingerprint) and the
    // moves and programmes the light ran over it - the one running now is kept up to date
    struct R585Snap
    {
        int beat = -1;
        QSet<int> fp;
        QMap<QString, TrackMove> moves;
        QHash<QString, quint32> motion;
    };
    QList<R585Snap> m_r585Snaps;
    int m_r585Cur = -1;
    // TRACK_APP_VOICES_R670: each lamp group follows its own part of the music. Per group: the materials of its
    // voice (the bass and the kick, the mids, the highs) it has played a look over in this part of the track,
    // with the move and the programme it ran over each - the one running now is kept up to date
    struct R670Snap
    {
        int beat = -1;
        QSet<int> fp;
        TrackMove move;
        quint32 motion = 0xffffffffu;    // Function::invalidId()
    };
    QHash<QString, QList<R670Snap> > m_r670Mem;
    QHash<QString, int> m_r670Cur;       // the material that plays
    QHash<QString, int> m_r670At;        // the beat the group's look last changed
    QString m_r670Title;                 // the track the memory is of
    QString m_r670Said;                  // this beat's verdicts, for the event column
    int r670Band(const QString &group) const;                // 0 the bass and the kick, 1 the mids, 2 the highs, -1 no voice
    bool r670Print(int band, int beat, QSet<int> *out) const;
    qreal r670Step(int band, int beat) const;
    static qreal r670Sim(const QSet<int> &a, const QSet<int> &b);
    QHash<QString, QString> m_r670Stem;  // group -> the programme (its name without its colour) to find again in the new colour
    static QString r670StemOf(const TrackFuncInfo &info);
    // TRACK_APP_NEWLOOK_R701: a look a voice calls for is another programme than the one the group wears
    QHash<QString, QString> m_r701Worn;  // group -> the programme (without its colour) the next pick must not find again
    QHash<QString, int> m_r701Turn;      // group -> looks its voice has called for in this section (its place in the pool)
    void r701Leave(const QString &group);
    int r701Part(int band, int beat, int secStart, int secEnd, qreal turnLine, const QSet<int> &fp) const;
    QSet<int> r585Print(int beat) const;
    qreal m_movesEnergy = -1.0;            // the energy the moves were last drawn at (the pulse's reference)
    qreal m_movesFader = -1.0;             // ... and the SLIDER then: a jump of a fifth redraws (runde 289)
    QString m_rhythmLead;                 // one leading effect, other groups support it
    QString m_compositionBase;
    TrackStage::Exposure m_exposure;
    int m_restUntil = -1;
    QStringList m_sequenceGroups;
    qint64 m_sequenceStart = -1;
    qreal m_sequenceBeatMs = 500.0;
    qint64 m_sequenceLast = -60000;
    QString m_incomingTitle, m_incomingState;
    qreal m_incomingEnergy = -1.0;
    qint64 m_incomingAt = -1;
    qreal m_mixMotionScale = 1.0;
    int m_compositionTier = 0;
    int m_dropLand = 0;                    // FAKE DROP: the bar of the drop the kick actually arrived on
    qreal m_castEnergy = -1.0;             // the SLIDER the cast size was last decided at (a nudge steps it; runde 289)
    qreal m_ceilEnergy = -1.0;             // the energy the star ceiling was last drawn at (a nudge redraws it)
    QSet<QString> m_blendSkipped;         // functions left out for building on a mask
    QSet<QString> m_r625BlendSaid;        // TRACK_APP_LIVEB_R625: ... last logged
    QMap<QString, quint32> m_sweepFunc;    // head group -> its hidden relative EFX
    QMap<QString, TrackSweep> m_sweep;     // this section's figure per head group
    QMap<QString, TrackSweep> m_sweepShown; // what the EFX is configured to right now
    QMap<QString, QList<int> > m_moveHistory;   // the last patterns per group - not again
    QMap<QString, QList<int> > m_sweepHistory;  // the last figures per head group
    QHash<QString, int> m_sweepDrawn;            // R447_HEADS_ROUND: the beat each group's figure was drawn on
    void r583BarLock(const QString &group, class EFX *efx, int beats, qreal beatMs, uint ms);   // TRACK_APP_BARLOCK_R583
    /* TRACK_APP_BARSCALM_R724: the laser bars' figure grows and moves its middle by gliding, never by a step; and what they do in this
     * part of the section: 0 as before R724, 1 they pump on the kick and stand still, 2 they dip on every second beat, 3 they are lit and glide */
    struct R724Glide { quint32 fid; qreal h0, h1, y0, y1; qint64 t0; qreal ms; };
    QMap<QString, R724Glide> m_r724Glide;
    QSet<QString> m_r724Home;            // bars whose figure is on its way home, lit
    QTimer m_r724Timer;
    int m_r724Man = 0, m_r724Part = -1;
    qreal m_r724Fader = -1.0;
    int r724H(const QString &group, const class EFX *efx) const;
    int r724Y(const QString &group, const class EFX *efx) const;
    void r724To(const QString &group, class EFX *efx, int height, int y, qreal ms);
    void r724Frame();
    int r724Draw(int part, int secStart, int secEnd, bool isDrop, qreal fader) const;
    bool r724Calm(const QString &group) const;
    /* TRACK_APP_BARS_R728: the laser bars' own pictures on one clock - the bar - stepping where the kick is */
    struct R728Bars
    {
        int figure = 0, last = -1, part = -1, cursor = -1, step = 0, from = 0, unit = 1;
        bool sink = false;               // TRACK_APP_BARS_R731: drawn for a build whose roof sinks
        bool stands = false;             // ... the colours stand still
        bool landed = false;             // ... drawn for a drop's first two bars
        int subs = 1;                    // ... steps between two beats (trackbarkick.h)
        int run = 0;                     // ... a kick-chase: its kicks so far (Step: the bars)
        int colours = 0;                 // ... its colours, and the soft row it runs over
        bool base = false, turned = false, same = false;
        int half = -1;                   // ... a kick-chase drop: the eight bars it was drawn for
        bool pump = false;               // every kick is a pump, 100 % and down to 1; else it stands, or steps and lets the last bars fall
        bool prog = false;               // one of the show's own programmes has this phrase (figure: what plays where it has none)
        bool form = false;               // a drop form's bars
        bool soft = false;               // a break: comes and goes softly
        bool back = false;               // the roll goes the other way
        qint64 rollMs = 0;               // ... and began here
        bool aside = false;              // another lamp type leads: the calmer pace, for the whole phrase (the lead changes hands inside it)
        bool lift = false;               // a break's roof that glides up and home again
        qint64 atMs = -1, wasMs = -1;    // the step it is on, and the one before
        unsigned shelf = 0;
    };
    QMap<QString, R728Bars> m_r728;
    // TRACK_APP_BARS_R739: never one, two or three bars alone for three beats (see r739Look)
    struct R739Bars { quint64 look = 0; quint32 lit = 0; int since = 0; int out = -1; qint64 ms = 0; qreal share = 1.0; bool stand = false; };
    QHash<QString, R739Bars> m_r739;
    bool r739On(const QString &group) const;
    bool r739Fades(const QString &group) const;
    void r739Look(const QString &group, const TrackMove &move, int beat, int secStart, const QVector<qreal> &mask);
    void r739Row(const QString &group, QVector<qreal> &mask) const;
    bool m_r737Kick = false;             // TRACK_APP_LIGHT_R737: a real kick in half of the next four bars' beats or more
    int m_r728Drawn = 0;                 // R724's draw for this part; m_r724Man is what the picture makes of it
    void r728Plan(const QSet<QString> &castSet, int beat, int beatInBar, int secStart, int secEnd, bool isDrop, bool isBreak, bool isBuild,
                  int dropBar, qreal fader, bool quiet, bool hold);
    void r728Draw(R728Bars &b, quint32 dice, bool landing, bool isDrop, bool isBreak, bool isBuild, qreal fader) const;
    /* TRACK_APP_BARS_R731: the roof that sinks through a build. For: the drop it is drawn for. r730BarsSink(): one of the big ones is on */
    int m_r730BarsFor = -1, m_r730BarsLast = -1;
    QString m_r730BarsTrack;
    bool r730BarsSink() const { return m_r728T.mode >= 4; }
    void r730BarsPlan(const QSet<QString> &castSet, int beat, bool isBuild, const QString &nextState, qreal fader, bool quiet, bool hold);
    bool r730BarsBeat(const QString &key, bool ours, bool inCast, int beat, bool isDrop, bool isBuild, int dropBar, qreal fader, bool hold);     // true: the mirrors are the roof's on this beat
    void r730BarsCast(QSet<QString> &castSet, const QStringList &eligible, int beat, bool isDrop, bool isBuild) const;
    int m_r730BarsUntil = -1;            // the drop it shot up on has the bars to this beat
    /* ... the kick-chases. r730KickRuns(): one runs down the bars now (or will on the next kick) - for whoever has the mirrors */
    bool m_r730Kick = false;
    bool m_r732Stop = false;             // TRACK_APP_BARS_R732: this phrase of a drop is a kick-chase at the slider's stop too
    bool r730KickRuns() const { return m_r730Kick; }
    int r730FormRun(int half) const;
    void r730Colours(R728Bars &b, quint32 dice, qreal fader) const;
    TrackBarKick::Bar r730Bar(const R728Bars &b, int bars, int place, qint64 now) const;
    quint32 r730Scene(const QString &key, unsigned shelf, const QString &a, const QString &b);
    bool r730Codes(const QString &key, unsigned shelf, const QString &a, const QString &b, QList<QVector<int> > *codes, QList<QList<quint32> > *eyes,
                   QList<SceneValue> *rest) const;
    void r730Eyes(const QString &key);
    struct R730Live                      // the eyes of a kick-chase, written on every frame
    {
        QString key, id;                 // whose, and which colours
        quint32 scene = 0xFFFFFFFFu;
        QList<QVector<int> > codes;      // a bar: dark, the one, the other, the hue between
        QList<QList<quint32> > eyes;     // a bar: its eyes, counted the same way in the room
        QVector<int> now;
    };
    R730Live m_r730Live;
    QString m_r730Base;                  // the group whose row stands at 1 % under its kick
    /* ... what the bars have done so far, in beats, by the part (trackbarkick.h): what came too seldom comes sooner */
    double m_r730Done[TrackBarKick::PartCount][TrackBarKick::DoesCount] = {};
    int m_r730DoneBeat = -1;
    static int r730Does(const R728Bars &b);
    /* ... "brug evt. de farve-kombinationer vi har liket": the partner for a colour. The look's own where it has one (never a third colour in the room), else
     *     one of those that fit, by how many of his saved looks have the two. The same answer for all who ask in one part of the song. group: one that
     *     these lamps can show apart from the colour (orange is red on the laser bars) */
    QString r730LikedPartner(const QString &colour, const QString &group = QString()) const;
    int r730Likes(const QString &a, const QString &b) const;
    static QStringList r730Weighed(const QStringList &pool, const QVector<int> &likes);
    quint32 m_r730PairPart = 0;
    mutable QHash<QString, QString> m_r730Pairs;
    int r728Form(const QString &key, int beat, int secStart, bool isDrop, int dropBar) const;
    void r728Move(const QString &key, TrackMove &mv, bool bare, bool isBreak, int beat, qreal fader, bool quiet);
    bool r728Takes(const QString &key) const;
    QVector<qreal> r728Mask(const QString &group, const TrackMove &move) const;
    bool r728Open(const QString &key, qreal fader) const;
    bool r728Free(const QString &key, qreal fader) const;
    bool r728NoAnd(const QString &key) const;
    bool r728Fits(const QString &group, const TrackFuncInfo &info, int tier, qreal bpm) const;
    void r728Codes();
    /* ... the colours over the lit row */
    quint32 r728Colour(const QString &key, const QString &colour, quint32 splitScene, quint32 mf, bool calm);
    quint32 r728Scene(const QString &key, int figure, int step, unsigned shelf, const QString &a, const QString &b);
    void r728ColourEnd();
    void r514EyesClear(const QString &key);
    QString m_r728Worn;                  // the group that wears one of ours
    QHash<QString, quint32> m_r728Scenes;
    /* ... and the mirrors: a dip under home in a drop, a break's roof that glides */
    struct R728Tilt
    {
        QString group;
        int mode = 0;                    // 0 none, 1 a dip of the figure that runs, 2 a dip from home, 3 the roof's way up and home,
                                         // 4 the roof that sinks through a build, 5 ... that shot up on the drop (TRACK_APP_BARS_R731)
        int began = 0, whole = 0;        // (4: its first beat, and the beats from there to the drop)
        qint64 beatAt = 0, seenAt = 0;   // (4: the beat it is on came here; the last frame)
        int beatNo = 0;
        bool dark = false, stop = false; // (4: the bars are dark, the mirrors go up; 5: at the slider's stop)
        quint32 fid = 0xFFFFFFFFu;
        qint64 t0 = 0, cutAt = -1;
        qreal ms = 0.0, depth = 0.0, now = 0.0, cutFrom = 0.0, h = 0.0, y = 127.0;
    };
    R728Tilt m_r728T;
    qreal m_r728Credit = 0.0;            // beats under home the slider has given and nobody has used
    int m_r728CreditBeat = -1;
    bool m_r728RiseSeen = false;
    static qreal r728Share(qreal energy);
    void r728Under(const QSet<QString> &castSet, const QSet<QString> &darkGroups, int beat, int secStart, int secEnd, bool isDrop, bool isBreak,
                   bool isBuild, int dropBar, qreal fader, bool quiet, bool hold);
    /* TRACK_APP_BARWAYS_R731: how the bars' mirrors move, a layer under whatever light they have (trackbarways.h) */
    TrackBarMirrors *m_r730Mirrors = nullptr;
    TrackBarWays::Table m_r730Table;
    struct R730Pick                      // what this stretch was drawn
    {
        int way = -1;                    // TrackBarWays::Way, -1: they stand at home
        int from = 0, until = -1;        // beats
        quint32 dice = 0;
        bool big = false;                // in a big drop, a movement that goes under home
        int section = -1;                // the section's first beat, when it was last drawn for a landing or a break
    };
    R730Pick m_r730Pick;
    int m_r730WayWas = -1;               // the one before it: never twice running
    QString m_r730WaysTrack;
    int m_r730UnderAt = -1, m_r730Under = -1, m_r730UnderWas = -1;       // a drop's own draw: which of those under home, if any
    int m_r730OutAt = -1;                // the beat they left the cast on
    bool m_r730Up = false;               // the roof went up in the build's dark last beat
    bool m_r730Roofs = false;            // a break's roof keeps the bars on stage
    int m_r730Said = -2;
    bool r730WaysOwn(const QString &key) const { return m_r730Pick.way >= 0 && key == dropFormBars(); }
    QString r730WaysName(const QString &key) const;
    int r730UnderDraw(int at, int land, qreal energy, bool rises);
    void r730WaysPlan(const QSet<QString> &castSet, int beat, int secStart, int secEnd, bool isDrop, bool isBreak, bool isBuild, const QString &nextState,
                      qreal fader, bool quiet, bool hold, bool forceNext, bool turns);
    int r730WaysSaved(const QString &key) const;
    void r730WaysBeat(const QSet<QString> &castSet, const QSet<QString> &darkGroups, int beat, int secEnd, qreal fader, bool quiet);
    bool r730WaysSink(qint64 now);
    void r730WaysStop();
    QString r730WaysKey() const;
    bool r730WaysAway(const QString &key) const;
    bool r728Frame(qint64 now);          // true: something moves
    quint32 r728TiltFx(const QString &key);
    void r728TiltStop();
    static quint32 r728Dice(int part, int secEnd, int cursor, int song, quint32 salt);
    static int r728Index(int beat, int beatInBar, int secStart);
    int r728Unit(const QString &key, bool isDrop, bool isBuild, int dropBar, qreal rampProg, qreal fader) const;
    QHash<QString, int> m_r583Anchor;    // the beat the round counts from, the figure length and draw it was set for
    QHash<QString, int> m_r583Beats;
    QHash<QString, int> m_r583Drawn;
    int m_musicTurnBeat = -1;                         // R447_HEADS_ROUND: the last musical turn (BLT)
    bool headsRoundDone(const QString &key, int beat) const;
    int m_fillUntil = -1;
    int m_fillLast = -8;
    QMap<QString, QPair<int, int> > m_autoRatings; // stable recipe -> up/down; never scene IDs
    QMap<QString, QString> m_autoStageKeys;
    QMap<QString, QString> m_verdictAutoKeys;
    QMap<QString, TrackMove> m_liveMove;   // the move as shaped for this beat (build, turnaround)
    QMap<QString, qreal> m_moveLevel;      // the level applyMove last gave a group (sub-beat steps)
    QMap<QString, bool> m_patterned;       // whether that group's pattern is live (sub-beat steps)
    QSet<QString> m_baseCover;             // runde 260: lamp groups lit beside the base this beat (tick)
    QSet<QString> m_motionDim;             // groups whose MOTION owns the dimmers this beat
    QMap<QString, QVector<qreal> > m_texture;  // per-fixture spread, drifting slowly
    QMap<QString, QList<quint32> > m_zoomScenes; // head group -> 9 levels narrow..wide, then alternating A and B (runde 214)
    QMap<QString, int> m_zoomMode;         // per head group: 0 held, 1 the drop's pulse, 2 alternating heads (runde 214)
    bool m_floorRound = false;             // this build: heads straight down, sharp, one blinking round (runde 214)
    int m_buildStyle = 0;                  // runde 339: this build's shape - 0 fill, 1 odd/even roll, 2 swell, 3 halves
    QMap<QString, int> m_zoom;             // the zoom pick per group, -1 none
    int m_dropStyle;          // this drop's character: 0 none, 1 hard, 2 wide, 3 tight, 4 heavy, 5 nervous
    bool m_landCoin = false;  // runde 287: a plain or tight drop lands on the impact chase (true) or still
    bool m_dropStyleDrawn = false; // m_dropStyle was drawn for the drop on stage - 0 is a style too (runde 282)
    // runde 316: how hard the drop's kick is, heard over its first two bars -
    // the strobes' chase steps on the kick for a hard one, in eighths for a
    // soft one (strobePaceFloor, over 75 %). Once per drop, then held.
    qreal m_dropKickSum = 0.0;
    int m_dropKickN = 0;
    int m_dropKickLast = -1;      // the beat last counted - tick() can run twice on one
    bool m_dropKickLocked = false;
    bool m_strobeOnKick = true;   // true: a beat a step; false: eighths
    // runde 317: the curves are normalised per track (BLT: kick to its 90th,
    // lows to its 75th percentile), so a drop is "full" in EVERY track. What
    // tells a hard kick from a soft one is the number they were divided by -
    // this track's, and the same for the last tracks played (QSettings).
    qreal m_kickRef = -1.0;
    qreal m_lowRef = -1.0;
    QList<qreal> m_punchKick;
    QList<qreal> m_punchLow;
    QStringList m_punchTitle;     // the track each drop was in (runde 322: the history is drops, not tracks)
    QString m_punchNow;           // the track setTrackPunch() last heard
    int m_dropFrom = -1;      // the beat this drop's look was drawn (fejljagt 3: the settle clock)
    bool m_dropCalm = false;  // this drop has settled - held to the next section (fejljagt 3)
    int m_kickGone;           // beats in a row the analysis heard no kick (0 without curves)
    int m_kickBeat;           // the beat it last counted - tick() can run twice on one beat
    bool m_sectionOwed = false;   // R233_SAME_BEAT: a same-beat call's landing, owed to the next beat
    int m_landedBeat = -1;        // R234: the beat the last section landed on - owed only if it was not this one
    qint64 m_whiteLandMs = -1;    // runde 233: the last white drop landing (m_clock ms)
    QTimer m_echoTimer;       // the bars answer a hit half a beat later ...
    QTimer m_echoOffTimer;    // ... and let go a third of a beat after that
    QTimer m_beatWatch;       // runde 302: a beat and a half with no tick - see slotBeatWatch()
    QString m_echoKey;        // the laser group that answers
    quint32 m_echoFid;        // in this colour scene
    int m_echoBeat;           // the beat of the last echo - at most one every four
    QHash<QString, quint32> m_offScenes;              // group -> the scene that forces it to zero
    QHash<QString, quint32> m_darkScenes;             // runde 356: group -> its Intensity channels at zero
    QHash<QString, QList<quint32> > m_strobeScenes;   // group -> a scene per rate, slow to fast
    int m_strobeUntil;        // the beat the burst ends on (-1: not strobing)
    int m_strobeSeen;         // the beat driveStrobe last saw, to catch a scrub
    int m_strobeRate;         // which of the rates is up
    bool m_strobeHeadsOnly = false;   // runde 346: the burst up is the heads' own, in a drop
    int m_strobeWindow;       // first beat of the current 64-beat strobe budget window (-1: none)
    int m_strobeSpent;        // strobe beats used in that window
    QMap<QString, qreal> m_pulseDepth;     // groups pulsing right now, and how deep
    QMap<QString, qint64> m_pulseStart;
    // TRACK_APP_SAVEDCOLOURS_R647: the laser bars' hit spacing (their pump falls to ~1 % before the next hit)
    mutable QHash<QString, qint64> m_r647LastHit;
    mutable QHash<QString, qint64> m_r647Gap;    // clock reading of their last pulse beat
    QHash<QString, qreal> m_r666Back;            // TRACK_APP_BARSBACK_R666: the laser bars of this beat that open again after a hit - beats to wait
    QMap<QString, qint64> m_r506HoldStart; // R506_DECL_HOLDMAP: groups holding up through a beat with no hit
    QMap<QString, int> m_r506HoldBeat;     // ... and the last beat they held on
    QMap<QString, qreal> m_pulseStrength;  // how hard that beat hit, 0.5..1 - the kick's say
    QMap<QString, int> m_subStepSeen;      // the last sub-step the pulse timer masked, per group
    QMap<QString, int> m_breathe;          // groups on a slow sine, and over how many bars
    QMap<QString, qreal> m_breathPhase;    // where that sine stands at the beat, in cycles (runde 273)
    QElapsedTimer m_clock;
    qreal m_beatMs;
    qint64 m_beatStartMs;                  // clock reading of the last beat
    int m_beatIndex;                       // beats since the section started
    QString m_lastMoves;                   // what the report said, for the log
    QTimer m_pulseTimer;                   // 40 ms: the breath between two beats
    // ---- runde 356: the music's own dark (R356_MUSIC_DARK) ----
    // BLACKOUT is the operator's; this is the engine's: the beats the music
    // itself is silent, the last beat before a drop, and the short stabs
    // (Tobias' own BLACKOUT taps) that chop a build and a break at the top.
    // Rides every output the BLACKOUT clamp rides (lightsOut()).
    bool lightsOut() const { return m_blackout || m_autoDark; }
    // R513_LIVE_PAD_DARK (r513 brief 2b: "flash pads beat the music's own dark, like the FLASH button"; r469's
    // pads stayed black under a pause stop's dark, R356's silent beats and the black beat before a drop): the
    // music's dark on every group but one his finger holds on its pad, for as long as it is held. BLACKOUT
    // still wins. A slot with no group (the FLASH button's own "flash") reads lightsOut() as before.
    bool lightsOutFor(const QString &group) const
    { return m_blackout || (m_autoDark && (group.isEmpty() || (m_padFlash.contains(group) == false
                                                              && r571StabThrough(group) == false))); }
    // TRACK_APP_STAB_R571 (Tobias 11-06, "Stab i moerket"): the strobes under a quiet break's stabs are lit
    // through the engine's own chop (only the chop: not a silent beat, the black beat before a drop, his
    // STUTTER, FLASH or BLACKOUT). Outside a stab their heads are dark anyway (r536PartOut)
    bool r571StabThrough(const QString &group) const
    { return m_r571ChopOnly && m_r536Live && group.isEmpty() == false && group == m_r536Key; }
    void r571StabMask(bool darkSame);
    bool m_r571ChopOnly = false;         // TRACK_APP_STAB_R571: the dark now is the engine's chop alone
    QString m_r571ThroughKey;            // TRACK_APP_STAB_R571: the strobe group the dark lets through now
    void padDarkMask(const QString &key);
    void setAutoDark(bool on);
    void clearMusicDark();
    bool silentBeat(int beat) const;
    bool silentish(int beat) const;
    int silentRunStart(int beat) const;
    qreal audLevel(int beat) const;
    QVector<quint8> m_audLevel;
    QVector<quint8> m_audKick;
    QVector<quint8> m_audHigh;
    bool m_autoDark = false;
    bool m_hardStart = false;            // runde 356: this tick starts out of the dark
    // TRACK_APP_KICKSTART_R673: a programme that starts on a kick starts without its fade-in
    bool m_r673KickStart = false;        // this beat carries a kick in a groove, a drop or a build with a bottom
    bool m_r673Mot = false;              // run() is starting a wash or a strobe group's programme (mot:)
    QList<quint32> m_r673Hard;           // the programmes started so: their own fades are back from the next beat
    int m_r673HardBeat = -1;             // ... the beat they started on
    bool m_r673BuildDeep = false;        // TRACK_APP_BUILDKICK_R673: this build beat's base pumps the whole way down
    bool m_silenceDark = false;
    QTimer m_chopTimer;
    QVector<QPair<qint64, qint64> > m_chopPlan;
    // R420_STUTTER: the operator's stutter - its own stabs beside the chop's
    bool m_stutter = false;
    int m_stutterRate = 3;                 // 1 = 1/4, 2 = 1/8, 3 = 1/16 (R427_STUTTER_16: 1/16 as standard)
    QVector<QPair<qint64, qint64> > m_stutterPlan;
    void planStutter();
    QString m_musicDarkEvent;
    // ---- runde 357 ----
    QVector<QPair<int, int> > m_fills;   // R357_FILLS
    bool inFill(int beat) const;
    QVector<QPair<int, int> > m_aiEvSpan;   // R526_ENGINE_MEMBERS: [first beat, end beat) per AI event
    QVector<int> m_aiEvKind;                // 1 pre-drop, 2 a dip in a drop, 3 outro
    int aiEventAt(int beat) const;          // the event's kind at the beat, 0 none
    int aiDipLen(int beat) const;           // R527_AI_LENDECL: a dip starting on the beat: its length, 0 none
    int m_curBeat = -1;                  // this tick's beat, set before anything is drawn
    int m_landBurstUntil = -1;           // R357_STROBE_LAND: the landing burst, the only hardware strobe on the strobe lamps
    bool landBurstNow() const { return m_landBurstUntil >= 0 && m_curBeat >= 0 && m_curBeat <= m_landBurstUntil; }
    // R362_MINI_LAND: the kick back after a pause inside a drop - the strobe
    // lamps blink the sixteenths like the landing, but UNDER MASTER and the trim
    int m_miniLandUntil = -1;
    int m_miniLandLast = -100;
    qreal m_miniSize = 0.0;
    bool miniLandNow() const { return m_miniLandUntil >= 0 && m_curBeat >= 0 && m_curBeat <= m_miniLandUntil; }
    bool blink16Now() const { return landBurstNow() || miniLandNow() || r740BurstNow(); }
    qreal m_nextDropSize = 1.0;          // R362_BUILD_SIZE: the size of the drop this build leads into (1 without curves)
    int m_nextDropBeat = -1;             // R363_NEXT_DROP: the next drop flag ahead (trackmanager), -1 none
    int m_landBurstFrom = -1;            // R363_LOOP_LAND: the beat the landing burst began
public:
    void setNextDropBeat(int beat) { m_nextDropBeat = beat; }
    // R521_EARLYDROP_DECL (runde 521, EARLYDROP): where a drop flagged at `flag` really lands - BLT's raw kick
    // back steady 1-4 bars before it (`flag` when not), and the landing's line on the tracklog
    int r521EarlyLand(int from, int flag) const;
    bool r544EarlyFlag(int land, int flag) const;   // R544_EARLY_FLAG_DECL
    void r521EarlyNote(int land, int flag);
    // R431_DROP_PICK
    QStringList dropSet() const;
    int dropMode() const { return m_dropMode; }
    QString planSection() const { return m_planSection; }   // R432_NEXT_SECTION
    bool planRemembered() const { return m_planRemembered; }   // R439_TRACK_MEMORY
    // TRACK_APP_PICKBACK_R705 (Tobias 12-24: "det ikke muligt at resette sine valg tilbage til motoren")
    QString planBy() const;
    QString sectionHis() const { return r707His() ? (m_r707Lent ? m_r707Section : m_forceSection) : r709Saved(); }
    // TRACK_APP_SOLO_R707 (Tobias 12-25: "solo"): a tap on BARS, STROBES, HEADS or LASER - that lamp type alone from the next
    // beat to the end of the section that plays; the same tile (or "") ends it, another tile takes over. The engine goes on
    // deciding the section's own lamps, the plan and the next drop as if nobody had tapped: only what is drawn is the one type
    QStringList soloTypes();
    QStringList soloReady() const;
    // TRACK_APP_SOLO_R712 (Tobias 12-25: "mulighed for at vaelge flere end en type lampe"): a tap turns that type on or off, the
    // others stay. Those that are on share the stage as a cast of the engine's of that size does - one of them is the room's
    // light (r712Carry()), the rest play on top of it. The last one off, and the engine has the room again
    QString solo() const { return m_r707Type.isEmpty() ? QString() : m_r707Type.last(); }
    QStringList soloOn() const;
    QString soloUntil() const { return m_r707Type.isEmpty() ? QString() : m_r707Coming ? m_r707After : m_r707Next; }
    Q_INVOKABLE void soloTap(const QString &type);
    // TRACK_APP_CONTROL_R711: his hand (all of it in trackcontrol.cpp)
    bool controlReady() const;
    QString controlWhy() const;
    QStringList controlTypes() const;
    QStringList controlOn() const;
    QStringList controlHeld() const;
    bool controlShown() const;
    void setControlShown(bool on);
    void controlPhone(bool on);                      // TRACK_APP_CONTROL_PHONE3_R714: a phone has CONTROL up
    bool controlRuns() const;
    int controlDarkBeats() const;
    bool controlDarkDrop() const;
    int controlAgainBars() const;
    bool controlAgainOn() const;
    QVariantList controlAgainMarks() const;
    qreal controlAgainPos() const;
    QVariantMap controlSpot() const;
    bool controlWindOn() const;
    int controlWindBeats() const;
    QString controlWindTo() const;
    qreal controlWindPos() const;
    int controlBallState() const;
    bool controlWaiting() const;
    QString controlWaitFor() const;
    int controlWaitCount() const;
    QStringList controlWaitKeys() const;
    bool controlWaitOnOne() const;
    Q_INVOKABLE void controlPad(const QString &type, bool down, bool quiet = false);         // quiet (R713): held from now, no hit at once
    Q_INVOKABLE void controlDark(bool down);
    bool controlBlinderOn() const;       // TRACK_APP_BLINDER_R745: a finger is on it
    Q_INVOKABLE void controlBlinder(int hand, bool down);    // 1 the desk's finger, 4 a MIDI pad
    bool controlSlowOn() const;          // TRACK_APP_SLOWMO_R742 (trackslowmo.h)
    Q_INVOKABLE void controlSlow(int hand, bool down);       // 1 the desk's finger, 2 the phone's
    Q_INVOKABLE void controlAgain();
    Q_INVOKABLE void controlTouch(int phase, qreal x, qreal y);
    Q_INVOKABLE void controlThrow(qreal x, qreal y, qreal dx, qreal dy, bool fast);
    Q_INVOKABLE void controlWind(bool down);
    Q_INVOKABLE void controlBall();
    Q_INVOKABLE void controlWait();
    Q_INVOKABLE void controlWaitNow();
    Q_INVOKABLE void controlWaitClear();
    // TrackManager's ENERGY waits too: a hand on it is kept, the slider shows what waits, and it falls before the beat is asked for
    bool controlCaughtEnergy(int percent, int live);
    int controlEnergy(int live) const;
    bool controlDue(const QString &state, int beat, int secStart, int *percent, bool *automatic);
    void controlGiveBack();                                  // ALL AUTO: what of CONTROL goes on by itself ends (on the 1), what waits is forgotten
    void controlMidi(const QString &what, bool down);        // a controller: "bars", "dark", "again", "throw-away" ... (no "still held" there)
    void controlKnob(bool vertical, qreal v);                // ... two knobs that are his finger on the surface
    // TRACK_APP_HANDS_R714 (all of it in trackcontrol3.cpp)
    QStringList controlKeys() const;
    QStringList controlKeysOn() const;
    QString controlKey() const;
    QVariantMap controlHands() const;
    QVariantList controlStrings() const;
    QVariantList controlRing() const;
    Q_INVOKABLE void controlKeyTap(const QString &key);
    Q_INVOKABLE void controlChoose(const QString &key);
    Q_INVOKABLE void controlFinger(const QString &key, int finger, int phase, qreal x, qreal y);
    Q_INVOKABLE void controlFingerPath(const QString &key, int finger, const QVariantList &points);
    Q_INVOKABLE void controlTwo(int phase, qreal x1, qreal y1, qreal x2, qreal y2);
    bool controlHandKnob(const QString &what, qreal v);      // a controller's fader: "hand-fire", "hand-two" ...
    // TRACK_APP_MIDNIGHT_R717: his finger on the key: 0 down, 1 still held, 2 up, 3 taken away. TRACK_APP_ONTOP_R717: a state, never a toggle
    QVariantMap controlCount() const;
    bool controlMidnightReady() const;                       // the key can be played (with no deck and no track too)
    Q_INVOKABLE void controlMidnight(int phase);
    bool controlOnTop() const;
    Q_INVOKABLE void setControlOnTop(bool on);
    // TRACK_APP_WHITE_R718: a state; and his finger on the key: 0 down, 1 still held, 2 up, 3 taken away (a tap or a hold: decided here)
    bool controlWhite() const;
    Q_INVOKABLE void setControlWhite(bool on);
    Q_INVOKABLE void controlWhiteKey(int phase);
    /* TRACK_APP_GAMES_R733: PONG, BOMB and DUEL for two phones (trackcontrolgames.h). `who`: a phone's name (trackphoneguest.cpp) */
    Q_INVOKABLE QStringList controlGames() const;            // what can be played here
    Q_INVOKABLE QVariantMap controlGame() const;             // the one that is open or runs, as a page draws it ({}: none)
    Q_INVOKABLE QVariantMap controlGuest() const;            // the QR code of its guests' page
    Q_INVOKABLE void controlGameOpen(const QString &name);   // "": it is over
    Q_INVOKABLE void controlGameGo();
    int controlGameSit(const QString &who);                  // its end: 0 the DJ's, 1 the back, -1 both are taken
    void controlGameDo(const QString &who, qreal x, int act);
    void controlGameLeave(const QString &who);
    // TRACK_APP_CONTROL2_R713 (all of it in trackcontrol2.cpp)
    void controlBy(int hand, int late);                      // whose the next calls are (0 the page, 1 a button, 2 a phone), played so many ms ago
    void controlLetGo();                                     // every finger of that hand is off
    QStringList controlPlaces() const;
    QStringList controlPlacesOn() const;
    int controlTapMs() const;
    QVariantList controlSpots() const;
    QVariantMap controlFigure() const;
    qreal controlFigurePos() const;
    qreal controlLiftAt() const;
    int controlLiftState() const;
    QVariantList controlPours() const;
    int controlCrowdState() const;
    int controlRoofState() const;
    int controlFlipState() const;
    bool controlFlipped() const;
    bool controlRoofHas() const;
    QString controlRunning() const;
    qreal controlBar() const;
    int controlBeatMs() const;
    QString controlNext() const;
    int controlNextBeats() const;
    QString controlHue() const;
    QString controlPartner() const;
    Q_INVOKABLE void controlPlace(const QString &place, bool down, bool quiet = false);
    Q_INVOKABLE void controlPoint(int phase, qreal x, qreal y);
    Q_INVOKABLE int controlSpotKeep(qreal x, qreal y);
    Q_INVOKABLE void controlSpotMove(int n, qreal x, qreal y);
    Q_INVOKABLE void controlSpotDrop(int n);
    Q_INVOKABLE void controlSpotGo(int n, bool on);
    Q_INVOKABLE bool controlDraw(const QVariantList &points, int ms);
    Q_INVOKABLE void controlDrawStop();
    Q_INVOKABLE void controlLift(qreal height, bool down);
    void controlLiftKnob(qreal v);
    QVariantMap controlNextLook() const;                     // TRACK_APP_NEXT_R714
    QVariantMap controlNextAt() const;
    Q_INVOKABLE void controlNextPull(int phase, qreal y);
    void controlNextFader(qreal v);
    Q_INVOKABLE void controlPour(const QString &colour, qreal x, qreal y);
    Q_INVOKABLE void controlPourBack();
    Q_INVOKABLE void controlEnd(const QString &what);        // "AGAIN" "BALL" "CROWD" "ROOF" "SPOT" "DRAW" "LIFT" "FLIP" or "ALL"
    QVariantList controlGoing() const;
    Q_INVOKABLE void controlCrowd(bool on, bool held);
    Q_INVOKABLE void controlRoof(bool on, bool held);
    Q_INVOKABLE void controlFlip(bool on, bool held);
    bool r713Inked() const;                                  // two poured colours stand: the bars are lit whole
    bool m_r727Tile = false;                                 // TRACK_APP_COLOURS_R727: a tile is being tapped, or the colour memory works: an empty set is not his AUTO
    bool r713Pours() const;                                  // CONTROL taps the tiles of a poured colour: not his taste
    // TRACK_APP_CONTROL_R712: BLACKOUT with who holds it. `blackout` is still the state, and writing it a plain on / off
    Q_INVOKABLE void controlBlackout(bool on, bool held);
    void r712BoHold(int hand, bool on);                      // 0 the page, 1 a controller, 2 a phone's CONTROL, 3 a phone's PLAY
    bool r712BoHeld() const { return m_blackout && m_r712BoHands.isEmpty() == false; }
    void r712Undark();                                       // a landing lets go of it
    QSet<int> m_r712BoHands;                                 // who holds it down now (none: it stands)
    QHash<int, qint64> m_r712BoDown;                         // whose finger is down on the key, and when it last said so
    bool m_r712Lands = false;
    QList<QStringList> controlMidiTargets();                 // for MIDI LEARN: { target, name, kind }
    friend class TrackControl;
    TrackControl *m_control = nullptr;
    bool r711Over(quint32 fixture) const;        // TRACK_APP_ONTOP_R717: ... or only this lamp, and the room plays on
    bool r711Over() const;                       // CONTROL has the room: the engine's own flashed pictures step aside
    bool r711Holds(const QString &group) const;  // ... these lamps: no dark mask, no eye picture on top of his light
    bool r728Shares(const QString &group) const; // TRACK_APP_LASERTOP_R728: ... with ON TOP: some of them are his, the others play on
    void r728ButHis(Scene *scene, const QString &group);     // ... an eye picture for all the bars, without his
    void r728EyesBack();                         // ... the bars he has just left
    QHash<quint32, QList<SceneValue> > m_r728ButHis;         // ... what was taken out of it
    qreal r711Rest(const QString &group) const;  // ... and how far down the engine's light on them is
    void r716Dark(const QString &key);       // TRACK_APP_FIX_R716: all the engine has lit on these bars goes out, now
    void r711Mirrors(const QString &group, quint32 aim);
    static bool r711Banned(const QString &colour);
    static QStringList r711Pairs(const QString &colour);
    // TRACK_APP_NEXT_R714 (trackcontrol4.cpp, tracknext.h): the look on the strip is chosen beforehand, with dice of its own
    struct R714Look
    {
        QString hue, other;                      // its colours ("" = one)
        QStringList pool, picks, cast;           // the lamp groups it was chosen among; those it has; all that play in it
        bool lamps = false;                      // the engine's to choose (false: his own set, which stays)
    };
    R714Look m_r714Strip, m_r714Owed;            // the one he sees; the one the beat that takes it has to draw ...
    bool m_r714Drop = false;                       // TRACK_APP_LANDDROP_R726: ... and it is a drop's first beat
    bool m_r714Owes = false;                     // ... which is this beat
    QStringList m_r714Pool;                      // the groups this beat could choose among, in its order, how many of them play ...
    int m_r714Places = 0;
    bool m_r714Open = false;                     // ... and whether NEXT means anything here
    void r714See(const QStringList &priority, int effects, bool open);
    QStringList r714Now() const;
    void r714Whole(R714Look *look) const;
    bool r714Choose(quint32 seed, const QList<QStringList> &seen, R714Look *look) const;
    void r714Take();
    QString r714Colour(const QString &drawn) const;
    void r714Cast(const QStringList &priority, int *effects, bool isBreak, int beat);
    void r714Partner(QString *accent);
    bool r711Caught(const char *call, const QString &text = QString(), int number = 0);      // WAIT FOR: his tap is kept, not done
    QString r707TypeOf(const QString &key) const;                  // a lamp group's tile ("" the Minis: never a solo)
    QSet<QString> r707GroupsOf(const QString &type) const;         // ... and a tile's groups that are on tonight
    QStringList r707Types(bool tonight) const;
    QStringList m_r707Type;              // the tiles that are on, the one tapped last at the end (TRACK_APP_SOLO_R712: was one)
    QStringList m_r712Late;              // ... those of them tapped on in the section's last beat (m_r707Coming)
    QSet<QString> m_r712Room;            // of its lamp groups (m_r707Keys) those that are the room's light: all of them where one type is alone
    void r712Leave(const QString &type, const QString &why);                   // one of several goes, the others stay
    QSet<QString> r712Carry(const QSet<QString> &keys) const;
    QSet<QString> r712Swinging(const QSet<QString> &keys, const QString &state, int beat);     // bars beside other lamps: their mirrors move
    int m_r707Sec = -1;                  // the section it was tapped in: its first beat ...
    QString m_r707State, m_r707Press;    // ... its kind, and the SECTION press held then
    // (Tobias 12-25: a tap must never be for nothing) tapped in the last beat of a section: it is for the one that comes. The
    // manager tells before each beat how many the section has left (0: nothing comes) and what comes after the coming one
    bool m_r707Coming = false;
    int m_r707Left = 0;
    QString m_r707After;
    void r707Ahead(int left, const QString &after) { m_r707Left = left; m_r707After = after; }
    int m_r707Beat = -1;                 // the last beat it was drawn on
    int m_r707Began = -1;                // ... and the first one
    QString m_r707Next;                  // the coming section's kind
    bool m_r707Live = false;             // this beat belongs to it
    bool m_r707On = false;               // the lamps of the last beat drawn were its own alone
    bool m_r707Turn = false;             // this beat it takes the stage, changes lamp, or gives it back
    QSet<QString> m_r707Keys;            // its lamp groups (empty: no SOLO - what follows asks nothing else)
    QSet<QString> m_r707Under;           // the engine's own lamps of the same beat
    QHash<QString, int> m_r707Known;     // the bars' four dark bars after a move from an aim the engine knew: the last of them
    QString m_r707Lead;                  // what the section ran on when it began: it comes back as it was
    QMap<QString, TrackMove> m_r707Moves;
    QHash<QString, quint32> m_r707Motion;
    qreal m_r707DrawnE = -1.0, m_r707DrawnF = -1.0;      // ... and the ENERGY they were drawn at
    bool m_r707New = false;              // this beat begins a section
    bool m_r707Fresh = false;            // it was on when the section began: there is nothing of the section's own to go back to
    // m_forceOn & co. are lent while its beats are drawn: the drawing sees a set of his, the engine's own decisions do not
    bool m_r707Lent = false, m_r707Force = false;
    QStringList m_r707Set;
    int m_r707From = -1, m_r707Form = 0;
    QString m_r707Section;
    void r707Give();                     // ... back to their owner
    void r707Take();                     // ... and lent again
    struct R707Own                       // ... back for as long as something between two beats decides for the engine
    {
        TrackEngine *engine;
        const bool lent;
        explicit R707Own(TrackEngine *e) : engine(e), lent(e->m_r707Lent) { engine->r707Give(); }
        ~R707Own() { if (lent) engine->r707Take(); }
        R707Own(const R707Own &) = delete;
        R707Own &operator=(const R707Own &) = delete;
    };
    bool r707His() const { return m_r707Lent ? m_r707Force : m_forceOn; }      // a set of his runs (not SOLO)
    bool r707Off(const QString &key) const   // a set of his keeps the engine's extras off this lamp - SOLO: off all the others
    { return m_r707Lent ? m_r707Force || m_r707Keys.contains(key) == false : m_forceOn; }
    bool r707Away(const QString &key) const  // the section's own lamp, dark for as long as another is alone
    { return m_r707On && m_r707Keys.contains(key) == false && m_r707Under.contains(key); }
    void r707Top(const QString &state, int beat, int secStart, const QString &nextState, bool sectionChanged);
    void r707Cast(QSet<QString> &castSet, const QString &base);    // tick(): the lamps of this beat ...
    void r707Mask(QSet<QString> &castSet) const;                   // ... and again when his ON, a saved look, a pad had their say
    bool r707Held(const QSet<QString> &keys, int beat, int least); // their mirrors still move in the dark, this many beats or more
    bool r707Swings(const QSet<QString> &keys, const QString &state);    // ... or begin to on this very beat
    bool r707LeadOn();                   // the lamp that is alone is the lead
    QString r707OwnLead(const QStringList &priority, const QString &base, int beat, bool isDrop) const;  // ... whose place it has
    void r707Look(const QString &key, TrackMove &mv, int beat, int secStart, int tier, bool isBuild,
                  qreal rise, bool hold, bool quiet) const;        // ... and carries the room with the music
    bool r707Blank(const QString &key, const TrackFuncInfo &info) const;     // a programme with a black step, for the lamp that is alone
    void r707End(const QString &why);
    void r707Stop(const QString &why);   // the show, the track, LAST TRACK: at once, nothing comes back
    void r707Tell();                     // the page: only when something it shows has changed
    QString m_r707Told;
    // TRACK_APP_HANDBACK_R709 (Tobias 12-25: "at lyset rykker tilbage til engine valg, fremfor at staa paa valget"): what he
    // gives back in the middle of a section is the engine's own from the next beat - its lamps, its lead, its looks
    QString r709Saved() const;           // the section that plays runs on a saved look (never UNDO's): its kind, "" = no
    void r709SavedBack();                // ... given back: the engine's look, colour and character as they stood under it
    void r709SavedTiles();               // ... his hand on the colours: the look plays on in them
    QString m_r709Told;                  // what the page was last told of it
    int m_r709Back = 0;                  // for the next beat: 1 HOLD lets go for it, 2 the roles are cast again, 4 every look too
    bool m_r709HeldOut = false;          // HOLD froze lamps of his own without the heads among them
    QVariantMap m_r709Own;               // the engine's own under the saved look that plays: colour, drop style ...
    QStringList m_r705Plan;              // the engine's own plan under his first tap: ENGINE PICKS puts that one back
    int m_r705FormFor = -1;              // the drop its form was decided for ...
    int m_r705FormFree = 0;              // ... and the form it has when no pick of his is in the way
    int m_r705LitFor = -1;               // the boundary his running set was remembered under (R439), -1 not lit yet
    QMap<QString, QPair<qreal, qreal> > m_r705Taste;   // what it taught (R433): "section/group" -> before (-1 none), after
    bool m_r705Again = false;            // a DJ loop put his lit section back before its flag (R438): the plan is that one again
    void r705Unlit(const QString &section);    // what his set left behind when it lit goes: R439's memory, R433's learning
    bool dropFormHis(int at) const;      // his own picks at this drop (or a set of his that runs): dropFormBlocked()'s, r705FormBack()'s
    void r705Forget(int boundary, const QString &section, qreal fader);    // R439's memory of one section of this track
    void r705GiveBack(int boundary, const QString &section);               // R484: the engine's, and no memory comes back
    void r705FormBack();
    bool r705PickNow(int beat) const;    // TRACK_APP_PICKWAIT_R705: the pick that waits is for the section that begins now
    Q_INVOKABLE void forgetTrackMemory(const QString &title);  // R439_TRACK_MEMORY: empty = all
    Q_INVOKABLE int trackMemoryCount(const QString &title);    // R439_TRACK_MEMORY: picks kept for a title
    QString m_planSection;               // the next section the plan is for
    bool m_forceOn = false;              // this section runs on his set
    QStringList m_forceSet;
    int m_forceFrom = -1;                // R438_LOOP_ACROSS: the beat his section began
    QString m_forceSection;              // ... and what kind it is
    QString m_pressHeld;                 // R475_HELD_PRESS_MEM: the SECTION press held now (the pick's end)
    QString m_pressWas;                  // R479_BUILD_STROBE_3: the music's own section under that press
    QStringList m_dropSet;               // the drop's groups, in the room's order
    int m_dropMode = 0;                  // 0 none, 1 the next drop (plan), 2 this drop
    bool m_dropTouched = false;          // he tapped: the set is his until the drop ends
    int m_dropPlanFor = -1;              // the drop flag the plan was drawn for
    int m_dropPlanBeat = -1;             // the beat the block last ran on
    qreal m_dropPlanFader = -1.0;        // the slider the plan was sized at
    // R439_TRACK_MEMORY: his picks per track - title -> { "<boundary beat>": "section|fader|a+b", "_t": secs }
    QVariantMap m_trackMem;
    bool m_trackMemLoaded = false;
    bool m_planRemembered = false;       // the plan for the next section is his set from last time
    void loadTrackMemory();
    void rememberPick(int boundary, const QString &section, const QStringList &set, qreal fader);
    QStringList recallPick(int boundary, const QString &section, qreal fader);
    quint32 m_dropPlanSeed = 431u;       // the plan's own dice
    // TRACK_APP_PLANHOLDS_R706: a section's own draw of lamps, made while the section before it plays - the page shows it
    // and the section takes it
    struct R706Draw
    {
        QString title, section;
        int at = -1;                     // the beat the section begins on
        quint32 seed = 0;
        QStringList order;               // the drawn order of the lamp types (R401)
        QStringList set;                 // what the page shows
        QStringList picks;               // ... the ones the count has room for, first in line first (no base, no break's washes)
        int effects = 0;                 // m_effects, stepped (one a section)
        int breakExtra = 0;
        int places = 0;                  // the count it begins with
        int form = 0;                    // the drop's form it was drawn with
        bool on = false;                 // the same kind of section goes on: its order and leads stand
        bool hit = false;                // DROP HIT was armed for it
        bool asBreak = false;            // it plays as a break (its flag, or the kick: R192)
        bool barsLead = false, grooveStrobes = false, leadYields = false, alone = false, roof = false, strobes = false;
        bool hatsOut = false;
        bool wild = false;               // the build into an "omvendt" drop: all the slider gives (R488)
        bool grooveAsked = false, aloneAsked = false;    // varietyDraw was asked: its wait moves where the section begins
        int grooveWait = 0, aloneWait = 0;
        bool second = false;             // TRACK_APP_SECONDDROP_R732: the track's second drop, its first one's picture with more on it
    };
    R706Draw m_r706;                     // the next section's, as shown
    R706Draw m_r706Draft;                // planCast()'s last
    R706Draw m_r706Due;                  // its beat has come, the section has not taken it yet (a drop waiting for its kick)
    R706Draw m_r706Now;                  // the running section's (m_r706On)
    bool m_r706On = false;
    int m_r706Start = -1;                // ... and where that began
    int m_r706Step = 0;                  // places over what tick() counts by itself
    bool m_r706StepOwed = false;
    int m_r706Form = 0;                  // the form this drop has run (TrackDropFormId, 0 = classic)
    bool m_r706Free = false;             // ... and it has played out, or the drop has settled: the order is tick()'s again
    bool m_r706Guess = false;            // planGuess(): a section after the next
    bool m_r706Curves = false;           // the kick may overrule the flags (R192: not with his own flags)
    QSet<QString> m_r706Cast;            // the lamp types on stage, for the rests
    quint32 m_r706Salt = 0;              // this play's dice (0 = not drawn yet: trackLoaded)
    // TRACK_APP_TURNOVER_R709: since when the lamp types on stage have stood, and the ones this section turned over to
    QString m_r709Title;                 // the track the two below are of
    QSet<QString> m_r709On;              // on stage now (a break's strobe lamps flash on its hits: not among them)
    int m_r709Since = -1;                // ... since this beat
    QStringList m_r709Picks;             // first in line to the end of the section (empty: it has not turned over)
    qreal r709Step(int band, int beat) const;
    int r709Stood(int beat, qreal fader, bool peak, int secStart, int secEnd) const;
    QStringList r709Swap(const QStringList &priority, int *places, const QString &section, const QString &base, int at,
                         bool breakHere, bool dropHere, bool turns, const QList<QSet<QString>> &notThese) const;
    quint32 r706Seed(int at);
    bool r706Flag(int at, const QString &section, qreal *energy, int *end) const;
    int r706Back(const QString &kind, const QVector<qreal> &sig, const QSet<int> &fp, int beat) const;
    int r706FormAt(int at) const;
    bool r706Wild(int at, qreal fader) const;
    bool r706Broken(qreal fader) const;
    bool r706Stabs(int at, int end, int *jumps);
    R706Draw r706Make(const QString &section, int at, qreal slider, quint32 seed, const QStringList &order);
    // R443_PLAN_LANE
    mutable bool m_planLane = false;
    mutable bool m_planLaneLoaded = false;
    qreal m_planFaderNow = 0.5;          // the slider the plan block last read
    QMap<int, QStringList> m_planRan;    // section start -> what it lit (this track)
    void planRecord(int secStart, const QSet<QString> &lit);
    void planRanReset();
    QString planKindOf(const QString &key) const;
    QString planShortOf(const QString &key) const;
    QVariantList planChips(const QStringList &keys) const;
    QStringList planGuess(const QString &section, int boundary);
    // R484_PL_MEMBERS: his picks for later sections of this play, by the section's flag -
    // boundary beat -> "section|a+b" ("section|" all out, "section|*" ENGINE DECIDES). Not
    // saved: the section's crossing makes it the RIG's touched plan, and what lights is
    // remembered (R439) and learned (R433) there, as a tap in RIG. A new track clears it
    QMap<int, QString> m_planAhead;
    int planAheadKey(int boundary, const QString &section) const;
    int planAheadAt(int boundary, const QString &section, QStringList *set) const;   // 0 none, 1 his, 2 engine
    QStringList planAheadShown(int boundary, const QString &section);
    bool planIsRig(int boundary) const;
    bool planAheadOpen(int boundary) const;
    void planAheadFollow();
    void planAheadLit(int boundary, const QString &section);
    QVariantList planRowsOf(const QStringList &set) const;
    bool m_testTrack = false;            // R450_TEST_TRACK: learns nothing, logs nothing
    // R445_DROP_HIT
    int m_hitKind = 0;
    mutable int m_hitLast = 0;
    bool m_hitDark = false;              // the DARK beats are ours (his BLACKOUT tile is lit for them)
    int m_hitDarkFrom = -1;
    int m_hitFlashBeat = -1;             // the beat the hit's FLASH went on
    bool m_hitStrobeNow = false;         // driveStrobe: this beat is his STROBE landing
    int m_hitStrobeUntil = -1;           // ... and the strobes are on stage to here
    quint32 m_hitDarkSerial = 0;         // R449_DARK_QUIET: which DARK the quiet timer is for
    QStringList m_hitAdded;              // R449_HIT_NOT_DROP: the groups hitCast() put on stage this beat
    void hitStep(int beat, bool isDrop, const QString &nextState, int beatsToNext, qreal bpm);
    void hitCast(int beat, QSet<QString> &castSet);
    void hitUndark();
    void hitReset();
    // R513_LIVE_HIT_ZERO_DECL (r513 brief 2c): ENERGY 0's start scene in the show is an effect, not a stop - an
    // armed DROP HIT stays armed under it, and the drop that lands there goes amok as DROP HIT promises
    bool m_startZero = false;            // the start scene up is ENERGY 0's in the show (setStartScene(true, true))
    bool m_hitZero = false;              // DROP HIT took the room from that start scene; its amok runs from 0
    int m_hitZeroBeat = -1;              // ... from this beat (a landing that never comes lets go after 8 bars)
    qreal hitZeroLevel() const;          // the amok's level for the fader, without hitAmok()'s counting
    // R480_HIT_DECL (Tobias 10-17: "saa gaar det helt amok!") - track_runtime/drophit.inc.cpp
    int m_hitStrobeFrom = -1;            // his burst's first beat (DARK: the beat after the bang)
    int m_hitStrobePlayed = 0;           // ... the beats it has played (a DJ loop counts)
    int m_hitBlinks = 0;                 // FLASH: the white beats still to come
    quint32 m_hitBlinkSerial = 0;
    bool m_hitFlashOwn = false;          // the FLASH WHITE is the hit's, not his finger's
    QHash<QString, qint64> m_hitPads;    // the pads the hit lit, with their "held" stamp
    int m_hitSeenBeat = -1;
    int m_hitStep = 0;                   // 1 on a beat's first tick, 0 on a second one
    int m_hitAmokFrom = -1;              // R480_HIT_AMOK: the landing the amok runs from
    int m_hitAmokPlayed = 0;
    int m_hitAmokFull = 32;              // beats at 100 %, then ENGINE_HIT_GLIDE back to his slider
    bool m_hitAmokOwed = false;          // DARK banged before its kick: the amok waits for it
    bool m_hitOwedLand = false;
    int m_hitOwedLeft = 0;
    qreal m_faderReal = 0.0;             // the slider as it reads, under the hit's amok
    bool hitLights(const QString &key) const;
    bool hitBurstNow(int beat) const;
    // TRACK_APP_MUSIC_R575: the phrase line's redraw by the music (-1 no curves, 0 the same, 1 changed, 2 a big
    // change), the landing's sixteenths on the music's hits, and where in the drop a burst belongs
    int r575PhraseTurn(int beat) const;
    qreal r575Land16Gate(qint64 now) const;
    qreal r575StrobeW(int beat, int dropBar) const;
    int m_r575RedrawBeat = -1000;
    void hitWhite(bool on);
    void hitBurst(int from, int beat);
    qreal hitAmok(int beat, bool lands, bool isDrop);
    void hitAmokEnd();
    // R446_DROP_VARIETY (track_runtime/dropvariety.inc.cpp)
    QStringList m_prevDropSet;           // the last drop's cast where it landed (sorted)
    QString m_prevDropLead;              // ... the rhythm lead it opened with
    QString m_prevDropTitle;             // ... and its track
    QStringList m_thisDropSet;           // the running drop's, moved over when it ends
    QString m_thisDropLead;
    QString m_thisDropTitle;
    QStringList dropPicks(const QStringList &priority, int effects) const;
    void dropVariety(QStringList &priority, int effects, const QString &base, bool strobeFirst);
    void dropRemember(bool isDrop, const QSet<QString> &castSet);
    // R493_INF_DECL (runde 493): the room features - one declaration block per file, each
    // owner writes only below its own marker line (track_runtime/r493_<name>.inc.cpp)
    QString m_trackGenreTag;             // R493 shared: the DJ's rekordbox genre tag ("" none) - set by the groove file
    qreal m_trackSwing = -1.0;           // R493 shared: the track's swing, 0 straight .. 1 full shuffle, -1 unknown
    // R493_DECL_ROOMMAP: A4 room map table (rig_room.json)
    // R493_A4_DECL_ROOMMAP (track_runtime/r493_roommap.inc.cpp): where each lamp hangs, from
    // rig_room.json (the generator writes the table). x 0 left .. 1 right from the DJ, y 0 at
    // the DJ .. 1 the back; a placeholder in address order until the real map comes
    bool roomOf(quint32 fixtureId, qreal *x, qreal *y) const;   // false: the map does not know it
    bool r737Place(quint32 fixtureId, qreal *x, qreal *y) const;       // his measures for a head, the map for the rest (TRACK_APP_LIGHT_R737)
    bool hangsOf(quint32 fixtureId, qreal *x, qreal *y) const;  // TRACK_APP_TRUEROOM_R720: a moving head's measured place (false: x, y as they were)
    QString roomGroupOf(quint32 fixtureId) const;
    QList<quint32> roomDiscoHeads() const;                      // the disco ball's heads (fixture ids)
    QHash<quint32, QList<SceneValue> > r710BallAims() const;    // TRACK_APP_BALLHEADS_R710: ... and their way to it, from his show
    QList<quint32> roomOrder(const QString &group) const;       // a group from the DJ to the back
    bool roomPlaceholder() const;
    void roomHangOrder(QList<quint32> &fixtures) const;         // R493_MAP_DECL: room order when the map knows them all
    bool roomBall(qreal *x, qreal *y) const;                    // the ball's position, when known
    int r493RoomRowOf(quint32 fixtureId) const;
    void roomAnnounce();                                        // sig:room:<status>:<known>:<heads>, once
    bool m_r493RoomLogged = false;
    // R493_DECL_GROOVE: A1 swing, stabs, genre tag, finer onsets
    // R493_A1_DECL (runde 493, A1): swing chases and chord stabs - track_runtime/r493_groove.inc.cpp.
    // Sets the shared m_trackGenreTag / m_trackSwing above; everything else is its own.
    void setTrackGroove(const QString &genre, qreal swing, qreal swing16, qreal swing8,
                        const QVariantList &stabMid);   // TrackManager: the track event's r493 fields
    int stabMid(int beat, int quarter) const;          // 0-15, or -1 without data
    void r493GrooveBeat(int beat, int secStart, qreal fader, bool isDrop, bool isBuild, bool isBreak,
                        bool isCalm, bool hold, bool still, bool preDrop, bool landing, int riffEnd = 0);
    qreal r493SwingDelay(int subSteps, qreal depth) const;
    qreal r493SwingWithin(const QString &key, const TrackMove &mv, qreal within) const;
    bool r493StabWanted() const;
    bool r493StabFrame(qint64 now);
    void r493StabEnd();
    qreal m_r493Swing16 = -1.0;          // the off sixteenths' swing, 0..1, -1 unknown
    qreal m_r493Swing8 = -1.0;           // the off eighths'
    QVector<quint16> m_r493StabMid;      // the mids' stabs per quarter beat (four nibbles)
    QString m_r493SwingTitle;            // the track sig:swing was logged for
    qreal m_r493SwingDepth16 = 0.0;      // this beat's swing on a sixteenth walk (0 = straight)
    qreal m_r493SwingDepth8 = 0.0;       // ... on an eighth walk
    int m_r493SwingSec = -1;
    qint64 m_r493BeatStartMs = -1;       // the beat the decisions were made on
    int m_r493StabQ = 0;                 // this beat's stab quarters (bits 1-3)
    int m_r493StabFired = 0;
    int m_r493StabBeat = 0;
    int m_r493StabSec = -1;
    int m_r493StabSecNow = -1;
    qreal m_r493StabPeak = 0.0;
    QString m_r493StabKey;
    QString m_r493BlinkKey;              // the blink running: group, its two colour scenes, levels, clock
    quint32 m_r493BlinkCol = 0;
    quint32 m_r493BlinkPartner = 0;
    qreal m_r493BlinkColLevel = 1.0;
    qreal m_r493BlinkPartnerLevel = 1.0;
    qreal m_r493BlinkPeak = 0.0;
    qreal m_r493BlinkLen = 100.0;
    qint64 m_r493BlinkFrom = -1;
    // R493_DECL_GENRE: A2 genre profile
    // R493_A2_GENRE_DECL: the track's genre profile (track_runtime/r493_genre.inc.cpp)
    void r493GenreBeat(qreal bpm);
    qreal r493GenreWeight() const;
    int r493GenreTickets(const QString &colour, int n) const;
    qreal r493GenreStrobe(qreal top) const;
    qreal r493GenrePace() const;
    int r493GenreHold(int holdBars) const;
    qreal r493GenreLaser(qreal pLead) const;
    bool r493GenrePercDraw(QRandomGenerator *rng) const;
    int r493GenreEffects(int effects, bool isDrop) const;
    int r493GenreFadePct(int pct) const;
    qreal r493GenreSwingScale() const;   // for the swing chases: 1 as measured, under 1 straighter
    bool m_r493GenreDraw = false;        // the room's own colour draw is under way (drawColour)
    QString m_r493GenreSeen;             // title|tag|swing the profile was read for
    int m_r493Genre = 0;                 // 0 house (neutral), 1 techno, 2 melodic, 3 afro, 4 minimal
    int m_r493GenreConf = 0;             // 0-100: under 50 the profile is neutral
    QString m_r493GenreSrc;              // analysis, tag or both
    // R493_DECL_MELODY: A2 melody wave
    // R493_A2_MELODY_DECL: the wash on the melody's arc in a kickless break (r493_melody.inc.cpp)
    QVector<qreal> r493MelodyArc(int from, int to) const;
    void r493MelodyBeat(int beat, int secStart, int secEnd, bool isBreak, bool quiet);
    qreal r493MelodyBreath(const QString &group, qreal sine) const;
    QVector<qreal> m_r493MelArc;         // the break's level per beat, 0.60-1.00 (empty: the sine)
    int m_r493MelFrom = -1;              // ... from this beat (the section's start)
    int m_r493MelBeat = -1;
    QString m_r493MelTitle;
    bool m_r493MelLogged = false;
    qreal m_r493MelW = 0.0;              // its weight over the sine at this beat's start
    qreal m_r493MelWTo = 0.0;            // ... and at its end (a quarter a beat)
    // R493_DECL_CAMELOT: A2 Camelot transitions
    // R493_A2_CAMELOT_DECL: glide or hold-and-cut by the two keys (r493_camelot.inc.cpp)
    void r493CamelotNextKey(const QString &key);
    void r493CamelotStash();
    void r493CamelotLanded(const QString &key, bool adopted);
    void r493CamelotBeat(int beat, int beatInBar, bool hold, bool isCalm, bool changeColour);
    bool r493CamelotCutNow(int beat) const;
    QString m_r493KeyNow, m_r493KeyNext; // the keys as rekordbox wrote them
    int m_r493CamState = 0;              // 0 -, 1 match, 2 clash holding, 3 cut owed, 4 cut in the mix
    bool m_r493CamDecided = false;       // this mix has been read
    bool m_r493CamDropOwed = false;      // the incoming drop arrived: cut on the bar line
    int m_r493CamMixEnd = -1;
    int m_r493CamCutBeat = -1;           // the beat the cut went in (a hard one)
    QString m_r493CamCut, m_r493CamIncoming;
    QString m_r493CamNext;               // the next colour a clash keeps out of the mix, for the cut
    // R493_DECL_ZOOMSQUEEZE: A3 zoom squeeze in builds
    // R493_A3_ZS_DECL (runde 493, A3): the build's zoom steps on two-bar lines (track_runtime/r493_zoomsqueeze.inc.cpp)
    bool m_r493ZsOn = true;               // the layer on (no UI in this round)
    int m_r493ZsLogged = -1;              // the build (its first beat) sig:zoom-squeeze was written for
    QString m_r493ZsGroup;                // the head group the squeeze drew the zoom for ...
    int m_r493ZsBeat = -1;                // ... on this beat
    int m_r493ZsStep = -1;                // the step it asked for (0 sharpest .. 8 widest)
    bool r493ZoomSqueeze(const QString &key, int beat, int secStart, int beatsToNext,
                         const QString &nextState, qreal energy, int &want);
    bool r493ZoomSqueezing(const QString &key) const;   // A4: the squeeze drew this group's zoom this beat
    // R493_DECL_EASING: A3 soft movement
    // R493_A3_EASE_DECL (runde 493, A3): soft movement on the wash heads (track_runtime/r493_easing.inc.cpp)
    struct R493EaseHead {
        quint32 scene = 0xFFFFFFFFu;      // its hidden Replace scene, TRACK Ease: <group> <fixture id>
        quint32 pan = 0xFFFFFFFFu, tilt = 0xFFFFFFFFu, dimmer = 0xFFFFFFFFu;
        quint32 chaser = 0xFFFFFFFFu;     // the figure whose steps it shapes
        int step = -1;                    // ... and the step
        qreal a[2] = { 0.0, 0.0 }, b[2] = { 0.0, 0.0 };     // pan, tilt: from, to
        qreal m0[2] = { 0.0, 0.0 }, m1[2] = { 0.0, 0.0 };   // the end slopes (0 = from or to rest)
        int out[2] = { -1, -1 };          // last written
        bool on = false;                  // the layer holds the head
        bool easing = false;              // a step is being shaped
    };
    struct R493EfxRamp {
        int w0 = 0, h0 = 0, w1 = 0, h1 = 0;
        qint64 t0 = 0;
        int ms = 0;
        bool returnOnKick = false;
    };
    void r683HeadReturn(int beat, int start, int end, qreal fader);
    struct R493EaseClock { quint32 chaser = 0xFFFFFFFFu; int index = -1; qint64 t0 = 0; qint64 lastPoll = -1; bool known = false; bool layered = false; };
    QMap<QString, R493EaseClock> m_r493EaseClock;     // head group -> its figure step's own clock
    QMap<quint32, R493EaseHead> m_r493Ease;            // wash head (fixture id) -> its layer
    QMap<QString, QList<quint32> > m_r493EaseGroups;   // head group -> its wash heads
    QMap<QString, R493EfxRamp> m_r493EfxRamp;          // head group -> its EFX size easing in
    QSet<quint32> m_r493Yield;            // heads another layer holds (A4's disco ball): no squeeze, no easing
    QTimer m_r493EaseTimer;
    bool m_r493EaseOn = true;             // the layer on (no UI in this round)
    bool m_r493EaseWired = false;
    bool m_r493EaseLogged = false;        // sig:easing:on written for this SHOW ON
    int m_r493EaseSteps = 0;              // figure steps shaped (harness)
    int m_r493EfxGrows = 0;               // EFX figures grown in (harness)
    void r493EnsureEase();
    void r493EaseTick();
    // TRACK_APP_ROOMFIGURES_R712: the wash heads the room knows are aimed in the room (trackheads.h)
    TrackHeads *m_r712Heads = nullptr;
    TrackBlinder *m_r745Blinder = nullptr;       // TRACK_APP_BLINDER_R745
    TrackSlowMo *m_r742Slow = nullptr;   // TRACK_APP_SLOWMO_R742
    QString m_r712Group;                  // their group, empty: this show has none whose every head the room knows
    quint32 m_r712Prog = 0xFFFFFFFFu;     // the aim programme that runs, its step now (x) and the one before (y)
    QPoint m_r712Step;
    qint64 m_r712Last = 0;                // when they were last ours
    qreal m_r712Fader = 0.5;              // the slider they were aimed for last (HOLD and ENERGY 0 keep it)
    int m_r712Round = 0;                  // the beats of the figure's round now
    QString m_r712Told;                   // the picture the trail (crumbs) was told last
    void r712Tell(const QString &what, double width, double height, double dx, double dy, double roundMs);
    struct R712Step { int fader = -1, beat = 0, beats = 2; qreal most = 1.0; };
    mutable QMap<int, R712Step> m_r712Steps;      // an aim programme (and the step it was drawn with): its beats a step and how much of its size it is drawn, for this slider and tempo
    mutable qreal m_r712Most = 1.0;       // ... of the one asked for last
    qreal m_r712Asked[4] = { 0.0, 0.0, 0.0, 0.0 };    // the pace, tier, tempo and round m_r712Round was worked out for, and the figure
    QByteArray m_r712AskedFor;
    void r712Ensure();
    QByteArray r712Aim(const QString &key, quint32 fid, int *prog) const;    // which of ours this position is
    bool r712Drives(const QString &key) const;
    bool r712Tick(const QString &key, quint32 pf, int step, qint64 since, qreal stepMs);
    int r712Beats(const QString &key, const TrackSweep &sw, int width, int height, qreal raw, qreal beatMs);
    int r712StepBeats(quint32 fid, int drawn) const;
    /* TRACK_APP_HEADSHOWS_R729: the heads' own programmes (trackshows.h), over what the engine draws for them */
    struct R729Show
    {
        int id = 0, last = 0;            // what runs (trackshows.h' number), and the last one that did
        int kind = -1, sec = -1;         // the section it was drawn in: 0 a break, 1 a groove, 2 a build, 3 a drop
        int from = 0, until = 0;         // the bar line it begins on, and the phrase line the next one is drawn on
        int cursor = -1, count = -1;     // NEXT, another track: drawn anew
        int beat = -1, drop = -1, landed = -1;       // march: the drop it goes to, and where that landed
        int build = -1, back = -1;       // the drop whose build has been drawn for; what a build that comes back had (R698)
        int ball = -1;                   // the break whose disco ball has been drawn for ...
        bool ballOn = false;             // ... and it got the rings
        double at = 0.0, page0 = 0.0, at0 = 0.0;     // beats since it began (never back in a DJ's loop); its own beat at such a one
        double base = 1.0, stretch = 1.0;            // beats of music to one of its own: as drawn, and with SPEED
        bool told = false;
        QString track;
        // TRACK_APP_PARTY_R731: where in the room it stands (TrackParty::Place), the section that was drawn for, and what the song had there before
        int spot = 1, spotSec = -1;
        int lands = 0;                   // TRACK_APP_CLIMB_R731: the last build's
        int pillar = 0, had = 0, prior = 0;          // TRACK_APP_ROUND_R740: the last one on the pillar; what this build has, and the one before had
        bool still = false;              // TRACK_APP_DRAMA_R732: "one", standing on its place before a big drop ...
        int before = 0;                  // ... and what `last` was: that one is no round of it
        // TRACK_APP_HOP_R733: the beat it was drawn for; the hop on the kick: its teams, the kicks so far, and the beat that was counted
        int line = 0, teams = 2, kicks = 0, kicked = -1;
    };
    R729Show m_r729;
    /* TRACK_APP_ROUND_R740: a build where the light goes round the pillar (trackpillarrun.h, trackpillarrunengine.h) */
    TrackPillarRun m_r742;
    bool r742Runs(int beat) const;       // on this beat
    bool r742May(qreal fader) const;     // may a build have the pillar
    int r742Pick(int drop, bool next, int back) const;          // which of the pillar's builds
    void r742Start(int drop, int left);
    double r742Level(const QString &key, int beat, qreal fader) const;       // what the heads give then (under 0: the engine's)
    qreal r742Under(const QString &key) const;           // ... and the rest
    /* TRACK_APP_COLOURS_R733: the colours go together, also on the way from one to the next (trackcolours.h) */
    mutable QHash<quint32, bool> m_r730Muddy;    // programmes asked about: does a lit lamp fade slowly through a third colour?
    QSet<quint32> m_r730White;           // an animation laser's pictures that write white and do not say so
    QHash<QString, quint32> m_r730Hues;  // ... and the scenes that put the room's colour on the wheel
    QString m_r730Ball;                  // the colour the disco ball is lit in
    bool r730Muddy(const TrackFuncInfo &info) const;
    bool r730Storm() const;              // a storm in white is on
    void r730Whites();
    void r730Start(const QString &group, Function *func);
    void r730NoTail(const QString &slot, quint32 fid);
    void r730Wheel();
    void r730BallColour();
    bool r730WhiteAlone(const QSet<QString> &castSet, const QString &accentGroup, const QString &accentColour) const;
    /* TRACK_APP_TEAMS_R733: two, prop and hop with the colours on AUTO: the room's colour on one team, the look's partner on the other */
    QString m_r730Other;                 // what the second team wears now (empty: one colour)
    QString r730Partner(const QString &key) const;
    quint32 r730Teams(const QString &key, const QString &colour);
    /* TRACK_APP_COLOURRUN_R733: the room's new colour runs from the DJ through the room in a bar (trackrun.h) */
    class TrackRun *m_r730Run = nullptr;
    int m_r730RunBeats = -1, m_r730RunBeat = -1;                 // the beats it has had (-1: none runs), and the last of them
    qint64 m_r730RunMs = -100000;        // the engine's last beat: nothing runs where the show has just begun
    void r730RunBeat(int beat, const QString &was, bool may, bool lands);
    bool r730RunStart(const QString &was);
    void r730RunStop();
    int r733ColourTurn(int beat, int secStart, int secEnd) const;            // the middle of a section: does the music turn here?
    void r733Beside(QStringList &pool, bool cuts) const;
    bool m_r733Whole = false;            // a stab in the partner's colour shows it whole, not a mix of the two
    /* TRACK_APP_DRAMA_R732: the seven heads alone (trackdrama.h): the last bar before some big drops, and some breaks */
    struct R730Drama
    {
        int at = -1;                     // the drop it is drawn for (-1: none)
        int decided = -1;                // the drop the die has been thrown for
        qint64 last = -1;                // when the last one played
        bool gathers = false;            // this beat: the beams come together ...
        bool dark = false;               // ... and every other lamp is out
        bool ball = false;               // TRACK_APP_BALL_R733: his three on the disco ball, the other four ...
        bool pillar = false;             // ... on the pillar, as he aims them there himself; else on the floor before the DJ
        bool alone = false, was = false; // the heads have this break; the one before it was theirs
        int sec = -1;                    // the break that has been drawn for
        QSet<QString> out;               // the groups it holds dark now
        QString track;
    };
    R730Drama m_r730d;
    /* TRACK_APP_SMOOTH_R733: a look that changes inside a section does it where the music turns, and comes through the room (tracksmooth.h) */
    QVector<int> m_r733Cuts;             // the bar lines of this section where the music turns, in order
    QString m_r733For;                   // the section (and ENERGY) they are of
    int m_r733Sec = -1, m_r733End = -1;
    bool m_r733On = false;               // ... and this song has the curves to say so
    void r733Section(int beat, int secStart, int secEnd);
    bool r733Cut(int beat) const { return m_r733On && m_r733Cuts.contains(beat); }       // the music turns on this bar
    int r733Last(int beat) const;        // the last turn (or the section's start) up to this beat ...
    int r733Next(int beat) const;        // ... and the next one after it (or the section's end)
    int r733Count(int beat) const;       // how many there have been
    TrackThrough *m_r733Through = nullptr;
    QHash<QString, QString> m_r733Look;  // group -> what it does, but for its colour
    QStringList m_r733Groups;            // TrackThrough::gain()'s order ...
    QVector<double> m_r733Was;           // ... and his faders as the run began
    bool m_r733Armed = false;            // this beat's look may come through the room
    double m_r733Span = 4.0;
    QString m_r733Said, m_r733Colour;    // (the room's colour a beat ago)
    int m_r733Show = 0;                  // the heads' own programme a beat ago
    QVector<double> r733Faders() const;
    bool r733Free() const;               // nothing has the room that comes at once
    void r733Begin(int beat, int secStart, int secEnd, bool sectionChanged);
    void r733Heads();
    void r733Drawn(const QSet<QString> &castSet, const QSet<QString> &darkGroups, bool stays);
    void r733Strobes(QStringList &priority, int effects, qreal fader) const;   // from 95 % ENERGY the strobe lamps are in every drop
    void r733Watch();                    // between two beats: his faders, his hand
    void r733Stop();
    void r730dDrop(int beat, bool isBuild, bool isDrop, const QString &nextState, int beatsToNext, qreal fader, bool hold, bool quiet, bool next);
    void r730dEnd(const QString &why);
    void r730dBreak(int beat, int secStart, int secEnd, bool isBreak, qreal fader, bool hold, bool quiet, bool next);
    void r730dMask(QSet<QString> &darkGroups, const QSet<QString> &castSet, const QString &hit);
    /* TRACK_APP_THUNDER_R733: the storm in some of the very biggest drops (trackstorm.h) */
    struct R733Storm
    {
        int at = -1, till = -1;          // the drop it is drawn for, and its last beat (-1: none)
        int decided = -1;                // the drop the die has been thrown for ...
        bool was = false;                // ... it got one: not the next one too
        bool on = false;                 // CONTROL's lamps have it (from six beats before the drop)
        QString track;
        bool his = false, landed = false, quiet = false;         // TRACK_APP_HITSTORM_R734: his DROP HIT's; the drop is there; CALM was on already
    };
    R733Storm m_r733;
    bool r734Storm(int beat, int beatInBar, bool isDrop, const QString &nextState, int beatsToNext, bool quiet, bool next);
    void r734Off(const QString &why);    // at once, not on the next beat
    void r733Storm(int beat, bool isBuild, bool isDrop, const QString &nextState, int beatsToNext, int secEnd, qreal fader, bool hold, bool quiet, bool next);
    void r733End(const QString &why);
    int r733Till(int at, int secEnd) const;
    void r730Place(int id, int secStart, int secEnd, int start, int back);
    void r730Opens(int beat, int beatInBar, int secStart, int secEnd, qreal fader);      // TRACK_APP_CLIMB_R731: the climb is out: it goes on as the flower
    /* TRACK_APP_SNAKEWAKE_R731: the snake wakes the strobe lamps (trackwake.h) */
    struct R730Snake
    {
        bool drawn = false, live = false, told = false;      // for this snake; now
        bool dark = false;               // the engine has the lamps in the dark this beat (before a drop)
        double peak = 0.0;               // a lamp's light as the snake's head goes by
        int spot = -1;                   // ... and what the round below was worked out for
        double way = -1.0;
        QString key;
        std::vector<TrackWakePass> round;
        std::vector<double> lit;         // each lamp's glow now: it comes up from the dark wherever the snake is as it begins, never in a step
        qint64 at = -1;
    };
    R730Snake m_r730Snake;
    bool r730SnakeHas(const QString &key) const { return m_r730Snake.live && key == m_r730Snake.key && heldFull(key) == false; }
    void r730SnakeBeat(const QSet<QString> &castSet, qreal fader, bool quiet);
    void r730SnakeCast(QSet<QString> &castSet, const QStringList &eligible);
    void r730SnakeFrame();
    qreal r730SnakeOut(const QString &group, int index) const;
    qreal m_r729Way = 1.0;
    bool m_r729Drop = false;             // the beat before was a drop's
    quint32 m_r729Held = 0xFFFFFFFFu;    // the programme the heads would have run under it
    bool r729On() const;                 // it is what the heads show now
    bool r729Sharp(qreal fader) const;   // ... with the narrowest beam
    quint32 r729Programme(const QString &group) const;       // the programme the group runs, or would run
    void r729Plan(const QSet<QString> &castSet, int beat, int beatInBar, int secStart, int secEnd, bool isDrop, bool isBreak, bool isBuild, int dropBar,
                  bool dropWaiting, qreal fader, bool quiet, bool hold, bool stays, bool next);
    void r729Draw(int beat, int beatInBar, int secStart, int secEnd, int kind, int start, qreal fader);
    void r729Start(int id, int beat, int beatInBar, int from, double base);
    void r729End();
    double r729Page(double at) const;
    void r729Frame();
    QString r729Name() const;
    /* TRACK_APP_KICKWAVE_R731: now and then every kick rolls out through the room from the DJ (trackkickwave.h) */
    struct R730Wave
    {
        bool on = false;                 // it rolls (R507's kick-wave drop has a state of its own, and the same lamps in `lag`)
        QHash<QString, QVector<qreal> > lag;     // the groups it goes through on this beat, and how many beats after the kick each lamp has it
        bool wide = false;               // the strobe lamps and the laser bars too
        int sec = -1, line = -1, cursor = -1;    // the phrase it has been drawn for
        int from = 0, until = 0, last = -1;      // where it rolls; the phrase line of the last one
        int kind = -1;
        QString track;
    };
    R730Wave m_r730Wave;
    QHash<QString, TrackKickWave::Line> m_r730Line;      // what each group's pump was
    bool m_r730Flag = false;             // the song's own flag here is a break's (it may play as a groove): the strobe lamps have its stabs and hits
    bool r730WaveOn(const QString &key) const { return m_r730Wave.lag.contains(key); }
    bool r730WaveLags(const QString &key, QVector<qreal> *lag) const;
    /* TRACK_APP_TURNS_R733: the heads run with the bars' kick-chase, or take turns with them (trackturns.h, trackturnsengine.h) */
    struct R733Turns
    {
        int mode = TrackTurns::None;
        int from = 0, until = 0, sec = -1, last = -1;        // the duel's beats; the end of the last one
        int part = -1;                   // the kick-chase on the bars that has been thrown for
        bool wants = false;              // ... and the heads go with it
        QString track;
    };
    R733Turns m_r733Turns;
    /* TRACK_APP_DUET_R734: the laser bars and the strobe lamps take turns beside the heads (trackduet.h, trackduetengine.h) */
    struct R734Duet
    {
        QString track, bars, strobes;
        int beat = -1, kind = -1, sec = -1;      // the last beat; 0 a break, 1 a groove, 2 a build, 3 a drop
        bool open = false, live = false; // it may run; both of them are on stage
        int duty = 0, from = 0;          // whose turn it is (1 the bars, 2 the strobe lamps), and since when
        int row = 0;                     // how many times running he has had it
        int land = 0, next = -1;         // everything plays up to this beat; the next beat one of them leaves on
        bool lands = false, changed = false, fresh = false, both = true;
        bool runs = false;               // TRACK_APP_STROBES_R740: the fast run through the room may still be there
        QString rests;                   // the one that is dark
        double done[2] = { 0.0, 0.0 };   // beats of the drops each has had, for the shares
        int countBeat = -1, pin = 0;
        int figure = 0, last = 0, line = -1, colours = 0;        // the strobe lamps' (TrackDuet)
        bool takes = false, lit = false, barsLit = false, turned = false, two = false, swells = false, swellDraw = false, kick = false;
        int run = 0;                     // kicks so far, and when the last two were
        qint64 kickMs = -1, wasMs = -1;
        QString rowFor, wears;           // where they hang; the two colours of the scene below
        QVector<int> depth, order, now;
        QVector<double> metres, comes;
        int shown = 0;
        quint32 scene = quint32(-1);
        QVector<QList<SceneValue> > codes[2];
        // TRACK_APP_STROBES_R739: the walk one way (the kick its first lamp had), the run before a drop, and the blinks of a drop's first bars
        bool oneWay = true, rush = false;
        double climb = 0.0, keeps = 1.0; // the least a build's one lamp has now, and what its own pump is of the level it has for that
        bool steps = false;
        int first = -1, walked = -9, inBar = 0, toDrop = 0, burst = 0, burstAt = -1;      // burst: 1 one lamp, 2 all of them
    };
    R734Duet m_r734;
    void r740Burst(int beat, int dropBar, qreal fader, bool stays);
    bool r740Build(int secStart, qreal fader) const;            // the build's last beats have the run
    bool r740Climbs(const QString &group) const;                // the strobe lamps in a build into a drop: they are seen
    int r740Lamp() const;                                       // which lamp of the row the walk is on (-1: none yet)
    int r740Place(int index) const;                             // a lamp's number from the DJ, in the row's order
    bool r740BurstNow() const { return m_r734.burst > 0 && m_r734.takes && m_r734.burstAt == m_curBeat; }
    /* TRACK_APP_STROBES_R738: the strobe lamps breathe in a break (trackbreath.h, trackbreathengine.h) */
    struct R738Breath
    {
        struct One { int lamp = -1, from = 0, rise = 4, fall = 8; bool other = false; };
        QString track;
        int beat = -1, sec = -1, next = 0, lastHit = -100, fades = -1, last = -1, before = -1;
        qint64 beatMs = 0;
        bool runs = false, drawn = false, stabs = false, kicks = false, white = false;
        double end = 1.0e9;              // the beat it has to be over by
        QVector<One> ones;               // the breaths there are now
        QVector<QPair<int, bool> > fresh;        // ... begun on this beat: the lamp, in the other colour
        QVector<double> x, y;
        mutable QVector<double> shown;   // what each lamp has, and when it was asked
        mutable QVector<qint64> at;
        QVector<QString> wears;
        quint32 scene = quint32(-1);
    };
    R738Breath m_r738;
    bool r738Hit(int beat) const;
    bool r738Stabs() const;
    bool r738Low() const;                // under HARMONY's low end, but a strobe lamp a kick may be
    void r738Plan(const QSet<QString> &castSet, const QSet<QString> &darkGroups, int beat, int beatInBar, int secStart, int secEnd, bool isBreak, bool isDrop, bool isBuild,
                  const QString &state, const QString &nextState, qreal fader, bool hold, bool quiet, bool stabs, bool kickHits);
    double r738Lamp(int index) const;
    bool r738Lit() const;
    quint32 r738Colour(const QString &key, const QString &colour, quint32 splitScene);
    /* TRACK_APP_FLOW_R736: a fast kick-chase, for the row that has the light (trackflow.h, trackflowengine.h) */
    struct R736Flow
    {
        QString track;
        bool on = false;
        int from = -1, until = -1;       // its beats
        bool drop = false;               // it came with a drop's 1
        int over = -1, last = -1000;     // it ends on this beat; the last beat one ran
        int beat = -1, kind = -1, sec = -1;
    };
    R736Flow m_r736;
    static bool r736Fast(int figure) { return TrackBars::runs(figure) && figure != TrackBars::Step; }
    bool r736Hole(int beat, int *kicks) const;
    void r736Beat(int beat, int beatInBar, int secStart, int secEnd, bool isDrop, bool isBreak, bool isBuild, int dropBar, qreal fader, bool hold, bool quiet, bool next);
    bool r736Thin() const;               // the laser bars rest: heads that take turns do it in two teams (TRACK_APP_LIGHT_R737)
    int r736Heads(int turn) const;       // the bar the heads' own programme changes on, for this turn of the music ...
    bool r736HeadsTurn(int beat) const;  // ... is it this one; and is it the colour's?
    bool r736ColourTurn(int beat) const;
    /* TRACK_APP_ENSEMBLE_R735: one picture of the room, and everybody asks it (trackensemble.h, trackensembleengine.h) */
    struct R735Room
    {
        QString track, said;
        QVector<double> beats;           // how full the song is, beat for beat; its own full parts
        double full = 1.0, music = -1.0;
        int beat = -1, sec = -1, kind = -1;
        bool on = true;                  // HARMONY, as the light has it: his switch, from the next bar
        bool open = false, isFull = false, pair = false;         // this part: full, a row beside the heads
        bool chase = false, alone = false;       // a kick-chase has the room; the strobe lamps are the only row
        struct Tune { double all = 1.0, room = 1.0, with = 1.0, low = 0.40, lowBars = 1.0, give = 1.0, mini = 0.90, top = 0.95, walk = 1.0; } tune;      // LIVE TUNING's
        QHash<QString, double> gain, raw, level; // what each lamp type has of its level, the level before that and after
        QHash<QString, QVector<float> > seen;
        struct Flow { QVector<float> last, top; QVector<double> sum; QVector<qint64> at; };
        QHash<QString, Flow> flow;       // the light each lamp gave since the last beat, before his faders
        qint64 flowFrom = -1;
        int flowBeat = -1;
        double light = -1.0, fill = 1.0; // what that came to over a bar or so, and how much the lit ones come up for it
    };
    R735Room m_r735;
    mutable bool m_r735Asked = false, m_r735Wanted = true;
    struct R735Ledger                    // TRACK_APP_LEVELSLOG_R735 (trackledger.h): the light's levels through the night, a row a bar
    {
        struct Lamp { int type, universe, address; };
        QTimer *timer = nullptr;
        QVector<Lamp> lamps;
        QVector<int> count;
        QVector<double> light, lit;
        qint64 lampsAt = -1, tickAt = 0, since = 0, wrote = 0, barAt = -100000;
        double ticks = 0.0;              // (each reading counts for the time it stood)
        int beat = -1;
        QString section, rows;
        void clear() { lamps.clear(); ticks = 0.0; rows.clear(); }
    };
    R735Ledger m_r735Ledger;
    int r735Type(const QString &key) const;
    void r735LedgerOn(bool showOn);
    void r735LedgerTick();
    void r735LedgerBar(int beatInBar);
    void r735LedgerRow();
    void r735LedgerWrite();
    double r735Music(int from, int to);
    void r735Decide(int beat, int beatInBar, int secStart, int secEnd, bool isDrop, bool isBreak, bool isBuild, int dropBar, qreal fader, bool hold, bool quiet, bool next);
    bool r735With() const;
    void r735Cast(QSet<QString> &castSet, const QStringList &eligible, const QString &state, qreal fader, bool hold);
    void r735Rest(QSet<QString> &darkGroups, qreal fader) const;
    bool r735Alone(const QString &key) const;
    void r735Look(const QSet<QString> &castSet, const QSet<QString> &darkGroups, int beat, int beatInBar);
    double r735Level(const QString &key, double level, qreal fader);
    void r735Fill(int beat);
    void r735Saw(const QString &group, int index, int count, double out);
    bool r734Open(int beat, qreal fader) const;
    bool r734Row(const QString &key);
    int r734Pin(int beat, int secEnd) const;
    void r734Turn(int duty, int beat, bool land);
    void r734Beat(int beat, int beatInBar, int secStart, int secEnd, bool isDrop, bool isBreak, bool isBuild, int dropBar, int beatsToNext,
                  const QString &nextState, qreal fader, bool hold, bool quiet, bool next);
    void r734Cast(QSet<QString> &castSet, const QStringList &eligible, const QString &state, bool hold);
    void r734Plan(const QSet<QString> &castSet, const QSet<QString> &darkGroups, int beat, int secStart, qreal fader, bool hold, bool next);
    void r734Join();
    void r734Beside();
    bool r734Runs() const;
    bool r734Chased() const;             // ... or the bars have one
    bool r734Rests(const QString &key) const { return key.isEmpty() == false && key == m_r734.rests; }
    bool r734Has(const QString &key) const { return m_r734.takes && key == m_r734.strobes; }
    double r734Lamp(int index, qreal pump) const;
    double r734Head(int index) const;
    quint32 r734Colour(const QString &key, const QString &colour, quint32 splitScene);
    void r734Eyes();
    bool r733Turn(int beat, int secStart, int secEnd) const;
    void r733TurnsPlan(const QSet<QString> &castSet, int beat, int beatInBar, int secStart, int secEnd, bool isDrop, bool isBreak, bool isBuild, int dropBar,
                       const QString &nextState, qreal fader, bool quiet, bool hold, bool stays, bool next);
    void r733TurnsEnd(const QString &why);
    bool m_r733Roof = false;             // TRACK_APP_NET_R733: the bars lie lit across the room
    bool r733Roof(const QSet<QString> &castSet) const;
    qreal r733TurnsAt(const QString &group, qreal pump) const;
    void r730WavePlan(const QSet<QString> &castSet, int beat, int beatInBar, int secStart, int secEnd, bool isDrop, bool isBreak, bool isBuild, int dropBar,
                      const QString &nextState, qreal fader, bool quiet, bool hold, bool stays, bool next);
    bool r730WaveDraw(int beat, int start, int secStart, int secEnd, int kind, const QString &nextState, qreal fader);
    void r730WaveJoin(const QSet<QString> &castSet, const QString &heads, bool isBreak, qreal fader);
    void r730WaveEnd(const QString &why);
    /* TRACK_APP_LIFT_R739: a build that builds, and the heads under a kick-chase (tracklift.h, trackcolumns.h, trackliftengine.h) */
    struct R741Lift
    {
        QString track, key;              // the laser bars
        bool on = false, was = false;    // ... were lit before it
        int sec = -1, from = -1, drop = -1;
        qint64 backMs = -1;              // it ended before its drop: the bars come back over a bar, from this moment ...
        double part = 0.0;               // ... and from this
        double gives = 1.0, gave = 1.0;  // the heads' light, this beat and the one before
    };
    R741Lift m_r741Lift;
    void r741Lift(const QSet<QString> &castSet, int beat, int secStart, bool isBuild, qreal fader, bool quiet, bool hold);
    bool r741Moves(const QString &key) const;
    qreal r741WaveAt(const QString &group, int index, qreal pump);
    struct R741Columns
    {
        QString track;
        bool on = false;                 // they stand, or go down
        bool wants = false, pumps = false, calm = false;
        int part = -1, early = -1;       // the beat this kick-chase began on; one that is about to
        int turn = 0;                    // his NEXTs
        int toldFor = -1;                // the die of a beat that is coming (r736Beat())
        quint32 told = 0;
    };
    R741Columns m_r741;
    bool r741Comes(int beat, int secStart, int secEnd, qreal fader, bool drop);
    void r741Dice(int part);
    bool r741Columns(int beat, int beatInBar, int secStart, int secEnd, int kind, int dropBar, qreal fader, bool next);
    qreal r730WaveAt(const QString &group, int index, qreal pump);       // this lamp's pump now, where the group's is `pump`
    int r712Whole(const QString &key, quint32 aim) const;    // TRACK_APP_WHOLEFIGURE_R712: the beats of one whole round of what they draw now
    void r493EaseRelease(quint32 fid);
    Scene *r493EaseScene(const R493EaseHead &h) const;
    void r493EaseEfxStart(const QString &group, Function *func, int width, int height, uint ms);
    bool r493EaseEfxSize(const QString &group, Function *func, int width, int height);
    void r493YieldHeads(const QSet<quint32> &fixtureIds);   // A4: heads it holds now (empty: none)
    bool r493EaseHolds(quint32 fixtureId) const;            // A4: the ease layer holds this head's pan/tilt
    // R493_DECL_DISCOBALL: A4 disco ball moment
    // R493_A4_DECL_DISCOBALL (track_runtime/r493_discoball.inc.cpp)
    int m_r493DiscoSec = -1;             // the break (its first beat) the moment was drawn for
    QString m_r493DiscoTitle;            // ... in this track
    int m_r493DiscoWait = 0;             // varietyDraw's wait
    int m_r493DiscoPhase = 0;            // 0 off, 1 travelling dark, 2 lit, 3 home under the dark mask
    int m_r493DiscoFrom = -1;            // the beat the phase began
    int m_r493DiscoKick = 0;             // kick beats in a row
    int m_r493DiscoKickBeat = -1;
    QString m_r493DiscoGroup;            // the heads' group
    QList<quint32> m_r493DiscoFx;        // the heads
    quint32 m_r493DiscoLook = 0xFFFFFFFFu;   // hidden scene: aim, sharp beam, colour (flashed)
    quint32 m_r493DiscoDark = 0xFFFFFFFFu;   // hidden scene: their intensity at nought (flashed)
    int m_r493DiscoAttr = -1;            // the look's intensity override
    qreal m_r493DiscoTarget = 0.0;       // the beam's level (ENERGY)
    qreal m_r493DiscoRamp = 0.0;         // its swell, 0..1
    int m_r493DiscoGen = 0;              // cancels a swell or a dark timer
    bool r493Kickless(int from, int beats, int allowed) const;
    bool r493HisPicks() const;
    bool r493HisTakes() const;           // R494_DECL_HIS_TAKES: his picks that END a ball/roof (not a BLACKOUT/FLASH tap)
    int r493DiscoTravel() const;
    bool r493DiscoHolds(quint32 fixtureId) const;               // for A3: the ball has this head
    qreal r493DiscoGain(const QString &group) const;
    Scene *r493DiscoSceneNamed(const QString &name);
    bool r493DiscoBuild(const QString &group, const QList<quint32> &heads);
    void r493DiscoLevel();
    void r493DiscoSwell(int gen);
    void r493DiscoHome(int beat, const QString &why);
    void r493DiscoReset(bool soft);
    void r493DiscoBeat(const QSet<QString> &castSet, const QString &state, int beat, int secStart, int secEnd,
                       int beatsToNext, qreal fader, qreal kick, bool hold, bool isCalm, bool still, bool silent);
    // R493_DECL_LASERROOF: A4 laser roof
    // R493_A4_DECL_LASERROOF (track_runtime/r493_laserroof.inc.cpp)
    bool m_r493RoofOn = false;           // the laser roof stands
    int m_r493RoofSec = -1;              // the break (its first beat) it was drawn for
    QString m_r493RoofTitle;
    int m_r493RoofWait = 0;              // varietyDraw's wait
    int m_r493RoofFrom = -1;             // its first beat
    int m_r493RoofKick = 0;              // kick beats in a row
    int m_r493RoofKickBeat = -1;
    QString m_r493RoofBars;              // the bars
    QString m_r493RoofA, m_r493RoofB;    // the wave's colours (B empty: one colour, no wave)
    int m_r493RoofPeriod = 16;           // beats from wave to wave
    int m_r493RoofStep = 2;              // beats a bar inside a wave
    quint32 m_r493RoofMask = 0;          // the bars in B now (bit = g.fixtures index)
    QList<quint32> m_r493RoofOrder;      // the bars from the DJ to the back (roomOrder)
    QHash<QString, quint32> m_r493RoofScenes;   // the wave's colour scenes
    bool r493HazeOn() const;
    bool r493RoofStill() const;
    void r493RoofEnd(const QString &why);
    void r493RoofReset();
    qreal r493RoomLevel(const QString &key, qreal groupLevel, bool still) const;
    quint32 r493RoofColour(const QString &key, int beat);
    void r493RoofBeat(QSet<QString> &castSet, const QStringList &eligible, const QString &state, int beat,
                      int secStart, int secEnd, qreal fader, qreal kick, bool hold, bool isCalm, bool still,
                      bool silent);
    // R497_INF_DECL (runde 497): one declaration block per file, each owner writes only
    // below its own marker line (track_runtime/r497_<name>.inc.cpp)
    // R497_DECL_BLOOM: A1 centre-out bloom
    // R497_A1_BLOOM_DECL (runde 497, A1): the wash opens from the centre on a bloom drop's first
    // beat, and collapses into it the beat before - track_runtime/r497_bloom.inc.cpp
    QString r497BloomWash() const;
    bool r497BloomRingsOf(const QString &key, QVector<int> *ring, int *rings) const;
    bool r497BloomReady() const;                // dropFormDecide: the map knows the wash whole
    bool r497BloomFree(const QString &key) const;
    bool r497BloomArm(int mode, int beat);
    bool r497BloomLand(int beat);               // the drop forms' landing: the bloom's beat
    void r497BloomBeat(int beat, bool isDrop, const QString &nextState, int beatsToNext, qreal fader,
                       bool hold, bool isCalm, bool still);   // tick(): the collapse's beat
    bool r497BloomScenes();                     // the rings' masks for this beat's colour
    Scene *r497BloomScene(quint32 id, const QString &name);
    void r497BloomStart();                      // tick(), the beat drawn: the first frame
    bool r497BloomFrame(qint64 now);            // the pulse timer and reapplyLevels: the rings now
    void r497BloomStop();
    int m_r497BloomMode = 0;                    // 0 none, 1 the collapse, 2 the bloom
    int m_r497BloomBeat = -1;                   // the beat it runs in
    qint64 m_r497BloomMs = -1;                  // ... that beat's start, once tick() has drawn it
    QString m_r497BloomKey;                     // the wash
    QVector<int> m_r497BloomRing;               // lamp -> ring, 0 the centre
    int m_r497BloomRings = 0;
    int m_r497CollapseFor = -1;                 // the drop the collapse ran for (once)
    bool m_r497BloomLogged = false;             // its sig: line written
    int m_r497BloomPrepFor = -1;                // the drop its masks were made ahead for
    QVector<quint32> m_r497BloomDark;           // per ring: the dark mask ...
    QVector<quint32> m_r497BloomLit;            // ... and the lit one (hidden scenes, flashed)
    QVector<int> m_r497BloomShown;              // per ring: 0 neither flashed, 1 dark, 2 lit
    QString m_r497BloomCache;                   // the wash and colour scene the masks were made for
    // R497_DECL_ROLL: A1 builds follow the drum roll
    // R497_A1_ROLL_DECL (runde 497, A1): the build's rate never past its measured roll -
    // track_runtime/r497_roll.inc.cpp
    int r497RollMeasure(int barStart) const;    // 4, 8, 16, or -1 no clear roll
    void r497RollBeat(int beat, int beatInBar, bool isBuild, bool isDrop, const QString &nextState,
                      int beatsToNext, bool hold, bool isCalm, bool still);
    int r497RollChop(int chop) const;           // the stabs
    void r497RollMove(TrackMove &mv, const TrackGroup &g) const;   // the walks
    int r497RollStrobe(int want, int rates) const;                 // the strobe riser
    // R521_ROLL32_DECL (runde 521, ROLL32): BLT's off-32nds (onset32) - the build's roll follows 32nds
    // where the music plays them (track_runtime/r497_roll.inc.cpp), and no engine chop under 70 %
    void setTrackOn32(const QVariantList &onset32);   // TrackManager: the track event's onset32
    int on32(int beat, int k) const;                  // 0-15: the off-32nd after sixteenth k, -1 without data
    bool r521Roll32(int barStart) const;              // the bar's sixteenth roll plays the off-32nds too
    int r521Roll32Chop(int chop, qreal fader, int toDrop, bool loop) const;   // the stabs: 4 = 32nds
    QVector<quint16> m_r521On32;                      // the off-32nds per beat (four nibbles)
    static constexpr qreal R521_CHOP_MIN = 0.70;      // Tobias 10-31: engine chops only from 70 % ENERGY
    int m_r497RollTier = -1;                    // this bar's roll, -1 none: today's ramp
    int m_r497RollBar = -1;                     // the bar it was read for
    int m_r497RollLogged = -1;                  // the roll last logged in this build
    QString m_r497RollTitle;
    // R497_DECL_CURTAIN: A2 the mix as a curtain
    // R497_A2_CURTAIN_DECL: the mix as a curtain across the room (track_runtime/r497_curtain.inc.cpp)
    bool m_r497CurtainOn = false;        // the glide shows as a curtain now
    int m_r497CurtainK = 0;              // heads in the new track's colour, counted from the right
    int m_r497CurtainMoved = -1;         // the beat the border last moved on
    QString m_r497CurtainKey;            // the group it runs on (the glide's base)
    QList<quint32> m_r497CurtainOrder;   // its heads from left to right (roomHangOrder)
    QHash<QString, quint32> m_r497CurtainScenes;   // "group|a|b|mask" -> hidden colour scene
    QString r497CurtainMayRun(const QString &key, QList<quint32> *order) const;
    void r497CurtainOff(const QString &why);
    void r497CurtainBeat(int beat, int beatInBar, bool frozen);
    quint32 r497CurtainScene(const QString &key, quint32 fa, quint32 fb, const QSet<quint32> &inB);
    bool r497CurtainGlide(const QString &key, quint32 fa, quint32 fb, qreal lvl);
    quint32 r497CurtainColour(const QString &key, const QString &colour);
    // R497_DECL_TAPS: A3 BLACKOUT taps
    // R497_A3_TAPS_DECL: his BLACKOUT taps learned, ghost holes from 80 % (track_runtime/r497_taps.inc.cpp)
    void r497TapLoad();
    void r497TapSave(bool force);
    void r497TapEdge(bool on);           // setBlackout: his tap, learned - the ghost stops at once
    void r497TapBeat(int beat, int bucket, int beatInBar, int dropBar, int beatsToNext, bool dropNext, bool open);
    void r497TapChop(qint64 now, bool &inStab, qint64 &next) const;   // slotChopTimer: the holes
    bool r497TapHush() const;            // his picks and the safeties: no hole
    qreal r497TapRate(int bucket, int ebin) const;   // his taps per 8 bars there
    bool m_r497TapLoaded = false;
    bool m_r497TapDirty = false;
    QVector<qreal> m_r497TapSlot;        // the sixteenth of the bar his taps start on (16)
    QVector<qreal> m_r497TapLen;         // how long, in sixteenths of a beat (16)
    QVector<qreal> m_r497TapTaps;        // taps per section x slider band (4 x 3)
    QVector<qreal> m_r497TapBeats;       // ... and the beats he was at the pad there
    QVector<qreal> m_r497TapBurst;       // his bursts of 1, 2, 3, 4 taps
    QList<QPair<qint64, qint64>> m_r497TapPlan;   // this beat's ghost holes (clock ms)
    qint64 m_r497TapPlanBeat = -1;       // ... planned on this beat start
    qint64 m_r497TapOnMs = -1;           // his tap down, being learned
    int m_r497TapOnSlot = 0;
    int m_r497TapOnBucket = -1;
    int m_r497TapOnEbin = -1;
    qint64 m_r497TapLastMs = -1;         // his last BLACKOUT edge (or STUTTER beat)
    qint64 m_r497TapHisMs = -1;          // his own burst, counted
    int m_r497TapHisN = 0;
    bool m_r497TapHisHigh = false;
    int m_r497TapBucket = -1;            // this beat: 0 drop, 1 break, 2 groove, 3 build, 4 intro/outro
    int m_r497TapBarBeat = 0;
    int m_r497TapBeatNo = -1;
    int m_r497TapCounted = -1;
    int m_r497TapChopBeat = -1;          // the last beat the room was closed to a hole
    int m_r497TapLearned = 0;            // taps learned tonight
    qint64 m_r497TapLogMs = -1;
    qint64 m_r497TapSaveMs = -1;
    qreal m_r497TapCredit = 0.0;         // towards the next burst
    qreal m_r497TapGap = -1.0;
    int m_r497TapLeft = 0;               // holes the burst still owes
    int m_r497TapWin = 0;                // beats left in its two bars
    bool m_r497TapFirst = false;
    qint64 m_r497TapFreeMs = -1;         // no dark before this (half a beat after the last light back)
    int m_r497TapGhosts = 0;
    // R497_DECL_MELODYHEADS: A4 heads follow the melody
    // R498_DECL_RUSH: the room rush (track_runtime/r498_rush.inc.cpp, R498_INF_DECL)
    // R498_R_DECL (runde 498, agent R): the room rush - a fast wave through the room over the wash
    // and the strobes, four directions, its speed on ENERGY (track_runtime/r498_rush.inc.cpp)
    bool r498RushMapped(const QString &key) const;      // a group the map knows whole
    QString r498RushWash() const;                       // the wash it runs on ("" none: no rush)
    QString r498RushStrobes() const;                    // the strobe bank ("" none: the wash alone)
    bool r498RushReady() const;                         // dropFormDecide: the map knows the wash whole
    bool r498RushFree() const;                          // his picks and the room's other owners: no rush
    bool r498RushStrobesFree(qreal fader) const;        // the strobes may join
    bool r498RushLand(int beat);                        // the drop forms' landing: the rush drop's first beat
    void r498RushBeat(int beat, bool isDrop, bool isBuild, const QString &nextState, int beatsToNext,
                      int dropBar, int beatInBar, qreal fader, bool hold, bool isCalm, bool still);
    void r498RushLamps();                               // the lamps: the wash, then the strobe bank
    bool r498RushGo(int beat, int beats, int why, bool toDj, qreal fader, bool isDrop);
    void r498RushPhases();                              // each lamp's place on the direction, 0..1
    bool r498RushMasks(bool isDrop);                    // the lamps' lit / dark masks for this beat's colours
    void r498RushStart();                               // tick(), the beat drawn: the first frame
    void r498RushStrobe(int beat, bool quiet, bool affordable, bool burst);   // driveStrobe: the strobes join, one burst
    bool r498RushFrame(qint64 now);                     // the pulse timer and reapplyLevels: the front now
    void r498RushStop();
    int m_r498RushState = 0;                    // 0 none, 2 a rush running
    int m_r498RushFrom = -1;                    // the beat it started on
    int m_r498RushBeats = 0;                    // its sweep, in beats (4, 2, 1)
    int m_r498RushBeatNow = -1;                 // the beat it is in
    qint64 m_r498RushMs = -1;                   // ... that beat's start, once tick() has drawn it
    int m_r498RushDir = -1;                     // 0 loop, 1 to-dj, 2 from-dj, 3 across
    int m_r498RushLastDir = -1;                 // never the same direction twice running
    bool m_r498RushRight = false;               // across: from the right this time
    int m_r498RushWhy = 0;                      // 0 the drop form, 1 the build, 2 a phrase turn
    qreal m_r498RushFader = 0.0;                // the slider it started at
    bool m_r498RushIsDrop = false;              // it started in a drop (white may be the partner)
    bool m_r498RushWithStrobes = false;         // the strobes joined (one burst spent)
    bool m_r498RushStrobeAsked = false;
    int m_r498RushCount = 0;                    // rushes so far: every other one in the partner colour
    QVector<quint32> m_r498RushFx;              // the lamps: the wash, then the strobes
    QVector<bool> m_r498RushIsStrobe;
    QVector<qreal> m_r498RushPhase;             // -1: not in this rush
    QVector<quint32> m_r498RushLit;             // per lamp: its lit mask - the colour (hidden scene, flashed) ...
    QVector<quint32> m_r498RushDim;             // ... its dimmer, full, carrying the level ...
    QVector<quint32> m_r498RushDark;            // ... and a strobe's dark one
    QVector<int> m_r498RushShown;               // per lamp: 0 neither flashed, 1 dark, 2 lit
    QString m_r498RushCache;                    // the groups and colour scenes the masks were made for
    QString m_r498RushWashKey;
    QString m_r498RushStrobeKey;
    int m_r498RushFormAt = -1;                  // the rush drop's landing beat
    QString m_r498RushTitle;
    int m_r498RushBuildFor = -1;                // the drop a build rush ran for (once)
    int m_r498RushPhraseAt = -100000;           // the last phrase rush (at most one in 32 bars)
    // R497_A4_DECL (runde 497, A4): the Shark heads' figure follows the melody in kickless breaks
    struct R497MhState
    {
        bool on = false;                 // the arc leads this group on this beat
        int sign = 0;                    // the tilt way that lifts off straight down (+1/-1), 0 unread
        qreal k = 1.0, kTo = 1.0;        // the figure's size factor at this beat's start / end
        qreal off = 0.0, offTo = 0.0;    // the centre's tilt offset (EFX y units), the same
        qreal appliedK = 1.0;            // what applySweep() was handed last
        qreal appliedOff = 0.0;
        qreal writtenOff = 0.0;          // what the EFX's centre carries of ours
    };
    QMap<QString, R497MhState> m_r497Mh;   // per wash-head group (r493EnsureEase's)
    int m_r497MhBeat = -1;
    int m_r497MhSec = -1;
    QString m_r497MhTitle;
    bool m_r497MhLogged = false;         // sig:melody-heads:on said in this section
    bool m_r497MhShown = false;          // ... and its off still owed
    int r497MelodyHeadsSign(const QString &group) const;
    void r497MelodyHeadsBeat(int beat, int secStart, bool isBreak, bool hold, bool quiet);
    qreal r497MelodyHeadsShape(const QString &group, Function *func, const TrackSweep &sw, int &width, int &height);
    void r497MelodyHeadsY(const QString &group, Function *func, const TrackSweep &sw);
    // TRACK_APP_HEADSLIFT_R613: over 80 % on the slider the heads' figure rides higher - the lift it wants now
    // (EFX y units, signed the way that lifts) and the lift on the EFX (walks a unit a beat)
    qreal r613LiftFor(const QString &group, const TrackSweep &sw) const;
    // TRACK_APP_GLITCH_R614 (Tobias 11-15, mockup approved): a hidden joke mode - the show "breaks" on purpose,
    // worse the longer it runs (across the whole night). Armed only by a long-press hidden in SETTINGS, toggled by
    // him alone, survives SHOW OFF and a restart, cleared only by his gesture. A pure output layer: freeze/blackout
    // flicker (held frames / zeroed dimmers), wrong colours and wrong head aims - all put back clean when it is off.
    bool glitch() const { return m_glitch; }
    Q_INVOKABLE void setGlitch(bool on);
    void r614Load();
    qreal r614Severity() const;
    bool r614GlitchHold(int beat);
    void r614GlitchMess(int beat);
    void r614GlitchRestore();
    void r613LiftStep(const QString &group, Function *func, const TrackSweep &sw, qreal want);
    QHash<QString, qreal> m_r613Lift;
    // TRACK_APP_GLITCH_R614
    bool m_glitch = false;
    bool m_glitchLoaded = false;
    int m_glitchBeat = -1;
    qint64 m_glitchSince = 0;             // epoch ms when armed (persisted) - the night-long ramp
    qint64 m_glitchHoldMs = -1;           // m_clock.elapsed() a freeze/blackout window runs to
    bool m_glitchHoldBlack = false;       // the window is a blackout (restore levels on end)
    QHash<QString, quint32> m_glitchColOld;   // group -> colour fid to put back next beat / on off
    QHash<QString, quint32> m_glitchPosOld;   // group -> head aim fid to put back next beat / on off
    QHash<QString, int> m_r613Sign;      // the way that lifts, fixed per figure (the aims sit round straight down)
    // R488_DX_DECL: the drop forms (track_runtime/dropforms.inc.cpp, runde 488)
    int m_formPlan = 0;                  // the form decided for the coming drop flag
    int m_formPlanFor = -1;              // ... that flag
    QString m_formPlanTitle;             // ... in this track
    qreal m_formPlanScore = 0.0;
    bool m_formPlanHit = false;          // ... with his DROP HIT armed
    int m_formNow = 0;                   // the form on stage in this drop (0 = the classic drop)
    int m_formFrom = -1;                 // its landing
    int m_formUntil = -1;                // its last beat
    int m_formLast = 0;                  // the last drop's form: never the same special twice
    int m_formDrops = 0;                 // drops landed in this track
    QString m_formTrack;
    int m_formLandBeat = -1;
    bool m_formWhite = false;            // strob-storm: white this drop
    bool m_formSingle = false;           // strob-storm: whole bars at the stop this drop (R489_EX_MEMBERS)
    bool m_formStormBars = false;        // strob-storm: the show has the storm programmes
    int m_formSideBeats = 2;             // side-mod-side: beats a side
    bool m_formWild = false;             // omvendt: this beat is in the build's wild bars
    int m_formWildFor = -1;
    qreal m_formWildProg = 0.0;          // ... the build's prog where they began
    qreal m_formWildFrac = 0.0;          // ... and how far in
    int m_riseStage = 0;                 // rejsen-op: 0 off, 1 dark, 2 down, 3 rising, 4/5 home in the dark
    int m_riseUnits = 0;
    int m_riseMs = 0;
    int m_riseBeats = 32;
    qint64 m_riseStartMs = -1;
    int m_riseBeat = -1;
    QString m_riseGroup;
    bool dropFormBlocked(int at) const;
    QString dropFormBars() const;
    QString dropFormStrobes() const;
    int dropFormDecide(int at, qreal fader, qreal bpm, int beat);
    void dropFormReset(bool newTrack);
    void dropFormEnd(const QString &why);
    void dropFormBeat(int beat, int secStart, int secEnd, const QString &nextState, bool isDrop,
                      bool isBuild, int dropBar, int beatInBar, qreal fader, bool hold, bool isCalm,
                      bool still, qreal bpm, qreal prog, bool forceNext);
    bool dropFormOwns(const QString &key) const;
    void dropFormMove(const QString &key, TrackMove &mv, int dropBar, qreal fader, const QString &base) const;
    void dropFormPulse(const QString &key, TrackMove &mv, const QString &base) const;
    bool dropFormNative(const QString &key) const;
    quint32 dropFormProgramme(const QString &key, const QString &colour, bool isDrop) const;
    int dropFormDivision(bool single) const;
    QString dropFormColour(const QString &key, const QString &colour) const;
    qreal dropFormLevel(const QString &key, const QString &base, int dropBar, int beatInBar) const;
    void dropFormBreathDark(QSet<QString> &darkGroups, const QSet<QString> &castSet, const QString &base,
                            int dropBar, int beatInBar) const;
    bool dropFormCalm() const;
    bool dropFormCalmLanding(bool isDrop, int secStart) const;
    bool dropFormFullBuild(int beat) const;
    bool dropFormHalfTime() const;
    bool dropFormHoldsColour(bool isDrop, int secStart) const;
    void dropFormCast(QStringList &priority) const;
    bool dropFormRises() const;
    QString dropFormEvent() const;
    int dropFormSide(const QString &group, int part) const;
    QVector<qreal> dropFormMask(const QString &group, const TrackMove &move, int step) const;
    quint32 dropFormRiseScene(const QString &key, quint32 home, int units);
    void dropFormRiseDark(const QString &key, QSet<QString> &darkGroups);
    qreal dropFormRiseLeft() const;
    bool dropFormRiseAim(const QString &key, QSet<QString> &darkGroups, bool inCast, bool isDrop,
                         bool dropWaiting, int beat, int dropBar, int beatInBar, int secStart,
                         qreal fader, bool isCalm, bool still);
    void dropFormRiseFader(qreal fader);
    static int dropFormRiseAllowed(qreal energy);                                    // R490_FX_RISE_DECL
    bool dropFormRiseSafe(const QString &key, quint32 held, qreal fader) const;
    quint32 dropFormSideColour(const QString &key, const QString &colour, int bar);
    bool dropFormRiseHolds(const QString &key) const;
    bool m_formKickFill = false;         // kick-chase: the fill (from 80 %), else the 3-eye packet
    quint32 m_formKickFid = 0xFFFFFFFFu;  // ... the programme last started on a kick (Function::invalidId())
    int m_formKickBeat = -1;             // ... the beat it last decided on
    int m_formKickLast = -10;            // ... the last beat with a kick (a launch)
    bool m_formKickLaunch = false;       // ... this beat launched
    int m_formKickKind = -1;             // ... 0 fill, 1 packet, 2/3 the same back, 4/5 the step
    bool m_formKickStep = false;         // ... R489_EX_STEP_MEMBERS: one bar a kick (80-90 %)
    int m_formKickStepNo = 0;            // ... the step's kicks so far this way
    bool dropFormKickReady() const;
    quint32 dropFormKick(const QString &key, const QString &colour, qreal kick, int beat, int dropBar);
    bool dropFormKickWait(const QString &key, quint32 mf, const Function *func) const;
    int dropFormKickDivision(quint32 mf) const;
    bool dropFormHomeOnly(const QString &key) const;
    // R483_NEXT_DECL (Tobias 10-20, "3": 57 of 263 NEXT within 4 s of the one before - the
    // staff flipping through). The looks NEXT threw away in this section, last four: not again
    QString m_nextRejState;                          // the section kind they were thrown away in
    QString m_nextRejTitle;                          // ... and the track
    QList<QStringList> m_nextRejCasts;               // their casts (sorted)
    QStringList m_nextRejColours;                    // their colours (the AUTO draw's, not his)
    QHash<QString, QList<int>> m_nextRejPatterns;    // group -> generated patterns thrown away
    QHash<QString, QStringList> m_nextRejFamilies;   // group -> programme families thrown away
    QStringList m_nextSkipped;                       // what the last NEXT's draw stepped round (sig:look-skip)
    bool m_nextFiled = false;                        // R485_A5_NEXT_ONCE_MEM: this look is filed - no beat took the NEXT yet
    void nextRemember();
    void nextForget();
    bool nextVariety(QStringList &priority, int effects, const QString &base, bool strobeFirst);
private:
    bool m_bigDrop = false;              // R357_KICK_BACK: this drop arrived big
    int m_kickBackLast = -100;
    mutable QHash<QString, qreal> m_colourTaste;   // R357_TASTE: learned from the colour tiles
    mutable bool m_tasteLoaded = false;
    // R433_SECTION_TASTE: learned from his picks in RIG, "section/group" -> weight
    mutable QHash<QString, qreal> m_sectionTaste;
    mutable bool m_sectionTasteLoaded = false;
    QStringList m_planOriginal;          // the engine's plan as it stood at his first tap
    // R479_HOLD_PICK_H (night review 10-17): his pick crossed its boundary, not yet on stage
    // (HOLD/CALM) - its boundary and the engine's plan, for the memory and the taste
    int m_pickOwedFor = -1;
    QStringList m_pickOwedPlan;
    qreal sectionTaste(const QString &section, const QString &key) const;
    bool tasteOut(const QString &section, const QString &key) const;
    int tasteWeight(const QString &section, const QString &key, int weight) const;
    void tasteLast(const QString &section, QStringList &order) const;
    void learnSection(const QString &section, const QStringList &plan, const QStringList &his);
    /* TRACK_APP_TASTE_R743: the thumbs weigh what the engine draws itself (tracktaste.h, tracktasteengine.h) */
    double r743Taste(const char *kind, const char *name) const;
    int r743Weighs(const char *kind, const char *name, int weight) const;
    static QByteArray r743Bar(int what);
    QList<QPair<QString, QString> > r743Stage() const;          // what is lit: its key, its lamp group
    QMap<QString, double> r743Vote(int verdict, const QString &group = QString(), bool next = false);
    void r743Load() const;
    void r743Save() const;
    void r743Undo();
    void r743Night();
    void r743Reset();
    mutable QMap<QString, TrackTaste> m_r743Votes;
    mutable bool m_r743Loaded = false;
    QList<QPair<QString, QString> > m_r743Point;                // as the finger landed
    QMap<QString, double> m_r743Next;    // what the last NEXT took (UNDO)
    QSet<QString> m_r743Dark;            // the groups that are dark on this beat
    void decaySectionTaste();            // R435_TASTE_DECAY: once a night, toward neutral
    void decayColourTaste();             // TRACK_APP_COLTASTE_R578
    // R435_CRUMBS: the crash trail (Documents/QLC+/crumbs-current.txt)
    QFile m_crumbs;
    QString m_crashNote;                 // the last run's crash file, for the tracklog
    void crumbsOpen();
    void crumb(const QString &what);
    // R519_FIXB_CRUMB_DECL: one line per BLACKOUT tap; MASTER kept for the night
    qint64 m_r519BlackoutMs = -1;        // the last "sig:blackout" crumb (m_clock)
    bool r519CrumbQuiet(const QString &what);
    QString m_r519MasterKept;            // the last "<night>;<level>" written
    void r519MasterKeep();
    void crumbsEnd();
    // R436_SHOW_CHECK
    QVariantList m_showMissing;
    int m_showWants = 0;
    QString m_showAckKey;
    void updateShowCheck();
    QString showKey() const;
    // R436_STROBE_LAB
    bool m_slabActive = false;
    mutable bool m_slabLoaded = false;
    bool m_slabWired = false;
    bool m_slabDark = true;
    bool m_slabHold = false;
    bool m_slabTest = false;
    int m_slabTab = 0;
    int m_slabIndex = 0;
    int m_slabAuto = 0;
    int m_slabSpeed = 0;
    QString m_slabGroup;
    QString m_slabColour = QStringLiteral("room");
    QString m_slabMessage;
    QList<quint32> m_slabList;
    QHash<int, quint32> m_slabResume;    // where he was, per tab
    mutable QHash<quint32, int> m_slabVerdict;
    mutable QHash<QString, QList<quint32> > m_r543SlabList;   // R543_SLAB_CACHE_MEMBER: slabListOf(order 0) per group/tab
    QTimer m_slabAutoTimer;
    QString slabPickGroup() const;
    void slabLoad() const;
    void slabSave() const;
    int slabTabOf(const TrackFuncInfo &info) const;
    QList<quint32> slabListOf(const QString &group, int tab, int order = 0) const;
    quint32 slabCurrent() const;
    QString slabColourNow() const;
    int slabDivision(const TrackFuncInfo &info) const;
    void slabDarkParts();
    void slabShow();
    void slabRestartTimer();
    void slabShowCandidate();
    int slabCountOf(int verdict) const;
    int slabAllOf(int verdict) const;
    void slabShutdown();                 // every way LASER LAB closes (labShutdown)
    // R440_BARS_LAB
    int m_slabKind = 0;                  // 0 the strobes, 1 the laser bars
    int m_slabOrder = 0;
    QHash<int, int> m_slabOrderOf;       // the order each lab was last left in
    QHash<int, int> m_slabTabOf;         // ... and the tab
    qint64 m_slabAimMs = 0;              // when the bars were last sent to their aim
    static bool slabKindOf(const TrackGroup &g, int kind);
    QString slabPickGroupOf(int kind) const;
    bool slabAim();                      // R442_BARS_NO_HOME: false = no safe aim known
    QString slabDarkText() const;
    int slabAllOfGroup(int verdict, const QString &group) const;
    // R440_COLOUR_LAB / R440_COLOUR_LEVEL
    bool m_clabActive = false;
    bool m_clabDark = true;
    QString m_clabColour;
    QString m_clabSolo;
    qreal m_clabTest = 0.60;
    QString m_clabMessage;
    mutable QHash<QString, qreal> m_colourLevel;   // "group/colour" -> level, 1.0 not stored
    mutable bool m_colourLevelLoaded = false;
    // R541_MEMBERS (COLOUR FULL): the levels of runde 440 (old store, "of what the show file made") until the
    // first change in the lab writes the new one; the engine's colour scenes at full and their colour channels;
    // the scene of each group/colour, the scenes carrying their level themselves, the as-before level of each
    // colour (its old peak / 255) and the painters' peaks
    mutable QHash<QString, qreal> m_r541Old;
    QHash<QString, QList<SceneValue> > m_r541Full;
    QHash<QString, QSet<quint64> > m_r541Col;
    QHash<QString, quint32> m_r541Scene;
    QSet<quint32> m_r541BakedIds;
    QHash<QString, qreal> m_r541Def;
    mutable QHash<QString, qreal> m_r541PeakCache;
    void clabLoad() const;
    void clabSave() const;
    bool clabGroupCan(const QString &key) const;
    QString colourShown(const QString &group) const;
    qreal colourLevel(const QString &group) const;
    // R541_DECL (COLOUR FULL): 100 % = the lamp's full output in a colour (Tobias 11-03)
    qreal r541Default(const QString &group, const QString &colour) const;
    bool r541Saved(const QString &group, const QString &colour, qreal *level) const;
    qreal r541Level(const QString &group, const QString &colour) const;
    void r541Materialize();
    QList<SceneValue> r541Baked(const QString &lk, qreal level) const;
    void r541Bake(const QString &group, const QString &colour);
    qreal r541Peak(quint32 fid, const QString &group) const;
    int r541WhiteCap(quint32 fxid) const;
    /** the night's group fader x the group's level in the colour it shows */
    qreal trimOf(const QString &group) const;
    /** R442_ANI_MASTER: the animation laser is lit only while MASTER x the
     *  closing is at least ENGINE_ANI_MASTER_MIN - its dimmer is a switch */
    bool aniMasterOn() const;
    QStringList clabGroups() const;
    void clabStopAll();
    void clabShow();
    void clabShutdown();
    void clabSetLevelIn(const QString &key, const QString &colour, qreal level);
    // R440_SEND
    int m_sendState = 0;                 // 0 idle, 1 packing, 2 zip done, 3 folder only
    QString m_sendResult;
    QString m_sendFolder;
    QString m_sendZip;
    QStringList sendFilesOf(const QString &id) const;
    bool sendSnapshot(const QString &path);
    void sendDone(bool ok);
    qreal colourTaste(const QString &colour) const;
    void learnColour(const QString &picked, const QString &shown);
    // ---- runde 358 ----
    QVector<quint8> m_audMid;            // R358_RHYTHM: the mid band, beat for beat
    QVector<quint16> m_onsetHigh;        // the highs' onsets per quarter beat
    int onsetHigh(int beat, int quarter) const;   // 0-15, or -1 without data
    QVector<quint16> m_onsetLow;         // R461_ONSETS: the bass's onsets per quarter beat
    QVector<quint16> m_onsetMid;         // ... and the mids'
    int onsetLow(int beat, int quarter) const;    // 0-15, or -1 without data
    int onsetMid(int beat, int quarter) const;
    // R501_B_HIT_DECL (runde 501, B): does the music hit on this beat? 1 yes, 0 no, -1 not known
    int r501KickAt(int beat, bool real) const;      // the RAW kick (BLT 323+): >= 0.20, or a real one >= 0.45
    int r501OnsetAt(int beat, int quarter) const;   // an onset on this quarter (bass, mids or highs)
    bool r501PulseHit(int beat, int pulseOn, bool grid, bool ani) const;   // a beat pulse may land here
    bool r506LevelHolds(int beat) const;   // R506_DECL_LEVELHOLDS: no quieter than the bars before
    bool m_andBass = false;              // R461_AND_BASS: the bass on the "and" in this groove
    QHash<QString, int> m_andSeen;       // ... the base / Minis already hit on it this beat
    int m_pluckSlots = 0;                // R461_BREAK_PLUCK: the quarters a break's pattern hits (bits 0-3)
    qreal audMid(int beat) const;        // 0-1, or -1 without data
    // R358_LOOP: the DJ's loop as the beat numbers show it - a step back to
    // the same beat from the same top, again and again
    int m_loopFrom = -1;                 // the loop's top (the last beat before the jump)
    int m_loopTo = -1;                   // where it jumps back to
    int m_loopPasses = 0;                // jumps seen (1 = could still be a cue)
    // TRACK_APP_DECKBEAT_R706: what the deck's numbers mean
    struct R706Deck
    {
        qint64 beatAt = 0;               // when the music's last beat began, on the wall clock the deck's messages are read with
        int one = -1;                    // the beat a DJ loop of one beat plays again and again, -1 none
        int from = -1;                   // where the light was when the deck went somewhere between two beats, -1: it did not
        bool says = false;               // this deck has said that it loops (a CDJ-2000NXS2): its "no" is true too
        bool again = false;              // the next beat ticked is the last one once more
    };
    R706Deck m_r706Deck;
    int m_loopLen = 0;                   // beats, a power of two
    qint64 m_loopJumpMs = -1;
    bool djLoopOn() const { return m_loopPasses >= 2 && m_loopLen > 0; }
    void clearDjLoop();
    void newTrackMemory(const QString &title);
    // R358_REPEAT: the first drop and the first build of a track, as they looked
    struct TrackLookMemory
    {
        QString colour;
        int dropStyle = -1;
        bool landCoin = false;
        QHash<QString, quint32> motion;
        QVector<qreal> sig;              // what it sounded like (level, kick, highs, mids)
        int beat = -1;
        // TRACK_APP_SONGBACK_R698: ... its hits (r585Print), and the rest of the picture (breaks, builds and grooves)
        QSet<int> fp;
        QHash<QString, TrackMove> moves;
        QHash<QString, TrackSweep> sweep;
        QStringList castOrder;
        QString lead;
        qreal fader = -1.0;              // the slider it was drawn at
        int tier = -1, effects = 0, breakExtra = 0, buildStyle = 0;
        bool barsLead = false, drawAlone = false, grooveStrobes = false, floorRound = false;
        int show = -1;                   // TRACK_APP_HEADSHOWS_R729: the heads' programme (0 none of them; -1 not known)
        int wave = -1;                   // TRACK_APP_KICKWAVE_R731: 1 its kicks rolled, 0 they did not (R733: 2 with the bars, 3 against them)
        int spot = -1;                   // TRACK_APP_PARTY_R731: ... and where in the room
    };
    // TRACK_APP_SECONDDROP_R732: the drops of this track as they have played here, and what the first one looked like
    struct R730Drops
    {
        int first = -1, second = -1;     // where they begin (a drop he never heard is not one of them)
        int begin = -1;                  // the running one's
        int heard = 0;
        int from = -1;                   // the first one's picture is written down from this beat, three bars
        int style = 0;                   // the character the running drop landed with
        int zoom = -1;                   // the first one's: the heads' beam ...
        qreal size = 0.0;                // ... how hard it landed ...
        QStringList lamps;               // ... and its lamp types, the heads apart
        int bars[2] = { 0, 0 };          // ... and the laser bars' picture: over the landing, and after it (0: none; + 1000 pumped, + 2000 the
                                         // show's own programme)
        int wears[2] = { 0, 0 };         // ... what colours it ran in (TrackMove::r730's bits)
        bool in = false, on = false;     // in a drop now; it is the second, on the first one's picture
        TrackLookMemory look;
    };
    R730Drops m_r730h;
    bool r730hSecond(int at, qreal fader) const;
    QStringList r730hLamps(const QStringList &priority, const QString &section, int top, int *places) const;
    void r730hBeat(int beat, int secStart, bool dropHere, bool takes, bool next);
    void r730hWrite(int beat, int dropBar, int tier, qreal fader, const QString &base);
    // TRACK_APP_CALMDROP_R732: the lamp type that rests while the song is thinner inside a drop (dark; it stays in the cast)
    QString m_r730hRest, m_r730hLast;    // now; the last one, whichever drop it was in
    int m_r730hFrom = -1, m_r730hTo = -1;
    qreal m_r730hFader = 0.0;            // the slider where it began
    TrackCalmPart r730hPart(int beat, qreal fader) const;
    QString r730hPick(const QSet<QString> &castSet, const QString &base) const;
    bool r730hStands(int beat, qreal fader, const QString &base) const;
    void r730hCalm(const QSet<QString> &castSet, const QString &base, int beat, int beatInBar, int dropBar, qreal fader, bool may, bool keep);
    static bool r698Alike(const QVector<qreal> &sig, const QSet<int> &fp, const TrackLookMemory &mem);
    int m_r698At = -1;                   // the beat a part of the song came back on (this beat only)
    TrackLookMemory m_r698Look;          // ... and the picture it had
    QString m_lookKey;                   // the part playing now in m_lookMemory (NEXT files its new look there)
    int m_lookIdx = -1;
    QHash<QString, QVector<TrackLookMemory> > m_lookMemory;   // up to four distinct drops / builds per track
    QString m_lookPending;               // "drop"/"build": recording its first bars
    int m_lookPendingIdx = -1;
    QString m_lookActive;                // a repeat wearing the memory
    int m_lookRepeat = 0;
    QString m_reuseColour;
    int m_reuseStyle = -1;
    bool m_reuseCoin = false;
    QHash<QString, quint32> m_reuseMotion;
    QVector<qreal> soundSig(int from, int beats) const;
    int m_lookFrom = -1;                 // the beat the recorded section began
    bool m_halfTime = false;             // R358_HALFTIME: the kick on every other beat at most
    qreal m_deckSpeed = 1.0;             // R358_BRAKE: deck tempo over its own running tempo
    qreal m_tempoRef = -1.0;
    qint64 m_brakeMs = -1;               // when the tempo fell away: a brake ends in a stop inside two seconds
    qreal brakeDim() const { return m_deckSpeed < 0.85 ? qBound(0.0, (m_deckSpeed - 0.25) / 0.60, 1.0) : 1.0; }
    int m_vocalRun = 0;                  // R358_VOCAL: of the last three beats, those with mids and no kick or bass
    int m_vocalBeat = -1;
    bool m_vocalNow = false;
    int m_grooveSlots = 0;               // R358_GROOVE: quarters (bits 1-3) the drums hit between the beats
    bool m_backbeat = false;             // claps/snare on 2 and 4
    int m_backbeatParity = 1;            // ... on the beats with this (beat - section start) parity
    QHash<QString, int> m_grooveSeen;    // the quarter each group last re-hit on
    // ---- runde 359 ----
    QVector<quint8> m_audPump;           // R359_PUMP: the fall between the kicks, beat for beat
    QVector<int> m_kickTail;             // R684: second quarter / attack, scaled by 200, -1 if missing
    QVector<int> m_kickBody;             // R686: latter half of first quarter, same units as kickTail
    qreal m_pumpNow = -1.0;              // its mean over the next eight kicked beats, -1 none
    int m_density = 0;                   // R359_DENSITY: +1 busy percussion, -1 sparse, 0 between
    qreal riserAt(int at, int from, int to) const;   // R359_RISER: the build's measured climb, -1 none
    bool m_landSixteenths = true;        // R359_LAND_16: the strobe lamps' landing blinks on the beat's sixteenths
    // ---- runde 360 ----
    bool m_landOwed = false;             // R360_LATE_LAND: a track loaded in a mix may arrive inside its drop
    bool m_dropArrivedNow = false;       // R365_LAND_ONCE: the drop arrives on this beat (tick -> driveStrobe)
    bool m_dropLanded = false;           // R369_FORCED_LAND: this drop has had its landing (or its one chance at it)
    bool m_lateLandNow = false;          // ... and this beat is that drop's landing, a beat or three late
    bool m_dropForced = false;           // R361_DROP_FORCED: the operator pressed DROP (trackmanager)
    qreal m_dropGrowHigh = 0.0;          // R361_GROW_BACK: the highs / level the drop grew to
    qreal m_dropGrowLevel = 0.0;
    qreal m_dropSize = 1.0;              // R360_DROP_SIZE: how big the arriving drop is, 0-1 (1 without curves)
    // R480_STROBE_PHASE (Tobias 10-17: "jo hoejere Energi og jo stoerre er drop, desto mere strob og jo
    // laengere tid"): how long the drop stays intense - its strobe bursts, and where a long drop settles
    qreal m_dropHard = -1.0;             // the drop's kick + bass against the drops before (runde 322), -1 unknown
    int m_dropPhaseRnd = 0;              // this drop's own -2..+2 bars
    int dropPhaseBeats() const;
    qreal dropSizeAt(int beat) const;
    bool m_dropGrow = false;             // R360_DROP_GROW: the drop stepped up on an 8-bar line
    int m_r698Big = -1;                  // TRACK_APP_BIGDROP_R698: the groups the song's biggest drop has (0 another drop)
    int m_r698BigFor = -1;               // ... read for the drop that starts on this beat
    bool r706BarsWait(int from, qreal fader) const;   // TRACK_APP_BARSWAIT_R706: does the build on `from` leave the laser bars to its drop?
    bool m_r706BarsWait = false;         // ... this one does (read where it begins and on its bar lines)
    bool m_r706InBuild = false;          // ... and it was a build a beat ago
    int m_dropGrowAt = -1;
    int m_dropLine = -1;                 // R367_GROW_TRACK: the TRACK beat the drop arrived on (never moved by a jump)
    int m_dropGrowLine = -1;             // ... and the track line the growth was last measured on
    // ---- R410_LAB: LASER LAB (track_runtime/tracklab.inc.cpp) ----
    void labLoad();
    void labSave();
    void labScan();
    bool labReady() const;
    QHash<QString, int> labValues(const QString &key, int step) const;
    bool r516AniStepped(const QString &slot, quint32 fid) const;   // R516_LAB_DECL: a chaser on an animation laser
    QList<SceneValue> labSceneValues(const QString &key, const QString &colour, int step, int lamps) const;
    QStringList labList(int pass) const;
    QString labCurrentKey() const;
    void labRefresh();
    int labOrdinal(const QString &key) const;
    QString labRange(const QString &key) const;
    QString labTitleOf(const QString &key) const;
    QString labDetailOf(const QString &key) const;
    QString labTagKey() const;
    QStringList labTagList(const QString &kind) const;
    int labVerdictOf(const QString &key) const;
    int labCountOf(int verdict) const;
    void labShow();
    void labShowCandidate();
    void labRestartTimers();
    void labStepTick();
    void labAutoTick();
    void labShutdown(bool rebuildNow);
    Scene *labUpsertScene(QHash<QString, Function *> &mine, const QString &name,
                          const QString &path, const QList<SceneValue> &values);
    void labEnsureShow();
    void labApplyTags();
    bool m_labActive = false;
    bool m_labLoaded = false;
    bool m_labLoadBad = false;           // R544_LABSTORE_MEMBER: laser-lab.json there but not read - never written over
    bool m_labWired = false;
    bool m_labDark = false;              // STOP / TOO LOW: the lab holds the laser dark
    bool m_labHold = false;              // HOLD: no auto-play
    bool m_labTrySlow = false;           // TRY SLOWER on the variant playing
    bool m_labShowDirty = false;         // a kept look changed: rebuild on close
    int m_labPass = 0;
    int m_labIndex = 0;
    int m_labAuto = 0;
    int m_labLamps = 0;
    int m_labBeat = 0;
    int m_labBeatsShown = 0;
    int m_labSide = 0;
    quint32 m_labScene[2] = { 0xFFFFFFFFu, 0xFFFFFFFFu };   // the A/B preview scenes
    QString m_labColour = QStringLiteral("white");
    QString m_labGroup;
    QString m_labMessage;
    QString m_labResumeKey;
    QString m_labLastGood;
    QStringList m_labList;
    QStringList m_labColours;
    QList<quint32> m_labFixtures;        // in address order
    QHash<quint32, QHash<QString, quint32> > m_labChan;   // fixture -> role -> channel
    QHash<QString, int> m_labBase;       // role -> the operator's most common value
    QHash<QString, int> m_labColourValue;
    QJsonObject m_labStore;              // key -> { v, sec, en, ch, st, note, slow, ban, t }
    QTimer m_labAutoTimer;
    QTimer m_labStepTimer;
    QSet<quint32> m_labLive;             // this build's kept looks
    QHash<quint32, QString> m_labFuncKey;
    QSet<QString> m_labOnlyGroups;       // R410_LAB_ONLY
    // TRACK_APP_ANIROT_R572: the animation laser's looks take turns - when each was last shown (group|look ->
    // a running number), the look of this section, and the helpers
    QHash<QString, qint64> m_r572AniSeen;
    QHash<QString, QString> m_r572SecLook;
    qint64 m_r572AniSeq = 0;
    QString r572AniLook(const TrackFuncInfo &info) const;
    // TRACK_APP_HEADS80_R572 (Tobias 11-07: "for lidt bevaegelse paa movingheads efter 80% energi helt generelt"):
    // 0 under 80 % on the slider, 1 at 100 % - how much more the heads move up there
    qreal r572HeadsHot() const { return std::sqrt(qBound(0.0, (m_faderNow - 0.50) / 0.50, 1.0)); }   // TRACK_APP_EVEN_R572: 50 -> 100 %, most of it by 80 % (was TRACK_APP_HEADS85_R572)
    void r572AniRotate(const QString &group, QList<TrackFuncInfo *> &ok) const;
    void r572AniSeen(const QString &group, quint32 fid, bool lit = true);   // TRACK_APP_FIX_R594: lit = it was really shown
    QTimer m_testTimer;                    // SELF TEST: one colour scene every 2 s
    QList<quint32> m_testSteps;            // the scenes it walks through
    QStringList m_testGroups;              // ... and the group each belongs to
    QStringList m_testLabels;    // "group / colour" for the report
    QStringList m_testSkipped;   // groups with no colour scene to test
    int m_testIndex;
    QHash<QString, quint32> m_sectionMotion; // group -> the motion it holds for this section
    QHash<QString, QString> m_lastFamily;  // group -> the figure it showed last section
    QString m_logAccent;                   // "group=colour" of this beat's accent, for the log
    QString m_logEvent;                    // what moved this beat: turn, colour, section - for the log
    QMap<QString, int> m_turnCursor;       // pattern devices: extra draw offset, bumped on a turn
    QMap<QString, int> m_turnBeat;         // ... and the beat it was last bumped on
    int m_room;
    bool m_roomAuto;
    bool m_closingOn = false;              // the closing sequence (SETTINGS_ENGINE_CLOSING) - R458_CLOSING_OFF
    qreal m_closingDim = 1.0;              // closingCap() as last applied to the light (closingTick)
    bool m_closingLidWas = false;          // R513_OLD_CLOSING_LIDWAS: LAST TRACK's lid ruled on the last closingTick
    // TRACK_APP_HAZECLOSE_R626: the hazer goes off at closing every night, whatever else is on
    void r626HazeClose(bool showOn);
    int r626HazeOut() const;
    qint64 r626Ms(qint64 ms) const;        // QLC_TRACK_R626_FAST: the warning's minutes as seconds (the simulator)
    int m_r626Warn = 0;                    // 0 none, 1 shown, 2 CONTINUE, 3 over (LAST TRACK, SHOW OFF, its 30 min)
    qint64 m_r626ShutMs = -1;              // the hazer reached nought at closing
    qint64 m_r626WarnMs = -1;              // the warning came up
    int m_r626WarnMin = -1;                // its minutes left, last told the page
    bool m_r626Continue = false;           // CONTINUE: the hazer his again for the rest of the night
    bool m_r626WantOff = false;            // SHOW OFF wanted (TrackManager takes it)
    QString m_r626LastNight;               // LAST TRACK ran on this night (from 02:00)
    qint64 m_r626DarkMs = -1;              // LAST TRACK's DARK began
    bool m_r626DarkOffDone = false;        // ... and its SHOW OFF 15 min later was asked
    bool m_r626Lid = false;                // from 5 min before closing to noon: the hazer is the closing's
    bool m_r626Shut = false;               // ... closed: its channels held at nought
    QString m_r626Night;                   // the evening it ran for
    int m_r626From = -1;                   // the hazer's output (0-255) as the 5 minutes began
    int m_r626Cap = -1;                    // the ceiling last set on its channels (-1 none yet)
    qint64 m_r626HandMs = -1;              // his hand on HAZE after closing: a test, for 10 minutes
    qint64 m_r626CapMs = -1;               // the ceiling last written
    QList<QPair<quint32, int> > m_r626Capped;   // (universe, address) it stands on - let go if the hazer moves
    // R458_LAST_TRACK (track_runtime/lasttrack.inc.cpp)
    int m_lastStage = 0;                   // 0 off, 1 armed, 2 outro, 3 house light, 4 dark
    // TRACK_APP_CASAMBI_R620 (Tobias 11-16: the restaurant's Casambi lights "skrue alle enheder langsomt op til 100%
    // henover last-track", each from its own level): casambi/casambi_helper.exe, fed LAST TRACK's curve on stdin
    QObject *m_casProc = nullptr;          // ... the helper (a QProcess), while it runs
    bool m_casArmed = false;               // ... this LAST TRACK has had its helper started (or its reason logged)
    bool m_casTried = false;               // TRACK_APP_REVIEWFIX_R622: ... casambiStart() has run for this LAST TRACK
    int m_casPeak = 0;                     // ... the furthest stage it reached: undone before the house light = lamps back
    qreal m_casSent = -1.0;                // ... the last progress sent
    qint64 m_casSentMs = -1;
    void casambiTick();
    void casambiStart(bool ahead = false);
    // TRACK_APP_BRIDGE_R730 (trackcasambi.h): the helper that waits, connected, from half an hour before closing
    TrackCasambiAhead m_casAhead;
    void casambiAheadTick();
    void casambiAheadGo(const QString &why);
    // TRACK_APP_CASAMBIPAGE_R632: SETUP > CASAMBI's own helper (--page), and what LAST TRACK's did last
    static QString casambiConfig();
    static QString casambiNetwork();
    QObject *m_casPageProc = nullptr;
    bool m_casPageWanted = false;
    bool m_casPageQuitting = false;
    bool m_casBusyWas = false;
    QString m_casPageWhy;
    QString m_casPageState = QStringLiteral("idle");
    QString m_casPageText = QStringLiteral("Not connected - SCAN AGAIN connects");
    QString m_casPageErr;
    QString m_casPageSecs;
    QMap<int, QVariantMap> m_casLamps;
    QMap<QString, QString> m_casRun;
    qint64 m_casRunMs = 0;
    void casambiPageStart();
    void casambiPageLetGo(const QString &why);
    void casambiPageSend(const QByteArray &line);
    void casambiPageLine(const QString &line);
    void casambiRunLine(const QString &line);
    void casambiRunEnd(int code);
    void casambiRunSave(const QString &text);
    // TRACK_APP_ROOMLIGHT_R637
    mutable QList<QPair<int, QString>> m_casScenes;   // the cache ("trackcasambi/scenes"), then the network's own
    mutable bool m_casScenesRead = false;
    QList<QPair<int, QString>> m_casScenesNew;
    bool m_casScenesFresh = false;         // m_casScenes is this connection's list
    bool m_casRoomWanted = false;
    bool m_casPendOn = false;              // a scene tapped, not sent yet
    int m_casPendId = -1;
    QString m_casPendName;
    int m_casSentScene = -1;
    QString m_casSentName;
    QString m_casRoomNote;
    int m_casLetGoGen = 0;
    void casambiScenesLoad() const;
    void casambiMaybeLetGo(int delayMs);
    void casambiScenePending();
    void casambiSceneLine(const QString &line);
    void casambiNoteLater();
    // TRACK_APP_CASDELAY_R639
    QList<int> casambiPicked() const;
    QString m_casTestMode;
    QList<int> m_casTestIds;
    QList<int> m_casTestTaps;
    QList<qint64> m_casTestUps;
    QMap<int, int> m_casTestBack;
    QMap<int, QList<int>> m_casMeasure;
    QMap<int, int> m_casMeasureLost;
    int m_casTestResult = -1;
    QString m_casTestResultMode;
    QString m_casTestText;
    bool m_casTestDot = false;
    qint64 m_casTestT0 = 0;
    int m_casTestK[4] = { 0, 0, 0, 0 };
    QTimer *m_casTestTimer = nullptr;
    void casambiTestTick();
    void casambiMeasureLine(const QString &line);
    int m_casMeasureGen = 0;
    /** LAST TRACK has (or is about to take) the Bluetooth connection: its helper runs, or it is armed with
     *  LAST TRACK LIGHTS ON and its helper not started yet */
    bool casambiLastBusy() const { return (m_casProc != nullptr && m_casAhead.waits == false) || (m_lastStage > 0 && m_casTried == false && casambiOn()); }
    QString m_lastTitle;                   // the track that was made the last
    int m_lastOutro = -1;                  // its OUTRO flag, once played
    int m_lastBeatNow = 0;
    int m_r725Real = -1, m_r725Back = 0;   // TRACK_APP_LASTLOOP_R725: the deck's own beat, and the beats its loops have played over again
    qreal m_lastBpm = 0.0;
    bool m_lastShown = false;              // the button's window
    bool m_lastWindowLatched = false;      // R500_DECL_LATCH: the window opened tonight (until 06:00)
    bool m_showOnNow = false;
    qint64 m_houseMs = 0;                  // when the house light began (m_clock)
    qreal m_houseHaze = 0.0;               // the haze it fades down from
    bool m_houseHazeDone = false;
    qreal m_houseLevel = -1.0;
    QMap<QString, quint32> m_houseZoom;    // group -> its widest-zoom scene
    // R479_LAST_WHITE_MEMBERS (Tobias 10-17): the warm white over the whole last track
    QMap<QString, quint32> m_houseWarm;    // group -> its warm white (RGB only) - never in the table
    QMap<QString, quint32> m_houseFade;    // group -> the same with its master dimmers at full
    QSet<QString> m_houseFadeRoot;         // ... the groups whose fade scene holds a dimmer
    int m_lastArmBeat = 0;                 // where it was armed: the white starts there
    qint64 m_lastBeatAtMs = -1;            // the last beat drawn (m_clock): the white between beats
    qreal m_lastWhiteP = -1.0;             // the white now, 0-1 of the house light (-1: not running)
    qreal m_houseFrom = 0.0;               // where the house light starts from
    qint64 m_mixerSourceMs = -1;          // LAST_TRACK_FRESH_MIXER: -1 is unknown
    qint64 m_airOffSourceMs = -1;
    qint64 m_fadersDownSourceMs = -1;
    qint64 m_airOffMs = -1;                // the deck off air since (m_clock); -1 on air or not known
    qint64 m_airSeenMs = -1;               // the last "pos" that said so
    qint64 m_fadersDownMs = -1;            // R484_LF_MEMBERS: every fader down since (m_clock); -1 up or not known
    qint64 m_fadersSeenMs = -1;            // ... the last "pos" that said so
    QString m_lastUndoTitle;               // ... the track LAST TRACK was undone on by hand: no fallback on it
    static int lastTrackMinutesNow();
    qint64 lastTrackSecsToClose() const;   // R463_LAST_SECS
    bool lastTrackHolds() const;           // R463_LAST_CLOCK
    int m_lastCloseMinSent = -100000;      // R463_HOUSE_SMALL
    bool m_linkIdle = false;               // R463_LINK_IDLE
    // R467_HAZE_NAG (track_runtime/hazenag.inc.cpp)
    int m_hazeNag = 0;
    qint64 m_hazeZeroMs = 0;               // how long the haze has stood at 0, watched
    qint64 m_hazeQuietUntil = -1;          // LATER (m_clock)
    qint64 m_hazeNagLastMs = -1;
    qint64 m_hazeBeatMs = -1;              // the last beat (m_clock): is music playing
    // R484_HZ_MEMBERS: haze AUTO (hazenag.inc.cpp) and HAZE & FAN BY CLOCK (clockhand.inc.cpp)
    int m_hazeLimit = 70;                 // saved per rig, 0..100 in 5% steps
    bool m_hazeAuto = false;               // off at every start-up, as ENERGY's AUTO (R378_ROOM_OFF)
    qint64 m_hazeAutoStepMs = -1;          // its last step (m_clock)
    QString m_hazeAutoNight;               // R487_B6_NIGHT: the night its state belongs to ("" = start-up)
    QString m_hazeAutoWhy;                 // R487_B6_WHY: the next change's reason in the log
    mutable QVector<int> m_atmosRowH;      // the row: haze % per point (-1 = none: AUTO holds)
    mutable QVector<int> m_atmosRowF;      // ... and the fan
    mutable quint32 m_atmosOwn = 0;        // bit i: point i is his - learning leaves it
    mutable bool m_atmosRowRead = false;
    quint32 m_atmosLearned = 0;            // bit i: point i holds his hand's average
    bool m_atmosRowFresh = false;          // the row has learned since start-up
    void atmosRowLoad() const;
    void atmosRowSave() const;
    void atmosIntoRow(int only);
    // R469_GROUP_FLASH (track_runtime/padflash.inc.cpp)
    QSet<QString> m_padFlash;              // the groups a pad holds (also in m_flashHeld)
    QHash<QString, qint64> m_padFlashMs;   // the last "still held" (m_clock)
    QHash<QString, quint32> m_padWasCol;   // R472_PAD_BACK: the colour scene at the press
    QHash<QString, qreal> m_padWasColLevel;
    /** full white under a held FLASH WHITE or a held pad: no MASTER, trim or pulse */
    bool heldFull(const QString &key) const;
    void padFlashClear();
    // R479_PAD_ONE_LASER (padflash.inc.cpp): the other laser type sits a held laser pad out
    QSet<QString> m_padLaserOut;           // what a pad took out of the cast (HOLD gives it back)
    bool padLaserDark(const QString &key, const QSet<QString> &cast) const;
    void padLaserCast(QSet<QString> &castSet, bool heldCast, qreal fader, const QStringList &eligible);
    // R470_COLOUR_MEMORY (track_runtime/colourmem.inc.cpp)
    QVariantMap m_colMem;                  // title -> { "<section start>": "section|set|mode", "_t" }
    bool m_colMemLoaded = false;
    bool m_colMemHand = false;             // he touched the colours in this play of the track
    bool m_colMemAfterStart = false;       // R472_COLMEM_START: the start scene was up
    bool m_colMemRecalled = false;         // the colours now are last time's
    QString m_colMemSection;
    int m_colMemFrom = -1;
    QString m_colMemLast;
    QString colourMemNow() const;
    void colourMemLoad();
    void colourMemWrite(int from, const QString &section, const QString &now);
    QString colourMemRecall(int from, const QString &section);
    void colourMemApply(const QString &entry);
    void colourMemoryBeat(int beat, const QString &state, bool sectionChanged);
    // R513_COLOUR_DECL_MEM: the replay that waits for HOLD to be let go (colourmem.inc.cpp)
    QString m_colMemWait;                  // what it brings: "set|mode", or empty = back to AUTO
    bool m_colMemWaiting = false;
    void colourMemHoldBeat(int beatInBar);
    void colourMemoryTrack();
    void colourMemForget(const QString &title);
    // R512_TILES_DECL (Tobias 10-28: "Farvefliserne skal altid skifte tilbage til AUTO ved sektionsskifte" -
    // they held until he tapped AUTO): back to AUTO at every real section change (colourmem.inc.cpp)
    QString m_tilesSeen = QStringLiteral("|0");   // the tiles (colourMemNow) as the last beat left them
    int m_tilesHandBeat = -1;              // the beat his hand's last change to them was seen on
    int m_tilesSecStart = -1;              // the real section start they were last read in
    bool m_tilesQuiet = false;             // the section's own AUTO is not his hand: no sig:colour-auto
    int m_tilesRedraw = 0;                 // 1: the room draws the engine's colour on this beat, 2: on the next
    void tilesHandSeen(int beat);
    void tilesSectionBeat(int beat, int start, const QString &state, bool newSection);
    bool tilesBackToAuto(int beat, int start, const QString &state);
    void tilesNewTrack();
    // R470_SYNC (track_runtime/sync.inc.cpp)
    bool m_syncOpen = false;
    int m_syncStep = 0;
    QList<int> m_syncSound, m_syncLight;
    int m_syncResult = 0;
    int m_syncSpread = 0;
    mutable int m_syncOffset = 0;
    mutable bool m_syncOffsetRead = false;
    QStringList m_syncBlink;
    QSet<QString> m_syncOwned;             // R472_SYNC_OWN: what the blink itself holds
    int m_realSecStart = -1;               // R475_REALSTART_MEM
    int m_syncBeatNo = -1;                 // R472_SYNC_CLOCK: the link's last beat, its time, its length
    qint64 m_syncBeatAt = -1;
    qreal m_syncBeatLen = 0.0;
    QTimer m_syncBlinkTimer;
    bool m_syncBlinkTimerOn = false;
    void syncSetOffset(int ms);
    void syncBeat(int beat, qreal bpm);
    void syncBlinkOff();
    // R470_CLOCK_HAND (track_runtime/clockhand.inc.cpp)
    mutable QVariantMap m_clockHandStore;
    mutable bool m_clockHandRead = false;
    qint64 m_clockHandSum[ENGINE_CLOCK_POINTS] = {};
    qint64 m_clockHandCnt[ENGINE_CLOCK_POINTS] = {};
    qint64 m_clockHandSavedMs = -1;
    // R484_EH_MEMBERS: YOUR HAND written into ENERGY by clock's row (track_runtime/clockhand.inc.cpp)
    mutable quint32 m_clockOwn = 0;        // bit q: point q is his - a tap set it; learning leaves it
    mutable bool m_clockOwnRead = false;
    quint32 m_clockLearned = 0;            // bit q: point q holds his hand's value
    bool m_clockRowFresh = false;          // the row has learned since the curve was read
    int m_clockView = 0;                   // the nights it learns from (R484_EH_VIEW)
    void clockOwnLoad() const;
    void clockOwnSave() const;
    void clockHandIntoRow(int only);
    void clockHandLoad() const;
    void clockHandSave();
    QStringList clockHandNightsAll() const;
    void clockHandTick(bool showOn);
    void clockHandFlush();
    // R473_ATMOS (track_runtime/clockhand.inc.cpp)
    mutable QVariantMap m_atmosStore;
    mutable bool m_atmosRead = false;
    qint64 m_atmosHazeSum[ENGINE_ATMOS_CELLS] = {};
    qint64 m_atmosFanSum[ENGINE_ATMOS_CELLS] = {};
    qint64 m_atmosCnt[ENGINE_ATMOS_CELLS] = {};
    qint64 m_atmosSavedMs = -1;
    qint64 m_atmosMinuteMs = -1;
    qint64 m_atmosChangedMs = -1;          // a haze / fan change, not logged yet
    QString m_atmosNextBy, m_atmosChangedBy;   // R475_ATMOS_WHO_MEM: who makes it, who made it
    int m_atmosLoggedHaze = -1;
    int m_atmosLoggedFan = -1;
    bool m_atmosShowWas = false;
    // R482_LOG_HAND_MEM: ENERGY by hand not logged yet (from, to, when it last moved) and the
    // phone's drags (when a command last came)
    int m_energyHandFrom = -1;
    int m_energyHandTo = -1;
    qint64 m_energyHandMs = -1;
    QHash<QString, qint64> m_remoteLogMs;
    void energyHandTick();
    int m_atmosView = 0;
    QFile m_atmosFile;
    QString m_atmosFileNight;
    void atmosLoad() const;
    QStringList atmosNightsFor(int view) const;
    QString atmosBy(bool showOn) const;
    void atmosCsv(const QString &why, const QString &by);
    void atmosTick(bool showOn);
    void atmosFlush();
    // R467_MIC_CHECK (track_runtime/miccheck.inc.cpp)
    MicTap *m_mic = nullptr;               // a child QObject: the capture and what it heard
    bool m_micOpen = false;
    QString m_micDeviceName;
    int m_micDeviceIndex = -1;
    int m_micDeviceCount = 0;
    QString m_micProblem;
    QString m_micFileProblem;            // R475_MIC_FILE: the problem is the file, not the capture
    QVariantMap m_micShown;                // the last frame, as the panel reads it
    QTimer m_micUiTimer;                   // 100 ms while the capture runs
    QList<qint64> m_micLinkBeats;          // the link's beats of the last seconds (m_clock)
    QString m_micState;                    // the section playing (tick)
    qreal m_micBpm = 0.0;
    qint64 m_micTriedMs = -1;
    qint64 m_micUnwantedMs = -1;
    mutable bool m_micAutoRead = false;
    mutable QString m_micAutoStored;       // EVERY SECTION TONIGHT: the night it is on for
    QFile m_micFile;
    qint64 m_micRecStartMs = -1;
    qint64 m_micRecUntilMs = -1;           // a recording runs until (m_clock); -1 none
    int m_micRecLeftSent = -1;
    QString m_micRecId, m_micRecWhy, m_micRecSection, m_micRecTitle;
    QVariantList m_micRecs;                // tonight's recordings
    QString m_micRecsNight;
    QSet<QString> m_micAutoDone;           // title|section recorded tonight
    void micDevicesRead();
    bool micStart();
    void micStop();
    void micRead();
    void micWindow();
    void micFrame();
    QVariantList micTrackNow() const;
    bool micRecBegin(const QString &why);
    void micRow(const QVariantMap &v);
    void micRecEnd();
    int lastTrackEndBeat() const;
    int lastTrackOutroBeat() const;
    bool lastTrackHouse() const;
    void setLastStage(int stage);
    void lastTrackBeat(const QString &state, int beat, int secStart, qreal bpm);
    qreal lastTrackCap() const;
    bool lastTrackDark(const TrackGroup &g) const;
    bool houseGroup(const QString &key, bool evenOff = false) const;
    void ensureHouseZoom();
    void houseLook(qreal level);
    void enterHouse();
    // R479_LAST_WHITE_DECLS (lasttrack.inc.cpp)
    void ensureHouseFade();
    quint32 houseColour(const QString &key) const;
    qreal lastWhiteNow() const;
    qreal lastWhiteShow(const QString &group) const;
    void lastWhiteDraw(qreal p);
    void lastWhiteStop();
    qreal lastWhiteDim(const QString &group) const;
    void lastTrackAuto(bool showOn);       // R484_LF_DECLS (lasttrack.inc.cpp)
    int m_roomSent;                        // last percent handed to the ENERGY trim
    bool m_fullAuto;
    QSet<QString> m_laserMoveDark;         // R401_LIFT_TWO_BEATS: bar figures waiting a dark beat to move
    QSet<QString> m_figureEndDark;         // R401_FIGURE_END_DARK: laser figures dark a beat before they stop
    QSet<QString> m_flashHeld;             // strobe groups the generated flash lit
    bool m_hold;
    // runde 227: the build's own programmes ("... Climb" in the name, from
    // gen_programs.py). m_buildLen is this beat's build length in beats (0
    // outside a build); m_climbGroups the groups that have any.
    int m_buildLen = 0;
    QSet<QString> m_climbGroups;
    // runde 237: the first flag of the build we are in (-1 outside one) - a
    // build split by inner flags climbs from here to the drop, not from each
    int m_buildFrom = -1;
    bool m_startScene;        // the opening picture is held by hand
    qreal m_startLevel;       // a trim on the opening picture
    bool m_startColour;       // the opening picture chose the colour, not the DJ
    // SAVED_LOOKS_MEM: only JSON recipes persist; queued/undo state belongs to this play.
    mutable bool m_savedLoaded = false;
    mutable QVariantList m_savedLooks;
    QString m_savedFeedback;
    QString m_savedContextTitle;
    QVariantList m_savedMarkers;
    int m_savedCur = -1;
    QMap<int, QString> m_savedQueue;
    QVariantMap m_savedPlaying, m_savedVerdict, m_savedUndo, m_savedRestore;
    int m_savedPlayingFrom = -1, m_savedUndoFrom = -1;
    QString m_savedPlayingState, m_savedUndoState;
    int m_savedBeatBoundary = -1;
    mutable QHash<quint32, QString> m_savedProgramCache;
    mutable QHash<QString, quint32> m_savedProgramIndex;
    QVariantMap m_savedUserColours;
    QHash<quint32, int> m_savedUndoDown;
    QMap<QString, int> m_savedUndoAutoDown;
    int m_savedUndoBucket = -1;
    QList<QStringList> m_savedUndoRejectCasts;
    QStringList m_savedUndoRejectColours;
    QHash<QString, QList<int>> m_savedUndoRejectPatterns;
    QHash<QString, QStringList> m_savedUndoRejectFamilies;
    QString m_savedUndoRejectState, m_savedUndoRejectTitle;
    bool m_savedUndoFiled = false;
    void savedLoad() const;
    void savedWrite();
    QVariantMap savedCapture() const;
    QString savedRigKey(const QStringList &groups) const;
    QString savedProgramKey(quint32 id) const;
    quint32 savedProgramFind(const QString &key) const;
    QString savedInvalid(const QVariantMap &look) const;
    QVariantMap savedById(const QString &id) const;
    int savedNext(const QString &type) const;
    int savedPlanKey(int boundary, const QString &section) const;
    bool savedActive() const;
    void savedRemember();
    void savedBeforeNext();
    void savedBeat(const QString &state, int beat, int boundary);
    void savedStop();
    void savedReset();
    void savedCancelAt(int boundary);
    void savedCast(QSet<QString> &cast, bool held, bool calm);
    void savedColours();
    void savedMoves(qreal energy);
    void savedSweep(const QString &group);
    void savedZoom(const QString &group, int &want, int &mode);
    // R501_A_DECL (runde 501): saved looks keep the movement - the drop form, AUTO programmes by figure
    quint32 savedAutoFind(const QString &figure, const QString &group, const QString &colour, int kind = 0) const;
    void savedMotionIn(const QString &key, const QString &colour, quint32 &mf);
    int savedFormAt(int at) const;
    int savedFormLand(int at, int form, bool quiet, qreal fader, int beat) const;
    bool savedLayerOk() const;
    QString savedLookName(const QVariantMap &look) const;
    void savedNames() const;
    mutable QHash<QString, quint32> m_savedAutoCache;   // figure|group|colour|room|partner -> programme
    mutable int m_savedAutoStamp = -1;                   // ... for this many functions in the table
    bool m_forceNext;
    /** runde 338: a fixture's per-eye channels (4 or more) and its master
     *  dimmer, for beamShareOf/fullBankOf - read once per table build: the
     *  regex over every channel of every fixture of every programme doubled
     *  the rebuild (553 -> 1105 ms headless) */
    mutable QHash<quint32, QSet<quint32> > m_eyeCache;
    mutable QHash<quint32, quint32> m_dimmerCache;
    QList<int> m_hitBeats;                 // beats that carried a hit, last 32 beats

    /* what is running: slot name -> fid, and its attribute override */
    QMap<QString, quint32> m_active;
    bool m_startWatchPending = false;      // runde 345: one restart per burst of stops
    int m_startWatchCount = 0;             // runde 345: restarts in the current 10 s
    qint64 m_startWatchSince = 0;          // runde 345: when that 10 s began (ms)
    QMap<QString, int> m_activeAttr;
    QMap<QString, qreal> m_activeLevel;
    QMap<QString, qreal> m_activeOut;      // what was actually written (pulse, trim, master, blackout applied)
    QMap<quint32, int> m_fadeAttr;
    QMap<quint32, qreal> m_fadeLevel;

public:
    // TRACK_APP_BARS_R552: the laser bars by hand (r552_barshand.inc.cpp)
    QString barsAim() const;
    void setBarsAim(const QString &aim);
    bool barsOn() const;
    void setBarsOn(bool on);
    bool barsChase() const;
    void setBarsChase(bool chase);
    bool barsAvailable() const;
    QString barsNote() const;
    Q_INVOKABLE void barsAuto();
private:
    QString r552BarsKey() const;
    bool r552Engaged() const;
    quint32 r552NamedAim(const QString &aim) const;
    quint32 r552HomeFor(const QString &group) const;
    bool r552MoveAllowed() const;
    bool r552PinAim(const QString &group) const;
    bool r552ChaseOn(const QString &group) const;
    bool r552SkipMotion(const QString &group, const TrackFuncInfo &info) const;
    bool r552BlocksMotion(const QString &key, const TrackFuncInfo &info) const;
    bool r552RunGate(const QString &slot, quint32 &fid, bool hard);
    void r552BarsCast(QSet<QString> &castSet);
    void r552Aim(bool restart);
    void r552Changed(const QString &why);
    bool r552Still() const;
    bool r552Travelling(const QString &group, qint64 now) const;
    void r552TravelDark(const QString &key);
    void r552StillMove(const QString &key, TrackMove &mv) const;
    qint64 m_r552TravelUntil = 0;        // m_clock ms: dark while the motors travel to his aim
    QString m_r552Aim;                   // "" AUTO, "home", "under", "down"
    bool m_r552On = false;               // ON: on stage, still
    bool m_r552Chase = false;            // CHASE (with ON)
    bool m_r552Running = false;          // r552Aim()'s own run(): past the gate
    QString m_r552Note;
    mutable QHash<QString, quint32> m_r552AimCache;

public:
    // TRACK_APP_LIST_R557: SETUP's YOUR CHANGES (r557_handlist.inc.cpp)
    Q_INVOKABLE QVariantList handChanges();
    Q_INVOKABLE void handReset(quint32 fid);
private:
    void r557HandStamp();
    QHash<quint32, QPair<qint64, QString> > m_r557Hand;   // fid -> when (s), what of it is his
    bool m_r557HandLoaded = false;

    // TRACK_APP_LABTOP_R559: LASER LAB - his rotation and height on top of a look (r559_labtop.inc.cpp)
    Q_PROPERTY(int labRot READ labRot NOTIFY labChanged)
    Q_PROPERTY(int labRotSpeed READ labRotSpeed NOTIFY labChanged)
    Q_PROPERTY(int labHeight READ labHeight NOTIFY labChanged)
    Q_PROPERTY(int labHome READ labHome NOTIFY labChanged)
    Q_PROPERTY(bool labCanRotate READ labCanRotate NOTIFY labChanged)
public:
    int labRot() const;                  // -8..8: counter-clockwise .. clockwise speed, 0 off
    int labRotSpeed() const;             // 1..8, the speed LEFT / RIGHT take
    int labHeight() const;               // CH14 now (-1: no height of his)
    int labHome() const;                 // his own height
    bool labCanRotate() const;
    Q_INVOKABLE void labSetRotation(int dir);
    Q_INVOKABLE void labRotationSpeed(int delta);
    Q_INVOKABLE void labHeightStep(int dir);
    Q_INVOKABLE void labHeightHome();
private:
    int r559RotOf(const QString &key) const;
    int r559HeightOf(const QString &key) const;
    bool r559LabHasTop(const QString &key) const;
    void r559LabTop(const QString &key, QHash<QString, int> &v) const;
    void r559LabSync();
    void r559LabKeep(QJsonObject &o, const QString &key) const;
    void r559LabChanged(const QString &why);
    QString r559LabDetail(const QString &key) const;
    QString r559LabHeightChip() const;
    QString r559LabRotChip() const;
    QString m_r559Key;                   // the look the values below belong to
    int m_r559Rot = 0;
    int m_r559Speed = 4;
    int m_r559H = 0;                     // CH14 from his height, a multiple of 16

public:
    // TRACK_APP_UI_R560: read only (r560_ui.inc.cpp)
    Q_INVOKABLE QVariantList roomNow() const;        // the room map's lamps: x, y, k(ind), l(it), c(olour)
    Q_INVOKABLE int clockTargetAt(int minutes) const; // the clock's ENERGY now (0) / later; -1 no curve
    Q_INVOKABLE QStringList coloursDark() const;     // colours no group on stage can show

public:
    // TRACK_APP_ANI_R561: the animation lasers by hand (r561_ani.inc.cpp)
    bool aniHand() const;
    bool aniOn() const;
    void setAniOn(bool on);
    QString aniProgram() const;
    bool aniPicked() const;
    bool aniQueued() const;              // his pick waits for the next section
    QString aniSection() const;
    int aniIndex() const;
    int aniCount() const;
    QString aniNote() const;
    Q_INVOKABLE QVariantList aniMenu() const;   // the list: name, lab, now
    Q_INVOKABLE void aniPick(int index); // from the list; -1 = ENGINE'S
    Q_INVOKABLE void aniStep(int dir);   // -1 / +1 through the list, 0 = ENGINE'S
    Q_INVOKABLE void aniAuto();
    // TRACK_APP_ROOM_R563: ROOM as his drawing, with the DMX addresses (r563_room.inc.cpp) - only read
    Q_INVOKABLE void markMoment();                 // TRACK_APP_WIRELOG_R726: "sig:mark", a finger held on the clock
    /* TRACK_APP_FREEZE_R727 (trackfreeze.h; trackcontrol6.cpp): all light and every motor stand still while a finger is on it */
    Q_INVOKABLE void freezeHand(int hand, bool down);        // 0 the desk's page, 1 a controller's button, 2 a phone
    bool freezing() const;                         // from the finger until the light is the engine's again
    bool freezeReady() const;                      // the show is on, and it is not the start scene
    void r726Said(qreal sent, qreal got);          // a new beat: when the bridge sent it (0: it does not say) and when it was here, epoch ms
    Q_INVOKABLE QVariantList roomMap() const;      // x, y, k, l, c, dmx, t (a name), on (in the show)
    Q_INVOKABLE QVariantMap roomShape() const;     // aspect, shelf, pillars, dj
private:
    QString r561AniKey() const;
    bool r561Picked() const;
    QString r561FigureKey(const TrackFuncInfo &info) const;
    QList<QPair<QString, quint32> > r561Figures() const;
    quint32 r561FigureIn(const QString &fk, const QString &colour) const;
    int r561IndexNow(const QList<QPair<QString, quint32> > &menu) const;
    void r561AniCast(QSet<QString> &castSet, const QString &state, int secStart, const QString &nextState);
    void r561AniMotionIn(const QString &key, const QString &colour, quint32 &mf, bool still);
    void r561Changed(const QString &why);
    bool m_r561On = false;               // ON: on stage until AUTO
    QString m_r561Fig;                   // his figure for this section ("kind|figure"), "" = the engine's
    quint32 m_r561FigFid = UINT_MAX;     // the programme he stepped to
    int m_r561PickSec = -1;              // the section it holds for (its first beat)
    QString m_r561PickState;
    bool m_r561Queued = false;           // without ON: his pick waits for the next section
    QString m_r561NextState;
    int m_r561Sec = -1;
    qint64 m_r561CastMs = 0;             // TRACK_APP_FIX_R570: the last beat's cast (a pause = none for 2 s)
    qint64 m_r561PickMs = 0;             // TRACK_APP_FIX_R570: when he picked                  // the section now
    QString m_r561State;
    QString m_r561Shown;                 // what the page shows (told when it changes)
    QString m_r561Note;
    mutable QHash<quint32, QString> m_r561FigOf;
    mutable int m_r561FigStamp = -1;
};

#endif // TRACKENGINE_H
