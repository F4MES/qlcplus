/*
  Q Light Controller Plus - TRACK
  trackheads.cpp

  See trackheads.h (TRACK_APP_ROOMFIGURES_R712).
*/

#include "trackheads.h"

#include <QMutexLocker>
#include <algorithm>
#include <cmath>

#include "doc.h"
#include "efx.h"
#include "efxfixture.h"
#include "fadechannel.h"
#include "fixture.h"
#include "genericfader.h"
#include "mastertimer.h"
#include "qlcchannel.h"
#include "scene.h"
#include "universe.h"

// trackfigures.h numbers the shapes as EFX does
static_assert(int(EFX::Circle) == int(FigCircle) && int(EFX::Eight) == int(FigEight) && int(EFX::Line) == int(FigLine)
              && int(EFX::Line2) == int(FigLine2) && int(EFX::Diamond) == int(FigDiamond) && int(EFX::Square) == int(FigSquare)
              && int(EFX::SquareChoppy) == int(FigSquareChoppy) && int(EFX::SquareTrue) == int(FigSquareTrue)
              && int(EFX::Leaf) == int(FigLeaf) && int(EFX::Lissajous) == int(FigLissajous), "the shapes' numbers");

#define HEADS_LEAP      0.012            // a target that leaves its way by more than this in one tick (12 cm) leapt
#define HEADS_FRESH     0.030            // ... while its way is not known yet
#define HEADS_EASE      0.07             // a tick's share of a small change (the slider, the melody): there in a second
#define HEADS_LEAST_MS  350.0            // the shortest glide after a leap
#define HEADS_MOST_MS   3500.0
#define HEADS_CLOSING   50               // ticks, at most, that the heads stand when this layer is asked to go
#define HEADS_PAN       142.0            // the motors' own speed (DMX units a second): the picture never runs ahead of them
#define HEADS_TILT      150.0
#define HEADS_HOP_MS    120.0            // TRACK_APP_HEADSHOWS_R729: a hop goes as fast as they can: the shortest one ...
#define HEADS_LIGHT     0.5              // ... and a tick's most of a head's light, on and off: two ticks

bool TrackHeads::Want::same(const Want &o) const
{
    return position == o.position && prog == o.prog && efx == o.efx && shape == o.shape && rotation == o.rotation
        && fx == o.fx && fy == o.fy && std::fabs(width - o.width) < 0.5 && std::fabs(height - o.height) < 0.5
        && std::fabs(dx - o.dx) < 0.05 && std::fabs(dy - o.dy) < 0.05 && std::fabs(out - o.out) < 0.05
        && spread == o.spread && fan == o.fan && mirror == o.mirror && std::fabs(fader - o.fader) < 0.004
        && std::fabs(roundMs - o.roundMs) <= 0.02 * o.roundMs && std::fabs(most - o.most) < 0.004;
}

TrackHeads::TrackHeads(Doc *doc)
    : m_doc(doc)
{
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
        m_plan.h[i] = TrackFigHead();
    m_plan.prog = ProgNone;
    m_plan.rx = m_plan.ry = 0.0;
    m_plan.push = 1.0;
    m_doc->masterTimer()->registerDMXSource(this);
}

TrackHeads::~TrackHeads()
{
    m_doc->masterTimer()->unregisterDMXSource(this);
    if (m_fader.isNull() == false)
        m_fader->requestDelete();
    if (m_light.isNull() == false)
        m_light->requestDelete();
    if (m_beam.isNull() == false)
        m_beam->requestDelete();
}

void TrackHeads::setBeams(bool on)
{
    QMutexLocker locker(&m_lock);
    m_beams = on;
}

/** TRACK_APP_BEAMS_R740 (Tobias 12-30: "overrider alt, saa uanset sektionskifte og sang/program, skal straalen vaere stram"): every head's narrowest
 *  beam in a fader of its own above all the others - the engine's zooms, the ball, CONTROL, his own scenes. Off: it lets go, and what is under it zooms again */
void TrackHeads::beamsOf(Universe *uni)
{
    if (uni == nullptr)
        return;
    if (m_beams == false || m_known == false)
    {
        if (m_beam.isNull() == false && m_beam->channelsCount() > 0)
            m_beam->removeAll();
        return;
    }
    if (m_beam.isNull() || uni->faders().contains(m_beam) == false)
    {
        m_beam = uni->requestFader(Universe::SimpleDesk);
        m_beam->setBlendMode(Universe::ReplaceBlend);
        m_beam->setName(QStringLiteral("TRACK heads' beams"));
    }
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
    {
        const Head &h = m_heads[i];
        if (h.dmx == 0 || h.zoom == QLCChannel::invalid())
            continue;
        const quint32 value = quint32(h.zoomTight);
        m_beam->updateChannel(m_doc, uni, h.fixture, h.zoom, [value](FadeChannel &fc) {
            fc.setStart(value);
            fc.setCurrent(value);
            fc.setTarget(value);
            fc.setElapsed(0);
            fc.setReady(false);
            fc.setFadeTime(0);
        });
    }
}

