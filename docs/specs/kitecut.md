# Kite Cut (Godot 4 + C++ GDExtension) — Design

Status: **approved by Dexter on 2026-12-04**. Building starts at M1.
Owner: Dexter (`Llenoxinn`), solo. Remote: `https://github.com/Llenoxinn/Kitecut`.

## 1. Intent and why

Kite Cut is a rooftop kite-fighting game. You fly a paper kite over a windy street, catch floating ribbons that attach to your tail, and snip the tail mid-way to escape rival kites, which chase the cut-off piece instead of you.

It comes from `DSA Project Plan/games/02-kite-cut.md`. It is **not** the group's chosen project. It is Dexter's own build and the **team's fallback if the chosen game fails**. So:

- It must reach a **playable, demoable state early**, before looks.
- Every data structure must do real work and be **explainable in class** (Big-O, memory ownership, why this structure).
- Art direction is Powerpuff Girls-style: thick black outlines, flat candy colors. It comes last.

## 2. Goals, non-goals, anti-goals

**Goals**
- Smooth 60 fps steering with weight-based turn drag (longer tail = slower turns).
- Ribbon pickup, a mid-tail snip (Space, or click a ribbon), a 3-gust forecast strip, and rival kites that chase decoys.
- A reproducible class demo: a 14-ribbon tail, two rivals dive in, snip mid-tail, rivals chase the decoys.
- A live telemetry overlay (F3) showing the data structures working (see 6).

**Non-goals (YAGNI, from the original plan plus mine)**
Online multiplayer, fluid wind particles, unlockable skins, shop upgrades, 3D, BST/AVL, save files, level editor, Godot-side game logic.

**Anti-goals (a failure even if it runs)**
- Game rules ending up in GDScript, so "Godot did that" instead of "my C++ did that".
- Any `std::vector/list/deque/queue/stack/map/set/priority_queue/unordered_map` inside `core/dsa/`.
- A pretty game Dexter can't explain.
- Using actual Powerpuff Girls characters, names or logos. The style is the inspiration, not the IP.

## 3. Approaches considered

| | Approach | Trade-off | Verdict |
|---|---|---|---|
| **A** | C++ owns the whole simulation; Godot only draws and reads input | Strongest DSA defense; more binding glue | **Chosen by Dexter** |
| B | C++ only wraps data structures; GDScript runs the logic | Fast to iterate; weaker defense | Rejected |
| C | Pure C++ + Raylib | Least setup; drops Godot | Rejected |

## 4. Architecture (4 layers, each only knows the one below it)

```
godot/            scenes + render-only GDScript  (draws, plays input -> sim)
  ↓ calls
gdext/src/        godot-cpp bindings: KiteWorld node (thin; no game rules)
  ↓ calls
core/sim/         pure C++17 game logic (no Godot includes): steering, tail, gusts, rivals
  ↓ uses
core/dsa/         pure C++17 zero-STL structures (course style, live_allocations)
```

Planned layout:

```
core/dsa/    VectorList.hpp LinkedList.hpp Queue.hpp MinHeap.hpp Live.hpp  (HashTable.hpp = stretch)
core/sim/    KiteSim.hpp  Tail.hpp  Rng.hpp  (header-only; gusts and rivals live inside KiteSim.hpp)
gdext/src/   kite_world.h/.cpp  register_types.h/.cpp
godot/       project.godot  kitecut.gdextension  scenes/  scripts/  (art is drawn in code)
tests/       dsa_test.cpp  sim_test.cpp
extern/godot-cpp   (git submodule, pinned to the same minor version as the Godot editor)
docs/specs/  kitecut.md
```

**Boundary rules**
- `core/` never includes a Godot header, so it compiles and tests with plain `g++`.
- Godot calls `KiteWorld.step(delta)` from `_physics_process` (fixed 60 Hz). The sim uses its own seeded xorshift RNG, so tests are reproducible.
- Input goes in via `set_input(steer: float, mouse_active: bool, mouse_pos: Vector2)` (M2). `steer` is -1..1 from A/D or the arrow keys; when it is 0 and the mouse is active, `KiteSim::steer_for_input` steers toward `mouse_pos` (signed angle from heading, full steer at 45 degrees). One-off actions are method calls instead of held input: `snip()` (Space) and `snip_at_point(p: Vector2)` (left click) cut the tail and emit `tail_snipped(count)` when ribbons dropped.
- State comes out as a `PackedFloat32Array` snapshot (stride 6: `kind, id, x, y, angle, state`) plus signals: `ribbon_caught`, `tail_snipped`, `hit_taken`, `game_over`. Godot uses the signals for juice only (shake, POW burst).
- `speed` and `turn_speed_deg` are Godot properties (tunable in the editor). Gust, rival and scoring numbers are named constants in `core/sim/KiteSim.hpp` (`kGustMin`, `kRivalSpeed`, `kDecoyValue`, ...), so they stay in C++ and in the tests.

