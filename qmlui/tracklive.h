// tracklive.h: TRACK_APP_LIVE_R732 (Tobias 12-29: corrections that "gerne MEGET hurtigt skal kunne laves", and "LIVE TUNING maa gerne altid vaere til ...
// naar jeg staar derinde i weekenden og gerne vil lave rettelser"). Numbers of the light that can be changed from outside while the show runs: no new build,
// no new start. SETTINGS > SYSTEM > LIVE TUNING (trackliveapp.h fetches them). This table is all there is: a name, the lowest and the highest it may be, and what it is when nobody has touched it. Never a text, a file,
// an address or a function's id.
//
// A new one: a row here, and LIVE("its.name") where the number is used. It is what the code always had until somebody sets it, so the light is the same to
// the byte. LIVE_OR("its.name", x): x until then, where the code has the number already.
// Set from the page's thread, taken over by the engine on the 1 of a bar (TrackEngine::r730Live), read from every thread. No Qt, no state but the numbers.
// r45/rush/live.py reads the rows with their Danish lines: one row, one line.
#ifndef TRACKLIVE_H
#define TRACKLIVE_H

#include <atomic>
#include <cmath>
#include <limits>

struct TrackLiveRow
{
    const char *name;
    double low, high, normal;
    bool whole;                          // a whole number (0 .. 1: off / on)
};

#define TL_ONOFF(name)               { name, 0.0, 1.0, 1.0, true },
#define TL_NUM(name, low, high, n)   { name, low, high, n, false },
#define TL_STEP(name, low, high, n)  { name, low, high, n, true },
// a movement of the laser bars: on, from and to which ENERGY (0 .. 1), how often beside the others
#define TL_WAY(name, from, to, often) \
    { "bars." name ".on", 0.0, 1.0, 1.0, true }, { "bars." name ".from", 0.30, 1.0, from, false }, \
    { "bars." name ".to", 0.30, 1.0, to, false }, { "bars." name ".often", 0.0, 8.0, often, false },
// one that has a place of its own (a break, a big drop); least: his rule for how low on the slider it may come
#define TL_PART(name, least, from, to) \
    { "bars." name ".on", 0.0, 1.0, 1.0, true }, { "bars." name ".from", least, 1.0, from, false }, { "bars." name ".to", least, 1.0, to, false },

