/*
  Q Light Controller Plus - TRACK
  trackhands.h

  TRACK_APP_HANDS_R714 (Tobias 12-25, the mockup of page 3: "Alt er godkendt"): CONTROL's third page. A key is what his finger
  IS in the room: it draws with the lasers, it plucks them, it gives the light a push, it rubs a fire, it pulls the room over like
  a bell. This file is the frame they all stand in: one class a play, with nothing in it but plain numbers - where the lamps
  hang, where his fingers are, which beat it is - so that every landing can be tried without a lamp and without QLC+
  (r25/a/t/t_hands.cpp plays the mockup's own logic.js). trackcontrol3.cpp is the other side: it gives the plays the room and puts
  what they draw on the DMX, the way page 1 and 2 do.

    TrackHandStage   the room, the clock, his fingers, and what a play has to say (a landing, a ring, a line in the log)
    TrackHandLight   one lamp in one frame: the engine's own light on it, the play's, its colour, where a head looks
    TrackHand        a play: down / move / up, tick, light, section

  MEASURES. All sums are in ROOM LENGTHS, as the mockup's: u across (0 .. TRACK_HAND_WIDE), v along (0 the DJ .. 1 the back wall),
  so that a circle is a circle. Leans are in degrees off straight down, as a vector (across, along).
  TRACK_APP_TRUEROOM_R720: that is the DRAWING's measure, for his fingers, the marks and how the light runs from lamp to lamp. Where a
  head has to lean is reckoned in the real room, which has another shape: trackHandTrue().
  THE CLOCK is beats; a multiple of 4 is a 1. It only runs forward: the DJ's loop or jump puts it on to the next bar.
  Plain C++17 / C++20, no Qt.
*/

#ifndef TRACKHANDS_H
#define TRACKHANDS_H

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "trackaim.h"

#define TRACK_HAND_WIDE     0.625    // the drawing's width in room lengths (560 / 896)
#define TRACK_HAND_DROP     (1.7 / TRACK_AIM_LONG)           // from a lamp down to a person's height, in the real room's lengths: most of them; each has its own
#define TRACK_HAND_PAN      180.0    // the motors, degrees a second, as CONTROL reckons with them (CONTROL_PAN_SPEED ...
#define TRACK_HAND_TILT     110.0    // ... CONTROL_TILT_SPEED)
#define TRACK_HAND_LEAN     87.0     // no aim is further off straight down than this (a hair under level)

inline double trackHandClamp(double x, double a = 0.0, double b = 1.0) { return x < a ? a : x > b ? b : x; }
inline double trackHandFrac(double x) { return x - std::floor(x); }
inline double trackHandWrap(double a) { return trackHandFrac(a / 6.283185307179586 + 0.5) * 6.283185307179586 - 3.141592653589793; }

/** A place as seen from a lamp (room lengths off it) -> how a head leans to look there, degrees; and the way back */
struct TrackHandVec { double u = 0.0, v = 0.0; };
inline double trackHandLong(const TrackHandVec &a) { return std::hypot(a.u, a.v); }
inline TrackHandVec trackHandTimes(const TrackHandVec &a, double k) { TrackHandVec o; o.u = a.u * k; o.v = a.v * k; return o; }
/** From a lamp to a place on the map as it is in the real room: in its lengths (TRACK_AIM_LONG metres), both ways */
inline TrackHandVec trackHandTrue(const TrackHandVec &lamp, const TrackHandVec &place)
{
    double x = place.u / TRACK_HAND_WIDE, y = place.v;
    trackAimIn(&x, &y);
    TrackHandVec o;
    o.u = (x - lamp.u / TRACK_HAND_WIDE) / TRACK_AIM_ASPECT;
    o.v = y - lamp.v;
    return o;
}
/** `drop`: how far the plane is under that lamp, in the same lengths as `off` */
inline TrackHandVec trackHandLean(const TrackHandVec &off, double drop)
{
    const double l = trackHandLong(off);
    return l < 1e-6 ? TrackHandVec() : trackHandTimes(off, std::min(TRACK_HAND_LEAN, std::atan(l / drop) * 57.29577951308232) / l);
}
inline TrackHandVec trackHandOff(const TrackHandVec &lean, double drop)
{
    const double l = trackHandLong(lean);
    return l < 1e-6 ? TrackHandVec() : trackHandTimes(lean, drop * std::tan(std::min(l, 89.0) / 57.29577951308232) / l);
}