bool TrackHeads::build(const QList<quint32> &fixtures)
{
    Head made[TRACK_FIG_HEADS];
    int found = 0;
    bool known = true;
    foreach (quint32 id, fixtures)
    {
        Fixture *fxi = m_doc->fixture(id);
        const int row = fxi != nullptr && fxi->universe() == 0 ? trackFigIndex(int(fxi->address()) + 1) : -1;
        if (row < 0 || made[row].dmx != 0)
        {
            known = false;
            break;
        }
        Head &h = made[row];
        h.fixture = id;
        h.dmx = trackFigRow(row);
        h.address = int(fxi->address());
        h.pan = fxi->channelNumber(QLCChannel::Pan, QLCChannel::MSB);
        h.panFine = fxi->channelNumber(QLCChannel::Pan, QLCChannel::LSB);
        h.tilt = fxi->channelNumber(QLCChannel::Tilt, QLCChannel::MSB);
        h.tiltFine = fxi->channelNumber(QLCChannel::Tilt, QLCChannel::LSB);
        h.dimmer = fxi->masterIntensityChannel();            // TRACK_APP_HEADSHOWS_R729 (as TrackEngine::dimmerChannel())
        for (quint32 c = 0; h.dimmer == QLCChannel::invalid() && c < fxi->channels(); c++)
            if (fxi->channel(c) != nullptr && fxi->channel(c)->group() == QLCChannel::Intensity && fxi->channel(c)->colour() == QLCChannel::NoColour)
                h.dimmer = c;
        h.zoom = QLCChannel::invalid();                      // TRACK_APP_BALL_R733
        for (quint32 c = 0; c < fxi->channels(); c++)
        {
            const QLCChannel *ch = fxi->channel(c);
            if (ch == nullptr || (ch->preset() != QLCChannel::BeamZoomSmallBig && ch->preset() != QLCChannel::BeamZoomBigSmall))
                continue;
            h.zoom = c;
            h.zoomTight = ch->preset() == QLCChannel::BeamZoomSmallBig ? 0 : 255;
        }
        // pan, fine, tilt, fine side by side, as on the Shark: the two bytes of a value go out together
        if (h.pan == QLCChannel::invalid() || h.tilt == QLCChannel::invalid()
            || h.panFine != h.pan + 1 || h.tiltFine != h.tilt + 1)
            known = false;
        found++;
    }
    known = known && found >= 3;         // never a wash of one or two lamps
    bool same = known && m_known;
    for (int i = 0; same && i < TRACK_FIG_HEADS; i++)
        same = made[i].dmx == m_heads[i].dmx && (made[i].dmx == 0 || (made[i].fixture == m_heads[i].fixture && made[i].pan == m_heads[i].pan
                                                                     && made[i].tilt == m_heads[i].tilt));
    if (same)
        return true;
    QMutexLocker locker(&m_lock);
    letGo();
    if (m_light.isNull() == false)
        m_light->removeAll();            // TRACK_APP_HEADSHOWS_R729
    if (m_beam.isNull() == false)
        m_beam->removeAll();             // TRACK_APP_BEAMS_R740 (written again on the next tick)
    m_whole = true;
    m_showOn = false;
    m_on = false;
    m_closing = 0;
    m_known = known;
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
        m_heads[i] = known ? made[i] : Head();
    for (int id = 1; known && id < TrackShow::Count; id++)
        shared(id);                      // TRACK_APP_HEADSHOWS_R729: who has which place: worked out while the show is loaded
    return known;
}

bool TrackHeads::planOf(const Want &w, TrackFigPlan *plan) const
{
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
    {
        plan->h[i] = TrackFigHead();
        plan->h[i].dmx = m_heads[i].dmx;
    }
    if (w.prog != ProgNone)
        return trackFigPlanProg(plan, w.prog, w.fader);
    const bool figure = w.efx != nullptr || w.figure;
    return trackFigPlanAim(plan, w.position.constData(), w.shape, figure ? w.width : 0.0, figure ? w.height : 0.0, w.rotation,
                           w.dx, w.dy, w.out, w.fader);
}

double TrackHeads::fits(const Want &w) const
{
    TrackFigPlan plan;
    if (m_known == false || planOf(w, &plan) == false)
        return 1.0;
    if (w.prog != ProgNone)
        return trackFigFit(plan, w.roundMs / 1000.0, w.prog == ProgGather || w.prog == ProgRise,
                           [&](int i, double a, double size) { return trackFigProgAt(plan, i, a, size); });
    if (w.efx == nullptr && w.figure == false)
        return 1.0;
    // (where each head starts on the figure does not change how fast it goes round)
    return trackFigFit(plan, w.roundMs / 1000.0, false, [&](int i, double a, double size) {
        return trackFigAimAt(plan, i, w.shape, a, w.rotation, w.fx, w.fy, w.width, w.height, w.mirror, size); });
}

int TrackHeads::round(const Want &w, double raw, int tier, double beatMs, int was) const
{
    TrackFigPlan plan;
    plan.in = &trackAimSketch();         // TRACK_APP_TRUEROOM_R720: as many beats as before (trackaim.h says why)
    if (m_known == false || planOf(w, &plan) == false || w.prog != ProgNone)
        return int(raw + 0.5);
    return trackFigRound(plan, raw, w.width, w.height, tier, w.fader, beatMs, was, [&](int i, double a, double size) {
        return trackFigAimAt(plan, i, w.shape, a, w.rotation, w.fx, w.fy, w.width, w.height, w.mirror, size); });
}

bool TrackHeads::aimOf(const char *position, quint32 fixture, int *pan16, int *tilt16) const
{
    if (m_known == false)
        return false;
    Want w;
    w.position = position;
    w.fader = 0.60;
    TrackFigPlan plan;
    if (planOf(w, &plan) == false)
        return false;
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
    {
        const TrackFigPlace at = { plan.h[i].cx, plan.h[i].cy };
        if (m_heads[i].dmx != 0 && m_heads[i].fixture == fixture)
            return trackFigTo(m_heads[i].dmx, at, pan16, tilt16, -1, -1);
    }
    return false;
}

void TrackHeads::want(const Want &w)
{
    if (m_known == false)
        return;
    if (m_on && w.same(m_want))
        return;
    TrackFigPlan plan;
    if (planOf(w, &plan) == false)
    {
        off();
        return;
    }
    const double size = std::fmin(fits(w), w.most);
    QMutexLocker locker(&m_lock);
    if (m_on == false || w.efx != m_want.efx)
    {
        m_efxElapsed = 0;
        for (int i = 0; i < TRACK_FIG_HEADS; i++)
            m_heads[i].started = false;
    }
    if (m_on == false || w.prog != m_want.prog)
        m_progNew = true;
    // the same picture a little bigger or further out: eased; another picture: the light glides over (writeDMX)
    const bool same = m_on && w.position == m_want.position && w.prog == m_want.prog && w.shape == m_want.shape
                   && w.rotation == m_want.rotation && (w.efx != nullptr) == (m_want.efx != nullptr);
    if (m_on == false)
        m_first = true;
    m_want = w;
    m_goal = plan;
    m_goalSize = size;
    if (same == false)
    {
        m_plan = plan;
        m_size = size;
        for (int i = 0; i < TRACK_FIG_HEADS; i++)
            m_heads[i].leap = true;
    }
    m_on = true;
}