inline constexpr TrackLiveRow trackLiveRows[] = {
    // ---- the laser bars' mirrors (trackbarways.h)
    TL_NUM("bars.speed", 0.30, 2.00, 1.0)        // barerne bevaeger sig for hurtigt / for langsomt (1 = som nu, 0.5 = halv fart; ved 100 % aldrig hurtigere end hans film)
    TL_NUM("bars.moves", 0.00, 1.50, 1.0)        // barerne bevaeger sig for tit / staar for meget stille (0 = altid hjemme)
    TL_ONOFF("bars.under")                       // barerne lyser folk i hovedet i de store drops: 0 = aldrig under hjem
    TL_NUM("bars.sink", 0.00, 3.00, 1.0)         // taget der falder gennem buildet: for tit / for sjaeldent (0 = fra)
    TL_WAY("drift", 0.30, 1.00, 4.0)             // barerne svaever hver til sin nye tilfaeldige hoejde
    TL_WAY("all", 0.30, 0.80, 1.0)               // hele raekken op og ned som en
    TL_WAY("slow", 0.35, 0.90, 2.0)              // den hoeje boelge, bar efter bar
    TL_WAY("back", 0.43, 1.00, 1.5)              // boelgen baglaens, ind mod DJ'en
    TL_WAY("centre", 0.48, 1.00, 1.5)            // boelgen ud fra midten
    TL_WAY("low", 0.55, 1.00, 3.0)               // Virtual Console: offset low
    TL_WAY("more", 0.60, 1.00, 2.5)              // Virtual Console: offset more
    TL_WAY("zig", 0.65, 1.00, 1.5)               // Virtual Console: zigzag
    TL_WAY("turn", 0.70, 1.00, 1.5)              // boelgen der vender
    TL_WAY("screw", 0.75, 1.00, 2.5)             // skruen
    TL_PART("glide", 0.30, 0.38, 1.00)           // raekken glider i breaks
    TL_PART("roof", 0.30, 0.40, 1.00)            // lasertaget der staar hoejt i breaks
    TL_PART("small", 0.70, 0.70, 1.00)           // den lille boelge, lidt under hjem (store drops)
    TL_PART("rise", 0.75, 0.75, 1.00)            // rejsen op (dropform)
    TL_ONOFF("bars.wave.on")                     // den store boelge, ned i folk (kun store drops ved 100 %)
    TL_ONOFF("bars.dip.on")                      // dykket ned i folk (kun store drops ved 100 %)
    TL_ONOFF("bars.sink.on")                     // taget der falder gennem buildet: 0 = fra
    TL_NUM("bars.sink.from", 0.30, 1.00, 0.45)   // taget der falder gennem buildet: fra hvilken ENERGY
    // ---- the laser bars' light (trackbarkick.h)
    TL_NUM("bars.stand", 0.00, 4.00, 1.0)        // barerne staar bare stille i farven: for meget / for lidt
    TL_NUM("bars.run", 0.00, 4.00, 1.0)          // farverne loeber paa barerne mens alt er taendt: for meget / for lidt
    TL_NUM("bars.pump", 0.00, 4.00, 1.0)         // barerne pumper: for meget / for lidt
    TL_NUM("bars.chase", 0.00, 4.00, 1.0)        // barernes chases (ikke kick-chase): for meget / for lidt
    TL_NUM("bars.rest", 0.00, 1.00, 1.0)         // aldrig kun et par af barerne taendt i en periode (0 = som foer R739)
    TL_NUM("bars.kick", 0.00, 4.00, 1.0)         // kick-chasen paa barerne: for tit / for sjaeldent
    TL_NUM("bars.two", 0.00, 1.50, 1.0)          // kick-chase i to farver: for tit / for sjaeldent (0 = een farve)
    TL_NUM("bars.soft", 0.00, 3.00, 1.0)         // kick-chase hen over det svage lys paa 1 %: for tit / for sjaeldent (0 = fra)
    // ---- the moving heads
    TL_NUM("heads.speed", 0.40, 1.25, 1.0)       // hovederne bevaeger sig for hurtigt / for langsomt
    TL_NUM("heads.size", 0.40, 1.20, 1.0)        // hovedernes figurer er for store / for smaa
    TL_STEP("heads.zoom", -4.0, 4.0, 0.0)        // straalerne er for brede (-) / for smalle (+), i trin
    TL_NUM("heads.shows", 0.00, 1.80, 1.0)       // de nye programmer til hovederne: for tit / for sjaeldent (0 = fra)
    TL_NUM("show.one", 0.00, 4.00, 1.0)          // program: et punkt der gaar rundt i rummet
    TL_NUM("show.horizon", 0.00, 4.00, 1.0)      // program: taget over folks hoveder
    TL_NUM("show.ring", 0.00, 4.00, 1.0)         // program: ringen
    TL_NUM("show.snake", 0.00, 4.00, 1.0)        // program: slangen
    TL_NUM("show.two", 0.00, 4.00, 1.0)          // program: to punkter
    TL_NUM("show.line", 0.00, 4.00, 1.0)         // program: linjen
    TL_NUM("show.flower", 0.00, 4.00, 1.0)       // program: soejlen aabner (blomsten), i drops
    TL_NUM("show.prop", 0.00, 4.00, 1.0)         // program: propellen, i drops
    TL_NUM("show.hop", 0.00, 4.00, 1.0)          // program: hoppet, i drops
    TL_NUM("show.blink", 0.00, 4.00, 1.0)        // program: hoppet paa hvert kick, fra 70 % ENERGY
    TL_NUM("look.turn", 0.50, 2.00, 1.0)         // looket skifter for tit / for sjaeldent midt i en sektion (hoejere = kun ved de store skift i musikken)
    TL_ONOFF("look.smooth")                      // et nyt look midt i en sektion loeber gennem rummet: 0 = det klipper
    TL_NUM("show.build", 0.00, 1.60, 1.0)        // builds hvor hovederne gaar mod DJ'en eller op ad soejlen: for tit / for sjaeldent (0 = fra)
    TL_NUM("heads.pillar", 0.00, 2.00, 1.0)      // op ad soejlen i builds: for tit / for sjaeldent (0 = altid linjen mod DJ'en)
    TL_ONOFF("heads.place")                      // midten af billederne flytter rundt i rummet: 0 = altid midt paa gulvet
    TL_NUM("heads.wake", 0.00, 1.00, 1.0)        // slangen vaekker stroberne: for tit (0 = fra)
    TL_NUM("heads.wave", 0.00, 2.50, 1.0)        // den bloede kick-boelge fra DJ'en: for tit / for sjaeldent (0 = fra)
    // ---- the heads and the bars together (trackturns.h)
    TL_NUM("turns.kicks", 0.00, 2.20, 1.0)       // hovederne loeber med kicket sammen med barerne: for tit / for sjaeldent (0 = fra)
    TL_NUM("turns.duel", 0.00, 2.20, 1.0)        // hoveder mod barer, to slag hver: for tit / for sjaeldent (0 = fra)
    TL_NUM("show.round", 0.00, 3.00, 1.0)        // build: lyset loeber rundt om soejlen, en lampe ad gangen: for tit / for sjaeldent (0 = fra)
    TL_NUM("pillar.from", 0.40, 1.00, 0.65)      // builds paa soejlen: fra hvilken ENERGY
    TL_NUM("show.roundsoft", 0.00, 3.00, 1.0)    // build: det samme, bloedt, ingen lamper slukket
    TL_NUM("show.net", 0.00, 4.00, 1.0)          // program: nettet over folks hoveder
    // ---- the laser bars and the strobe lamps take turns beside the heads (trackduet.h)
    TL_NUM("duet.landing", 0.00, 4.00, 1.0)      // droppets start hvor baade barer og strober lyser: for lang / for kort (0 = de skiftes fra foerste slag)
    TL_NUM("duet.strobes", 0.00, 2.00, 1.0)      // strobe-lamperne har for meget / for lidt af droppet (0 = barerne har det hele, 2 = stroberne)
    TL_ONOFF("duet.apart")                       // barer og strober skiftes: 0 = begge paa en gang, som foer
    TL_NUM("strobe.run", 0.00, 4.00, 1.0)        // kick-chasen paa strobe-lamperne: for tit / for sjaeldent (0 = fra)
    TL_NUM("strobe.wave", 0.00, 4.00, 1.0)       // den bloede boelge paa strobe-lamperne alene, i grooves: for tit / for sjaeldent (0 = kun sammen med hovederne)
    TL_NUM("strobe.runlength", 0.00, 8.00, 1.0)  // kick-chasen paa strobe-lamperne: hvor laenge den maa loebe (1 = droppets foerste 4 takter, 2 = 8 takter)
    TL_NUM("strobe.oneway", 0.00, 1.00, 0.8)     // een strobe-lampe pr. kick: saa stor en del gaar een vej gennem rummet og starter forfra (resten frem og tilbage)
    TL_NUM("strobe.walkfrom", 0.30, 0.60, 0.35)  // een strobe-lampe pr. kick: fra hvilken ENERGY
    TL_NUM("strobe.breath", 0.00, 4.00, 1.0)     // strobe-lamperne aander i breaks: for tit / for sjaeldent (0 = fra)
    TL_NUM("strobe.breathtop", 0.20, 3.00, 1.0)  // ... lyset paa dem: for meget / for lidt
    TL_NUM("flow.length", 0.25, 2.00, 1.0)       // hvor lang tid det gamle look og det nye er om at skifte midt i en sektion: for brat (hoejere) / for langsomt
    TL_NUM("flow.kick", 0.00, 2.00, 1.0)         // hurtige kick-chases paa droppets 1: for tit / for sjaeldent (0 = fra)
    TL_NUM("flow.hole", 0.00, 2.00, 1.0)         // ... og naar kicket kommer tilbage efter et hul: for tit / for sjaeldent (0 = fra)
    TL_NUM("lift.builds", 0.00, 1.00, 0.80)      // builds hvor barerne er slukkede foerst og taeller op mod droppet: saa mange af dem (0 = ingen)
    TL_NUM("show.columns", 0.00, 2.00, 1.0)      // hovederne peger lige ned under en kick-chase: for tit / for sjaeldent (0 = fra)
    TL_ONOFF("flow.apart")                       // farven og hovedernes program skifter lidt efter looket: 0 = det hele paa en gang
    TL_NUM("harmony.all", 0.00, 1.50, 1.0)       // lampegrupperne spiller sammen (HARMONY), det hele: for meget / for lidt (0 = som OFF)
    TL_NUM("harmony.room", 0.00, 1.00, 1.0)      // saa langt gaar de andre ned under en kick-chase (0 = slet ikke)
    TL_NUM("harmony.with", 0.00, 1.00, 1.0)      // saa mange af kick-chasene loeber hovederne med paa (0 = ingen, de gaar ned)
    TL_NUM("harmony.low", 0.00, 0.60, 0.40)      // op til den ENERGY er der roligt: hoveder og lidt laser-barer
    TL_NUM("harmony.lowbars", 0.40, 1.60, 1.0)   // laser-barernes lys dernede: for meget / for lidt
    TL_NUM("harmony.give", 0.00, 2.00, 1.0)      // lys der gives hvor musikken er fyldt og rummet ikke er: for meget / for lidt (0 = fra)
    TL_NUM("harmony.mini", 0.20, 1.50, 0.90)     // Mini 4 Eyes: det meste de maa have mod hovederne
    TL_NUM("harmony.top", 0.50, 0.98, 0.95)      // fra den ENERGY slipper HARMONY (helt vaek ved 100 %)
    TL_NUM("strobe.walk", 0.40, 1.50, 1.0)       // strobe-lamperne en ad gangen: lyset paa dem
    TL_ONOFF("duet.together")                    // hovederne foelger barernes og strobernes figur: 0 = som foer
    // ---- the drama
    TL_NUM("drama.still", 0.00, 2.00, 1.0)       // sidste takt foer et stort drop hvor alt doer undtagen hovederne: for tit / for sjaeldent (0 = fra)
    TL_NUM("ball.build", 0.00, 3.00, 1.0)        // diskokuglen i builds, lyset loeber rundt om den: for tit / for sjaeldent (0 = fra)
    TL_NUM("ball.spot", 0.00, 4.00, 1.0)         // tre hoveder paa diskokuglen lige foer et stort drop: for tit / for sjaeldent (0 = fra)
    TL_NUM("ball.from", 0.40, 1.00, 0.65)        // diskokuglens build: fra hvilken ENERGY
    TL_NUM("ball.light", 0.30, 1.50, 1.0)        // lampernes lys paa kuglen: for meget / for lidt
    TL_NUM("ball.glow", 0.02, 0.50, 0.10)        // de to lamper der venter imens: deres gloed
    TL_NUM("ball.fast", 0.50, 2.00, 1.0)         // det mindste trin rundt om kuglen: 0.5 = dobbelt saa hurtigt til sidst, 2 = halvt
    TL_NUM("ball.glint", 0.00, 3.00, 1.0)        // smaa blink paa diskokuglen: for tit / for sjaeldent (0 = fra)
    TL_NUM("drama.alone", 0.00, 2.00, 1.0)       // breaks kun med hovederne: for tit / for sjaeldent (0 = fra)
    TL_ONOFF("drama.calm")                       // en lampetype hviler naar droppet bliver tyndere: 0 = fra
    TL_NUM("drama.second", 0.00, 1.25, 1.0)      // andet drop er en stoerre udgave af det foerste: 0 = fra
    TL_NUM("drama.storm", 0.00, 1.50, 1.0)       // tordenvejret i de allerstoerste drops: for tit / for sjaeldent (0 = fra)
    TL_NUM("drama.storm.from", 0.90, 1.00, 0.90) // tordenvejret: fra hvilken ENERGY (aldrig under 90 %)
    TL_ONOFF("colour.run")                       // den nye farve loeber gennem rummet: 0 = den skifter paa en gang
    TL_ONOFF("gold.on")                          // guldet efter midnat: 0 = fra, farverne som normalt
    TL_ONOFF("pong.on")                          // PONG: 0 = det kan ikke startes
    // ---- strobe and blink
    TL_NUM("strobe.often", 0.00, 2.00, 1.0)      // der strober for tit / for sjaeldent (selve drop-landingen er strobe.land)
    TL_NUM("strobe.long", 0.25, 2.00, 1.0)       // stroben varer for laenge / for kort
    TL_STEP("strobe.fast", -4.0, 3.0, 0.0)       // stroben blinker for hurtigt (-) / for langsomt (+), i trin
    TL_ONOFF("strobe.land")                      // strobe naar droppet lander: 0 = fra
    TL_ONOFF("strobe.build")                     // strobe op gennem buildets slutning: 0 = fra
    TL_NUM("strobe.lamps", 0.00, 1.00, 1.0)      // strobe-lamperne strober for meget (0 = aldrig, de pumper stadig)
    TL_NUM("strobe.heads", 0.00, 1.00, 1.0)      // moving heads strober for meget (0 = aldrig)
    TL_NUM("strobe.minis", 0.00, 1.00, 1.0)      // Mini 4 Eyes strober for meget (0 = aldrig)
    TL_NUM("strobe.bars", 0.00, 1.00, 1.0)       // laser-barerne strober for meget ved 100 % (0 = aldrig)
    // ---- the pump: how much of its way down
    TL_NUM("pump.heads", 0.00, 1.00, 1.0)        // hovederne pumper for voldsomt (0 = slet ikke)
    TL_NUM("pump.lamps", 0.00, 1.00, 1.0)        // strobe-lamperne pumper for voldsomt
    TL_NUM("pump.minis", 0.00, 1.00, 1.0)        // Mini 4 Eyes pumper for voldsomt
    TL_NUM("pump.bars", 0.00, 1.00, 1.0)         // laser-barerne pumper for voldsomt
    // TRACK_APP_LIVE_R741 (Tobias 12-30: "alle de aendringer vi har lavet de sidste par dage, skal kunne justeres live"): the ones that had no number yet
    TL_NUM("strobe.one", 0.00, 4.00, 1.0)        // een strobe-lampe pr. kick: for tit / for sjaeldent
    TL_NUM("strobe.pairs", 0.00, 4.00, 1.0)      // strobe-lamperne to ad gangen: for tit / for sjaeldent (0 = fra)
    TL_NUM("strobe.half", 0.00, 4.00, 1.0)       // strobe-lamperne to skridt pr. slag i drops: for tit / for sjaeldent (0 = fra)
    TL_NUM("strobe.pumps", 0.00, 4.00, 1.0)      // alle seks strobe-lamper pumper paa kicket i drops: for tit / for sjaeldent (0 = fra)
    TL_NUM("strobe.runfrom", 0.40, 1.00, 0.65)   // kick-chasen paa strobe-lamperne: fra hvilken ENERGY
    TL_NUM("strobe.blink", 0.00, 3.00, 1.0)      // dobbeltblinket paa een strobe-lampe i droppets start: for tit / for sjaeldent (0 = fra)
    TL_NUM("strobe.again", 0.00, 2.00, 1.0)      // alle seks blinker en gang til paa tredje takt: for tit / for sjaeldent (0 = fra)
    TL_NUM("strobe.rush", 0.00, 3.00, 1.0)       // det hurtige loeb gennem strobe-lamperne foer droppet: for tit / for sjaeldent (0 = fra)
    TL_NUM("show.climb", 0.00, 3.00, 1.0)        // build: lyset klatrer op ad soejlen: for tit / for sjaeldent (0 = fra)
    TL_NUM("ball.break", 0.00, 3.00, 1.0)        // diskokuglen i breaks: for tit / for sjaeldent (0 = fra)
    TL_NUM("bars.one", 0.00, 4.00, 1.0)          // barerne een ad gangen: for tit / for sjaeldent (0 = fra)
    TL_NUM("bars.pumpfull", 0.31, 1.00, 0.50)    // fra den ENERGY pumper alle barer der staar stille paa hvert kick
    TL_NUM("white.from", 0.60, 1.00, 0.90)       // hvid som farve ved siden af (barer, hoveder): fra hvilken ENERGY motoren selv maa
    TL_NUM("blinder.white", 0.05, 1.00, 0.80)    // BLINDER i CONTROL: hvor kraftig den er i hvid ...
    TL_NUM("blinder.colour", 0.05, 1.00, 1.00)   // ... og i rummets farve
    TL_NUM("blinder.fade", 0.20, 8.00, 1.80)     // ... hvor mange sekunder den er om at gaa ud
    TL_NUM("slowmo.light", 0.05, 1.00, 0.80)     // SLOW MO i CONTROL: hvor kraftigt det hvide er
    TL_NUM("slowmo.flash", 20.0, 100.0, 40.0)    // ... hvor laenge et blink varer (ms)
    TL_STEP("slowmo.steps", 1.0, 8.0, 4.0)       // ... hvor mange blink der er pr. slag
    TL_NUM("taste.strength", 0.00, 2.00, 1.0)    // tommel op / ned paa det motoren selv traekker: betyder for meget / for lidt (0 = slet ikke)
    TL_STEP("chase.pace", -2.0, 1.0, 0.0)        // alle chases er for hurtige (-1 = halv fart, -2 = kvart) / for langsomme (1 = dobbelt)
};

