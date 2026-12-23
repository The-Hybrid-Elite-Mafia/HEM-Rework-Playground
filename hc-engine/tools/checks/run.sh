#!/bin/bash
# See README.txt. Takes about 10 minutes on 4 cores.
set -e
H=$(cd "$(dirname "$0")" && pwd); R=$(cd "$H/../../.." && pwd); mkdir -p "$1"; W=$(realpath "$1"); OLD=${2:-509577d}; FIRST=${3:-0431d40}
F="-std=c++23 -O2 -ffp-contract=off -w -include cstring"
inc() { find "$1/hc-engine" -type d \( -name tests -o -name tools \) -prune -o -type d -print | sed 's/^/-I/' | tr '\n' ' '; find "$1/external/HybridCore" -maxdepth 3 -type d -name include | sed 's/^/-I/' | tr '\n' ' '; }
libs() { echo "-Wl,--start-group $(find "$1" -name '*.a' | tr '\n' ' ') -Wl,--end-group -lpthread"; }
mkdir -p "$W/old"; git -C "$R" archive "$OLD" | tar x -C "$W/old"
cmake -S "$R/hc-engine" -B "$W/new-build" -DCMAKE_BUILD_TYPE=Release > /dev/null; cmake --build "$W/new-build" -j4 > /dev/null
cmake -S "$W/old/hc-engine" -B "$W/old-build" -DCMAKE_BUILD_TYPE=Release > /dev/null; cmake --build "$W/old-build" -j4 --target hem_pg_registry > /dev/null
g++ $F $(inc "$R") "$H/plugins-old-new.cpp" $(libs "$W/new-build") -o "$W/plugins-new"
g++ $F $(inc "$W/old") "$H/plugins-old-new.cpp" $(libs "$W/old-build") -o "$W/plugins-old"
g++ $F $(inc "$R") "$H/zero-glide.cpp" $(libs "$W/new-build") -o "$W/zero-glide"
g++ $F $(inc "$R") "$H/zero-pitch.cpp" $(libs "$W/new-build") -o "$W/zero-pitch"
older() { git -C "$R" show "$1:hc-engine/library/AudioFacts.cpp" | sed "s/^namespace hem::pg::library/namespace hem::pg::$2/; /^std::string AudioFacts::keyName/,/^}/d; 0,/^{/s//{\nusing library::AudioFacts;/" > "$W/$2.cpp"; g++ $F $(inc "$R") -c "$W/$2.cpp" -o "$W/$2.o"; }
older "$OLD" oldlib; older "$FIRST" firstlib
g++ $F $(inc "$R") "$H/tempo-compare.cpp" "$W/oldlib.o" "$W/firstlib.o" $(libs "$W/new-build") -o "$W/tempo-compare"
cd "$W"
./plugins-new > new.txt & ./plugins-old > old.txt; wait
echo "plug-in renders: $(wc -l < new.txt), different:"; diff old.txt new.txt | grep '^>' || true
./zero-glide $SONG; ./zero-pitch
for p in 0 1 2 3; do ONLY="${ONLY-dnbb,punk,}" ./tempo-compare ${SEED:-201} 2 $p > beats$p.txt & done; wait
python3 "$H/tempo-table.py" beats?.txt
