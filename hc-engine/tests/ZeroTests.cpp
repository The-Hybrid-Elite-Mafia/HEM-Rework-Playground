// Elite Multiband and Elite De-Ess with every control at its starting value: the sound passes through
// untouched, bit for bit. Moving the first control, and going back, may not click, dip or jump; turning
// slowly around zero may not go in and out; and with a control moved they do exactly what they did before.
#include "Registry.hpp"
#include "UnitTest.hpp"
#include "hem/pg/Biquad.hpp"

#include <functional>
#include <numbers>

namespace hem::pg::test
{
namespace
{
    constexpr double kFs = 48000.0;
    constexpr int kBlock = 256;
    constexpr double kButter = 0.70710678118654752;
    constexpr double kTau = 2.0 * std::numbers::pi;
    using Buffer = std::vector<float>;
    struct Stereo { Buffer l, r; };
    using Turn = std::function<void (Plugin&, double)>;

    Stereo sine (double hz, double seconds)
    {
        Stereo s;
        for (int i = 0; i < (int) (seconds * kFs); ++i) s.l.push_back ((float) (0.5 * std::sin (kTau * hz * i / kFs)));
        s.r = s.l;
        return s;
    }

    /** A bass line: four notes a second apart, six harmonics. */
    Stereo bassLine (double seconds)
    {
        Stereo s;
        constexpr std::array<double, 4> notes { 55.0, 65.4, 49.0, 73.4 };
        double phase = 0.0;
        for (int i = 0; i < (int) (seconds * kFs); ++i)
        {
            const double t = i / kFs, in = std::fmod (t, 1.0);
            phase += notes[(std::size_t) t % 4] / kFs;
            double v = 0.0;
            for (int h = 1; h < 7; ++h) v += std::sin (kTau * h * phase) / h;
            s.l.push_back ((float) (0.25 * v * std::min (1.0, in * 100.0) * std::min (1.0, (1.0 - in) * 100.0)));
        }
        s.r = s.l;
        return s;
    }

    /** Drums, bass and wide noise, loud enough to touch full scale. */
    Stereo song (double seconds)
    {
        auto s = bassLine (seconds);
        hemtest::Random rng (7);
        for (std::size_t i = 0; i < s.l.size(); ++i)
        {
            const double beat = std::fmod ((double) i / kFs, 0.5), hat = std::fmod ((double) i / kFs, 0.125);
            const float kick = (float) (0.5 * std::sin (kTau * (50.0 + 100.0 * std::exp (-beat * 40.0)) * beat) * std::exp (-beat * 9.0));
            const float decay = 0.2f * (float) std::exp (-hat * 60.0) + 0.02f;
            s.l[i] = jlimit (-1.0f, 1.0f, s.l[i] + kick + decay * (rng.nextFloat() * 2.0f - 1.0f));
            s.r[i] = jlimit (-1.0f, 1.0f, s.r[i] + kick + decay * (rng.nextFloat() * 2.0f - 1.0f));
        }
        return s;
    }

    Stereo play (const char* id, const Stereo& in, const Turn& turn, double fs = kFs)
    {
        auto p = PluginRegistry::create (id);
        turn (*p, 0.0);
        p->prepare (fs, kBlock);
        auto out = in;
        for (std::size_t at = 0; at < in.l.size(); at += (std::size_t) kBlock)
        {
            turn (*p, (double) at / fs);
            p->processStereo (out.l.data() + at, out.r.data() + at, (int) std::min ((std::size_t) kBlock, in.l.size() - at));
        }
        return out;
    }

    bool same (const Stereo& a, const Stereo& b) { return a.l == b.l && a.r == b.r; }

    /** Furthest the level of `out` strays from `in` (dB), in windows of `window` samples. */
    double levelError (const Buffer& in, const Buffer& out, int window)
    {
        double worst = 0.0;
        for (std::size_t at = 0; at + (std::size_t) window < in.size(); at += (std::size_t) std::max (1, window / 4))
        {
            double a = 0.0, b = 0.0;
            for (std::size_t i = at; i < at + (std::size_t) window; ++i) { a += (double) in[i] * in[i]; b += (double) out[i] * out[i]; }
            if (a > 1.0e-3 * window) worst = std::max (worst, std::abs (10.0 * std::log10 ((b + 1.0e-20) / a)));
        }
        return worst;
    }

    /** Loudest thing above `hz` (dBFS): a click shows up here. */
    double topPeak (const Buffer& x, double hz)
    {
        const auto c = BiquadCoeffs::highPass (kFs, hz, 0.7071);
        std::array<BiquadState, 4> s;
        double peak = 0.0;
        for (std::size_t i = 0; i < x.size(); ++i)
        {
            float y = x[i];
            for (auto& q : s) y = q.process (c, y);
            if (i > 4800) peak = std::max (peak, (double) std::abs (y));
        }
        return 20.0 * std::log10 (peak + 1.0e-12);
    }

    struct Unit { const char* id; const char* knob; float small, large; };
    constexpr std::array<Unit, 2> units { Unit { "elite-multiband", "low_gain", 0.1f, 6.0f }, Unit { "elite-de-ess", "range", 0.1f, 12.0f } };
} // namespace

class UntouchedAtZeroTests final : public hemtest::UnitTest
{
public:
    UntouchedAtZeroTests() : hemtest::UnitTest ("Untouched At Zero", "Engine") {}

