#pragma once
// =============================================================================
//  "At zero settings nothing is touched" for plug-ins that split the sound into bands.
//
//  The bands add back up to the same level and tone, but the split turns the phase (180 degrees at
//  each split point). So a plain fade between the untouched sound and the split sound would cancel
//  around the split points. Instead a second set of the same filters glides: it starts with its
//  split points above the hearing range, where it leaves the sound as it is, and brings them down
//  to where the plug-in has them. (Up from below would be shorter on paper, but turns the bass by
//  nearly a full circle: a bend in pitch you can hear. From above the bass hardly turns.)
//  From then on the plug-in's own filters run, exactly as before.
//  Back to zero is the same way backwards, after every knob has rested at zero for a while.
//  Audio thread only: no allocation, no locks.
// =============================================================================
#include "hem/pg/Param.hpp"

#include <array>
#include <cmath>
#include <numbers>
#include <vector>

namespace hem::pg
{
/** Linkwitz-Riley 24 dB/oct split whose frequency may move while it runs. At rest it does what two
    Butterworth BiquadStates per side do. */
class GlidingSplit
{
public:
    void reset() noexcept { first = low = high = {}; }
    /** g = tan (pi * f / fs) */
    void process (double x, double g, double& lowOut, double& highOut) noexcept
    {
        double l, h, unused;
        first.process (x, g, l, h);
        low.process (l, g, lowOut, unused);
        high.process (h, g, unused, highOut);
    }

private:
    struct Section
    {
        double s1 = 0.0, s2 = 0.0;
        void process (double x, double g, double& lowPassed, double& highPassed) noexcept
        {
            constexpr double k = std::numbers::sqrt2;
            highPassed = (x - (g + k) * s1 - s2) / (1.0 + g * (g + k));
            const double v1 = g * highPassed, band = v1 + s1;
            s1 = band + v1;
            const double v2 = g * band;
            lowPassed = v2 + s2;
            s2 = lowPassed + v2;
        }
    };
    Section first, low, high;
};

/** Knows whether every control stands at its starting value, and when to glide. */
template <int NumSplits>
class ZeroGlide
{
public:
    /** Call once, when the controls exist. The bypass switch does not count. */
    void watch (ParamSet& set)
    {
        controls.clear();
        for (const auto& p : set.all())
            if (p->id() != "bypass") controls.push_back ({ p->rawPointer(), p->spec().defaultValue });
    }

    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        away.fill (std::log (std::tan (std::numbers::pi * 0.49)));
        restart();
    }

    /** The next block decides at once, without a glide (nothing has been heard yet). */
    void restart() noexcept { fresh = true; silent = 0; }

    enum class Path { untouched, own, gliding };

    /** Start of a block. `cleared` = true: the plug-in must clear its filters now. */
    Path begin (const float* left, const float* right, int n, bool& cleared) noexcept
    {
        cleared = false;
        const bool zero = atZero();
        rested = zero ? rested + n : 0;

        // after half a second of digital silence there is nothing to glide
        bool quiet = true;
        for (int i = 0; i < n && quiet; ++i) quiet = left[i] == 0.0f && right[i] == 0.0f;
        const bool jump = fresh || (silent >= (int) (0.5 * fs) && zero != ! wanted);
        silent = quiet ? jmin (silent + n, 1 << 28) : 0;

        if (jump)
        {
            cleared = ! fresh;
            fresh = false;
            wanted = ! zero;
            wet = own = wanted ? 1.0 : 0.0;
            position = away;
            warm = lead = 0;
        }
        else if (! zero && ! wanted)
        {
            wanted = true;
            if (wet == 0.0) { cleared = true; lead = (int) (0.01 * fs); position = away; }   // from rest: 10 ms to settle, not heard yet
        }
        else if (zero && wanted && rested >= (int) (kRestSeconds * fs))
        {
            wanted = false;
            if (own == 1.0) warm = -1;        // the gliding filters have to catch up first
        }

        if (wanted && own == 1.0 && wet == 1.0) return Path::own;
        if (! wanted && wet == 0.0) return Path::untouched;
        return Path::gliding;
    }

    /** One sample further. `target[i]` = tan (pi * f / fs) of the plug-in's own split i. Gives the gliding split points
        in g(), the share of the plug-in's own filters in ownShare() and the share of the plug-in in wetShare(). */
    void step (const std::array<double, NumSplits>& target) noexcept
    {
        const double sec = 1.0 / fs;
        if (warm < 0) { position = logOf (target); clearSplits = true; warm = 0; }
        else clearSplits = false;

        if (wanted)
        {
            if (lead > 0) --lead;
            else wet = jmin (1.0, wet + sec / 0.03);
            if (own < 1.0 && lead == 0)
            {
                bool there = true;
                const auto goal = logOf (target);
                for (std::size_t i = 0; i < NumSplits; ++i) there = move (position[i], goal[i]) && there;
                settled = there ? settled + 1 : 0;
                if (settled > (int) (0.05 * fs)) own = jmin (1.0, own + sec / 0.05);
            }
        }
        else if (own == 1.0 && warm < (int) (0.1 * fs)) { ++warm; position = logOf (target); }
        else if (own > 0.0) { own = jmax (0.0, own - sec / 0.05); position = logOf (target); }
        else
        {
            settled = 0;
            bool there = true;
            for (std::size_t i = 0; i < NumSplits; ++i) there = move (position[i], away[i]) && there;
            if (there) wet = jmax (0.0, wet - sec / 0.05);
        }
        if (own == 1.0 && wanted) { settled = 0; warm = 0; }
        for (std::size_t i = 0; i < NumSplits; ++i) now[i] = std::exp (position[i]);
    }

    bool splitsMustClear() const noexcept { return clearSplits; }
    double g (int split) const noexcept { return now[(std::size_t) split]; }
    float ownShare() const noexcept { return (float) own; }
    float wetShare() const noexcept { return (float) wet; }

private:
    static constexpr double kRestSeconds = 3.0;

    struct Control { const std::atomic<float>* value; float start; };

    bool atZero() const noexcept
    {
        for (const auto& c : controls)
            if (std::abs (c.value->load (std::memory_order_relaxed) - c.start) > 1.0e-4f * jmax (1.0f, std::abs (c.start))) return false;
        return true;
    }

    static std::array<double, NumSplits> logOf (std::array<double, NumSplits> v) noexcept
    {
        for (auto& x : v) x = std::log (x);
        return v;
    }

    /** Moves one split point: slower the lower it is, so that no note bends by more than about 25 cents. */
    bool move (double& p, double goal) const noexcept
    {
        const double hz = std::exp (p) * fs / std::numbers::pi;
        const double speed = jlimit (0.5, 30.0, 0.02 * hz);   // e-folds a second
        const double d = speed / fs;
        if (std::abs (goal - p) <= d) { p = goal; return true; }
        p += goal > p ? d : -d;
        return false;
    }

    std::vector<Control> controls;
    std::array<double, NumSplits> away {}, position {}, now {};
    double fs = 48000.0, wet = 0.0, own = 0.0;
    int rested = 0, silent = 0, settled = 0, warm = 0, lead = 0;
    bool wanted = false, fresh = true, clearSplits = false;
};
} // namespace hem::pg
