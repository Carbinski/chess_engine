# C++ engine

One source tree lives in this directory. Previous versions are saved as git tags and built binaries, so old engines can play new ones without copying the source.

## Versions

Edit `src/` in place. Git history is the record of how the engine changed. When a version is worth keeping as an opponent, freeze it: tag the commit, build that commit, and copy the binary into `releases/`. Leave `src/` as the working copy and keep going.

`releases/` is gitignored. The tag is the source of truth. The binary is a cache you can rebuild from the tag.

### Naming

Each major version gets a magic-themed name, and the first letter continues in alphabetical order. The number after `-v` is the subversion, so `cantrip-v3` is the third subversion of cantrip. The tag and the binary use that same name. Names that start with `cpp-` are older engines and are not part of this scheme.

`arcane`, `black-magic`, and `cantrip` are already in use.

| Letter | Name           |
| ------ | -------------- |
| A      | `arcane`       |
| B      | `black-magic`  |
| C      | `cantrip`      |
| D      | `dumbledore`   |
| E      | `eldritch`     |
| F      | `freya`        |
| G      | `ganymede`     |
| H      | `helios`       |
| I      | `icarus`       |
| J      | `jinx`         |
| K      | `kratos`       |
| L      | `leviathan`    |
| M      | `minerva`      |
| N      | `nike`         |
| O      | `oracle`       |
| P      | `pandora`      |
| Q      | `quetzalcoatl` |
| R      | `rhea`         |
| S      | `sirius`       |
| T      | `talisman`     |
| U      | `umbra`        |
| V      | `veil`         |
| W      | `warloc`       |
| X      | `xylomancy`    |
| Y      | `yarrow`       |
| Z      | `zodiac`       |

### Freeze a version

From the repo root, with a clean tree. A Release build is `-O3 -DNDEBUG -march=native` with link-time optimization. Those flags come from `CMakeLists.txt`. The binary is `chess_engine`. `<name>` is the version name, such as `jinx-v1`. The copy in `releases/` uses that same name.

```bash
git tag <name>
cmake -S engines/cpp -B engines/cpp/build  \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_FLAGS_RELEASE="-O3 -DNDEBUG -march=native" \
  -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON
cmake --build engines/cpp/build
cp engines/cpp/build/chess_engine engines/cpp/releases/<name>
```

Confirm the compile or link line contains both `-march=native` and `-flto`. `cmake --build engines/cpp/build -v` prints it. If the build directory was configured before those flags were in `CMakeLists.txt`, reconfigure and build with `--clean-first` once, then check the line again.

`uci` must print `uciok`:

```bash
printf 'uci\nquit\n' | CHESS_LOG=off engines/cpp/releases/<name>
```

To rebuild a binary you deleted, add a worktree at that tag so the current checkout stays put. Initialize `engines/cpp/chess-library` in the worktree before configuring. On macOS, `git worktree remove` may need the `/private/tmp/<name>` path from `git worktree list`.

From `freya-v4` on, that tag's `CMakeLists.txt` sets `-march=native` and link-time optimization, so the configure line is the same Release build:

```bash
git worktree add /tmp/<name> <name>
git -C /tmp/<name> submodule update --init engines/cpp/chess-library
cmake -S /tmp/<name>/engines/cpp -B /tmp/<name>/engines/cpp/build -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/<name>/engines/cpp/build
cp /tmp/<name>/engines/cpp/build/chess_engine engines/cpp/releases/<name>
git worktree remove /tmp/<name>
```

Tags before `freya-v4` leave those flags out of `CMakeLists.txt`. Pass them on the configure line. `-DCMAKE_CXX_FLAGS_RELEASE` replaces the default Release flags, which is why `-O3 -DNDEBUG` stays in the string.

```bash
cmake -S /tmp/<name>/engines/cpp -B /tmp/<name>/engines/cpp/build \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_FLAGS_RELEASE="-O3 -DNDEBUG -march=native" \
  -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON
```

Rebuild a pre-`freya-v4` tag with those flags before a match against a later engine.

### Binary contract

Every frozen binary is a UCI engine. Fastchess starts the process and keeps it open. The engine reads commands on stdin and writes one response line at a time on stdout.

```text
uci
id name Random
id author chess_engine
uciok

isready
readyok

ucinewgame
position startpos moves e2e4
go wtime 10000 btime 10000
bestmove e7e5

quit
```

`bestmove` is the last line of a `go` response. Search, the board representation, and eval can change between tags. This exchange stays fixed.

### Local books and tablebases

`books/` and `tablebases/` are gitignored. The files below are the local copies used by Fastchess and by the working engine.

`books/Performance.bin` is the Polyglot opening book. It was installed from the public Performance zip:

```bash
curl -L -o /tmp/Performance.zip \
  https://github.com/ChrisWhittington/polyglot-books/releases/download/v1.0/Performance.zip
unzip -o /tmp/Performance.zip -d books
```

`books/UHO_Lichess_4852_v1.epd` is the Fastchess start-position suite, not the engine book. Reinstall it from the Stockfish books repo:

```bash
curl -L -o /tmp/UHO_Lichess_4852_v1.epd.zip \
  https://github.com/official-stockfish/books/raw/master/UHO_Lichess_4852_v1.epd.zip
unzip -o /tmp/UHO_Lichess_4852_v1.epd.zip -d books
```

`tablebases/syzygy/` holds the 3–5 piece Syzygy WDL and DTZ files: 145 `.rtbw` and 145 `.rtbz`. They were installed from Lichess:

```bash
mkdir -p tablebases/syzygy
for kind in 3-4-5-wdl 3-4-5-dtz; do
  curl -fsSL "https://tablebase.lichess.ovh/tables/standard/${kind}/" \
    | grep -oE 'K[A-Z]+vK[A-Z]*\.rtb[wz]' \
    | while read -r file; do
        curl -fsSL -o "tablebases/syzygy/${file}" \
          "https://tablebase.lichess.ovh/tables/standard/${kind}/${file}"
      done
done
```

### Playing versions

Build fastchess with `make -j` in `tools/fastchess`, then point it at the frozen binaries:

```bash
tools/fastchess/fastchess \
  -engine cmd=engines/cpp/releases/black-magic-v2 name=black-magic-v2 \
  -engine cmd=engines/cpp/releases/cantrip-v1 name=cantrip-v1 \
  -each tc=10+0.1 -rounds 50 -repeat -concurrency 10 \
  -openings file=books/UHO_Lichess_4852_v1.epd format=epd order=random
```

If two versions differ only by eval weights or search parameters, a data file next to the binary is enough. When search or the board changes, freeze a new binary.

The working engine also accepts `setoption`. Defaults assume the process starts at the repo root:

```text
option name OwnBook type check default true
option name BookFile type string default books/Performance.bin
option name SyzygyPath type string default tablebases/syzygy
option name SyzygyProbeLimit type spin default 5 min 0 max 5
```

`OwnBook` plays a Polyglot book move at the root when the position is in `BookFile`. `SyzygyPath` is a directory of 3–5 piece `.rtbw` and `.rtbz` files. Root tablebase positions use DTZ; search nodes use WDL. Missing files fall through to search.

The 13 December 2026 round robin of the latest major versions is in `TOURNAMENT_2026-12-13.md`.