void TrackHeads::phase(double at, double rate)
{
    QMutexLocker locker(&m_lock);
    m_progAt = at;
    m_progRate = rate;
}

void TrackHeads::off(bool waits)
{
    QMutexLocker locker(&m_lock);
    if (m_on || (waits && m_closing > 0))
        m_closing = HEADS_CLOSING;
    m_on = false;
    m_showOn = m_showOpen = false;       // TRACK_APP_HEADSHOWS_R729
    m_part = 1.0;
    m_pass.clear();                      // TRACK_APP_SMOOTH_R733
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
    {
        m_heads[i].waits = 0.0;
        m_heads[i].glints = m_heads[i].goes = m_heads[i].home = m_heads[i].slow = false;       // TRACK_APP_BALL_R733
    }
}

void TrackHeads::line(const TrackLine &l, double at, double rate)
{
    QMutexLocker locker(&m_lock);
    if (m_known == false)
        return;
    if (m_on == false && m_lineOn == false)
        m_first = true;                                      // (he holds a position of his own: from where the heads look now)
    m_line = l;
    m_lineOn = m_lineNew = true;
    m_lineAt = m_lineNow = at;
    m_lineRate = rate;
}

void TrackHeads::linePhase(double at, double rate)
{
    QMutexLocker locker(&m_lock);
    m_lineAt = at;
    m_lineRate = rate;
}

void TrackHeads::lineOff()
{
    QMutexLocker locker(&m_lock);
    if (m_lineOn == false)
        return;
    m_lineOn = false;
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
        m_heads[i].leap = true;                              // the light glides back to the engine's picture
}

/* ---- TRACK_APP_HEADSHOWS_R729: the programmes of trackshows.h ----
 * The same road as his line: another target for the seven, and the light glides over to it and back. What it has of its own: some places hang
 * higher than a person, and it takes light away from single heads - a team that hops, a head that turns over, a head that is more than about half
 * a metre beside its place. Everything else about the light is the engine's: the pump, the faders, BLACKOUT, his FLASH. */
void TrackHeads::showSpot(int spot)
{
    QMutexLocker locker(&m_lock);
    m_spot = spot;
}

const TrackShow &TrackHeads::shared(int id, int spot)
{
    const int key = id + TrackShow::Count * spot;            // TRACK_APP_PARTY_R731
    const auto it = m_shares.constFind(key);
    if (it != m_shares.constEnd())
        return it.value();
    TrackShow s;
    s.id = id;
    s.spot = trackShowParty(id, spot, nullptr) ? spot : int(TrackParty::Middle);
    trackShowShare(&s);
    trackShowSees(&s);                                       // TRACK_APP_SHELF_R733
    return m_shares.insert(key, s).value();
}

double TrackHeads::showAsks(int id, double beatMs)
{
    const TrackShow &s = shared(id);                         // (TRACK_APP_SHELF_R733: before the lock: it takes some ms the first time; m_shares is the GUI's)
    QMutexLocker locker(&m_lock);
    return trackShowAsks(s, beatMs / 1000.0);
}

bool TrackHeads::show(int id, double at, double rate, double way, double span, double part, bool open)
{
    const TrackShow &next = shared(id, m_spot);              // (TRACK_APP_SHELF_R733: before the lock)
    QMutexLocker locker(&m_lock);
    bool all = m_known && m_on;
    for (int i = 0; all && i < TRACK_FIG_HEADS; i++)
        all = m_heads[i].dmx != 0 && m_heads[i].dimmer != QLCChannel::invalid();
    if (all == false)
    {
        m_showOn = false;
        return false;
    }
    m_showAt = at;
    m_showRate = rate;
    m_showWay = way;
    m_showSpan = span;
    m_showPart = part;
    m_showOpen = open;
    if (m_showOn && m_show.id == id && m_show.spot == next.spot)
        return true;
    passes(id);                          // TRACK_APP_SMOOTH_R733
    leaveBall();                         // TRACK_APP_BALL_R733
    m_show = next;
    m_show.way = way;
    m_showNow = at;
    m_showOn = true;
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
    {
        Head &h = m_heads[i];
        h.leap = h.waits <= 0.0;
        h.stands = h.waits <= 0.0 && (id == TrackShow::Hop || id == TrackShow::Blink);
    }
    return true;
}

int TrackHeads::showTeam(int id, int dmx)
{
    QMutexLocker locker(&m_lock);
    const int i = trackFigIndex(dmx);
    if (i < 0)
        return 0;
    if (id == TrackShow::Blink)          // TRACK_APP_HOP_R733: its teams, every other one of them
        return m_showOn && m_show.id == id && m_hop.teams > 1 ? 1 + trackHopTeam(i, m_hop.teams) % 2 : 0;
    if (trackShowRounds(id))             // TRACK_APP_ROUND_R740: every other one round the pillar
        return 1 + trackRoundPlace(i) % 2;
    const TrackShow &now = m_showOn && m_show.id == id ? m_show : shared(id);
    return now.who[i] < 4 ? 1 : 2;       // (trackShowAt(): four and three; the propeller's middle goes with the first blade)
}

void TrackHeads::showBy(double ms)
{
    QMutexLocker locker(&m_lock);
    m_showBy = ms;
}

void TrackHeads::showPillar(bool on)
{
    QMutexLocker locker(&m_lock);
    if (on == m_showPillar)
        return;
    m_showPillar = on;
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
        m_heads[i].leap = true;
}

