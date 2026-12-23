#include "AudioFacts.hpp"
#include "hem/pg/Fft.hpp"
#include "Loudness.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>

namespace hem::pg::library
{
namespace
{
constexpr int kFft = 2048;
constexpr const char* kNames[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };

// Krumhansl-Kessler key profiles
constexpr std::array<double, 12> kMajor { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
constexpr std::array<double, 12> kMinor { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };

double correlation (const std::array<double, 12>& a, const std::array<double, 12>& b, int shift)
{
    double ma = 0, mb = 0;
    for (int i = 0; i < 12; ++i) { ma += a[(size_t) i]; mb += b[(size_t) i]; }
    ma /= 12.0; mb /= 12.0;
    double num = 0, da = 0, db = 0;
    for (int i = 0; i < 12; ++i)
    {
        const double x = a[(size_t) ((i + shift) % 12)] - ma, y = b[(size_t) i] - mb;
        num += x * y; da += x * x; db += y * y;
    }
    return num / std::sqrt (da * db + 1e-30);
}

/** gain -> dB, -100 for silence (as 0.10.0). */
float gainToDb100 (float g) { return g > 0.0f ? jmax (-100.0f, std::log10 (g) * 20.0f) : -100.0f; }

float interp (const std::vector<float>& v, double x)
{
    const int i = (int) x;
    if (i < 0 || i + 1 >= (int) v.size()) return 0.0f;
    const float t = (float) (x - i);
    return v[(size_t) i] + t * (v[(size_t) i + 1] - v[(size_t) i]);
}

/** Triangle blur over 5 frames (about 50 ms). A one-frame-wide hit only lines up with itself when the
    beat is a whole number of frames long, which is why some fast tempos used to be missed. */
std::vector<float> blurred (const std::vector<float>& v)
{
    static constexpr float k[5] { 1.0f / 9.0f, 2.0f / 9.0f, 3.0f / 9.0f, 2.0f / 9.0f, 1.0f / 9.0f };
    std::vector<float> out (v.size(), 0.0f);
    const int n = (int) v.size();
    for (int i = 0; i < n; ++i)
        for (int j = -2; j <= 2; ++j)
            if (i + j >= 0 && i + j < n) out[(size_t) i] += k[j + 2] * v[(size_t) (i + j)];
    return out;
}

/** The three hit curves the tempo is read from (one value per frame, blurred). */
struct Hits
{
    std::vector<float> all;     // every onset
    std::vector<float> snare;   // 250 Hz - 5 kHz energy jumps: snares and claps far above hats
    std::vector<float> kick;    // below 130 Hz: kicks and bass notes
    double lowHeld = 0.0;       // share of the song with a low note (under 75 Hz) sounding: long 808s ring, short kicks don't
    std::vector<float> sharp;   // every onset, not blurred: tells the hits of a hat roll apart
};

struct BeatFit { double period = 0.0, phase = 0.0, strength = -1.0; };

/** The best phase (half-frame steps) for a beat `period` frames long. */
BeatFit fitPhase (const std::vector<float>& v, double period)
{
    BeatFit f { period, 0.0, -1.0 };
    const double end = (double) v.size() - 1.0;
    for (double ph = 0.0; ph < period; ph += 0.5)
    {
        double s = 0.0;
        int k = 0;
        for (double t = ph; t < end; t += period, ++k) s += interp (v, t);
        s /= jmax (1, k);
        if (s > f.strength) { f.strength = s; f.phase = ph; }
    }
    return f;
}

/** Average height `offset` beats after every `step`-th beat. */
double averageAt (const std::vector<float>& v, const BeatFit& f, double offset, int step = 1)
{
    double s = 0.0;
    int k = 0;
    for (double t = f.phase + offset * f.period; t < (double) v.size() - 1.0; t += step * f.period, ++k) s += interp (v, t);
    return s / jmax (1, k);
}

/** The share of slow beats holding five hits or more: 32nd or triplet hat rolls, faster than any 16th-note hats. */
double rollShare (const std::vector<float>& v, const BeatFit& f)
{
    const int beats = (int) (((double) v.size() - f.phase) / f.period) - 2;
    if (beats < 1) return 0.0;
    std::vector<float> top;
    for (int b = 0; b < beats; ++b)
    {
        const int c = (int) std::lround (f.phase + b * f.period);
        float m = 0.0f;
        for (int i = jmax (0, c - 3); i <= c + 3; ++i) m = jmax (m, v[(size_t) i]);
        top.push_back (m);
    }
    std::nth_element (top.begin(), top.begin() + beats / 2, top.end());
    const float floor = 0.25f * top[(size_t) (beats / 2)];
    std::vector<int> hits ((size_t) beats, 0);
    for (size_t i = 2; i + 2 < v.size(); ++i)
        if (v[i] > floor && v[i] >= v[i - 1] && v[i] > v[i + 1] && v[i] >= v[i - 2] && v[i] >= v[i + 2])
            if (const double b = std::floor (((double) i - f.phase) / f.period + 0.06); b >= 0.0 && b < beats) ++hits[(size_t) b];
    return (double) std::count_if (hits.begin(), hits.end(), [] (int c) { return c >= 5; }) / beats;
}

/** Decides between a tempo and its double from where the drums fall. `slow` = the slower reading. */
bool isDoubleTime (const Hits& h, double slow, double frameRate)
{
    BeatFit fit;
    for (double bpm = slow * 0.985; bpm <= slow * 1.015; bpm += 0.05)
        if (const auto f = fitPhase (h.all, 60.0 * frameRate / bpm); f.strength > fit.strength) fit = f;
    const double on = jmax (1.0e-9, averageAt (h.all, fit, 0.0));
    const double half = averageAt (h.all, fit, 0.5) / on;                                                   // hits half-way between the slow beats
    const double quarters = jmax (averageAt (h.all, fit, 0.25), averageAt (h.all, fit, 0.75)) / on;         // and at the quarters
    const double snare = averageAt (h.snare, fit, 0.5) / jmax (1.0e-9, averageAt (h.snare, fit, 0.0));
    // kicks at the eight quarter-beat places of two slow beats, against the busiest place
    std::array<double, 8> kick {};
    for (int i = 0; i < 8; ++i) kick[(size_t) i] = averageAt (h.kick, fit, 0.25 * i, 2);
    const double top = jmax (1.0e-9, *std::max_element (kick.begin(), kick.end()));
    const double kickHalf = jmax (kick[2], kick[6]) / top;
    const double kickQuarter = jmax (jmax (kick[1], kick[3]), jmax (kick[5], kick[7])) / top;

    if (2.0 * slow > 200.0) return false;
    // the same hit on every half beat and nothing between: a plain pulse, take the comfortable speed
    if (half >= 0.97 && quarters < 0.05 && slow >= 85.0) return false;
    const bool hats = quarters >= 0.3;
    // the backbeat sits between the slow beats: kick - snare - kick - snare runs at the double tempo
    const bool boomBapZone = slow >= 82.0 && slow <= 92.8;
    if (! boomBapZone && snare >= 0.72) return true;
    // Boom bap and R&B live at 82 to 92, often with a kick half-way between two beats. That kick leaks into the snare band
    // (up to 0.75), so there the snare must be clearer, or the kick not in its way.
    if (boomBapZone && (snare >= 0.8 || (snare >= (hats ? 0.65 : 0.72) && (kickHalf < 0.3 || (kickQuarter >= 0.5 && kickQuarter >= kickHalf))))) return true;
    // the same, counted from the other side: the "beats" are the snares and every kick falls between them
    if (half >= 0.5 && jmin (kick[2], kick[6]) >= 2.0 * jmax (kick[0], kick[4])) return true;
    // boom-chick: no kick between the slow beats, but a soft snare or strum there, far above what hats do
    if (kickHalf < 0.1 && snare >= (hats ? 0.2 : 0.34) && half >= (hats ? 0.5 : 0.7)) return true;
    // four on the floor: a kick on every half beat
    if (jmin (jmin (kick[0], kick[2]), jmin (kick[4], kick[6])) >= 0.6 * jmax (jmax (kick[0], kick[2]), jmax (kick[4], kick[6]))) return true;
    // nothing at the quarters: the "beats" of the double tempo were only 8th-note hats
    if (! hats) return false;
    // busy at the quarters: 8th-note hats of the double tempo (trap), or 16th hats of the slow one. The hats sound the
    // same, so the rest decides: trap holds long 808s, rolls its hats and kicks off the beat.
    // hits at the eighths of the slow beat are 32nd-note hat rolls: trap, also with no 808 and one kick per bar
    const double rolls = jmax (jmax (averageAt (h.all, fit, 0.125), averageAt (h.all, fit, 0.375)),
                               jmax (averageAt (h.all, fit, 0.625), averageAt (h.all, fit, 0.875))) / on;
    if (slow < 82.0 && rolls >= (slow < 70.0 ? 0.2 : 0.06)) return true;   // below 70, 16th hats alone read up to 0.16
    if (! boomBapZone) return snare >= 0.45 || (slow < 82.0 && (h.lowHeld >= 0.34 || jmax (kickHalf, kickQuarter) >= 0.38));
    // drum and bass, punk: the snare falls on every slow beat, as strong on the even as on the odd ones. In boom bap kick and snare take turns.
    const double even = averageAt (h.snare, fit, 0.0, 2), odd = averageAt (h.snare, fit, 1.0, 2);
    const double alike = jmin (even, odd) / jmax (1.0e-9, jmax (even, odd));
    if (snare >= 0.39 && alike >= 0.9) return true;
    // here a kick half-way between the beats proves nothing, so it takes long 808s, hat rolls or kicks at the quarters
    return h.lowHeld >= 0.63 || rollShare (h.sharp, fit) >= 0.06 || (kickQuarter >= 0.45 && kickQuarter >= 1.5 * kickHalf)
        || (h.lowHeld >= 0.5 && kickQuarter >= 0.5 && kickQuarter >= kickHalf);
}
} // namespace

std::string AudioFacts::keyName() const
{
    if (keyRoot < 0) return {};
    return std::string (kNames[keyRoot % 12]) + (minor ? " minor" : " major");
}

AudioFacts measure (const AudioBuffer& audio, double sr, const std::atomic<bool>* cancel)
{
    AudioFacts f;
    const int n = audio.getNumSamples();
    const int chans = audio.getNumChannels();
    if (n == 0 || chans == 0 || sr <= 0.0) return f;
    f.seconds = n / sr;
    f.peakDb = gainToDb100 (audio.getMagnitude (0, n));
    {
        dsp::LoudnessMeter lm;
        lm.prepare (sr);
        lm.process (audio.getReadPointer (0), audio.getReadPointer (chans > 1 ? 1 : 0), n);
        f.lufs = lm.getIntegrated();
    }
    auto cancelled = [cancel] { return cancel != nullptr && cancel->load(); };

    // mono
    std::vector<float> mono ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        float s = 0.0f;
        for (int c = 0; c < chans; ++c) s += audio.getSample (c, i);
        mono[(size_t) i] = s / (float) chans;
    }