/** From here with this speed so that it stands at `to` with speed `w` after `time`: real momentum, an exact landing. s = 0 .. 1 */
inline double trackHandGlide(double from, double speed, double to, double w, double time, double s)
{
    const double s2 = s * s, s3 = s2 * s;
    return from * (2 * s3 - 3 * s2 + 1) + speed * time * (s3 - 2 * s2 + s) + to * (3 * s2 - 2 * s3) + w * time * (s3 - s2);
}

/** There at an even speed with soft ends: the motors like it, and it looks like a pendulum */
inline double trackHandSoft(double s, double ends = 0.27)
{
    s = trackHandClamp(s);
    const double v = 1.0 / (1.0 - ends);
    return s < ends ? v * s * s / 2.0 / ends : s > 1.0 - ends ? 1.0 - v * (1.0 - s) * (1.0 - s) / 2.0 / ends : v * (s - ends / 2.0);
}

/** The same "dice" for the same two numbers, 0 .. 1; and a flicker made of them, `rate` changes a beat */
inline double trackHandHash(double a, double c) { return trackHandFrac(std::sin(a * 127.1 + c * 311.7) * 43758.5453); }
inline double trackHandFlicker(double b, int i, double rate)
{
    const double t = b * rate, n = std::floor(t), s = t - n;
    return trackHandHash(n, i) * (1.0 - s) + trackHandHash(n + 1.0, i) * s;
}

/* ---- colours ---- */

/** A lamp that mixes (heads, strobe lamps, Minis): the room's colour, its partner, or one of the play's own; `white` 0 .. 1 on the way to white */
struct TrackHandColour
{
    enum From { Room = 0, Other, Own, PlayerA, PlayerB };        // TRACK_APP_GAMES_R733: the players' (TrackGame::hues)
    int from = Room;
    unsigned rgb = 0xFFFFFFu;            // Own: red << 16 | green << 8 | blue, as on a screen
    double white = 0.0;
};
inline TrackHandColour trackHandRoom(double white = 0.0) { TrackHandColour c; c.white = trackHandClamp(white); return c; }
inline TrackHandColour trackHandOther(double white = 0.0) { TrackHandColour c; c.from = TrackHandColour::Other; c.white = trackHandClamp(white); return c; }
inline TrackHandColour trackHandOwn(unsigned rgb, double white = 0.0) { TrackHandColour c; c.from = TrackHandColour::Own; c.rgb = rgb; c.white = trackHandClamp(white); return c; }

/** A laser beam has a fixed colour, and is lit or not */
enum TrackHandBeamColour { TrackBeamOff = 0, TrackBeamRoom, TrackBeamOther, TrackBeamRed, TrackBeamOrange, TrackBeamWhite, TrackBeamPlayerA, TrackBeamPlayerB };

/* ---- the room ---- */

struct TrackHandLamp
{
    enum Kind { Bars = 0, Strobes, Heads, Laser, Minis };        // (TrackControl's own order)
    int kind = Heads;
    int dmx = 0;
    double u = 0.3, v = 0.5;             // where it hangs
    double drop = TRACK_HAND_DROP;       // a head: how far under it a person's height is, in the real room's lengths
    bool on = true;                      // its group is on tonight (and nobody else has it: the ball's heads are not)
    bool known = false;                  // a head whose aim CONTROL knows (else it only lights)
    TrackHandVec lean;                   // ... how it leans NOW, degrees off straight down
    double pan = -1.0, tilt = -1.0;      // ... and its motors, 0 .. 65535 (-1: nobody knows)
    int columnPan = -1, columnTilt = -1; // TRACK_APP_PILLAR_R717: his own aim at the pillar under the wine shelf, "Soejle stop" (-1: his show has none)
};

struct TrackHandBeam                     // one beam of a laser bar: from its eye straight across to the wall or the shelf
{
    int lamp = 0;                        // TrackHandStage::lamps' index
    int eye = 0;                         // 0 .. 7, 0 nearest the back wall
    double v = 0.0, u0 = 0.0, u1 = 0.0;
};

/* ---- his fingers ---- */

