// LIBRARY: tempo / key / loudness measurement, the library index (add, save, load, search, remove)
// and the engine's preview player.

#include "UnitTest.hpp"
#include "Library.hpp"
#include "BandComposer.hpp"
#include "BandRender.hpp"
#include "PlaygroundEngine.hpp"
#include "export/WavFile.hpp"
#include "hem/pg/Files.hpp"
#include "media/MediaLoader.hpp"

#include <algorithm>

namespace hem::pg::test
{
using hemtest::Str;
namespace fs = std::filesystem;
namespace
{
AudioBuffer bandMix (band::Genre g, int key, bool minor, double bpm, uint32_t seed, double sr)
{
    band::Request r;
    r.genre = g; r.keyRoot = key; r.minor = minor; r.bpm = bpm; r.fullSong = false; r.seed = seed;
    std::vector<band::Stem> stems;
    band::renderSong (band::compose (r), sr, stems);
    AudioBuffer mix (2, stems[0].audio.getNumSamples());
    mix.clear();
    for (auto& s : stems) for (int c = 0; c < 2; ++c) mix.addFrom (c, 0, s.audio, c, 0, mix.getNumSamples(), 0.4f);
    return mix;
}

void writeWav (const fs::path& f, const AudioBuffer& b, double sr)
{
    WavWriter w;
    std::string err;
    if (! w.open (f, sr, 2, 24, err)) return;
    const float* chans[2] { b.getReadPointer (0), b.getReadPointer (1) };
    w.write (chans, b.getNumSamples());
    w.close();
}

int indexOf (const std::vector<std::string>& v, const std::string& s)
{
    const auto it = std::find (v.begin(), v.end(), s);
    return it == v.end() ? -1 : (int) (it - v.begin());
}

/** A made-up beat with chords: kick and snare taking turns on the beats, 8th-note hats, one chord a bar. */
AudioBuffer madeUpBeat (double bpm, int key, bool minor, double sr)
{
    static constexpr int chords[2][4][3] { { { 0, 4, 7 }, { 5, 9, 12 }, { 7, 11, 14 }, { 0, 4, 7 } }, { { 0, 3, 7 }, { 5, 8, 12 }, { 7, 10, 14 }, { 0, 3, 7 } } };
    constexpr double tau = 6.283185307179586;
    AudioBuffer a (2, (int) (sr * 24.0));
    band::Rng rng (5);
    auto noise = [&rng] { return rng.uniform() * 2.0 - 1.0; };
    const double beatLen = 60.0 / bpm * sr;
    for (int i = 0; i < a.getNumSamples(); ++i)
    {
        const int beat = (int) (i / beatLen);
        const double t = (i - beat * beatLen) / sr, hat = std::fmod ((double) i, beatLen * 0.5) / sr, bar = std::fmod ((double) i, beatLen * 4.0) / sr;
        double v = beat % 2 == 0 ? 0.5 * std::sin (tau * (55.0 * t + 8.0 * (1.0 - std::exp (-t * 30.0)))) * std::exp (-t * 12.0)
                                 : 0.25 * noise() * std::exp (-t * 25.0);
        v += 0.06 * noise() * std::exp (-hat * 90.0);
        for (int k = 0; k < 3; ++k)
        {
            const double hz = 261.6256 * std::pow (2.0, (key + chords[minor ? 1 : 0][(beat / 4) % 4][k] - 12) / 12.0);
            v += 0.07 * (std::sin (tau * hz * i / sr) + 0.4 * std::sin (2.0 * tau * hz * i / sr)) * std::min (1.0, bar * 50.0) * std::exp (-bar * 0.6);
        }
        a.setSample (0, i, (float) v);
        a.setSample (1, i, (float) v);
    }
    return a;
}

/** A made-up drum loop, one bar of 16ths in three rows. `sub` = how long an 808 rings after each kick (in beats, 0 = none),
    `strum` = a guitar chord on every snare, `bassLine` = a bass note on every 8th. */
AudioBuffer drumLoop (double bpm, const char* kicks, const char* snares, const char* hats, double sub, double snareLevel, bool strum, bool bassLine = false)
{
    constexpr double sr = 48000.0, tau = 6.283185307179586;
    AudioBuffer a (2, (int) (sr * 24.0));
    a.clear();
    band::Rng rng (9);
    const double step = 15.0 / bpm * sr;
    auto add = [&a] (double start, double seconds, auto wave)
    {
        const int st = (int) start, n = (int) (seconds * sr);
        for (int i = 0; i < n && st + i < a.getNumSamples(); ++i)
            for (int c = 0; c < 2; ++c) a.setSample (c, st + i, a.getSample (c, st + i) + (float) wave (i / sr));
    };
    std::vector<float> noise (48000);
    for (auto& v : noise) v = (float) (rng.uniform() * 2.0 - 1.0);
    auto hiss = [&noise] (double t) { return (double) noise[(size_t) (t * sr + 0.5) % noise.size()]; };
    for (int s = 0; s * step < a.getNumSamples(); ++s)
    {
        const double at = s * step;
        if (kicks[s % 16] == 'x')
        {
            add (at, 0.35, [&] (double t) { return 0.5 * std::sin (tau * (52.0 * t + 7.0 * (1.0 - std::exp (-t * 32.0)))) * std::exp (-t * 11.0); });
            const double len = sub * 60.0 / bpm;
            if (sub > 0.0) add (at, len, [&] (double t) { return 0.35 * std::sin (tau * 46.0 * t) * std::exp (-t * 1.4) * std::min (1.0, (len - t) * 60.0); });
        }
        if (snares[s % 16] == 'x')
        {
            add (at, 0.3, [&] (double t) { return snareLevel * (0.26 * hiss (t) + 0.12 * std::sin (tau * 190.0 * t)) * std::exp (-t * 22.0); });
            if (strum)
                for (double hz : { 220.0, 277.2, 329.6 })
                    add (at, 0.4, [&] (double t) { return 0.05 * (std::sin (tau * hz * t) + 0.5 * std::sin (2.0 * tau * hz * t) + 0.3 * std::sin (3.0 * tau * hz * t)) * std::min (1.0, t * 300.0) * std::exp (-t * 4.0); });
        }
        if (bassLine && s % 2 == 0)
            add (at, 27.0 / bpm, [&] (double t) { return (0.12 * std::sin (tau * 110.0 * t) + 0.06 * std::sin (tau * 220.0 * t) + 0.036 * std::sin (tau * 330.0 * t))
                                                         * std::min (1.0, t * 300.0) * std::min (1.0, (27.0 / bpm - t) * 80.0) * std::exp (-t * 4.0); });
        if (hats[s % 16] == 'x') add (at, 0.1, [&] (double t) { return (s % 4 == 0 ? 0.06 : 0.045) * hiss (t) * std::exp (-t * 80.0); });
    }
    return a;
}

bool has (const std::string& hay, const char* needle) { return hay.find (needle) != std::string::npos; }
} // namespace

class LibraryTests final : public hemtest::UnitTest
{
public:
    LibraryTests() : UnitTest ("Library", "Playground") {}