## 5. Data structures: what each does here

| Structure | Job in the game | Cost | In scope |
|---|---|---|---|
| `LinkedList` (doubly) | The kite tail. Ribbons are appended at the end; each follows the one before it. `splitAfter(w, keepCount, out)` cuts at any link and moves the dropped chain into another `LinkedList` (a decoy). | append and cut are `O(1)` | M1 |
| `Queue` (circular array) | Gust forecast. The spawner always keeps at least 5 queued; the HUD shows the front 3 via a read-only `peek(i)`. The front gust is dequeued when it arrives. | `O(1)` | M1 |
| `VectorList` | Pools for ribbons, decoys and rivals. Despawn uses `removeSwap(i)`. | `O(1)` access, amortized `O(1)` push | M1 |
| `MinHeap` (array binary heap) | Rival targeting every 0.25 s: candidates `{decoy or player, cost = distance / value}`; pop the cheapest. | `O(log n)` | M3 |
| `HashTable` | Spatial grid for collision (cell key → `VectorList` of ids) | `O(1)` avg | **Stretch** (see 9) |

## 6. Gameplay rules (my proposals; numbers are the builder's to tune)

- **Flight.** The kite moves at constant speed along its heading and turns at `turn_speed_deg`, a function of tail length (about 220°/s with no tail, down to about 95°/s at 12+). The tail is follow-the-leader: each ribbon trails the previous one at a fixed spacing.
- **Gusts.** The front gust applies a sideways shove for about 1.5 s. You must counter it by turning, and a heavy tail can't, so it drifts you.
- **Score.** Catching a ribbon scores `points × current tail length`. A snip drops your multiplier to the kept length. That is the cost of escaping.
- **Rivals.** 1 at start, 2 after about 45 s, max 3. A rival steers toward its heap-chosen target. Touching a decoy makes it eat the decoy and pause for about 2 s.
- **Losing.** 3 hearts. A rival touching the kite's head costs a heart. A rival touching your tail cuts it at that link, which is a forced snip. Arena edges and the roofline steer you back with no penalty.
- **Demo hotkey (debug overlay, F2).** Builds a 14-ribbon tail and spawns two rivals, which are exactly the class demo's starting state.
- **Telemetry overlay (F3).** Tail length and snip count, sky-ribbon pool size/capacity/resizes, decoy pool size/capacity, gust queue size and arrivals, rival count and heap target picks, and `live_blocks` vs `expected_blocks` (equal means leaks 0; valid while only one game is running, because the counter is process-wide).

## 7. Art direction (style in M3 shapes, full juice in M4)

The detailed, binding style guide is [art-direction.md](art-direction.md) (palette tokens, outline weights, shapes, juice tiers, HUD rules, Godot 4.6.2 limits). The summary below stays for context.

Powerpuff-style, **no original characters, names or logos**.
- Thick, uniform black outlines (about 6 px at 1080p) and flat, saturated fills.
- Sky is a bubblegum-pink to pale-blue gradient with a big round sun and spiral clouds. The roofline is a dark flat Townsville-ish skyline with chunky window dots.
- Kite is hot red or pink. Ribbon colors are pink, blue and green (1, 2, 3 points).
- Rivals are black and magenta, spiky, with zigzag tails.
- Juice: comic "POW"/"SNIP!" burst text, speed lines, a brief screen shake on a snip or hit.
- **Rendering approach (my call).** Draw everything in code with Godot `Polygon2D`/`Line2D`/`_draw()`, with the black outline made by a slightly larger black copy behind the fill. No external art tools are needed for a solo build.

## 8. Constraints and verified environment