struct TrackLive
{
    enum { Count = int(sizeof(trackLiveRows) / sizeof(trackLiveRows[0])) };

    static constexpr bool same(const char *a, const char *b)
    {
        while (*a != 0 && *a == *b)
            a++, b++;
        return *a == *b;
    }
    // -1: no such name
    static constexpr int find(const char *name)
    {
        for (int i = 0; i < Count; i++)
            if (same(trackLiveRows[i].name, name))
                return i;
        return -1;
    }

    struct Numbers
    {
        std::atomic<double> now[Count];  // what the light plays with; not a number: nobody has set it
        std::atomic<double> want[Count]; // ... and from the next bar
        std::atomic<int> number{ 0 };    // the change these are of
        std::atomic<bool> fresh{ false };        // want is not now yet
        std::atomic<bool> any{ false };  // something of now is set
        std::atomic<bool> show{ false }; // SHOW is ON (they are asked for more often then)
        Numbers()
        {
            for (int i = 0; i < Count; i++)
            {
                now[i].store(std::numeric_limits<double>::quiet_NaN());
                want[i].store(std::numeric_limits<double>::quiet_NaN());
            }
        }
    };
    static Numbers &numbers()
    {
        static Numbers n;
        return n;
    }

    static bool any() { return numbers().any.load(std::memory_order_relaxed); }