    void runTest() override
    {
        using band::Genre;
        beginTest ("tempo and key of Band Forge songs are measured (tempo within 0.5 BPM, key exact)");
        struct Case { Genre g; int key; bool minor; double bpm; };
        for (const auto& c : { Case { Genre::outlawCountry, 7, false, 96.0 }, Case { Genre::bluegrass, 2, false, 132.0 },
                               Case { Genre::folk, 9, true, 104.0 }, Case { Genre::gospel, 5, false, 74.0 },
                               Case { Genre::popTrap, 1, true, 100.0 }, Case { Genre::cinematic, 2, true, 72.0 } })
        {
            for (double sr : { 48000.0, 44100.0 })
            {
                const auto mix = bandMix (c.g, c.key, c.minor, c.bpm, 5, sr);
                const auto f = library::measure (mix, sr);
                const Str name = Str (band::genreName (c.g)) + " @" + Str (sr);
                logMessage (name + ": " + Str (f.bpm, 2) + " BPM (conf " + Str (f.tempoConfidence, 2) + "), "
                            + f.keyName() + " (conf " + Str (f.keyConfidence, 2) + "), " + Str (f.lufs, 1) + " LUFS");
                // a slow song with busy 8th notes can read at double time (the LIBRARY has x2 / /2 for that);
                // every other genre must be exact
                const bool octave = c.g == Genre::cinematic && std::abs (f.bpm - 2.0 * c.bpm) <= 1.0;
                if (! octave) expectWithinAbsoluteError (f.bpm, c.bpm, 0.5, name + " tempo " + Str (f.bpm));
                expectEquals (f.keyRoot, c.key, name + " key " + f.keyName());
                expectEquals ((int) f.minor, (int) c.minor, name + " mode " + f.keyName());
                expectWithinAbsoluteError (f.seconds, mix.getNumSamples() / sr, 1.0e-6);
                expect (f.lufs > -40.0f && f.lufs < 0.0f);
            }
        }

        beginTest ("fast and slow beats read at their real tempo (172 used to read 114.7, 70 used to read 140)");
        struct Beat { double bpm; int key; bool minor; };
        for (const auto& c : { Beat { 70.0, 9, true }, Beat { 92.0, 7, false }, Beat { 110.0, 2, false }, Beat { 128.0, 0, true }, Beat { 140.0, 5, false },
                               Beat { 150.0, 4, true }, Beat { 160.0, 7, false }, Beat { 172.0, 4, true }, Beat { 180.0, 2, false } })
        {
            const auto f = library::measure (madeUpBeat (c.bpm, c.key, c.minor, 48000.0), 48000.0);
            logMessage ("made " + Str (c.bpm, 0) + " BPM, read " + Str (f.bpm, 1));
            expectWithinAbsoluteError (f.bpm, c.bpm, 0.5, "a " + Str (c.bpm, 0) + " BPM beat read as " + Str (f.bpm, 1));
        }

        beginTest ("fast Band Forge songs read at their real tempo");
        for (const auto& c : { Case { Genre::bluegrass, 2, false, 150.0 }, Case { Genre::blues, 4, false, 184.0 },
                               Case { Genre::outlawCountry, 7, false, 184.0 }, Case { Genre::gospel, 5, false, 150.0 } })
        {
            const auto f = library::measure (bandMix (c.g, c.key, c.minor, c.bpm, 5, 48000.0), 48000.0);
            expectWithinAbsoluteError (f.bpm, c.bpm, 0.5, Str (band::genreName (c.g)) + " at " + Str (c.bpm, 0) + " read as " + Str (f.bpm, 1));
        }

        beginTest ("fast trap, boom-chick country and slow beats with 16th hats are not read at half or double speed");
        struct Loop { const char* name; double bpm; const char *kicks, *snares, *hats; double sub, snare; bool strum, bassLine = false; };
        for (const auto& c : { Loop { "trap", 140.0, "x.....x...x.....", "........x.......", "x.x.x.x.x.x.x.x.", 2.0, 1.0, false },
                               Loop { "trap", 168.0, "x.....x...x.....", "........x.......", "x.x.x.x.x.x.x.x.", 2.0, 1.0, false },
                               Loop { "trap", 175.0, "x.....x...x.....", "........x.......", "x.x.x.x.x.x.x.x.", 2.0, 1.0, false },
                               Loop { "trap", 180.0, "x.....x...x.....", "........x.......", "x.x.x.x.x.x.x.x.", 2.0, 1.0, false },
                               Loop { "boom-chick", 130.0, "x.......x.......", "....x.......x...", "................", 0.0, 0.12, true },
                               Loop { "boom-chick", 160.0, "x.......x.......", "....x.......x...", "................", 0.0, 0.12, true },
                               Loop { "boom-chick with 16th hats", 64.0, "x.......x.......", "....x.......x...", "xxxxxxxxxxxxxxxx", 0.0, 0.4, true },
                               Loop { "boom-chick with 16th hats", 76.0, "x.......x.......", "....x.......x...", "xxxxxxxxxxxxxxxx", 0.0, 0.4, true },
                               Loop { "boom bap", 88.0, "x......xx.x.....", "....x.......x...", "x.x.x.x.x.x.x.x.", 0.0, 1.0, false },
                               Loop { "boom bap with 16th hats", 83.0, "x.........x.....", "....x.......x...", "xxxxxxxxxxxxxxxx", 0.0, 1.0, false },
                               Loop { "boom bap with 16th hats", 87.0, "x.........x.....", "....x.......x...", "xxxxxxxxxxxxxxxx", 0.0, 1.0, false },
                               Loop { "boom bap with 16th hats", 91.0, "x..x......x.....", "....x.......x...", "xxxxxxxxxxxxxxxx", 0.0, 1.0, false },
                               Loop { "drum and bass", 165.0, "x.........x.....", "....x.......x...", "x.x.x.x.x.x.x.x.", 0.0, 1.0, false, true },
                               Loop { "drum and bass", 170.0, "x.........x.....", "....x.......x...", "x.x.x.x.x.x.x.x.", 0.0, 1.0, false, true },
                               Loop { "drum and bass", 176.0, "x..x......x.....", "....x.......x...", "x.x.x.x.x.x.x.x.", 0.0, 1.0, false, true } })
        {
            const auto f = library::measure (drumLoop (c.bpm, c.kicks, c.snares, c.hats, c.sub, c.snare, c.strum, c.bassLine), 48000.0);
            expectWithinAbsoluteError (f.bpm, c.bpm, 0.6, Str (c.name) + " at " + Str (c.bpm, 0) + " read as " + Str (f.bpm, 1));
        }

        beginTest ("a typed tempo is understood, or refused when it can't be one");
        expectEquals (library::Library::parseTempo ("172"), 172.0);
        expectEquals (library::Library::parseTempo (" 92.5 BPM "), 92.5);
        expectEquals (library::Library::parseTempo ("92,5"), 92.5);
        for (const char* bad : { "", " ", "fast", "39", "241", "-120", "1.2.3", ".", "12 0", "1e2" })
            expectEquals (library::Library::parseTempo (bad), 0.0);

        beginTest ("silence and very short files don't invent a tempo or key");
        {
            AudioBuffer quiet (2, 48000 * 3);
            quiet.clear();
            const auto f = library::measure (quiet, 48000.0);
            expectEquals (f.bpm, 0.0);
            expectEquals (f.keyRoot, -1);
        }

        const auto dir = fs::temp_directory_path() / "hem-library-test";
        std::error_code ec;
        fs::remove_all (dir, ec);
        const auto src = dir / "in";
        fs::create_directories (src, ec);

        beginTest ("files are copied in, guessed, saved, loaded back, searched and removed (never deleted)");
        {
            library::Library lib (dir / "Library");
            std::string err;
            expect (lib.load (err) && lib.size() == 0, err);
            const auto beat = src / "Dirt Road Trap (Instrumental).wav";
            const auto vocal = src / "Whiskey Gospel Vocals.wav";
            const auto song = src / "Front Porch Folk.wav";
            writeWav (beat, bandMix (Genre::trap, 1, true, 140.0, 2, 48000.0), 48000.0);
            writeWav (vocal, bandMix (Genre::gospel, 5, false, 74.0, 2, 48000.0), 48000.0);
            writeWav (song, bandMix (Genre::folk, 9, true, 96.0, 2, 48000.0), 48000.0);
            const auto idBeat = lib.addFile (beat, err);
            const auto idVocal = lib.addFile (vocal, err);
            const auto idSong = lib.addFile (song, err);
            const auto idAgain = lib.addFile (beat, err);   // same name again: kept, new file name
            expect (! idBeat.empty() && ! idVocal.empty() && ! idSong.empty() && ! idAgain.empty(), err);
            expectEquals (lib.size(), 4);
            expect (fs::exists (beat, ec), "the original stays where it was");
            expect (fs::exists (lib.fileOf (*lib.find (idBeat)), ec) && fs::exists (lib.fileOf (*lib.find (idAgain)), ec));
            expect (lib.fileOf (*lib.find (idBeat)) != lib.fileOf (*lib.find (idAgain)));
            expectEquals (lib.find (idBeat)->kind, std::string ("Beat"));
            expectEquals (lib.find (idBeat)->genre, std::string ("Trap"));
            expectEquals (lib.find (idVocal)->kind, std::string ("Vocal"));
            expectEquals (lib.find (idVocal)->genre, std::string ("Gospel"));
            expectEquals (lib.find (idSong)->kind, std::string ("Song"));

            // measure like the UI does (decode the copied file)
            for (auto id : { idBeat, idVocal, idSong, idAgain })
            {
                auto* e = lib.find (id);
                auto d = MediaLoader::decodeNative (lib.fileOf (*e), err);
                expect (d != nullptr, err);
                if (d == nullptr) continue;
                AudioBuffer b (2, d->getNumFrames());
                for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, d->channel (c), d->getNumFrames());
                e->facts = library::measure (b, d->getSourceRate());
                e->measured = true;
            }
            lib.find (idSong)->stars = 5;
            lib.find (idSong)->notes = "took it through Suno, kept the hook";
            lib.find (idSong)->madeFrom = "C:/Band Forge/2026-10-17 Folk";
            expect (lib.save (err), err);

            library::Library again (dir / "Library");
            expect (again.load (err), err);
            expectEquals (again.size(), 4);
            const auto* s2 = again.find (idSong);
            expect (s2 != nullptr && s2->stars == 5 && has (s2->notes, "Suno") && s2->measured && has (s2->madeFrom, "Folk"));
            if (s2 != nullptr) expectWithinAbsoluteError (s2->facts.bpm, 96.0, 0.5);

            expectEquals ((int) again.query ("", "", 8, true).size(), 4);
            expectEquals ((int) again.query ("", "Vocal", 8, true).size(), 1);
            expectEquals (again.query ("gospel", "", 8, true)[0], idVocal);
            expectEquals (again.query ("95", "", 8, true)[0], idSong);             // number = tempo within 3 BPM
            expectEquals (again.query ("suno", "", 8, true)[0], idSong);           // notes are searched
            expectEquals ((int) again.query ("trap minor", "", 1, true).size(), 2);      // both beats: trap + C# minor
            expectEquals (again.query ("", "", 0, false)[0], idSong);              // 5 stars first
            logMessage ("trap beat measured " + Str (again.find (idBeat)->facts.bpm) + " BPM, " + again.find (idBeat)->facts.keyName());
            // a tempo set by hand is saved, survives measuring again, and can be handed back to the finder
            {
                const auto measured = again.find (idBeat)->facts;
                expect (again.setTempo (idBeat, 172.0) && ! again.setTempo (idBeat, 300.0) && ! again.setTempo ("nobody", 120.0));
                expect (again.save (err), err);
                library::Library third (dir / "Library");
                expect (third.load (err), err);
                expect (third.find (idBeat)->bpmByHand && ! third.find (idSong)->bpmByHand);
                expectEquals (third.find (idBeat)->facts.bpm, 172.0);
                expect (third.setMeasured (idBeat, measured));
                expectEquals (third.find (idBeat)->facts.bpm, 172.0);
                expect (indexOf (third.query ("172", "", 8, true), idBeat) >= 0, "found by the tempo set by hand");
                auto noTempo = measured;
                noTempo.bpm = 0.0;
                expect (! third.replaceMeasured (idBeat, noTempo) && third.find (idBeat)->bpmByHand, "no tempo found: the one set by hand stays");
                expectEquals (third.find (idBeat)->facts.bpm, 172.0);
                expect (third.replaceMeasured (idBeat, measured) && ! third.find (idBeat)->bpmByHand && third.find (idBeat)->measured);
                expectEquals (third.find (idBeat)->facts.bpm, measured.bpm);
                expect (! third.replaceMeasured (idBeat, noTempo) && ! third.find (idBeat)->bpmByHand);
                expectEquals (third.find (idBeat)->facts.bpm, measured.bpm);
                expect (! third.replaceMeasured (idBeat, {}) && third.find (idBeat)->facts.seconds == measured.seconds
                        && third.find (idBeat)->facts.keyRoot == measured.keyRoot, "a file with nothing in it wipes nothing");
                expectEquals (third.find (idBeat)->facts.bpm, measured.bpm, "no tempo found: a measured one stays too");
                again.find (idBeat)->facts = measured;
                again.find (idBeat)->bpmByHand = false;
            }
            const auto byTempo = again.query ("", "", 4, true);
            expect (indexOf (byTempo, idVocal) < indexOf (byTempo, idSong), "74 BPM before 96 BPM");

            expect (again.remove (idAgain, err), err);
            expectEquals (again.size(), 3);
            int removedFiles = 0;
            for (auto& f : fs::directory_iterator (dir / "Library" / "Removed", ec)) removedFiles += f.is_regular_file() ? 1 : 0;
            expect (removedFiles == 1, "moved, not deleted");
            expect (again.save (err), err);

            files::writeTextAtomic (dir / "Library" / "library.json", "{ not json");
            library::Library broken (dir / "Library");
            expect (! broken.load (err) && has (err, "damaged"));
        }