struct TrackHandFinger
{
    struct At { double b = 0.0, u = 0.0, v = 0.0, now = 0.0; };          // beats, the place, seconds
    int id = 0;
    TrackHandVec p, p0, was;             // now, where it went down, and before this move
    double b0 = 0.0;                     // when it went down
    std::vector<At> way;                 // the last quarter of a beat of it, at least two places
    TrackHandVec speed;                  // up(): room lengths a beat over that quarter (nought when it stood, or was taken away)
    bool gone = false;                   // up(): taken away (the system, a hidden page, a lost phone), not lifted
    /* the play's own notes on it */
    int tag = 0;
    double n0 = 0.0, n1 = 0.0;
    TrackHandVec at0;
};

#define TRACK_HAND_TO_DROP      8.5      // beats: TRACK_APP_LANDDROP_R726, two bars and a finger that is a little early
#define TRACK_HAND_TO_DROP_BAR  4.5      // ... one bar: what is dark while it waits (BOUNCE), or answers a finger (HARP)

struct TrackHandStage
{
    /* the clock */
    double b = 0.0;                      // now
    double ago = 0.0;                    // TRACK_APP_PUSH_R716: ... and so many beats before it his finger did what is told now (a phone's way to us; the desk: nought)
    double db = 0.0;                     // since the last tick (0 .. 0.5)
    double beat = 0.5;                   // a beat in seconds
    double dt = 0.01;                    // seconds since the last frame
    double now = 0.0;                    // seconds, whatever the deck does
    bool still = false;                  // the deck stands still: no 1 will come. Only a tool (LASER) plays on then
    bool fresh = false;                  // TRACK_APP_NEWPLAY_R725: (in section()) he has only just started it: it is the new section's
    double end = 1e9;                    // where the section ends (1e9: nobody knows)
    bool quiet = false;                  // a break, an intro, an outro: no kick, soft landings
    bool kick = true;                    // TRACK_APP_PILLAR_R717: there is a kick on the beat that plays now
    bool black = false;                  // BLACKOUT is on: only what he plays is lit
    bool top = false;                    // TRACK_APP_ONTOP_R717: the rest of the room plays on: nothing glows round what he plays
    bool barsPlay = false;               // TRACK_APP_LASERTOP_R728: ... and the engine has a programme on the laser bars now
    double drop = 1e9;                   // TRACK_APP_LANDDROP_R726: where the next section begins, when it is a drop (1e9: it is not, or nobody knows)
    double next1(double least = 0.25) const { return std::ceil((b + least) / 4.0) * 4.0; }
    /** TRACK_APP_LANDDROP_R726 (Tobias 12-27: PILLAR's burst came one bar before the drop): is there a drop to land on instead of the 1? */
    bool nears(double least, double most = TRACK_HAND_TO_DROP) const { return drop - b >= least && drop - b <= most; }
    /** ... the drop when there is, else the next 1. (A break and a build pull nothing) */
    double lands(double least = 0.25, double most = TRACK_HAND_TO_DROP) const { return nears(least, most) ? drop : next1(least); }
    /* the room */
    std::vector<TrackHandLamp> lamps;
    std::vector<TrackHandBeam> beams;    // from the DJ to the back wall
    /* TRACK_APP_THUNDER_R733: what the song does now (trackthunder.h) */
    int part = 0;                        // TrackThunder::Part
    double section = -1e9;               // where this section began, on this clock
    int sounds = 0;                      // this beat's quarters (bits) with the song's own small sounds: hats in a groove, stabs and hits in a break
    bool dark = false;                   // the engine has the room dark: the music stopped
    bool tiles = false;                  // he has picked the colours himself
    double energy = 0.0;                 // the slider, 0 .. 1
    bool held = false;                   // TRACK_APP_HITSTORM_R734: he holds the heads in a position
    std::function<int(int)> kicks;       // is there a kick so many beats from now? (0: no)
    std::function<int(int)> bigs;        // ... one of the drop's own big hits: how big (0: none)
    std::function<int(const TrackHandVec &)> sees;               // how many of the heads that are on see this place (pillars); empty: nobody knows
    std::function<bool(const TrackHandLamp &, const TrackHandVec &)> seesOne;      // TRACK_APP_SHELF_R733: does this head see it (pillars, the wine shelf)
    /* his fingers, this play's only, in the order they came */
    std::vector<TrackHandFinger> fingers;
    /* what a play has to say; the frame does it when the call is over */
    enum { NoLanding = 0, RoomLanding, OwnLanding };
    int land = NoLanding;                // the whole room once (a break: only the heads). OwnLanding: it is his hit, BLACKOUT does not take it
    struct Ring { double u = 0.0, v = 0.0, seconds = 0.5; };
    std::vector<Ring> rings;             // controlBurst()
    std::vector<std::string> logs;       // sig:control:<...>
    void ring(const TrackHandVec &p, double beats) { Ring r; r.u = p.u; r.v = p.v; r.seconds = beats * beat; rings.push_back(r); }
    /* dice of its own: the engine's are never drawn */
    unsigned seed = 1;
    double dice() { seed = seed * 1103515245u + 12345u; return double((seed >> 16) & 0x7FFF) / 32768.0; }
};