    // may it be that?
    static bool fits(int i, double v)
    {
        return i >= 0 && i < Count && std::isfinite(v) && v >= trackLiveRows[i].low - 1e-9 && v <= trackLiveRows[i].high + 1e-9
            && (trackLiveRows[i].whole == false || std::fabs(v - std::round(v)) < 1e-9);
    }
    static double value(int i, double normal)
    {
        const double v = i < 0 || i >= Count ? std::numeric_limits<double>::quiet_NaN() : numbers().now[i].load(std::memory_order_relaxed);
        return std::isnan(v) ? normal : v;
    }
    static double value(int i) { return value(i, i < 0 || i >= Count ? 1.0 : trackLiveRows[i].normal); }
    // before the bar line has it: for what plays without a deck
    static double wanted(int i)
    {
        const double v = numbers().want[i].load(std::memory_order_relaxed);
        return std::isnan(v) ? trackLiveRows[i].normal : v;
    }

    // something that was drawn with this chance is wanted `times` as often: the draw stands where nobody asks. die: 0 .. 99, not the draw's own
    static bool more(bool drawn, double chance, double times, unsigned die)
    {
        if (times <= 1.0)
            return drawn && (times >= 1.0 || double(die % 100u) < 100.0 * times);
        return drawn || (chance < 1.0 && double(die % 100u) < 100.0 * chance * (times - 1.0) / (1.0 - chance));
    }
};

// the compiler finds the row: a name that is not in the table does not build
template <int Row> inline double trackLiveOf() { static_assert(Row >= 0, "not in trackLiveRows"); return TrackLive::value(Row); }
template <int Row> inline double trackLiveOf(double normal) { static_assert(Row >= 0, "not in trackLiveRows"); return TrackLive::value(Row, normal); }
template <int Row> inline double trackLiveWanted() { static_assert(Row >= 0, "not in trackLiveRows"); return TrackLive::wanted(Row); }
#define LIVE(name)            trackLiveOf<TrackLive::find(name)>()
#define LIVE_OR(name, normal) trackLiveOf<TrackLive::find(name)>(normal)
#define LIVE_SOON(name)       trackLiveWanted<TrackLive::find(name)>()

#endif
