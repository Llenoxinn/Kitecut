# Kite Cut — Art Direction

Status: **in use since M3 task 3.2** (palette in `godot/scripts/palette.gd`, sky, skyline, kite and ribbons drawn in this style). M4 adds the full juice. It extends section 7 of [kitecut.md](kitecut.md).

> **Design inspiration: *The Powerpuff Girls*** (the 1998 Cartoon Network series). Every visual decision in this guide comes from its look. When in doubt, ask "would this fit in a Powerpuff Girls episode?"

What we take from it:
- Flat candy colors, with the pink, blue and green trio as our three ribbon values.
- Thick, confident ink outlines.
- Huge expressive eyes on simple bodies.
- A flat, graphic city skyline at the bottom of a bright sky.
- Spiky villains against round heroes.
- Comic action bursts ("POW!", "SNIP!").
- Snappy, bouncy, mid-century (UPA-style) motion.

What we do **not** take: any of its characters, names, logos, the city's name or traced art. Everything in the game is original and only *styled* after the show.

Sources applied: the `cartoon-style`, `vector-style`, `illustration-outlined-cartoon`, `game-feel`, `game-ui-ux`, `godot-shaders`, `godot-animation` and `godot-ui-control` skills. Those skills target Godot 4.7, while we use **4.6.2**; see section 8 for what that rules out.

## 1. Rules (the style in five lines)

1. **Silhouette first.** Every object must read as a solid black shape at 1x. That covers the kite, a ribbon, a rival and a gust icon.
2. **Flat fills, ink outlines.** There are no gradients, textures or soft shadows. The one exception is the sky's flat color bands (section 3).
3. **Exaggerate.** Big eyes, chunky shapes, short squat proportions, bouncy motion.
4. **Limited palette, bold accents.** Use only the colors in section 2, with one saturated color per object.
5. **Detail lives in shapes, not texture.** Highlights are white tapered slivers, never noise or blur.

## 2. Palette

| Token | Hex | Use |
|---|---|---|
| `INK` | `#1e1b1b` | every outline, pupils, brows, text outline. Never pure `#000`. |
| `WHITE` | `#ffffff` | eye whites, highlight slivers, sparkles |
| `KITE` / `KITE_SHADE` | `#ff3d7f` / `#c21f5b` | player kite (hot pink-red); shade for the thin cross-spars only |
| `RIBBON_1` (pink) | `#ff8cc6` | 1-point ribbon |
| `RIBBON_2` (blue) | `#4fc3f7` | 2-point ribbon |
| `RIBBON_3` (green) | `#7ed957` | 3-point ribbon |
| `RIVAL` / `RIVAL_ACCENT` | `#2b2525` / `#c2187a` | rival kites: near-black body, magenta trim |
| `TOXIC` | `#b6ff3b` | rival eyes and the danger accent (gust "strong" icon, hit flash tint) |
| `SKY_TOP` / `SKY_MID` / `SKY_LOW` | `#ff9ccf` / `#d9b8ff` / `#bfe6ff` | three flat horizontal sky bands (bubblegum, lilac, pale blue) |
| `SUN` | `#ffe14d` | big round sun, window dots |
| `SKYLINE` / `SKYLINE_FAR` | `#3b2a5a` / `#6a4f8f` | near and far rooftop silhouettes |
| `CLOUD` | `#fff4fb` | puffy clouds (ink outlined) |

The colors live in one place in code, as a GDScript `const` palette (for example `godot/scripts/palette.gd`). No other file may write a raw hex value.

## 3. Shapes and characters

**Player kite.** A diamond with a fat, rounded top. It's about 64 px tall at 1080p.
- **Fill and highlight:** `KITE` fill, with one white highlight sliver on the upper-left edge.
- **Cross-spars:** thin `KITE_SHADE` lines at the details weight (softer than ink, so the face reads first).
- **Eyes:** two big eyes, white ellipses with an ink pupil and a white glint. The pupils look toward the heading, or toward the mouse in mouse mode. It blinks every 3–5 s, and squints on a hit.
- **Mood:** a small mouth shows it. A grin with a long tail, worried when a rival is close.

**Ribbons (tail).** Rounded rectangles with a little bow-tie knot.
- **Color:** `RIBBON_1/2/3` by point value. A shape cue also shows the value, one, two or three white dots, so color is never the only signal.
- **Spacing:** the follow-the-leader spacing comes from the sim.
- **Flutter:** a sine-wave tilt per segment, applied in render only.

**Rivals.** Spiky, angular diamonds in `RIVAL` with `RIVAL_ACCENT` trim, and zigzag tails.
- **Face:** narrow `TOXIC` eyes under thick, angry slanted brows (tapered slivers, 4 px).
- **Shape language:** spikes and points for rivals against rounds and curves for the player.

**Decoys (cut tail).** The same ribbons, now tumbling and falling. Rivals that grab them get a "nom" burst.

**Background (parallax, render only).**
- Three flat sky bands and a big `SUN` circle with an ink outline.
- Two or three puffy clouds (overlapping circles, one shared ink outline) drifting slowly.
- Far skyline `SKYLINE_FAR`, near skyline `SKYLINE` with chunky `SUN` window dots, and the odd antenna and water tower.
- Nothing in the background is outlined thinner than the details weight (section 4).

**Sparkles.** These are "+" clusters: one big plus and two small ones. They appear on pickups and on the title screen, never as random noise.

## 4. Line and fill (Godot technique)

Outline weights at a **1920x1080** reference (scale with the viewport):