bool TrackHeads::pillarAims()
{
    const Scene *column = nullptr;
    const QString name = QString::fromUtf8("S\xc3\xb8jle stop");
    const QList<Function *> all = m_doc->functions();
    for (const Function *f : all)
    {
        const Scene *sc = column == nullptr && f->type() == Function::SceneType ? qobject_cast<const Scene *>(f) : nullptr;
        if (sc != nullptr && sc->name().startsWith(name, Qt::CaseInsensitive))
            column = sc;
    }
    if (column == nullptr)
        return false;
    const QList<SceneValue> values = column->values();
    double aims[TRACK_FIG_HEADS][2] = { };
    QMutexLocker locker(&m_lock);
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
    {
        const Head &h = m_heads[i];
        int at[4] = { -1, 0, -1, 0 };        // pan, its fine, tilt, its fine
        for (const SceneValue &sv : values)
        {
            const quint32 channels[4] = { h.pan, h.panFine, h.tilt, h.tiltFine };
            for (int k = 0; h.dmx != 0 && sv.fxi == h.fixture && k < 4; k++)
                if (sv.channel == channels[k])
                    at[k] = int(sv.value);
        }
        if (at[0] < 0 || at[2] < 0)
            return false;
        aims[i][0] = 256.0 * at[0] + at[1];
        aims[i][1] = 256.0 * at[2] + at[3];
    }
    std::copy(&aims[0][0], &aims[0][0] + 2 * TRACK_FIG_HEADS, &m_pillar[0][0]);
    return true;
}

/* ---- TRACK_APP_BALL_R733: the disco ball ---- */
void TrackHeads::showRound(const TrackPillarRun &r)          // TRACK_APP_ROUND_R740
{
    QMutexLocker locker(&m_lock);
    m_round = r;
}

void TrackHeads::showOrbit(const TrackOrbit &o)
{
    QMutexLocker locker(&m_lock);
    m_orbit = o;
}

void TrackHeads::showBall(bool on)
{
    QMutexLocker locker(&m_lock);
    if (on == m_showBall)
        return;
    leaveBall();
    m_showBall = on;
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
        if (trackOrbitPlace(i) >= 0)
            m_heads[i].leap = true;
}

bool TrackHeads::glint(int lamps, double ms, double full, double fall)
{
    QMutexLocker locker(&m_lock);
    if (m_known == false || m_on == false || m_lineOn)
        return false;
    bool any = false;
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
    {
        Head &h = m_heads[i];
        if ((lamps & (1 << i)) == 0 || trackOrbitPlace(i) < 0 || h.dmx == 0 || h.dimmer == QLCChannel::invalid())
            continue;
        if (h.glints)
        {
            h.hitMs = h.hitMs > 0.0 && ms > 0.0 ? ms : h.hitMs;          // (the deck's own time)
            any = true;
            continue;
        }
        const TrackShowPlace ball = trackShowBall(1.0);
        int pan = 0, tilt = 0;
        if (trackShowTo(h.dmx, ball, &pan, &tilt, int(h.pan16), int(h.tilt16)) == false)
            continue;
        const double way = 1.5 * 1000.0 / 256.0 / TRACK_GLINT_PAN * std::fmax(std::fabs(pan - h.pan16), std::fabs(tilt - h.tilt16));
        // (it may be further off by then: a half more, and a second at the least)
        h.leadMs = std::fmax(1000.0, TRACK_GLINT_FADE + 1.5 * way + TRACK_GLINT_WAIT);
        if (ms > 0.0 && TRACK_GLINT_FADE + way + TRACK_GLINT_WAIT > ms)
            continue;                    // it would come too late
        h.glints = any = true;
        h.goes = ms <= 0.0 && m_showBall;                    // (it stands there already: it stays)
        h.home = h.slow = false;
        h.hitMs = ms;
        h.fullMs = full;
        h.fallMs = fall;
    }
    return any;
}

void TrackHeads::glintOff()
{
    QMutexLocker locker(&m_lock);
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
    {
        Head &h = m_heads[i];
        if (h.glints && h.goes)
            h.home = h.slow = h.leap = true;
        h.glints = h.goes = false;
    }
}

void TrackHeads::leaveBall()
{
    // from the ball to whatever comes: in the dark, and softly back
    const bool there = m_showOn && (m_showBall || (m_show.id == TrackShow::Orbit && m_showNow < TRACK_SHOW_LANDS + TRACK_ORBIT_OUT));
    for (int i = 0; i < TRACK_FIG_HEADS && there; i++)
        if (trackOrbitPlace(i) >= 0 && m_heads[i].glints == false)
            m_heads[i].home = m_heads[i].slow = true;
}

void TrackHeads::beamOf(Universe *uni, Head &h, bool narrow)
{
    if (h.zoom == QLCChannel::invalid())
        return;
    if (narrow == false)
    {
        FadeChannel fc(m_doc, h.fixture, h.zoom);
        m_fader->remove(&fc);
        return;
    }
    const quint32 value = quint32(h.zoomTight);
    m_fader->updateChannel(m_doc, uni, h.fixture, h.zoom, [value](FadeChannel &fc) {
        fc.setStart(value);
        fc.setCurrent(value);
        fc.setTarget(value);
        fc.setElapsed(0);
        fc.setReady(false);
        fc.setFadeTime(0);
    });
}

void TrackHeads::showOff()
{
    QMutexLocker locker(&m_lock);
    if (m_showOn == false)
        return;
    passes(TrackShow::None);             // TRACK_APP_SMOOTH_R733
    leaveBall();                         // TRACK_APP_BALL_R733
    m_showOn = m_showOpen = false;
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
        m_heads[i].leap = m_heads[i].waits <= 0.0;           // home to the engine's own picture, as after his line
}

/* ---- TRACK_APP_SMOOTH_R733: another programme in the middle of a section comes from the DJ down through the room, head by head ---- */
void TrackHeads::pass(const QVector<double> &ms)
{
    QMutexLocker locker(&m_lock);
    m_pass = ms;
    for (int i = 0; ms.isEmpty() && i < TRACK_FIG_HEADS; i++)
        if (m_heads[i].waits > 0.0)
        {
            m_heads[i].waits = 0.0;
            m_heads[i].leap = true;
            m_heads[i].stands = m_showOn && (m_show.id == TrackShow::Hop || m_show.id == TrackShow::Blink);
        }
}

