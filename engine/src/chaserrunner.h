/*
  Q Light Controller Plus
  chaserrunner.h

  Copyright (c) Heikki Junnila
                Massimo Callegari
                Jano Svitok

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
*/

#ifndef CHASERRUNNER_H
#define CHASERRUNNER_H

#include <QList>
#include <QMap>
#include <QAtomicInt>

#include "function.h"
#include "chaseraction.h"

// TRACK_APP_BARSTEPS_R679. A short score for a live beat chaser. Only
// consulted at natural Link boundaries, never a request to start a step.
struct TrackStepCue
{
    enum { Walk = -1, Stride = -2 };
    qreal anchor = -1;
    int count = 0;
    bool travelling = false;
    int target[3] = { Walk, Walk, Walk }; // beat, "and", next beat

    // Called on the timer thread only: Link's cached beat belongs there.
    bool align(qreal now)
    {
        if (anchor < 0)
        {
            anchor = qRound64(now);
            return anchor >= 0 && qAbs(now - anchor) <= 0.20;
        }
        return now >= anchor - 0.25 && now <= anchor + 1.25;
    }

    int selectStep(qreal boundary, int previous, int natural, int steps) const
    {
        if (anchor < 0 || count != steps || steps < 3 || previous < 0 || natural < 0)
            return natural;
        for (int i = 0; i < 3; ++i)
        {
            if (!(qAbs(boundary - (anchor + 0.5 * i)) < 0.00001))
                continue;
            const int idx = target[i] == Stride ? (natural + 1) % steps : target[i];
            if (idx >= 0 && idx < steps && idx != previous)
                return idx;
        }
        return natural;
    }
};

// Do not skip the same fixture on every lap of a repeating riff.
struct TrackStride
{
    int remaining = 0;
    int skipped = -1;

    int advance(int natural, int candidate, int steps)
    {
        if (remaining > 0)
        {
            --remaining;
            return natural;
        }
        if (candidate == natural)
            return natural;
        if (natural == skipped)
        {
            skipped = -1;
            return natural;
        }
        skipped = natural;
        remaining = steps - 2;
        return candidate;
    }
};

class QElapsedTimer;
class FadeChannel;
class ChaserStep;
class Function;
class Universe;
class Chaser;
class Doc;

/** @addtogroup engine_functions Functions
 * @{
 */

typedef struct
{
    int m_index;                        //! Index of the step from the original Chaser
    Function *m_function;               //! Currently active function
    quint32 m_fid;                      //! ID of m_function - still valid after the Function is deleted
    qreal m_masterIntensity;            //! Current master intensity applied to this step
    qreal m_stepIntensity;              //! Current step intensity applied to this step
    quint32 m_elapsed;                  //! Elapsed milliseconds
    quint32 m_elapsedBeats;             //! Elapsed beats
    quint32 m_elapsedAtLastBeat;        //! Value of m_elapsed (ms) at the last counted beat, used for sub-beat interpolation
    qreal m_linkBeatStart;              //! Ableton Link beat position when this step started (Link sub-beat timing)
    uint m_fadeIn;                      //! Step fade in in ms
    uint m_fadeOut;                     //! Step fade out in ms
    uint m_duration;                    //! Step hold in ms
    Universe::BlendMode m_blendMode;    //! The original Function blend mode
    int m_intensityOverrideId;          //! An ID to control the step intensity
    int m_pIntensityOverrideId;         //! An ID to control the step parent intensity
} ChaserRunnerStep;

class ChaserRunner final : public QObject
{
    Q_OBJECT

public:
    ChaserRunner(const Doc* doc, const Chaser* chaser, quint32 startTime = 0);
    ~ChaserRunner();

private slots:
    void slotChaserChanged();

private:
    const Doc *m_doc;
    const Chaser *m_chaser;

    /************************************************************************
     * Speed
     ************************************************************************/
private:
    /** Get the currently active fade in value (See Chaser::SpeedMode) */
    uint stepFadeIn(int stepIdx) const;

    /** Get the currently active fade out value (See Chaser::SpeedMode) */
    uint stepFadeOut(int stepIdx) const;

    /** Get the currently active duration value (See Chaser::SpeedMode) */
    uint stepDuration(int stepIdx) const;

    /** A fade of the chaser in the units the step function will read it in */
    uint stepFadeUnits(const Function *func, uint fade) const;

    /** Timer-thread half of slotChaserChanged() */
    void applyChaserChange();

private:
    bool m_updateOverrideSpeeds;
    /** B24: TRACK started this chaser - remembered, because stop(master)
     *  clears the sources before the last step's fade-out is computed */
    mutable bool m_trackStarted = false;
    /** Raised by slotChaserChanged() on the GUI thread, consumed by write()
     *  on the timer thread - the only thread that touches m_runnerSteps. */
    QAtomicInt m_chaserChanged;

