# Kite Cut

A rooftop kite-fighting game. Catch drifting ribbons to grow your tail and multiply your score. A heavy tail turns slowly, so snip it to escape rivals.

Built with **Godot 4.6** and a **C++17 GDExtension**. All game logic runs on hand-written data structures. The look is inspired by *The Powerpuff Girls*.

## Controls

| Key | Action |
|---|---|
| `A` / `D` or arrows | steer |
| Mouse | kite steers toward the cursor |
| `Space` | snip the tail in the middle |
| Left click a ribbon | snip right after that ribbon |

## Build and run (Windows)

Needs: Godot 4.6.2, MSYS2 MinGW `g++`, Python + SCons.

```sh
git clone --recursive https://github.com/Llenoxinn/Kitecut
cd Kitecut/gdext
scons platform=windows use_mingw=yes target=template_debug
```

Then open `godot/project.godot` in Godot and press **F5**.

## Tests

```sh
g++ -std=c++17 -Wall -Wextra -Werror tests/dsa_test.cpp -o dsa_test && ./dsa_test
g++ -std=c++17 -Wall -Wextra -Werror tests/sim_test.cpp -o sim_test && ./sim_test
```

GitHub Actions CI ([`.github/workflows/tests.yml`](.github/workflows/tests.yml)) runs these tests, `-DNDEBUG` and `-fno-exceptions` checks, and the core lint greps on Linux and Windows on every push and pull request to `main`.

## Data structures

| Structure | Used for | Key cost |
|---|---|---|
| `LinkedList` | the kite's tail | snip with `splitAfter` in O(1) |
| `VectorList` | the pool of sky ribbons | remove with `removeSwap` in O(1) |
| `Queue` (circular array) | upcoming wind gusts | enqueue and dequeue in O(1) |

The code is in `core/dsa/` (no STL containers), the game rules are in `core/sim/`, the Godot binding is in `gdext/`, and the scenes and art are in `godot/`.

## Status

- [x] M1: data structures
- [x] M2: Godot loads the C++
- [ ] M3: playable slice (tail, catching and snipping done; gusts and rivals next)
- [ ] M4: full art and juice

Design: [docs/specs/kitecut.md](docs/specs/kitecut.md)