| Weight | px | Used for |
|---|---|---|
| Silhouette | 6 | kite, rival, ribbon outer edge, skyline, sun |
| Parts | 4 | bow knots, eye outlines |
| Details | 3 | kite spars, ribbon outlines, eye whites, smile |

- **Draw in code, no image assets.** Use `_draw()` (`draw_colored_polygon` + `draw_polyline(..., closed, width, antialiased=true)`) or `Polygon2D` + `Line2D` (`joint_mode = round`, `begin/end_cap_mode = round`).
- **Union outline:** for shapes that join (kite body plus spars, tail ribbons that overlap), draw **all ink outlines first** at their weight, **then all fills**. That way two shapes of the same color never show a seam. This follows the union-outline rule in `illustration-outlined-cartoon`.
- **Highlights and brows are tapered slivers.** Build them as a polygon that swells in the middle and comes to a point at both ends, never a round-capped line of one width.
- **Shader:** we need one only for the screen-flash tint (section 5), a `canvas_item` shader with a `source_color` uniform. Outlines are geometry, not shaders. Every `.gdshader` must pass the headless compile check from `godot-shaders`.

## 5. Juice (from `game-feel`)

Juice is **visual only**. It never changes the C++ sim. It attaches to the signals `KiteWorld` emits (M3 adds `ribbon_caught`, `tail_snipped`, `hit_taken`, `game_over`). It's never polled.

| Event | Tier | Camera trauma | Hit-stop | Extras |
|---|---|---|---|---|
| ribbon caught | small | 0.15 | none | ribbon pops (scale 1.3→1, TRANS_BACK), sparkle "+", tick sound |
| gust arrives | small | 0.20 | none | gust card slides out, wind lines across the screen |
| tail snipped | medium | 0.40 | 0.05 s | **"SNIP!"** comic burst text, ink scissor slash, kite squash and stretch (it gets lighter) |
| rival eats decoy | small | 0.10 | none | "nom" burst at the rival |
| hit by rival | large | 0.80 | 0.12 s | **"POW!"** burst, `TOXIC` tint flash, kite squint |
| game over | large | 1.00 | 0.15 s | slow fall, big title card |

- **Shake:** decaying trauma² on the `Camera2D` **offset**, using summed sines and real-time decay. The kite never shakes, only the camera does.
- **Hit-stop:** `Engine.time_scale`. Only the newest call restores it (the overlapping-hits pattern), and the timer has `ignore_time_scale = true`.
- **Ease everything that moves:** `TRANS_BACK`/`EASE_OUT` for pops, ease-out for settling. Kill the previous tween on a property before starting a new one.
- **Accessibility:** a shake strength from 0 to 100 %, and "reduce flashing" (a tint instead of a flash, never more than 3 flashes per second).

## 6. HUD and UI (from `game-ui-ux` / `godot-ui-control`)

- **Viewport:** reference **1920x1080**, `stretch/mode = canvas_items`, `stretch/aspect = expand` (set in `godot/project.godot` since M3 task 3.2).
- **Layering:** the HUD is a `CanvasLayer` with a `Control` tree, anchored to edges and corners and laid out with containers. There are no hard-coded positions.
  - **Top-left:** score in big chunky numerals, with an ink outline.
  - **Top-right:** hearts, as three drawn hearts.
  - **Right edge:** the gust strip. It shows three cards in arrival order, each with an arrow icon for direction, chevrons for strength and a countdown. The information never relies on color alone.
- **Event-driven:** the HUD updates from signals, never by polling in `_process`. It sets its initial values once on connect.
- **Text:** at least 18 px at 1080p. Comic burst text ("SNIP!", "POW!") uses a chunky display font with an ink outline (`outline_size` on the Label theme). The font must be licensed for free use (for example SIL OFL), and its licence file is committed next to it.
- **Theme:** one `Theme` resource for all UI. Per-node overrides are exceptions only.
- **Menus:** title, pause and game over are a screen stack. The first button is focused on open, and they're navigable by keyboard and gamepad.

## 7. Animation

- **Tweens** handle short code-driven motion (pops, card slides, flash fades). An `AnimationPlayer` is used only if a looping idle (kite bob, blink) gets fiddly in code.
- **Render-only wobble:** kite bob, ribbon flutter and eye blinks use time inside the draw code. They never feed back into the sim.

## 8. Godot 4.6.2 limits (the skills assume 4.7)

These are **not available** to us: `Control.offset_transform_*` (container-child pops), `Tween.tween_await()` and the `VirtualJoystick` node. Instead, pop a container child by animating a non-container wrapper, and await `finished` signals or timers. If one of these is ever needed, upgrade the editor and re-pin godot-cpp (AGENTS P6) first.

## 9. Checks (done = all true)

- [ ] No raw hex outside the palette file; no gradient other than the sky bands.
- [ ] Every filled shape has an `INK` outline at one of the three weights.
- [ ] A grayscale screenshot still separates the kite, ribbons, rivals and background.
- [ ] Ribbon value and gust strength readable without color (dots, chevrons).
- [ ] Shake and hit-stop always return to rest (offset 0, `time_scale` 1.0) — checked headless by firing two events 30 ms apart.
- [ ] HUD fits at 1280x720, 1920x1080 and 2560x1080 (`--resolution`, screenshots), nothing overlaps.
- [ ] Any `.gdshader` passes the headless compile check.
- [ ] No Powerpuff Girls characters, names, logos or traced art anywhere.