        beginTest ("preview plays a file straight to the output, without the session, and stops at its end");
        {
            PlaygroundEngine e;
            e.prepare (48000.0, 512);
            e.startPreview (std::make_shared<const SampleData> (std::vector<std::vector<float>> { std::vector<float> (4800, 0.25f), std::vector<float> (4800, -0.25f) }, 48000.0, fs::path()));
            expect (e.isPreviewPlaying());
            std::vector<float> l (512), r (512);
            float* out[2] { l.data(), r.data() };
            e.process (out, 2, 512);
            expectWithinAbsoluteError (l[100], 0.25f, 1.0e-6f);
            expectWithinAbsoluteError (r[100], -0.25f, 1.0e-6f);
            expectWithinAbsoluteError (e.getPreviewPosition(), 512.0 / 48000.0, 1.0e-6);
            e.seekPreview (0.05);   // 2400 samples in
            e.process (out, 2, 512);
            expectWithinAbsoluteError (e.getPreviewPosition(), (2400.0 + 512.0) / 48000.0, 1.0e-6);
            for (int k = 0; k < 6; ++k) e.process (out, 2, 512);
            expect (! e.isPreviewPlaying(), "stopped at the end of the file");
            float m = 0.0f;
            for (int i = 0; i < 512; ++i) m = jmax (m, std::abs (l[(size_t) i]), std::abs (r[(size_t) i]));
            expectEquals (m, 0.0f);
            e.stopPreview();
            e.collectGarbage();
        }
        fs::remove_all (dir, ec);
    }
};

static LibraryTests libraryTests;
} // namespace hem::pg::test