/* ---- the light ---- */

struct TrackHandLight                    // one lamp, one frame
{
    double m = 1.0;                      // the engine's own light on it (0 = out)
    double l = 0.0;                      // the play's (the brighter of the two is seen)
    TrackHandColour colour;
    double glow = 0.0;                   // TRACK_APP_WHITE_R718: so much of l is only the room's glow round the play (trackHandOut()) ...
    bool pale = false;                   // TRACK_APP_THUNDER_R733: white as WHITE makes it on this lamp (a strobe lamp: its W), whatever `colour` says
    bool heat = false;                   // ... and this lamp's light has colours of its own (FIRE): WHITE leaves both alone
    unsigned char eyes[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };          // a bar: TrackHandBeamColour for each beam (l > 0 and all 0 = the whole bar in the room's colour)
    /* a head */
    enum Aim { NoAim = 0, Place, Lean, Motor };          // NoAim: the engine's; Place: a place in the room (u, v), also beyond a wall; Lean:
                                                         // degrees off straight down, across and along; Motor: exactly this pan and tilt
    int aim = NoAim;
    TrackHandVec at;
    int pan = 0, tilt = 0;               // Motor: 0 .. 65535
    double quick = 7.0;                  // how it gets there: 7 = brakes into the spot (a finger); 40 = right behind a movement the play has reckoned out itself
    bool lit = false;                    // full light in a long swing too (else little, and full on the spot, as under his finger)
    bool clear = false;                  // Place: a head with a pillar between it and the place stays dark (where two others see it)
    double pool = 0.0;                   // the beam: metres across on the floor (0: the engine's zoom) ...
    double way = -1.0;                   // ... at this distance from the lamp in room widths (-1: at the place it looks at. A beam that sways keeps ONE zoom: say one)
};
typedef std::vector<TrackHandLight> TrackHandFrame;              // one a lamp, TrackHandStage::lamps' order

/** The brighter light has the lamp */
inline void trackHandRaise(TrackHandLight &p, double l, const TrackHandColour &c)
{
    if (l > p.l)
    {
        p.l = l;
        p.colour = c;
    }
}
inline void trackHandLight(TrackHandLight &p, int eye, int colour) { p.l = 1.0; p.eyes[eye & 7] = static_cast<unsigned char>(colour); }
/** The room out: the engine's light and what is drawn so far; the heads (not under BLACKOUT) at `glow` in the room's colour */
inline void trackHandOut(const TrackHandStage &s, TrackHandFrame &f, double glow)
{
    for (size_t i = 0; i < f.size(); i++)
    {
        TrackHandLight clean;
        clean.m = 0.0;
        clean.l = s.lamps[i].kind == TrackHandLamp::Heads && s.black == false && s.top == false ? glow : 0.0;
        clean.glow = clean.l;            // TRACK_APP_WHITE_R718
        f[i] = clean;
    }
}
inline void trackHandAim(TrackHandLight &p, const TrackHandVec &place, double pool, double quick = 7.0)
{
    p.aim = TrackHandLight::Place;
    p.at = place;
    p.pool = pool;
    p.quick = quick;
}

/* ---- what its page draws: plain values under names ---- */