    void runTest() override
    {
        for (const auto& u : units)
        {
            const hemtest::Str name (u.id);
            const auto music = song (12.0);

            beginTest (name + ": at zero settings every sample comes out as it went in");
            for (double fs : { 44100.0, 48000.0, 96000.0 })
                expect (same (play (u.id, music, [] (Plugin&, double) {}, fs), music), "changed at zero settings");

            beginTest (name + ": the first move and the way back do not click, dip or jump");
            {
                const Turn once = [&u] (Plugin& p, double t) { p.setParameter (u.knob, t >= 1.0 && t < 4.0 ? u.small : 0.0f); };
                for (double hz : { 40.0, 100.0, 180.0, 300.0, 1000.0, 3500.0, 4550.0, 7000.0 })
                {
                    const auto in = sine (hz, 10.0);
                    const auto out = play (u.id, in, once);
                    expectLessThan (levelError (in.l, out.l, (int) std::round (4.0 * kFs / hz)), 0.5, "level of a sine moved (dB) at " + hemtest::Str (hz));
                    const double above = std::max (2500.0, hz * 2.5);
                    expectLessThan (topPeak (out.l, above), std::max (-85.0, topPeak (in.l, above) + 1.5), "a click at " + hemtest::Str (hz));
                    expect (std::equal (out.l.end() - 48000, out.l.end(), in.l.end() - 48000), "not untouched again after going back to zero");
                }
                const auto bass = bassLine (10.0), bassOut = play (u.id, bass, once);
                expectLessThan (topPeak (bassOut.l, 2500.0), topPeak (bass.l, 2500.0) + 3.0, "a click in the bass line");
                expectLessThan (levelError (bass.l, bassOut.l, 9600), 0.5, "the bass line's level jumped (dB)");
                const auto songOut = play (u.id, music, once);
                expectLessThan (levelError (music.l, songOut.l, 9600), 0.5, "the song's level jumped (dB)");
                expect (std::equal (songOut.l.end() - 48000, songOut.l.end(), music.l.end() - 48000), "the song is not untouched again");
            }

            beginTest (name + ": turning slowly around zero never goes in and out");
            {
                // one step every second: 0, 1, 2, 1, 0, 1 ... and two seconds of standing at zero in between
                const Turn slow = [&u] (Plugin& p, double t)
                {
                    constexpr std::array<int, 10> steps { 0, 1, 2, 1, 0, 0, 1, 0, 1, 1 };
                    p.setParameter (u.knob, u.small * (float) steps[(std::size_t) std::min (9.0, t)]);
                };
                const auto out = play (u.id, music, slow);
                int entries = 0;
                bool in = false;
                for (std::size_t at = 0; at + (std::size_t) kBlock <= music.l.size(); at += (std::size_t) kBlock)
                {
                    const auto from = (std::ptrdiff_t) at, to = from + kBlock;
                    const bool touched = ! std::equal (out.l.begin() + from, out.l.begin() + to, music.l.begin() + from);
                    if (touched && ! in) ++entries;
                    in = touched;
                }
                expect (entries == 1 && in, "went in " + hemtest::Str (entries) + " times");
            }

            beginTest (name + ": after the first move it ends up exactly where it would have been");
            {
                const auto late = play (u.id, music, [&u] (Plugin& p, double t) { p.setParameter (u.knob, t >= 1.0 ? u.large : 0.0f); });
                const auto always = play (u.id, music, [&u] (Plugin& p, double) { p.setParameter (u.knob, u.large); });
                double worst = 0.0;
                for (std::size_t i = (std::size_t) (4.0 * kFs); i < late.l.size(); ++i) worst = std::max (worst, (double) std::abs (late.l[i] - always.l[i]));
                expectLessThan (worst, 1.0e-4, "different from a project saved with the knob there");
            }
        }

        beginTest ("with a knob moved from the start they do what they always did, from the first sample");
        {
            const auto in = song (2.0);
            struct Split
            {
                BiquadCoeffs lp, hp;
                std::array<BiquadState, 2> a, b;
                explicit Split (double hz) : lp (BiquadCoeffs::lowPass (kFs, hz, kButter)), hp (BiquadCoeffs::highPass (kFs, hz, kButter)) {}
                float low (float x) noexcept { return a[1].process (lp, a[0].process (lp, x)); }
                float high (float x) noexcept { return b[1].process (hp, b[0].process (hp, x)); }
            };
            const auto multi = play ("elite-multiband", in, [] (Plugin& p, double)
            {
                for (const char* id : { "low_ratio", "mid_ratio", "high_ratio" }) p.setParameter (id, 1.0f);
            });
            Split first (180.0), second (3500.0), turn (3500.0);
            const auto deess = play ("elite-de-ess", in, [] (Plugin& p, double) { p.setParameter ("threshold", -20.0f); });
            Split ess (6500.0f * 0.7);
            int wrongMulti = 0, wrongEss = 0;
            for (std::size_t i = 0; i < in.l.size(); ++i)
            {
                const float x = in.l[i], low = first.low (x), rest = first.high (x);
                const float mid = second.low (rest), high = second.high (rest), lowTurned = turn.low (low) + turn.high (low);
                wrongMulti += std::abs (multi.l[i] - (lowTurned + mid + high)) > 1.0e-6f ? 1 : 0;
                const float top = ess.high (x);
                wrongEss += std::abs (deess.l[i] - (ess.low (x) + top)) > 1.0e-6f ? 1 : 0;
            }
            expect (wrongMulti == 0, "Elite Multiband changed: " + hemtest::Str (wrongMulti) + " samples");
            expect (wrongEss == 0, "Elite De-Ess changed: " + hemtest::Str (wrongEss) + " samples");
        }
    }
};

static UntouchedAtZeroTests untouchedAtZeroTests;
} // namespace hem::pg::test