    // STFT: spectral flux (onsets); chroma comes from its own long-window pass below
    const int hop = jmax (64, (int) std::lround (sr * 512.0 / 48000.0));
    const double frameRate = sr / hop;
    dsp::Fft fft;
    fft.prepare (kFft);
    std::vector<float> window ((size_t) kFft);
    for (int i = 0; i < kFft; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * MathConstants<float>::pi * i / kFft);
    const int bins = kFft / 2;
    const int fluxTop = jmin (bins - 1, (int) (10000.0 * kFft / sr));
    std::vector<std::complex<float>> buf ((size_t) kFft);
    std::vector<float> prev ((size_t) bins, 0.0f), cur ((size_t) bins);
    std::vector<float> flux, snareFlux, kickFlux, low, prevMag ((size_t) bins, 0.0f);
    const int snareLo = (int) (250.0 * kFft / sr), snareHi = (int) (5000.0 * kFft / sr), kickHi = (int) (130.0 * kFft / sr), lowHi = (int) (75.0 * kFft / sr);
    const int frames = n > kFft ? 1 + (n - kFft) / hop : 0;
    for (auto* v : { &flux, &snareFlux, &kickFlux, &low }) v->reserve ((size_t) frames);
    for (int fr = 0; fr < frames; ++fr)
    {
        if ((fr & 255) == 0 && cancelled()) return f;
        const int st = fr * hop;
        for (int i = 0; i < kFft; ++i) buf[(size_t) i] = { mono[(size_t) (st + i)] * window[(size_t) i], 0.0f };
        fft.perform (buf.data(), false);
        float fl = 0.0f, snare = 0.0f, kick = 0.0f, sub = 0.0f;
        for (int k = 1; k <= fluxTop; ++k)
        {
            const float mag = std::abs (buf[(size_t) k]);
            cur[(size_t) k] = std::log1p (1000.0f * mag);
            fl += jmax (0.0f, cur[(size_t) k] - prev[(size_t) k]);
            const float rise = jmax (0.0f, mag - prevMag[(size_t) k]);
            prevMag[(size_t) k] = mag;
            if (k >= snareLo && k <= snareHi) snare += rise;
            if (k <= kickHi) kick += rise;
            if (k <= lowHi) sub += mag * mag;
        }
        std::swap (prev, cur);
        flux.push_back (fr == 0 ? 0.0f : fl);
        snareFlux.push_back (fr == 0 ? 0.0f : snare);
        kickFlux.push_back (fr == 0 ? 0.0f : kick);
        low.push_back (std::sqrt (sub));
    }

