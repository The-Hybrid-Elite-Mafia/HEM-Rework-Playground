Check programs for the tempo finder and for "untouched at zero settings". Not part of the app or the tests.
  run.sh <empty work folder> [older commit] [oldest commit]      Linux, needs git, cmake, g++ and python3
tempo-compare   made-up beats (tempo-beats.hpp) through three versions; table: style, count, right in oldest, older, now, lost
                <seed> <BPM step> <part 0-3>; ONLY="dnbb,punk," picks styles
plugins-old-new every plug-in, every control at 4 places and random settings: fingerprints of old and new. Only "zero" of
                elite-multiband and elite-de-ess may differ (against 509577d)
zero-glide      level and click of the first knob move and the way back: sines, bass, and a song if one is given
                (raw stereo float 48 kHz, at least 14 s)
zero-pitch      how far notes bend while Elite Multiband glides in and out, and when the knob is fully there
