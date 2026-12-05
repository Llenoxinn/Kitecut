# Kite Cut — Art Direction

Status: **implemented in M4** (palette & typography in `godot/scripts/palette.gd`, screen-tint shader in `godot/shaders/screen_tint.gdshader`, render & juice in `godot/scripts/main.gd`, `godot/scripts/score_hud.gd`, `godot/scripts/hearts.gd`, `godot/scripts/gust_strip.gd`, `godot/scenes/main.tscn`). It extends section 7 of [kitecut.md](kitecut.md).

> **Design inspiration: *The Powerpuff Girls* (1998 Cartoon Network) & UPA mid-century animation**, grounded directly in Dexter's `assets/insp/` reference board (`01.jpg`, `ART.jpg`, `ARTSTYLE.jpg`, `download.jpg`, `The powerpuff girls.jpg`).

The core visual contrast from all 5 references — **lineless luminous background vs. bold cel-inked foreground**:
- **Background (100% lineless):** silky daytime cerulean-to-ice-blue vertical sky gradient with soft sunlit radiance, artisanal lineless clouds (flat-bottomed PPG puffs, sweeping lavender-shaded vector ribbon clouds, and airy `ART.jpg` puffs with thin sky-blue UPA spiral strokes), two-tone distant mountain peaks, 3-tier lineless Townsville mid-century skyline (pastel/warm/lilac far towers, mid towers with observation needle, glass ribbon windows and diagonal sun-glints, near slate-teal silhouettes), scalloped dark-teal park treeline, faceted geometric green meadow hills, and lineless two-tone pink leaf-trees.
- **Foreground actors (bold `#1e1b1b` cel-ink outlines):** smooth organic hero kite with giant glossy 1998 PPG eyes, sweeping 3-stripe candy flight trail with white 4-point sparkles, union-outlined curved bow-tie ribbons (Blossom pink / Bubbles blue / Buttercup green + 1–3 ink-ringed white value dots), and sculpted dark-plum razor-wing villain kites with half-lidded glowing acid-lime eyes and serrated hot-magenta lightning tails.
- **HUD & Comic FX:** double-rimmed Powerpuff sticker typography (`WHITE` outer halo + thick `#1e1b1b` ink outline + solid offset drop shadow) floating cleanly over the sky with zero bulky boxes, asymmetric comic bursts (`"SNIP!"`, `"POW!"`, `"NOM!"`, `"+N"`), trauma² camera shake, overlapping-safe hit-stop, and a flat graphic `canvas_item` hit-tint frame shader.

What we do **not** take: any Powerpuff Girls characters, names, logos, the city's name or traced art. Everything is original and drawn in code.

Sources applied: `ponytail`, `audit-ai-design-slop`, `better-colors`, `cartoon-style`, `vector-style`, `comic-book-style`, `environment-artist`, `illustration-outlined-cartoon`, `illustration-bold-pop`, `illustration-flat`, `game-feel`, `game-ui-ux`, `godot-shaders`, `godot-animation`, `godot-ui-control`, `godot-gdscript`, `godot-nodes-scenes` and `godot-gdscript-headless-testing`. Those Godot skills target 4.7 while we use **4.6.2**; see section 8 for what that rules out.

## 1. Rules (the style in five lines)

1. **Lineless background, inked foreground.** The environment uses atmospheric depth and sunlit/shaded planes with zero heavy black outlines so gameplay actors leap off the screen like cel animation over painted UPA plates.
2. **Silhouette first.** Every gameplay object reads as a solid black shape at 1x (round organic hero kite, bow-tie ribbons, razor-wing rivals, directional gust arrows).
3. **Exaggerate & simplify.** Giant glossy eyes, clean tiny `'u'` mouths, bold double-rimmed sticker numerals, snappy squash-and-stretch.
4. **Cohesive color ramps.** Atmospheric cool blues/pastels in the sky and city; warm/saturated candy colors and high-contrast charcoal/toxic lime on gameplay actors.
5. **No decorative box clutter.** Float sticker numerals and glossy hearts directly over the sky; reserve container panels for modals and the F3 telemetry table.