void TrackHeads::passes(int next)
{
    // (m_show is still the old one)
    const bool may = m_pass.count() == TRACK_FIG_HEADS && m_lineOn == false && (next != m_show.id || m_showOn == false) && m_showPillar == false;
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
        m_heads[i].waits = may ? m_pass.at(i) : 0.0;
    m_pass.clear();
    m_was = m_show;
    m_wasOn = m_showOn;
    m_wasNow = m_showNow;
    m_wasRate = m_showRate;
    if (may && m_wasOn && m_was.id == TrackShow::Blink)      // TRACK_APP_HOP_R733: it blinks on, a beat a time, on the heads it still has
    {
        m_wasNow = m_hopKick + 0.99;
        m_wasRate = 1.0 / std::fmax(100.0, m_showSpan);
        m_wasSpan = m_showSpan;
    }
}

/* ---- TRACK_APP_HOP_R733 ---- */
void TrackHeads::showHop(int teams, unsigned seed)
{
    QMutexLocker locker(&m_lock);
    m_hop.clear(teams, seed);
    m_hopKick = -1.0;
}

void TrackHeads::hopKick(double count, double ms)
{
    m_hopKick = count;
    m_hop.kick(ms / 1000.0, [this](int i, double *pan, double *tilt) {
        *pan = m_heads[i].pan16;
        *tilt = m_heads[i].tilt16;
        return m_heads[i].dmx != 0; });
}

void TrackHeads::lights(Universe *uni, bool own)
{
    bool whole = true;
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
        whole = whole && (own == false || m_heads[i].dmx == 0 || m_heads[i].keeps >= 0.999);
    if (whole)
    {
        if (m_whole == false && m_light.isNull() == false)
            m_light->removeAll();                            // the engine's light, untouched
        m_whole = true;
        for (int i = 0; own == false && i < TRACK_FIG_HEADS; i++)
            m_heads[i].keeps = 1.0;
        return;
    }
    if (m_light.isNull() || uni->faders().contains(m_light) == false)
    {
        m_light = uni->requestFader(Universe::Auto);
        m_light->setBlendMode(Universe::FilterBlend);
        m_light->setName(QStringLiteral("TRACK heads' light"));
    }
    m_whole = false;
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
    {
        const Head &h = m_heads[i];
        if (h.dmx == 0 || h.dimmer == QLCChannel::invalid())
            continue;
        const quint32 value = quint32(std::lround(255.0 * trackFigBound(0.0, h.keeps, 1.0)));
        m_light->updateChannel(m_doc, uni, h.fixture, h.dimmer, [value](FadeChannel &fc) {
            fc.setStart(value);
            fc.setCurrent(value);
            fc.setTarget(value);
            fc.setElapsed(0);
            fc.setReady(false);
            fc.setFadeTime(0);
        });
    }
}

void TrackHeads::forget()
{
    QMutexLocker locker(&m_lock);
    m_want.efx = nullptr;
}

void TrackHeads::letGo()
{
    // emptied, not given back: of two layers of one kind the later lies on top, and CONTROL's must stay above this one
    if (m_fader.isNull() == false && m_empty == false)
        m_fader->removeAll();
    m_empty = true;
}

TrackFigPlace TrackHeads::target(int i, bool live)
{
    Head &h = m_heads[i];
    if (m_lineOn)
        return trackLineGoes(m_line, m_lineNow, i);       // TRACK_APP_CONTROL2_R713
    if (m_want.prog != ProgNone)
        return trackFigProgAt(m_plan, i, m_progNow, m_size);
    const TrackFigPlace still = { m_plan.h[i].cx, m_plan.h[i].cy };
    if (m_want.efx == nullptr || live == false || h.started == false)
        return still;
    // the size as it is on this very tick: it grows in at a start and eases with ENERGY
    return trackFigAimAt(m_plan, i, m_want.shape, h.round, m_want.rotation, m_want.fx, m_want.fy,
                         m_want.efx->width(), m_want.efx->height(), m_want.mirror, m_size);
}