    // chroma: 16384-point frames (about 3 Hz bins), spectral peaks only between 65 Hz and 1.1 kHz,
    // each peak shared between its two nearest pitch classes. Peaks keep drums and noise out, the
    // long window resolves the low notes, and each frame is normalised so loud parts don't dominate.
    std::array<double, 12> chroma {};
    {
        constexpr int kLong = 16384;
        dsp::Fft big;
        big.prepare (kLong);
        std::vector<float> win ((size_t) kLong);
        for (int i = 0; i < kLong; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * MathConstants<float>::pi * i / kLong);
        std::vector<std::complex<float>> b2 ((size_t) kLong);
        std::vector<float> mag ((size_t) kLong / 2);
        const int kLo = jmax (2, (int) (65.0 * kLong / sr)), kHi = jmin (kLong / 2 - 2, (int) (1100.0 * kLong / sr));
        for (int st = 0; st + kLong <= n; st += kLong / 2)
        {
            if (cancelled()) return f;
            for (int i = 0; i < kLong; ++i) b2[(size_t) i] = { mono[(size_t) (st + i)] * win[(size_t) i], 0.0f };
            big.perform (b2.data(), false);
            float top = 0.0f;
            for (int k = kLo - 1; k <= kHi + 1; ++k) { mag[(size_t) k] = std::abs (b2[(size_t) k]); top = jmax (top, mag[(size_t) k]); }
            if (top < 1.0e-4f) continue;
            std::array<double, 12> fc {};
            double e = 0.0;
            for (int k = kLo; k <= kHi; ++k)
            {
                const float m = mag[(size_t) k];
                if (m < top * 0.01f || m <= mag[(size_t) k - 1] || m < mag[(size_t) k + 1]) continue;
                // parabolic peak position
                const float a = mag[(size_t) k - 1], c = mag[(size_t) k + 1];
                const float den = a - 2.0f * m + c;
                const double kk = k + (std::abs (den) > 1e-12f ? 0.5 * (a - c) / den : 0.0);
                const double pitch = 69.0 + 12.0 * std::log2 (kk * sr / kLong / 440.0);
                const int lo = (int) std::floor (pitch);
                const double frac = pitch - lo;
                // low notes (bass, chord roots) count double: they carry the key, while the upper
                // partials of a bright note would otherwise push the key a fifth up
                const double w = std::sqrt ((double) m) * (pitch < 55.0 ? 2.0 : 1.0);
                fc[(size_t) (((lo % 12) + 12) % 12)] += w * (1.0 - frac);
                fc[(size_t) ((((lo + 1) % 12) + 12) % 12)] += w * frac;
                e += w;
            }
            if (e > 0.0)
                for (int p = 0; p < 12; ++p) chroma[(size_t) p] += fc[(size_t) p] / e;
        }
    }