struct TrackHandMarks
{
    std::map<std::string, double> numbers;               // x, y are ROOM PLACES 0 .. 1 (place() makes them)
    std::map<std::string, std::string> words;
    std::map<std::string, std::vector<double> > lists;
    std::map<std::string, std::vector<TrackHandMarks> > rows;
    void place(const char *x, const char *y, const TrackHandVec &p)
    {
        numbers[x] = p.u / TRACK_HAND_WIDE;
        numbers[y] = p.v;
    }
};

/* ---- a play ---- */

class TrackHand
{
public:
    virtual ~TrackHand() {}
    enum Takes { TakesRoom = 1, TakesBars = 2 };         // the heads and the rest of the room; the laser bars' beams
    virtual const char *name() const = 0;                // the page's word: "SWING"
    virtual int takes() const { return TakesRoom; }      // what it wants for itself: the one touched last has it (only LASER and HARP say TakesBars)
    virtual bool needsBars() const { return false; }     // its key is only there with laser bars
    virtual bool key() const { return true; }            // it has a key on page 3
    /** a tool, not something that runs: its key is gold only while it is chosen, a section does not end it, nothing is given back (LASER) */
    virtual bool tool() const { return false; }
    /** his key is gold: something of it goes on */
    virtual bool runs() const = 0;
    /** ... or it is over and still rings out (a chord, a bang) */
    virtual bool lives() const { return runs(); }
    /** it goes on by itself, no finger on it (a chip) */
    virtual bool goesOn() const { return runs(); }

    /* his finger. `f` is in s.fingers already (down, move) and not any more (up) */
    virtual void down(TrackHandFinger &f, TrackHandStage &s) = 0;
    virtual void move(TrackHandFinger &f, TrackHandStage &s) { (void)f; (void)s; }
    virtual void up(TrackHandFinger &f, TrackHandStage &s) { (void)f; (void)s; }

    /** every frame while it lives, before light(): what falls on a beat falls here (s.b has passed it) */
    virtual void tick(TrackHandStage &s) = 0;
    /** its light over the frame as it is: trackHandOut() first when it wants the room dark */
    virtual void light(const TrackHandStage &s, TrackHandFrame &f) = 0;
    /** a new section's first beat (s.b is on it); `held`: a finger of his is on this play, then it keeps what it holds.
     *  Returns true when it made the landing itself (FIRE's bang); else the whole room comes when it ends here */
    virtual bool section(TrackHandStage &s, bool held) { (void)s; if (held == false) stop(); return false; }
    /** TRACK_APP_NEWPLAY_R725: it runs to an end of its own and is on its way there (ROULETTE's light): a section line does not cut it */
    virtual bool finishes() const { return false; }
    /** TRACK_APP_LANDDROP_R726: the drop it waits for (the stage's clock; -1: it waits for none). Its key says so */
    virtual double waits() const { return -1.0; }
    /** ... one more tap on its key: not the drop then, now. False: it has no such thing, the room is back on the 1 as ever */
    virtual bool instead(TrackHandStage &s) { (void)s; return false; }
    /** TRACK_APP_THUNDER_R733: a drop's first beat is its own (the others step aside for the whole room's) */
    virtual bool drops() const { return false; }
    /** ... tapped off: over on this beat */
    virtual double given(const TrackHandStage &s) const { return s.next1(0.15); }
    /** over, now: nothing of it is left. The frame makes the landing (landing()) when it was given back on a 1 */
    virtual void stop() = 0;
    virtual int landing() const { return TrackHandStage::RoomLanding; }
    /** another play has the bars' beams now (LASER and HARP) */
    virtual void robbed(TrackHandStage &s) { (void)s; }
    /** the breath before a bang of its own: everything is black */
    virtual bool hushes(double b) const { (void)b; return false; }
    /** TRACK_APP_WHITE_R718: its colours are what it is (FIRE's heat): WHITE does not take them */
    virtual bool ownHeat() const { return false; }
    /** TRACK_APP_GAMES_R733: it has a beat of its own: a deck that stands, another track, a drop's first beat do not end it nor cover it */
    virtual bool ownClock() const { return false; }
    virtual void marks(const TrackHandStage &s, TrackHandMarks *m) const { (void)s; (void)m; }

    double back = -1.0;                  // given back: over on this beat (the frame's)
};

#endif // TRACKHANDS_H