## 2. Palette & Typography

All color tokens, outline weights, and `SystemFont`/`FontVariation` builders live in one file: `godot/scripts/palette.gd`. No other `.gd`, `.gdshader` or `.tscn` file writes a raw hex value.

| Group | Tokens (`palette.gd`) | Role |
|---|---|---|
| Cel Ink & White | `INK` (`#1e1b1b`), `WHITE` (`#ffffff`) | Actor outlines, pupils, brows, sticker halos, drop shadows |
| Daytime Sky | `SKY_ZENITH` (`#208fe6`) → `SKY_UPPER` (`#43bcf9`) → `SKY_LOWER` (`#8be0ff`) → `SKY_HORIZON` (`#dcf6ff`), `SUN_GLOW`, `SUN_RAY` | Silky GPU vertex-color vertical sky gradient + soft sun radiance |
| Clouds | `CLOUD_TOP`, `CLOUD_SHADOW`, `CLOUD_LAVENDER`, `CLOUD_SWIRL` (`#36a0d4`) | Lineless PPG puffs, sweeping ribbon clouds, delicate `ART.jpg` UPA curls |
| Skyline & Park | `PEAK_LIT/SHADE`, `CITY_FAR_*` (blue/warm/lilac), `CITY_MID_*` + `GLASS/GLINT`, `CITY_NEAR_*`, `BUSH_BACK/FRONT`, `HILL_TOP/MID/DEEP/SHADOW`, `TREE_PINK_LIT/SHADE/STEM` | 3-tier two-tone lineless Townsville city, observation needle, meadow & pink leaf-trees |
| Hero & Ribbons | `KITE` (`#ff3b7d`), `KITE_LIGHT`, `KITE_SHADE`, `KITE_BLUSH`, `RIBBON` (`#ff6ab5`/`#38bfff`/`#7ce043`), `RIBBON_HILITE`, `RIBBON_SHADE` | Hero kite, sweeping 3-stripe candy trail, 1/2/3-pt bow-tie ribbons |
| Villains & FX | `RIVAL` (`#221e2b`), `RIVAL_PANEL` (`#3b274a`), `RIVAL_ACCENT` (`#eb1e84`), `TOXIC` (`#b8ff38`), `SUN` (`#ffe042`), `BURST_PINK` (`#ff5ca8`) | Razor-wing rivals, lightning tails, comic bursts, active gusts, hit tint |

## 3. Shapes and characters

- **Player kite:** 32-segment Bezier-curved plump kite silhouette (`LINE_SILHOUETTE` ink outline), `KITE_LIGHT` cel highlight facet, tapered `WHITE` shoulder crescent, giant circular-oval PPG eyes with hot-pink iris ring + dual white catchlights + mouse/heading tracking + blink/squint, tiny blush ovals, and mood mouth (`'u'` smile, joyful `'D'` with tail `>= 6`, tiny `'o'` when rival `< 280 px`). Trails a sweeping 3-stripe candy flight banner with white specular lines and 4-point sparkles.
- **Ribbons (tail & sky):** Bezier-curved bow-tie wings with lower fold shade, upper glossy sheen, central knot, union `INK` outline, and 1–3 ink-ringed white value dots so value reads without color.
- **Rivals:** Swept-back angular hawk-wing villain kites (`RIVAL` + `RIVAL_PANEL` wing planes + `RIVAL_ACCENT` chevron & serrated lightning tail) with half-lidded `TOXIC` eyes under thick slanted brows.

## 4. Line and fill (Godot technique)

Outline weights at **1920x1080** reference (gameplay actors, bursts & HUD only):
- `LINE_SILHOUETTE` (`6 px`): hero kite, rivals, HUD modal borders.
- `LINE_PARTS` (`4 px`): bow-tie outlines, eye blinks/squints, gust chevrons, comic bursts.
- `LINE_DETAILS` (`3 px`): eye contours, smile, kite tail string, gust arrows.
- **Union outlines** on joined actor shapes (bow-tie wings + knot); **zero image assets**; **1 `canvas_item` shader** (`godot/shaders/screen_tint.gdshader`, compiled headless with zero `SHADER ERROR`).