    // key
    {
        double best = -2.0;
        for (int r = 0; r < 12; ++r)
            for (int m = 0; m < 2; ++m)
            {
                const double c = correlation (chroma, m == 0 ? kMajor : kMinor, r);
                if (c > best) { best = c; f.keyRoot = r; f.minor = m == 1; }
            }
        f.keyConfidence = (float) jmax (0.0, best);
        if (best < 0.3) f.keyRoot = -1;
    }

    // onset envelope: flux above its local mean (half a second)
    const int nf = (int) flux.size();
    if (nf < (int) (frameRate * 8.0)) return f;   // too short for a tempo
    std::vector<float> onset ((size_t) nf);
    {
        const int w = (int) (frameRate * 0.25);
        double run = 0.0;
        int lo = 0, hi = -1;
        for (int i = 0; i < nf; ++i)
        {
            while (hi < jmin (nf - 1, i + w)) run += flux[(size_t) ++hi];
            while (lo < i - w) run -= flux[(size_t) lo++];
            const float mean = (float) (run / (hi - lo + 1));
            onset[(size_t) i] = jmax (0.0f, flux[(size_t) i] - mean);
        }
    }

    // autocorrelation: a beat repeats after 1, 2 and 4 beats, and its 8th notes after half a beat, so all
    // four have to agree (a dotted beat, 2/3 of the tempo, fails this). A tempo prior (log-gaussian around
    // 110 BPM) picks the octave, then isDoubleTime() checks it against the drums.
    double lowHeld = 0.0;
    {
        auto sorted = low;
        std::nth_element (sorted.begin(), sorted.begin() + (nf * 98) / 100, sorted.end());
        const float loud = sorted[(size_t) ((nf * 98) / 100)];
        lowHeld = (double) std::count_if (low.begin(), low.end(), [loud] (float v) { return v > 0.25f * loud; }) / nf;
    }
    const Hits hits { blurred (onset), blurred (snareFlux), blurred (kickFlux), lowHeld, onset };
    constexpr double kSlowest = 58.0, kFastest = 200.0;
    const int lagMax = (int) std::ceil (4.0 * 60.0 * frameRate / kSlowest) + 2;
    std::vector<float> ac ((size_t) lagMax + 1, 0.0f);
    for (int lag = (int) (0.5 * 60.0 * frameRate / kFastest); lag <= lagMax && lag < nf; ++lag)
    {
        if ((lag & 31) == 0 && cancelled()) return f;
        double s = 0.0;
        for (int i = 0; i + lag < nf; ++i) s += (double) hits.all[(size_t) i] * hits.all[(size_t) (i + lag)];
        ac[(size_t) lag] = (float) (s / (nf - lag));
    }
    double coarse = 0.0, bestScore = 0.0;
    for (double bpm = kSlowest; bpm <= kFastest; bpm += 0.1)
    {
        const double period = 60.0 * frameRate / bpm, octaves = std::log2 (bpm / 110.0);
        const double s = (0.5 * interp (ac, 0.5 * period) + interp (ac, period) + interp (ac, 2.0 * period) + interp (ac, 4.0 * period))
                         * std::exp (-0.5 * octaves * octaves);
        if (s > bestScore) { bestScore = s; coarse = bpm; }
    }
    if (coarse <= 0.0) return f;
    if (coarse < 101.0 || coarse >= 119.0)   // in between there is only one sensible reading
    {
        const double slow = coarse < 101.0 ? coarse : 0.5 * coarse;
        if (cancelled()) return f;
        coarse = isDoubleTime (hits, slow, frameRate) ? 2.0 * slow : slow;
    }

    // beat comb: fine tempo (+-3 %) and phase over the whole song
    double bestBpm = coarse, bestComb = -1.0;
    double mean = 0.0;
    for (float v : onset) mean += v;
    mean /= nf;
    for (double bpm = coarse * 0.97; bpm <= coarse * 1.03; bpm += 0.02)
    {
        if (cancelled()) return f;
        const double period = 60.0 * frameRate / bpm;
        for (double ph = 0.0; ph < period; ph += 0.5)
        {
            double s = 0.0;
            int k = 0;
            for (double t = ph; t < nf - 1; t += period, ++k) s += interp (onset, t);
            s /= jmax (1, k);
            if (s > bestComb) { bestComb = s; bestBpm = bpm; }
        }
    }
    // Suno and Band Forge tempos are whole numbers: snap when the whole number fits as well
    {
        const double whole = std::round (bestBpm);
        if (std::abs (whole - bestBpm) < 0.25) bestBpm = whole;
    }
    f.bpm = std::round (bestBpm * 10.0) / 10.0;
    f.tempoConfidence = (float) jlimit (0.0, 1.0, mean > 0.0 ? (bestComb / mean - 1.0) / 3.0 : 0.0);
    return f;
}
} // namespace hem::pg::library