void TrackHeads::writeDMX(MasterTimer *timer, QList<Universe *> universes)
{
    Q_UNUSED(timer)
    QMutexLocker locker(&m_lock);
    Universe *uni = universes.isEmpty() ? nullptr : universes.first();
    beamsOf(uni);                        // TRACK_APP_BEAMS_R740
    if (m_known && uni != nullptr && (m_fader.isNull() || uni->faders().contains(m_fader) == false))
    {
        // (a project that is loaded anew has new universes)
        m_fader = uni->requestFader(Universe::Auto);
        m_fader->setBlendMode(Universe::ReplaceBlend);
        m_fader->setName(QStringLiteral("TRACK heads"));
        m_fader->setHandleSecondary(true);
        m_empty = true;
    }
    if ((m_on == false && m_lineOn == false) || uni == nullptr || m_fader.isNull())
    {
        if (uni != nullptr && m_whole == false)
            lights(uni, false);                              // TRACK_APP_HEADSHOWS_R729
        // what runs under this layer knows nothing of the room (the figure, an aim programme's own steps) and stops a few
        // ticks after the engine asks it to: until then the heads stand where they are. Then nothing writes them, or he does
        if (m_closing > 0 && uni != nullptr && m_empty == false
            && (m_closing > HEADS_CLOSING - 12 || (m_want.efx != nullptr && m_want.efx->isRunning())))
        {
            m_closing--;
            return;
        }
        m_closing = 0;
        letGo();
        m_first = true;
        return;
    }
    const double tick = double(MasterTimer::tick());
    // the figure's clock
    EFX *efx = m_want.efx;
    const bool live = efx != nullptr && efx->isRunning();
    if (live)
    {
        const uint now = efx->elapsed();
        if (now < m_efxElapsed)                              // it began again
            for (int i = 0; i < TRACK_FIG_HEADS; i++)
                m_heads[i].started = false;
        m_efxElapsed = now;
        const QList<EFXFixture *> list = efx->fixtures();
        for (int k = 0; k < list.count(); k++)
        {
            for (int i = 0; i < TRACK_FIG_HEADS; i++)
            {
                Head &h = m_heads[i];
                if (h.dmx == 0 || h.fixture != list.at(k)->head().fxi)
                    continue;
                const double a = double(list.at(k)->trackRound());
                if (a != 0.0)
                    h.started = true;                        // (one after another: the others wait on their aim)
                h.round = a + double((m_want.fan * k) % 360) / 360.0;
            }
        }
    }
    // an aim programme's: its own even walk, pulled softly to where the chaser is
    if (m_want.prog != ProgNone)
    {
        m_progAt += m_progRate * tick;
        const double miss = m_progAt - m_progNow - m_progRate * tick;
        const bool climb = m_want.prog == ProgGather || m_want.prog == ProgRise;
        const double turn = climb ? miss : miss - std::floor(miss + 0.5);
        if (m_progNew || std::fabs(turn) > 0.10)
            m_progNow = m_progAt;
        else
            m_progNow += m_progRate * tick + 0.08 * turn;
        m_progNew = false;
    }

    // TRACK_APP_CONTROL2_R713: his line's own even walk, pulled softly to where the music is
    if (m_lineOn)
    {
        m_lineAt += m_lineRate * tick;
        const double miss = m_lineAt - m_lineNow - m_lineRate * tick;
        if (std::fabs(miss) > 0.10)
            m_lineNow = m_lineAt;
        else
            m_lineNow += m_lineRate * tick + 0.08 * miss;
    }

    // TRACK_APP_HEADSHOWS_R729: ... and a programme's
    const bool isShown = m_showOn && m_lineOn == false;
    if (m_showOn)
    {
        m_showAt += m_showRate * tick;
        const double miss = m_showAt - m_showNow - m_showRate * tick;
        if (std::fabs(miss) > 1.5)
            m_showNow = m_showAt;
        else
            m_showNow += m_showRate * tick + 0.08 * miss;
        m_show.way += HEADS_EASE * (m_showWay - m_show.way);
        if (m_show.id == TrackShow::Blink && m_lineOn == false && std::floor(m_showAt) != m_hopKick)      // TRACK_APP_HOP_R733: a kick
            hopKick(std::floor(m_showAt), m_showSpan);
        m_show.orbit = m_orbit;          // TRACK_APP_BALL_R733
        m_show.round = m_round;          // TRACK_APP_ROUND_R740
    }
    m_wasNow += m_wasRate * tick;        // TRACK_APP_SMOOTH_R733
    if (m_wasOn && m_was.id == TrackShow::Blink && (m_showOn == false || m_show.id != TrackShow::Blink) && std::floor(m_wasNow) != m_hopKick
        && std::any_of(m_heads, m_heads + TRACK_FIG_HEADS, [](const Head &h) { return h.waits > 0.0; }))
        hopKick(std::floor(m_wasNow), m_wasSpan);
    m_part += HEADS_EASE * ((isShown ? m_showPart : 1.0) - m_part);
    if (isShown == false && m_part > 0.995)
        m_part = 1.0;

    // small changes of the plan
    auto ease = [](double &now, double goal) { now += HEADS_EASE * (goal - now); };
    ease(m_size, m_goalSize);
    ease(m_plan.rx, m_goal.rx);
    ease(m_plan.ry, m_goal.ry);
    ease(m_plan.push, m_goal.push);
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
    {
        TrackFigHead &p = m_plan.h[i];
        const TrackFigHead &g = m_goal.h[i];
        if (std::hypot(g.cx - p.cx, g.cy - p.cy) > 0.08)     // it had to turn its lean: a leap
        {
            p.cx = g.cx;
            p.cy = g.cy;
            m_heads[i].leap = true;
        }
        ease(p.cx, g.cx);
        ease(p.cy, g.cy);
    }

    m_empty = false;
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
    {
        Head &h = m_heads[i];
        if (h.dmx == 0)
            continue;
        if (m_lineOn)
            h.leap = m_lineNew;                              // (what the engine draws meanwhile moves nothing)
        // TRACK_APP_SMOOTH_R733: it goes on in the old programme until it is its turn
        if (h.waits > 0.0 && (h.waits -= tick) <= 0.0)
        {
            h.waits = 0.0;
            h.leap = true;
            h.stands = m_showOn && (m_show.id == TrackShow::Hop || m_show.id == TrackShow::Blink);
        }
        const bool waits = h.waits > 0.0 && m_lineOn == false && m_first == false;
        const TrackShow &show = waits ? m_was : m_show;
        const double showNow = waits ? m_wasNow : m_showNow;
        const bool shown = waits ? m_wasOn : isShown;
        const bool blinks = shown && show.id == TrackShow::Blink;                // TRACK_APP_HOP_R733
        // TRACK_APP_BALL_R733: up to the ball for a glint, or with two or three others before a drop
        const bool his3 = trackOrbitPlace(i) >= 0;
        if (h.glints)
        {
            h.hitMs -= tick;
            if (h.goes == false && h.hitMs <= h.leadMs)
                h.goes = h.leap = true;
            if (m_lineOn || h.hitMs < -h.fullMs - h.fallMs)
            {
                h.home = h.slow = h.leap = true;
                h.glints = h.goes = false;
            }
        }
        const bool glints = h.glints && h.goes, onBall = glints || (isShown && m_showBall && his3);
        const bool sharp = glints || (isShown && waits == false && m_show.id == TrackShow::Columns && m_showOpen == false);      // TRACK_APP_LIFT_R739
        if (sharp)
            beamOf(uni, h, true);
        else if (h.tight)
            beamOf(uni, h, false);
        h.tight = sharp;
        const bool dark = onBall || h.home || (shown && his3 && show.id == TrackShow::Orbit && showNow < TRACK_SHOW_LANDS);
        const bool rounds = shown && onBall == false && show.id == TrackShow::Round && showNow < TRACK_SHOW_LANDS + 0.5;      // TRACK_APP_ROUND_R740: from one lamp to the next in one frame
        const bool columns = shown && onBall == false && show.id == TrackShow::Columns;       // TRACK_APP_LIFT_R739
        const TrackShowPlace place = onBall ? trackShowBall(1.0)
                                   : blinks ? TrackShowPlace{ m_hop.of(i).x, m_hop.of(i).y, TRACK_AIM_PERSON, trackHopTeam(i, m_hop.teams) == m_hop.lit ? 1.0 : 0.0 }
                                   : shown ? trackShowAt(show, i, showNow) : TrackShowPlace{ 0.0, 0.0, 0.0, 1.0 };       // TRACK_APP_HEADSHOWS_R729
        const bool hops = onBall == false && (blinks || (shown && show.id == TrackShow::Hop));
        if (hops && m_showOpen)
            h.stands = true;                                 // his FLASH: they stay where they are, lit, and go on from there after it
        if (hops && h.stands && place.light < 0.5 && m_showOpen == false)
        {
            h.stands = false;                                // its team is dark for the first time: now it goes
            h.leap = true;
        }
        const TrackFigPlace raw = shown || onBall ? TrackFigPlace{ place.x / TRACK_AIM_WIDE, place.y / TRACK_AIM_WIDE } : target(i, live);
        if (m_first)
        {
            // from where the head looks now (his scene, the start picture)
            h.pan16 = uchar(uni->preGMValue(h.address + int(h.pan))) * 256.0 + uchar(uni->preGMValue(h.address + int(h.panFine)));
            h.tilt16 = uchar(uni->preGMValue(h.address + int(h.tilt))) * 256.0 + uchar(uni->preGMValue(h.address + int(h.tiltFine)));
            h.panWay = h.tiltWay = 0.0;
            h.leap = true;
        }
        const bool r730His = shown && m_showPillar && onBall == false;          // TRACK_APP_DRAMA_R732: his own aims at the pillar, as they stand in his scene
        const double off = std::hypot(raw.x - h.raw.x - h.rawWay.x, raw.y - h.raw.y - h.rawWay.y);
        bool over = false;                                   // TRACK_APP_HEADSHOWS_R729
        bool leap = h.leap || off > (h.fresh ? HEADS_FRESH : HEADS_LEAP);
        int pan = int(h.rawPan), tilt = int(h.rawTilt);
        if (h.leap)
        {
            // another picture: the way round that leaves its whole figure room before the end stops
            const bool line = m_want.prog != ProgNone && m_plan.rx <= 0.0 && m_plan.ry <= 0.0;     // along one line through the lamp: its far end
            const TrackFigPlace mid = line ? trackFigProgAt(m_plan, i, m_want.prog == ProgBloom ? 0.0 : (m_want.prog == ProgBreathe ? 0.5 : 1.0), m_size)
                                           : TrackFigPlace{ m_plan.h[i].cx, m_plan.h[i].cy };
            if (onBall)                  // TRACK_APP_BALL_R733: the nearest way
            {
                pan = int(h.pan16);
                tilt = int(h.tilt16);
            }
            else if (shown)
            {
                if (blinks || columns)   // the nearest way, always (TRACK_APP_HOP_R733)
                {
                    pan = int(h.pan16);
                    tilt = int(h.tilt16);
                }
                else
                    trackShowSide(show, i, h.dmx, showNow, showNow + m_showSpan, h.pan16, h.tilt16, &pan, &tilt);
            }
            else if (m_lineOn)
                trackLineSide(m_line, i, h.dmx, m_lineNow, h.pan16, h.tilt16, &pan, &tilt);
            else
                trackFigSide(h.dmx, mid, h.pan16, h.tilt16, &pan, &tilt);
        }
        if (r730His)
        {
            pan = int(m_pillar[i][0]);
            tilt = int(m_pillar[i][1]);
        }
        else if (shown || onBall)
        {
            trackShowTo(h.dmx, place, &pan, &tilt, pan, tilt);
            if (leap == false && std::fabs(pan - h.rawPan) > 40.0 * 256.0)
                leap = over = true;                          // round its lamp and at the end of its pan: it turns over, in the dark
        }
        else
            trackFigTo(h.dmx, raw, &pan, &tilt, pan, tilt);
        h.rawPan = pan;
        h.rawTilt = tilt;
        h.fresh = leap;
        h.rawWay = leap ? TrackFigPlace{ 0.0, 0.0 } : TrackFigPlace{ raw.x - h.raw.x, raw.y - h.raw.y };
        h.raw = raw;
        if (leap)
        {
            // the head goes on as it went and glides over to the new target: calmly at low ENERGY
            h.leap = false;
            h.gapPan = h.pan16 - h.rawPan;
            h.gapTilt = h.tilt16 - h.rawTilt;
            h.gapPanWay = h.panWay;
            h.gapTiltWay = h.tiltWay;
            const double speed = (40.0 + 70.0 * m_want.fader) * 256.0 / 1000.0;      // TRACK_APP_HEADSPACE_R723 (was 20 + 90)
            h.gapFor = trackFigBound(HEADS_LEAST_MS, 1.5 * std::fmax(std::fabs(h.gapPan), std::fabs(h.gapTilt)) / speed, HEADS_MOST_MS);
            if (shown && m_showBy > 0.0)      // TRACK_APP_DRAMA_R732: all seven are to stand there by then
                h.gapFor = std::fmin(h.gapFor, std::fmax(m_showBy, 1.5 * 1000.0 / 256.0 * std::fmax(std::fabs(h.gapPan) / HEADS_PAN, std::fabs(h.gapTilt) / HEADS_TILT)));
            h.gapMs = 0.0;
            h.turns = shown && (over || h.turns || std::fabs(h.gapPan) > 100.0 / TRACK_AIM_PAN * 65536.0
                                || (show.id == TrackShow::Net && std::fabs(h.gapTilt) > 0.25 * 65536.0));      // (TRACK_APP_NET_R733: up from the floor in the dark)
            if (r730His && std::fmax(std::fabs(h.gapPan), std::fabs(h.gapTilt)) > 4.0 * 256.0)
                h.turns = true;          // TRACK_APP_DRAMA_R732: to the pillar in the dark: no lit swing through the room
            if (dark && std::fmax(std::fabs(h.gapPan), std::fabs(h.gapTilt)) > 2.0 * 256.0)
            {
                h.turns = true;          // TRACK_APP_BALL_R733: ... and to the ball and from it
                h.dims = h.keeps < 0.02 ? 0.0 : h.dims;
            }
            if (columns && std::fmax(std::fabs(h.gapPan), std::fabs(h.gapTilt)) > 2.0 * 256.0)
                h.turns = true;          // TRACK_APP_LIFT_R739: down in the dark, never a lit swing
            if (hops || h.turns)         // TRACK_APP_HEADSHOWS_R729: in the dark, as fast as they can
                h.gapFor = std::fmax(HEADS_HOP_MS, 1.5 * 1000.0 / 256.0 * std::fmax(std::fabs(h.gapPan) / HEADS_PAN, std::fabs(h.gapTilt) / HEADS_TILT));
        }
        double toPan = h.rawPan, toTilt = h.rawTilt;
        if (h.gapMs < h.gapFor)
        {
            if ((dark == false && columns == false) || h.turns == false || h.dims <= 0.0)      // (TRACK_APP_BALL_R733: first the light, then the mirror)
                h.gapMs += tick;
            const double u = trackFigBound(0.0, h.gapMs / h.gapFor, 1.0);
            const double left = 1.0 - trackFigSmooth(u), run = u * (1.0 - u) * (1.0 - u) * h.gapFor / tick;
            toPan += h.gapPan * left + h.gapPanWay * run;
            toTilt += h.gapTilt * left + h.gapTiltWay * run;
        }
        if (shown)                       // TRACK_APP_HEADSHOWS_R729: never at an end stop
            toPan = trackFigBound(TRACK_AIM_STOP / TRACK_AIM_PAN * 65536.0, toPan, (1.0 - TRACK_AIM_STOP / TRACK_AIM_PAN) * 65536.0);
        if (h.gapMs >= h.gapFor)
        {
            h.turns = false;
            h.home = false;              // TRACK_APP_BALL_R733
        }
        h.dims = h.turns ? std::fmax(0.0, h.dims - tick / (columns ? 100.0 : 200.0)) : 1.0;
        if (hops && h.stands)            // (TRACK_APP_HEADSHOWS_R729: it comes to rest where it is)
        {
            toPan = h.pan16 + 0.75 * h.panWay;
            toTilt = h.tilt16 + 0.75 * h.tiltWay;
        }
        const double mostPan = HEADS_PAN * 256.0 * tick / 1000.0, mostTilt = HEADS_TILT * 256.0 * tick / 1000.0;
        h.panWay = trackFigBound(-mostPan, trackFigBound(0.0, toPan, 65535.0) - h.pan16, mostPan);
        h.tiltWay = trackFigBound(-mostTilt, trackFigBound(0.0, toTilt, 65535.0) - h.tilt16, mostTilt);
        h.pan16 += h.panWay;
        h.tilt16 += h.tiltWay;
        // TRACK_APP_HEADSHOWS_R729: how much of its light it may show. On its way over from another picture all of it, as ever - unless it hops, or
        // has to turn over
        double keeps = 1.0;
        if (glints)                      // TRACK_APP_BALL_R733
            keeps = m_showOpen ? 1.0 : h.hitMs > 0.0 ? (h.turns ? h.dims : 0.0)
                  : trackShowKeeps(trackShowBeside(h.dmx, place, h.pan16, h.tilt16)) * trackGlintLight(-h.hitMs - h.fullMs, h.fallMs);
        else if (h.home && shown == false)
            keeps = h.turns ? h.dims : 1.0;
        else if (shown && m_showOpen == false && (hops && h.stands) == false)
        {
            const double r730Off = std::fmax(std::fabs(h.pan16 - h.rawPan) * TRACK_AIM_PAN, std::fabs(h.tilt16 - h.rawTilt) * TRACK_AIM_TILT) / 65536.0;
            const double there = r730His ? trackFigBound(0.0, (8.0 - r730Off) / 5.0, 1.0)              // TRACK_APP_DRAMA_R732: degrees
                                         : trackShowKeeps(trackShowBeside(h.dmx, place, h.pan16, h.tilt16));
            const bool comes = h.gapMs < h.gapFor;
            keeps = place.light * (comes && hops == false ? (h.turns ? std::fmax(columns ? qMax(0.08, h.gapMs < 0.9 * h.gapFor ? 0.0 : there) : there, h.dims) : 1.0) : there);
            // TRACK_APP_ROUND_R740: they gather on the pillar in a low light
            if (rounds && comes && h.turns == false && std::fmax(std::fabs(h.gapPan), std::fabs(h.gapTilt)) > 6.0 * 256.0)
                keeps = std::fmax(keeps, 0.30);
        }
        const double full = keeps * (m_showOpen ? 1.0 : m_part);
        h.slow = h.slow && (glints || h.home || h.keeps < full - 0.01);
        if ((blinks || rounds) && onBall == false && h.slow == false && h.stands == false && m_showOpen == false)              // TRACK_APP_HOP_R733: out on the kick, and lit on it, in one frame
            h.keeps = full;
        else
            h.keeps += trackFigBound(-HEADS_LIGHT, full - h.keeps, h.slow ? 0.04 : HEADS_LIGHT);     // (TRACK_APP_BALL_R733: back from the ball: half a second)
        const struct { quint32 msb, lsb; quint32 value; } out[2] = { { h.pan, h.panFine, quint32(h.pan16) }, { h.tilt, h.tiltFine, quint32(h.tilt16) } };
        for (int c = 0; c < 2; c++)
        {
            const quint32 value = out[c].value;
            m_fader->updateChannel(m_doc, uni, h.fixture, out[c].msb, [](FadeChannel &) {});
            m_fader->updateChannel(m_doc, uni, h.fixture, out[c].lsb, [value](FadeChannel &fc) {
                fc.setStart(value);
                fc.setCurrent(value);
                fc.setTarget(value);
                fc.setElapsed(0);
                fc.setReady(false);
                fc.setFadeTime(0);
            });
        }
    }
    m_first = m_lineNew = false;
    lights(uni, true);                                       // TRACK_APP_HEADSHOWS_R729
}