## 5. Juice (from `game-feel`)

Signal-driven (`score_changed`, `tail_snipped`, `gust_arrived`, `hit_taken`, `game_over` + visual rival chewing state) — never feeds back into C++:

| Event | Tier | Trauma | Hit-stop | Visuals |
|---|---|---|---|---|
| ribbon caught | small | 0.15 | none | kite squash/stretch, tail ribbon pop, score pop, 4-point sparkles, `"+N"` burst |
| gust arrives | small | 0.20 | none | gust strip card slide/pop, tapered white wind speed streaks |
| tail snipped | medium | 0.40 | 0.05 s | offset `"SNIP!"` asymmetric comic burst, ink+white X scissor slash, kite stretch, sparkles |
| rival eats decoy | small | 0.10 | none | `"NOM!"` comic burst at rival |
| hit by rival | large | 0.80 | 0.12 s | offset `"POW!"` burst (leaves squinting kite visible!), `TOXIC` frame tint shader, recoil |
| game over | large | 1.00 | 0.15 s | `KITE` tint, chunky sticker Game Over card with auto-focused `FLY AGAIN (R)` button |

Wall-clock `Time.get_ticks_usec()` delta (clamped) decays trauma² on `Camera2D.offset` cleanly to `Vector2.ZERO`; incrementing `_hit_stop_id` + `ignore_time_scale = true` keeps overlapping hits safe; exported `shake_strength` (`0..1`), `reduce_flashing` (`calm_mode`), and WCAG `>= 0.34 s` flash spacing (`<= 3/s`).

## 6. HUD and UI (from `game-ui-ux` / `godot-ui-control`)

- `1920x1080`, `stretch/mode = canvas_items`, `stretch/aspect = expand`.
- `HUD` (`CanvasLayer`) holds `TintRect` + `HUDRoot` (`Control`, `PRESET_FULL_RECT`, `MOUSE_FILTER_IGNORE`) on a single shared `Theme` with `MarginContainer`/`HBoxContainer`/`VBoxContainer`/`CenterContainer`:
  - **Top-left:** `ScoreHud` floating double-rimmed slanted sticker numerals + `"SCORE"` eyebrow (no boxy pill).
  - **Top-right:** `Hearts` floating white-haloed glossy hearts (no capsule cage).
  - **Right edge:** compact `GustStrip` (`168 px` wide) with `"NEXT GUSTS"` / `"GUST NOW!"` eyebrow, directional arrow, 1–3 chevrons, countdown, and active `TOXIC` pop.
  - **Bottom-left:** monospace `TelemetryPanel` (`F3`).
  - **Center:** `GameOverCard` sticker modal with auto-focused `RestartButton`.

## 7. Animation & 8. Godot 4.6.2 limits

Tweens handle pops, slides, squash/stretch and tint fades (all killing prior tweens and using `set_ignore_time_scale(true)`). Godot 4.6.2 omits `Control.offset_transform_*`, `Tween.tween_await()` and `VirtualJoystick`; pops use custom `_draw()` scale (`ScoreHud`, `Hearts`, `GustStrip`) and timers use `await create_timer(...).timeout`.

## 9. Checks (done = all true)

- [x] No raw hex outside `godot/scripts/palette.gd`; zero image assets.
- [x] Background is 100% lineless atmospheric UPA art; foreground gameplay actors wear bold `INK` outlines at the three weights.
- [x] Grayscale screenshot separates kite, ribbons, rivals, clouds and skyline cleanly.
- [x] Ribbon value (1–3 dots) and gust strength (1–3 chevrons + arrows) read without color.
- [x] Shake, hit-stop, stretch and score pop return to rest after overlapping hits 30 ms apart (`verify_m4.gd`: 39 passed, 0 failed).
- [x] HUD fits with zero overlap at 1280x720, 1920x1080, 2560x1080 and 4:3, and Game Over button grabs focus on open.
- [x] `godot/shaders/screen_tint.gdshader` passes headless compile check with zero `SHADER ERROR`.
- [x] No Powerpuff Girls characters, names, logos or traced art anywhere.