    /************************************************************************
     * Step control
     ************************************************************************/
public:
    void setAction(const ChaserAction &action);
    void setTrackStepCue(const TrackStepCue &cue) { m_trackCue = cue; }

    /**
     * Produce a tap event to the runner, possibly producing a next() call.
     */
    void tap();

    /**
     * Get the current step number.
     *
     * @return Current step number
     */
    int currentStepIndex() const;

    /**
     * Compute next step for manual fading
     */
    int computeNextStep(int currentStepIndex) const;

    /**
     * Get the running step number.
     *
     * @return Running step number
     */
    int runningStepsNumber() const;

    /**
     * Get the first step of the running list.
     * If none is running this returns NULL
     */
    ChaserRunnerStep *currentRunningStep() const;

private:
    /**
     * Shuffle the current steps order
     */
    static void shuffle(QVector<int> & data);

    /**
     * Retrieve the randomized index of a
     * step at the given index
     */
    int randomStepIndex(int step) const;

    /**
     * Convenience function to fill the m_oder
     * array with all the steps indices
     */
    void fillOrder();

    /**
     * Fill the m_order array with the step indices
     * and the given size
     */
    void fillOrder(int size);

signals:
    /** Tells that the current step number has changed. */
    void currentStepChanged(int stepNumber);

private:
    TrackStepCue m_trackCue;
    TrackStride m_trackStride;
    Function::Direction m_direction;        //! Run-time direction (reversed by ping-pong)
    QList <ChaserRunnerStep *> m_runnerSteps;  //! Queue of the currently running steps
    quint32 m_startOffset;                  //! Start step offset time in milliseconds
    ChaserAction m_pendingAction;           //! Action to be performed on steps at the next write call
    int m_lastRunStepIdx;                   //! Index of the last step ran
    quint32 m_lastFunctionID;               //! ID of the last Function ran (Scene only)
    QElapsedTimer *m_roundTime;             //! Counts the time between steps
    QVector<int> m_order;                   //! Array of step indices in a randomized order
    quint32 m_beatMs;                       //! ms accumulated since the last beat (Beats mode)
    quint32 m_beatDurationMs;               //! measured duration of the last beat in ms
    qreal m_nextLinkBeatStart;              //! carried-forward exact Link beat boundary for the next step (-1 = none/fresh)
    quint32 m_beatCarryMs;                  //! Beats without Link: ms the last sub-beat step ran past its end
    QList <quint32> m_overlapFids;          //! Overlap mode: step functions left running, stopped with the chaser

    /************************************************************************
     * Intensity
     ************************************************************************/
public:
    /** Adjust the intensities of chaser steps */
    void adjustStepIntensity(qreal fraction, int stepIndex = -1, int fadeControl = 0);

    /************************************************************************
     * Running
     ************************************************************************/
private:
    /**
     * Stop every running Function and clear the running list
     */
    void clearRunningList();

    /**
     * Start a Chaser step Function with the given $index, at the given
     * master and step intensity and from the given $elapsed time.
     * $fadeControl specifies how the step Function should fade, according to
     * the Chaser::FadeControlMode enumeration:
     * - Chaser::FromFunction will use the original Function fadeIn time
     * - Chaser::Crossfade means that the user is manually overriding the Function intensity with a slider
     *                     so the Function fadeIn time will be set to 0
     * - Chaser::LinkedCrossfade is like Crossfade, and the Function will also be requested
     *                           to use the Universe::AdditiveBlend mode
     */
    void startNewStep(int index, MasterTimer *timer, qreal mIntensity, qreal sIntensity,
                      int fadeControl, quint32 elapsed = 0);

    /**
     * Get the index of the next step that should be started,
     * according to the Chaser running order
     */
    int getNextStepIndex();

private:
    FunctionParent functionParent() const;

public:
    /**
     * Call this from the parent function's write() method to run the steps.
     *
     * @param timer The MasterTimer that runs the show
     * @param universes DMX address space
     * @return true if the chaser should continue, otherwise false
     */
    bool write(MasterTimer* timer, QList<Universe*> universes);

    /** If running, pauses the runner and all the current running steps. */
    void setPause(bool enable, QList<Universe *> universes);

    /**
     * Perform postRun operations. Call this from the parent function's postRun().
     *
     * @param timer The MasterTimer that runs the show
     * @param universes DMX address space
     */
    void postRun(MasterTimer* timer, QList<Universe *> universes);
};

/** @} */

#endif