- Windows 11. `scons` (Python 3.10), MinGW `g++` (`C:\msys64\mingw64\bin`) and `cmake` are on PATH. **Not on PATH:** `cl`/`clang++`, and the Godot editor (it lives at `C:\Users\Dexter\Documents\firstYear-f\Godot\`, version 4.6.2 stable).
- godot-cpp (`godot-4.5-stable`) builds with `scons platform=windows use_mingw=yes` and this MinGW (verified 2026-12-04).
- **Known Godot quirk:** the very first `Godot --headless --path godot --import` on a project with a new extension crashes (signal 11). It does not happen with `--headless --editor --quit-after 200` or in a normal editor, nor once `.godot/extension_list.cfg` exists. To check from a clean checkout, open the project in the editor (or run `--headless --editor --quit-after 200`) before running the game.
- **Risk: AddressSanitizer on MinGW.** MinGW GCC does not normally ship ASan or UBSan. Task 1.0 verifies this first. Fallback: the `live_allocations` counters (already in the architecture guide), plus ASan through MSYS2 `clang64` if it can be installed.
- Exporting a Windows `.exe` with the GDExtension DLL is a stretch. Demoing from the Godot editor is acceptable.

## 9. Milestones and tasks (tick off as they pass)

**M1. Core structures (pure C++, tested)**
- [x] 1.0 Checked on 2026-12-04 with MSYS2 `g++` 15.2.0: `-fsanitize=address` and `-fsanitize=undefined` fail to link (`-lasan`, `-lubsan` missing); `-Wall -Wextra -Werror` works. Decision: tests use plain `g++` and assert `live_allocations == 0` at exit. Recorded in `AGENTS.md`. (ASan via MSYS2 `clang64` is possible but not installed; optional.)
- [x] 1.1 `VectorList` (with `removeSwap`), `LinkedList` (with `splitAfter(w, keepCount, out)`), `Queue` (circular array with `peek(i)`), plus a `live_allocations` counter (`core/dsa/Live.hpp`, counts live heap blocks). Rewritten in M3 in the course's style (`IntVector`, `DLList`, circular `queue`): `int` indices, no exceptions, no move semantics; lists deep-copy and forbid assignment.
- [x] 1.2 `tests/dsa_test.cpp`: append, cut at first, middle and last link, cut at the tail (no-op), copy and move, empty cases, 0 leaks. 1102 checks pass. Review fixes kept: `push_back` aliasing for both overloads, debug-checked `keep_count` (an `assert`). In M3 the structures were simplified to use no exceptions (godot-cpp builds with `-fno-exceptions`): empty cases return `false` or an empty list, mistakes are asserts.

**M2. Godot loads C++**
- [x] 2.0 Godot 4.6.2 stable (already on Dexter's machine, `Godot_v4.6.2-stable_win64_console.exe --version` printed `4.6.2.stable.official.71f334935`). `extern/godot-cpp` pinned to tag `godot-4.5-stable` (godot-cpp has no 4.6 branch; an extension built for 4.5 loads in 4.6.2, observed). Built from `gdext/` with `scons platform=windows use_mingw=yes target=template_debug -j8` using MSYS2 g++ 15.2.0: succeeded.
- [x] 2.1 `KiteWorld` registers, `step()` runs, and a gray triangle steers with A/D and the mouse. (Headless checks in Godot 4.6.2; Dexter saw the kite moving in the editor on 2026-12-04.)

**M3. Playable slice (placeholder shapes)**
- [x] 3.1 `Tail`: ribbons follow the leader; turn speed depends on length. (`core/sim/Tail.hpp`: LinkedList of ribbons with stored index, 28 px rope, turn factor `max(0.43, 1 - 0.0475 * length)`, `cut_after`/`cut_middle`; wired into `KiteSim`.)
- [x] 3.2 Ribbon spawn and pickup; score = points × length. (Sky ribbons in a `VectorList` pool with O(1) `removeSwap`, seeded `Rng`, arena edges hold the kite above the rooftops, catch radius 50, `score_changed` signal drives the HUD; drawn in the Powerpuff palette per the art direction.)
- [x] 3.3 Snip (Space, or click a ribbon) → decoy chain drifts down. (`KiteSim::snip`/`snip_at`: O(1) `splitAfter`, dropped ribbons become falling decoys in a `VectorList` pool with gravity; `ribbon_at` picks the clicked ribbon; `tail_snipped(count)` signal; decoy rows are kind 3.)
- [x] 3.4 `Gusts` queue + HUD strip showing the next 3. (`KiteSim` keeps at least 5 gusts in a `Queue<Gust>`; the front arrives after a 3.5-6.5 s countdown, is dequeued and pushes the kite sideways at 120-220 px/s for 1.5 s; `get_gust_forecast()` + `gust_arrived` signal; `gust_strip.gd` draws the next 3 cards with arrow, strength chevrons and countdown; wind streaks while a gust blows.)
- [x] 3.5 Rivals + `MinHeap` (binary heap) targeting; decoy distraction; hearts and game over. (`core/dsa/MinHeap.hpp` in the course's TrackedMinHeap style; every 0.25 s each rival builds a `MinHeap` of targets with cost = distance / value (decoy 3, kite 1) and pops until it finds an unclaimed decoy or the kite; rivals arrive at 3 s, 45 s, 90 s (max 3); eating a decoy pauses 2 s; touching the kite costs a heart with 1.5 s of safety; touching the tail cuts after the nearest ribbon; 0 hearts freezes the round; signals `hit_taken`, `game_over`; R restarts.)
- [x] 3.6 F2 demo setup and F3 telemetry overlay. (`KiteSim::demo_setup` = 14-ribbon tail, 2 rivals, full hearts; `get_telemetry()` reports tail, pools (size/capacity/resizes), gust queue, rival heap picks, and `live_blocks` vs `expected_live_blocks` (equal = leaks 0 while one game runs); F3 toggles a panel in the HUD.)
- [x] 3.7 `tests/sim_test.cpp`: seeded run is deterministic, a snip keeps the correct lengths, rivals prefer decoys. (`test_same_seed_same_game` replays a scripted 60 s game with rivals; snip-length, decoy-preference and spreading tests from 3.3 and 3.5.)

**M4. Powerpuff art and juice**
- [x] 4.1 Sky, skyline, kite, ribbons, rivals drawn in code with outlines. (Lineless atmospheric UPA daytime sky gradient + soft sun glow + flat-bottomed/ribbon/UPA-swirl clouds + distant two-tone peaks, 3-tier Townsville skyline with observation needle, glass bands & sun-glints, scalloped park treeline, faceted green meadow & pink leaf-trees; cel-inked Bezier hero kite with PPG eyes/blush/mood, sweeping 3-stripe candy flight trail, union-outlined bow-tie ribbons with 1–3 dots, and razor-wing rivals with serrated magenta lightning tails; single-source `palette.gd` and floating sticker `Control` HUD on a shared `Theme`.)
- [x] 4.2 POW/SNIP bursts, speed lines, screen shake driven by the signals. (Signal-driven trauma² `Camera2D.offset` shake, overlapping-safe `Engine.time_scale` hit-stop, asymmetric white-rimmed comic bursts `"SNIP!"` / `"POW!"` / `"NOM!"` / `"+N"`, scissor slashes, 4-point sparkle clusters, tapered wind speed lines, `screen_tint.gdshader` hit frame with `shake_strength` and `reduce_flashing` accessibility controls; verified headless + live GPU screenshots across resolutions and grayscale.)

**Stretch (only if M4 is done and time remains)**
- [ ] S1 `HashTable` spatial grid with its own integer hash (no `std::hash`), only if brute-force collision is shown to be the slow part or the demo needs it.
- [ ] S2 Windows export with the DLL. Needs a `target=template_release` build and a `windows.release.x86_64` line in `godot/kitecut.gdextension` (only the debug entry exists now).
- [ ] S3 Basic sound.

## 10. Checkable behaviors (done = these are true and observed)

1. With a tail of length n and a cut after ribbon k (`splitAfter(w, k+1, out)`), the kept list has `k+1` ribbons, the decoy has `n-k-1`, and both are valid doubly-linked chains.
2. Total allocated nodes = live nodes at all times; 0 leaks at exit.
3. Turn rate at tail length 0 is greater than at 12, and the HUD shows the next 3 gusts in arrival order.
4. Pressing Space with a 14-ribbon tail and two rivals nearby leaves the kite light and rivals heading for the decoy within 0.5 s.
5. The same seed and inputs give the same score.
6. `core/` compiles with no Godot includes and no forbidden STL containers (grep-checkable).

## 11. Known fixes to the original sketch

- `sever_after` didn't update `length_`, leaked the dropped nodes, and left `dropped->prev` pointing into the kept chain. Fixed by `splitAfter(w, keepCount, out)`, which moves the dropped nodes into an owning `LinkedList` and updates both lengths.
- Each tail ribbon stores its position index from the head. This stays stable because the tail only grows and shrinks at the end, so the cut gets both lengths in `O(1)` without walking. The decoy chain doesn't need indices.
- The architecture guide's `HashTable` calls `std::hash`; the stretch version needs its own integer hash.

## 12. Calls I made (Dexter, please check these)

1. 2D, not 3D. 2. Free-flight steering by heading (snake-like tail), not a side-scroller. 3. The rules in 6: lose condition, hearts, and rival pacing. 4. A binary heap (`MinHeap`) is in scope; `HashTable` is a stretch. 5. Art drawn in code, no sprites. 6. Tests with plain `g++`; sanitizer choice pending Task 1.0. 7. `core/sim/` as a separate Godot-free layer. 8. Spec path `docs/specs/kitecut.md` (dex-flow's path, not brainstorming's).
