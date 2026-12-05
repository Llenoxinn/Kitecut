extends Node2D
# Render, input, and visual juice only. All game rules live in C++ KiteWorld (core/sim/).
# Art direction: docs/specs/art-direction.md — Powerpuff Girls (1998) & UPA mid-century
# animation (assets/insp/): luminous lineless daytime skyline/park backdrops behind bold
# ink-outlined cel gameplay actors, sweeping candy flight trails, and comic sticker HUD.

const SNAPSHOT_STRIDE := 6  # kind, id, x, y, angle_deg, state
const KIND_KITE := 0
const KIND_TAIL := 1
const KIND_SKY := 2
const KIND_DECOY := 3
const KIND_RIVAL := 4
const HEARTS := 3
const ARENA := Vector2(1920.0, 1080.0)
# Screen layout, not a game rule: rooftops sit below SKY_FLOOR so the scene tells
# C++ how tall the playable sky is. Edge steering lives in C++ (KiteSim::step).
const SKY_FLOOR := 820.0
const KITE_SCALE := 1.38
const RIBBON_SCALE := 1.48
const MAX_TRAIL_POINTS := 22
const MAX_BURSTS := 10
const MAX_SPARKLES := 20
const MIN_FLASH_GAP_SEC := 0.34   # WCAG 2.3.1: never more than 3 flashes per second

@export_range(0.0, 1.0) var shake_strength := 1.0
@export var reduce_flashing := false

var use_mouse := false
var snapshot := PackedFloat32Array()
var gust := PackedFloat32Array()

# Prebuilt static lineless backdrop geometry (seed-fixed, ultrawide-safe past 1920).
var mountain_peaks: Array = []    # Array of Dictionary {left, right}
var far_buildings: Array = []     # Array of Dictionary {lit, shade, spire_x, spire_y0, spire_y1, lit_col, shade_col}
var mid_buildings: Array = []     # Array of Dictionary {lit, shade, bands, glint}
var near_buildings: Array = []    # Array of Dictionary {lit, shade, windows, warm_windows, roof_kind}
var bush_back: Array = []         # Array of Dictionary {pos, r}
var bush_front: Array = []        # Array of Dictionary {pos, r}
var hill_facets: Array = []       # Array of Dictionary {poly, color}
var pink_trees: Array = []        # Array of Dictionary {base, h, rx, ry}
var clouds: Array = []            # Array of Dictionary {pos, scale, kind, speed}
var tower_x := 295.0

# Render-only fonts & visual juice pools (never feed back into C++ sim).
var _display_font: Font
var _ui_font: Font
var _mono_font: Font
var trail_pts: Array[Vector2] = []
var bursts: Array[Dictionary] = []
var sparkles: Array[Dictionary] = []
var slashes: Array[Dictionary] = []
var _last_score := 0
var _last_hearts := HEARTS
var _last_kite_pos := Vector2(960.0, 492.0)
var _last_tail_len := 0
var _rival_chewing: Dictionary = {}
var _tail_pop_timer := 0.0
var _squint_timer := 0.0

# Camera trauma^2 shake (written to Camera2D.offset only).
var trauma := 0.0
var _shake_t := 0.0
const SHAKE_DECAY := 1.45
const SHAKE_MAX_OFFSET := Vector2(22.0, 16.0)

# Overlapping-safe hit-stop & visual tweens.
var _hit_stop_id := 0
var _prev_us := 0
var kite_stretch := Vector2.ONE
var _stretch_tw: Tween
var _tint_tw: Tween
var _game_over_tw: Tween
var _last_flash_sec := -10.0

@onready var world = $KiteWorld
@onready var camera: Camera2D = $Camera2D
@onready var tint_rect: ColorRect = $HUD/TintRect
@onready var hud_root: Control = $HUD/HUDRoot
@onready var score_hud: Control = $HUD/HUDRoot/Margin/TopBar/ScoreHud
@onready var hearts_hud: Control = $HUD/HUDRoot/Margin/TopBar/RightColumn/Hearts
@onready var gust_strip: Control = $HUD/HUDRoot/Margin/TopBar/RightColumn/GustStrip
@onready var game_over_card: PanelContainer = $HUD/HUDRoot/GameOverCenter/GameOverCard
@onready var game_over_score: Label = $HUD/HUDRoot/GameOverCenter/GameOverCard/VBox/ScoreLine
@onready var restart_button: Button = $HUD/HUDRoot/GameOverCenter/GameOverCard/VBox/RestartButton
@onready var telemetry_panel: PanelContainer = $HUD/HUDRoot/Margin/BottomBar/TelemetryPanel
@onready var telemetry_label: Label = $HUD/HUDRoot/Margin/BottomBar/TelemetryPanel/Telemetry


func _ready() -> void:
	_prev_us = Time.get_ticks_usec()
	_display_font = Palette.make_display_font(0.15)
	_ui_font = Palette.make_ui_font()
	_mono_font = Palette.make_mono_font()

	camera.position = ARENA * 0.5
	camera.offset = Vector2.ZERO
	hud_root.theme = _build_hud_theme()
	_style_hud_cards()
	_set_tint(Palette.TOXIC, 0.0)

	restart_button.pressed.connect(_new_round)

	world.set_arena(ARENA.x, SKY_FLOOR)
	world.set_rivals_enabled(true)
	world.score_changed.connect(_on_score_changed)
	world.tail_snipped.connect(_on_tail_snipped)
	world.gust_arrived.connect(_on_gust_arrived)
	world.hit_taken.connect(_on_hit_taken)
	world.game_over.connect(_on_game_over)

	_build_backdrop()
	_new_round()


# ------------------------------------------------------------------ HUD theme

func _build_hud_theme() -> Theme:
	var th := Theme.new()
	th.default_font = _ui_font
	th.default_font_size = 22

	th.set_color("font_color", "Label", Palette.WHITE)
	th.set_color("font_outline_color", "Label", Palette.INK)
	th.set_constant("outline_size", "Label", 6)

	var btn_normal := _make_sticker_box(Palette.KITE, 18, int(Palette.LINE_PARTS), 6)
	var btn_hover := _make_sticker_box(Palette.BURST_PINK, 18, int(Palette.LINE_PARTS), 6)
	var btn_focus := _make_sticker_box(Palette.SUN, 18, int(Palette.LINE_SILHOUETTE), 6)
	var btn_pressed := _make_sticker_box(Palette.KITE_SHADE, 18, int(Palette.LINE_PARTS), 2)

	th.set_font("font", "Button", _display_font)
	th.set_stylebox("normal", "Button", btn_normal)
	th.set_stylebox("hover", "Button", btn_hover)
	th.set_stylebox("focus", "Button", btn_focus)
	th.set_stylebox("pressed", "Button", btn_pressed)
	th.set_color("font_color", "Button", Palette.WHITE)
	th.set_color("font_hover_color", "Button", Palette.WHITE)
	th.set_color("font_focus_color", "Button", Palette.WHITE)
	th.set_color("font_pressed_color", "Button", Palette.WHITE)
	th.set_color("font_outline_color", "Button", Palette.INK)
	th.set_constant("outline_size", "Button", 7)
	th.set_font_size("font_size", "Button", 26)
	return th


func _make_sticker_box(bg: Color, radius: int, border: int, shadow_px: int) -> StyleBoxFlat:
	var box := StyleBoxFlat.new()
	box.bg_color = bg
	box.border_color = Palette.INK
	box.set_border_width_all(border)
	box.set_corner_radius_all(radius)
	box.shadow_color = Palette.INK
	box.shadow_size = 0
	box.shadow_offset = Vector2(float(shadow_px), float(shadow_px))
	box.set_content_margin_all(14)
	return box


func _style_hud_cards() -> void:
	var modal_box := _make_sticker_box(Palette.WHITE, 28, int(Palette.LINE_SILHOUETTE), 10)
	modal_box.set_content_margin_all(30)
	game_over_card.add_theme_stylebox_override("panel", modal_box)

	var title_lbl: Label = game_over_card.get_node("VBox/Title")
	title_lbl.add_theme_font_override("font", _display_font)
	title_lbl.add_theme_color_override("font_color", Palette.BURST_PINK)
	title_lbl.add_theme_font_size_override("font_size", 62)
	title_lbl.add_theme_constant_override("outline_size", 16)

	game_over_score.add_theme_color_override("font_color", Palette.INK)
	game_over_score.add_theme_color_override("font_outline_color", Palette.WHITE)
	game_over_score.add_theme_constant_override("outline_size", 2)
	game_over_score.add_theme_font_size_override("font_size", 24)

	var tel_box := _make_sticker_box(Palette.PANEL_BG, 16, int(Palette.LINE_PARTS), 6)
	tel_box.set_content_margin_all(16)
	telemetry_panel.add_theme_stylebox_override("panel", tel_box)
	telemetry_label.add_theme_font_override("font", _mono_font)
	telemetry_label.add_theme_font_size_override("font_size", 20)
	telemetry_label.add_theme_constant_override("outline_size", 0)


# ------------------------------------------------------------------ round & signals

func _new_round() -> void:
	world.set_seed(randi())
	world.reset(ARENA.x * 0.5, SKY_FLOOR * 0.6, 0.0)
	_reset_visual_effects()
	_last_score = world.get_score()
	_last_hearts = world.get_hearts()
	score_hud.set_score(_last_score, false)
	hearts_hud.set_hearts(_last_hearts, HEARTS, false)
	game_over_card.visible = false
	game_over_card.scale = Vector2.ONE
	snapshot = world.get_snapshot()
	gust = world.get_gust_forecast()
	gust_strip.set_forecast(gust)
	_seed_initial_trail()


func _reset_visual_effects() -> void:
	trail_pts.clear()
	bursts.clear()
	sparkles.clear()
	slashes.clear()
	_rival_chewing.clear()
	_last_tail_len = 0
	_tail_pop_timer = 0.0
	_squint_timer = 0.0
	trauma = 0.0
	camera.offset = Vector2.ZERO
	_hit_stop_id += 1
	Engine.time_scale = 1.0
	if _stretch_tw != null and _stretch_tw.is_valid():
		_stretch_tw.kill()
	if _tint_tw != null and _tint_tw.is_valid():
		_tint_tw.kill()
	if _game_over_tw != null and _game_over_tw.is_valid():
		_game_over_tw.kill()
	kite_stretch = Vector2.ONE
	score_hud.reset_pop()
	_set_tint(Palette.TOXIC, 0.0)


func _seed_initial_trail() -> void:
	# Seed a short sweeping trail behind the kite's starting heading so it reads right away.
	if snapshot.size() < SNAPSHOT_STRIDE:
		return
	var kpos := Vector2(snapshot[2], snapshot[3])
	var hrad := deg_to_rad(snapshot[4])
	var back := Vector2(-sin(hrad), cos(hrad))
	trail_pts.clear()
	for i in 10:
		trail_pts.append(kpos + back * (float(i) * 14.0))


func _on_score_changed(score: int) -> void:
	var gained := score - _last_score
	_last_score = score
	score_hud.set_score(score, gained > 0)
	if gained > 0:
		add_trauma(0.15)
		_pop_kite_stretch(Vector2(1.24, 0.80))
		_tail_pop_timer = 0.24
		_spawn_sparkle_cluster(_last_kite_pos)
		_spawn_burst(_last_kite_pos + Vector2(68.0, -76.0), "+%d" % gained, Palette.SUN, Palette.INK, 0.72, 0.55)


func _on_tail_snipped(count: int) -> void:
	add_trauma(0.40)
	trigger_hit_stop(0.05, 0.08)
	_pop_kite_stretch(Vector2(0.82, 1.26))
	_spawn_burst(_last_kite_pos + Vector2(-92.0, -96.0), "SNIP!", Palette.BURST_PINK, Palette.WHITE, 1.02, 0.68)
	_spawn_slash(_last_kite_pos + Vector2(0.0, 22.0))
	_spawn_sparkle_cluster(_last_kite_pos)
	if count > 3:
		_trigger_tint(Palette.BURST_PINK, 0.35, 0.18)


func _on_gust_arrived(_dir: int, _strength: float) -> void:
	add_trauma(0.20)
	gust_strip.on_gust_arrived()


func _on_hit_taken(hearts: int) -> void:
	var took_hit := hearts < _last_hearts
	_last_hearts = hearts
	hearts_hud.set_hearts(hearts, HEARTS, took_hit)
	if took_hit:
		add_trauma(0.80)
		trigger_hit_stop(0.12, 0.05)
		_squint_timer = 0.65
		_pop_kite_stretch(Vector2(1.34, 0.70))
		# Offset above-right so the player still sees the kite's > < hit squint cleanly.
		_spawn_burst(_last_kite_pos + Vector2(105.0, -98.0), "POW!", Palette.SUN, Palette.KITE, 1.18, 0.78)
		_trigger_tint(Palette.TOXIC, 0.95, 0.42)


func _on_game_over(score: int) -> void:
	add_trauma(1.00)
	trigger_hit_stop(0.15, 0.05)
	_trigger_tint(Palette.KITE, 0.65, 0.38)
	game_over_score.text = "FINAL SCORE  %d  •  PRESS R OR SPACE" % score
	game_over_card.visible = true
	if _game_over_tw != null and _game_over_tw.is_valid():
		_game_over_tw.kill()
	game_over_card.pivot_offset = game_over_card.size * 0.5
	game_over_card.scale = Vector2(0.75, 0.75)
	_game_over_tw = create_tween()
	_game_over_tw.set_ignore_time_scale(true)
	_game_over_tw.tween_property(game_over_card, "scale", Vector2.ONE, 0.28) \
		.set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)
	restart_button.grab_focus()


# ------------------------------------------------------------------ juice helpers

func add_trauma(amount: float) -> void:
	trauma = clampf(trauma + amount, 0.0, 1.0)


func trigger_hit_stop(duration: float, slow := 0.05) -> void:
	_hit_stop_id += 1
	var my_id := _hit_stop_id
	Engine.time_scale = slow
	await get_tree().create_timer(duration, true, false, true).timeout
	if is_inside_tree() and my_id == _hit_stop_id:
		Engine.time_scale = 1.0


func _pop_kite_stretch(target: Vector2) -> void:
	if _stretch_tw != null and _stretch_tw.is_valid():
		_stretch_tw.kill()
	kite_stretch = target
	_stretch_tw = create_tween()
	_stretch_tw.set_ignore_time_scale(true)
	_stretch_tw.tween_property(self, "kite_stretch", Vector2.ONE, 0.22) \
		.set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)


func _trigger_tint(col: Color, peak: float, duration: float) -> void:
	var now := Time.get_ticks_msec() / 1000.0
	if now - _last_flash_sec < MIN_FLASH_GAP_SEC:
		return
	_last_flash_sec = now
	if _tint_tw != null and _tint_tw.is_valid():
		_tint_tw.kill()
	_set_tint(col, peak)
	_tint_tw = create_tween()
	_tint_tw.set_ignore_time_scale(true)
	_tint_tw.tween_method(_set_tint_intensity, peak, 0.0, duration) \
		.set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_OUT)


func _set_tint(col: Color, intensity: float) -> void:
	var mat := tint_rect.material as ShaderMaterial
	if mat == null:
		return
	mat.set_shader_parameter("tint_color", col)
	mat.set_shader_parameter("intensity", intensity)
	mat.set_shader_parameter("calm_mode", 1.0 if reduce_flashing else 0.0)


func _set_tint_intensity(intensity: float) -> void:
	var mat := tint_rect.material as ShaderMaterial
	if mat != null:
		mat.set_shader_parameter("intensity", intensity)


func _spawn_burst(pos: Vector2, text: String, fill: Color, text_col: Color, burst_scale: float, dur: float) -> void:
	if bursts.size() >= MAX_BURSTS:
		bursts.pop_front()
	bursts.append({
		"pos": Vector2(clampf(pos.x, 160.0, ARENA.x - 240.0), clampf(pos.y, 120.0, SKY_FLOOR - 60.0)),
		"text": text,
		"fill": fill,
		"text_col": text_col,
		"scale": burst_scale,
		"tilt": -0.10 if text != "SNIP!" else 0.08,
		"age": 0.0,
		"dur": dur,
	})


func _spawn_sparkle_cluster(centre: Vector2) -> void:
	# 1 big 4-point star + 2 small ones (01.jpg & illustration-outlined-cartoon).
	var offsets := [Vector2(-32.0, -34.0), Vector2(36.0, -44.0), Vector2(28.0, 22.0)]
	var sizes := [17.0, 10.5, 8.5]
	for i in offsets.size():
		if sparkles.size() >= MAX_SPARKLES:
			sparkles.pop_front()
		sparkles.append({
			"pos": centre + offsets[i],
			"size": sizes[i],
			"age": 0.0,
			"dur": 0.44 + float(i) * 0.06,
		})


func _spawn_slash(centre: Vector2) -> void:
	slashes.append({"pos": centre, "age": 0.0, "dur": 0.24})


# ------------------------------------------------------------------ input & loop

func _input(event: InputEvent) -> void:
	if event is InputEventMouseMotion:
		use_mouse = true
	elif event is InputEventKey and event.pressed and not event.echo and event.physical_keycode == KEY_SPACE:
		if not world.is_game_over():
			world.snip()
	elif event is InputEventKey and event.pressed and not event.echo and event.physical_keycode == KEY_R and world.is_game_over():
		_new_round()
	elif event is InputEventKey and event.pressed and not event.echo and event.physical_keycode == KEY_F2:
		world.demo_setup()
		_reset_visual_effects()
		snapshot = world.get_snapshot()
		_seed_initial_trail()
		game_over_card.visible = false
	elif event is InputEventKey and event.pressed and not event.echo and event.physical_keycode == KEY_F3:
		telemetry_panel.visible = not telemetry_panel.visible
	elif event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT:
		if not world.is_game_over():
			world.snip_at_point(get_global_mouse_position())


func _process(_delta: float) -> void:
	var now_us := Time.get_ticks_usec()
	var real_dt := clampf(float(now_us - _prev_us) / 1000000.0, 0.0, 0.05)
	_prev_us = now_us

	var needs_redraw := false
	if trauma > 0.0:
		trauma = maxf(trauma - SHAKE_DECAY * real_dt, 0.0)
		var shake := trauma * trauma * shake_strength
		_shake_t += real_dt * 32.0
		camera.offset = Vector2(
			SHAKE_MAX_OFFSET.x * shake * sin(_shake_t * 1.7),
			SHAKE_MAX_OFFSET.y * shake * sin(_shake_t * 2.3)
		)
		if trauma == 0.0:
			camera.offset = Vector2.ZERO
		needs_redraw = true

	if _tail_pop_timer > 0.0 or _squint_timer > 0.0 or not bursts.is_empty() or not sparkles.is_empty() or not slashes.is_empty() or not kite_stretch.is_equal_approx(Vector2.ONE):
		needs_redraw = true

	_tail_pop_timer = maxf(_tail_pop_timer - real_dt, 0.0)
	_squint_timer = maxf(_squint_timer - real_dt, 0.0)
	_tick_fx(bursts, real_dt)
	_tick_fx(sparkles, real_dt)
	_tick_fx(slashes, real_dt)
	if needs_redraw:
		queue_redraw()


func _tick_fx(pool: Array[Dictionary], dt: float) -> void:
	var i := pool.size() - 1
	while i >= 0:
		pool[i]["age"] = float(pool[i]["age"]) + dt
		if float(pool[i]["age"]) >= float(pool[i]["dur"]):
			pool.remove_at(i)
		i -= 1


func _physics_process(delta: float) -> void:
	var steer := 0.0
	if Input.is_physical_key_pressed(KEY_A) or Input.is_physical_key_pressed(KEY_LEFT):
		steer -= 1.0
	if Input.is_physical_key_pressed(KEY_D) or Input.is_physical_key_pressed(KEY_RIGHT):
		steer += 1.0
	if steer != 0.0:
		use_mouse = false
	world.set_input(steer, use_mouse, get_global_mouse_position())
	world.step(delta)
	snapshot = world.get_snapshot()
	gust = world.get_gust_forecast()
	gust_strip.set_forecast(gust)
	_track_visual_snapshot()
	if telemetry_panel.visible:
		_update_telemetry()
	queue_redraw()


func _track_visual_snapshot() -> void:
	var seen_rivals: Dictionary = {}
	var tail_count := 0
	for i in range(0, snapshot.size() - SNAPSHOT_STRIDE + 1, SNAPSHOT_STRIDE):
		var kind := int(snapshot[i])
		var pos := Vector2(snapshot[i + 2], snapshot[i + 3])
		if kind == KIND_KITE:
			_last_kite_pos = pos
			if trail_pts.is_empty() or trail_pts[0].distance_to(pos) >= 12.0:
				trail_pts.push_front(pos)
				if trail_pts.size() > MAX_TRAIL_POINTS:
					trail_pts.pop_back()
		elif kind == KIND_TAIL:
			tail_count += 1
		elif kind == KIND_RIVAL:
			var rid := int(snapshot[i + 1])
			var chewing := snapshot[i + 5] > 0.5
			var was_chewing: bool = bool(_rival_chewing.get(rid, false))
			if chewing and not was_chewing:
				add_trauma(0.10)
				_spawn_burst(pos + Vector2(0.0, -68.0), "NOM!", Palette.WHITE, Palette.INK, 0.72, 0.55)
			seen_rivals[rid] = chewing
	_rival_chewing = seen_rivals
	_last_tail_len = tail_count


func _update_telemetry() -> void:
	var t: Dictionary = world.get_telemetry()
	var leaks: int = int(t["live_blocks"]) - int(t["expected_blocks"])
	telemetry_label.text = "\n".join([
		"LinkedList  tail       %d ribbons, %d snips" % [t["tail_length"], t["snips"]],
		"VectorList  sky        %d / cap %d  (%d resizes)" % [t["sky_size"], t["sky_capacity"], t["sky_resizes"]],
		"VectorList  decoys     %d / cap %d" % [t["decoys"], t["decoy_capacity"]],
		"Queue       gusts      %d queued, %d arrived" % [t["gusts_queued"], t["gusts_arrived"]],
		"MinHeap     rivals     %d up, %d target picks" % [t["rivals"], t["heap_picks"]],
		"live blocks %d = expected %d   leaks %d" % [t["live_blocks"], t["expected_blocks"], leaks],
	])


# ------------------------------------------------------------------ lineless UPA backdrop

func _build_backdrop() -> void:
	var rng := RandomNumberGenerator.new()
	rng.seed = 1998

	# 1. Distant faceted two-tone mountain peaks (The powerpuff girls.jpg, lineless).
	mountain_peaks.clear()
	var peak_specs := [
		[-520.0, 290.0, 690.0], [-140.0, 260.0, 720.0], [180.0, 320.0, 735.0],
		[620.0, 360.0, 755.0], [1160.0, 340.0, 730.0], [1560.0, 340.0, 675.0],
		[1880.0, 320.0, 705.0], [2240.0, 340.0, 690.0],
	]
	for p in peak_specs:
		var cx: float = p[0]
		var half_w: float = p[1]
		var py: float = p[2]
		var base_y := 1060.0
		var ridge_x := cx + half_w * 0.10
		mountain_peaks.append({
			"left": PackedVector2Array([Vector2(cx - half_w, base_y), Vector2(cx, py), Vector2(ridge_x, base_y)]),
			"right": PackedVector2Array([Vector2(cx, py), Vector2(cx + half_w, base_y), Vector2(ridge_x, base_y)]),
		})

	# 2. Far pastel mid-century skyscrapers (download.jpg & 01.jpg: sunlit + shaded faces, lineless).
	far_buildings.clear()
	var x := -580.0
	var far_palettes := [
		[Palette.CITY_FAR_LIT, Palette.CITY_FAR_SHADE],
		[Palette.CITY_FAR_LIT, Palette.CITY_FAR_SHADE],
		[Palette.CITY_FAR_LILAC, Palette.CITY_FAR_LILAC_SHADE],
		[Palette.CITY_FAR_WARM, Palette.CITY_FAR_WARM_SHADE],
	]
	while x < ARENA.x + 580.0:
		var w := rng.randf_range(76.0, 142.0)
		var h := rng.randf_range(240.0, 415.0)
		var top_y := ARENA.y - h
		var side_w := w * 0.28
		var slant := rng.randf_range(-26.0, 26.0) if rng.randf() < 0.50 else 0.0
		var lit := PackedVector2Array([
			Vector2(x, top_y + maxf(slant, 0.0)),
			Vector2(x + w - side_w, top_y + maxf(-slant, 0.0)),
			Vector2(x + w - side_w, ARENA.y + 20.0),
			Vector2(x, ARENA.y + 20.0),
		])
		var shade := PackedVector2Array([
			Vector2(x + w - side_w, top_y + maxf(-slant, 0.0)),
			Vector2(x + w, top_y + maxf(-slant, 0.0) + 12.0),
			Vector2(x + w, ARENA.y + 20.0),
			Vector2(x + w - side_w, ARENA.y + 20.0),
		])
		var pal: Array = far_palettes[rng.randi() % far_palettes.size()]
		var has_spire := rng.randf() < 0.28
		far_buildings.append({
			"lit": lit,
			"shade": shade,
			"lit_col": pal[0],
			"shade_col": pal[1],
			"spire_x": x + (w - side_w) * 0.5 if has_spire else -9999.0,
			"spire_y0": top_y,
			"spire_y1": top_y - rng.randf_range(34.0, 74.0),
		})
		x += w * rng.randf_range(0.76, 1.05)

	# 3. Mid Townsville skyscrapers (The powerpuff girls.jpg & download.jpg: two-tone + glass strips + sun-glints).
	mid_buildings.clear()
	x = -560.0
	while x < ARENA.x + 560.0:
		if absf(x - tower_x) < 95.0:
			x += 125.0
			continue
		var w := rng.randf_range(92.0, 168.0)
		var h := rng.randf_range(195.0, 330.0)
		var top_y := ARENA.y - h
		var side_w := w * 0.26
		var lit_rect := Rect2(x, top_y, w - side_w, h + 20.0)
		var shade_rect := Rect2(x + w - side_w, top_y + 8.0, side_w, h + 12.0)

		# Horizontal modernist glass window bands (clean architecture, not noisy dots).
		var bands: Array[Rect2] = []
		var wy := top_y + 22.0
		while wy < ARENA.y - 140.0:
			if rng.randf() < 0.72:
				bands.append(Rect2(x + 12.0, wy, maxf(lit_rect.size.x - 24.0, 12.0), 8.0))
			wy += 22.0

		# Occasional crisp diagonal sun-glint band across glass facade (download.jpg).
		var glint := PackedVector2Array()
		if rng.randf() < 0.28 and lit_rect.size.x > 64.0:
			var gy := top_y + 30.0
			glint = PackedVector2Array([
				Vector2(x + 6.0, gy + 44.0),
				Vector2(x + lit_rect.size.x - 6.0, gy),
				Vector2(x + lit_rect.size.x - 6.0, gy + 24.0),
				Vector2(x + 6.0, gy + 68.0),
			])

		mid_buildings.append({
			"lit": lit_rect,
			"shade": shade_rect,
			"bands": bands,
			"glint": glint,
			"stepped": rng.randf() < 0.35,
		})
		x += w + rng.randf_range(12.0, 48.0)

	# 4. Near deep slate-teal silhouettes with architectural roofs (lineless!).
	near_buildings.clear()
	x = -540.0
	while x < ARENA.x + 540.0:
		var w := rng.randf_range(108.0, 196.0)
		var h := rng.randf_range(128.0, 215.0)
		var top_y := ARENA.y - h
		var side_w := w * 0.24
		var lit_rect := Rect2(x, top_y, w - side_w, h + 20.0)
		var shade_rect := Rect2(x + w - side_w, top_y + 6.0, side_w, h + 14.0)
		var windows: Array[Rect2] = []
		var warm_windows: Array[Rect2] = []
		var wy := top_y + 24.0
		while wy < ARENA.y - 120.0:
			var wx := x + 16.0
			while wx < x + lit_rect.size.x - 22.0:
				var roll := rng.randf()
				if roll < 0.44:
					windows.append(Rect2(wx, wy, 10.0, 16.0))
				elif roll < 0.56:
					warm_windows.append(Rect2(wx, wy, 10.0, 16.0))
				wx += 24.0
			wy += 30.0
		var roof_kind := 0
		var rr := rng.randf()
		if rr < 0.28:
			roof_kind = 1   # stepped penthouse
		elif rr < 0.44:
			roof_kind = 2   # slender spire mast
		near_buildings.append({
			"lit": lit_rect,
			"shade": shade_rect,
			"windows": windows,
			"warm_windows": warm_windows,
			"roof_kind": roof_kind,
		})
		x += w + rng.randf_range(14.0, 52.0)

	# 5. Scalloped dark-teal park treeline (The powerpuff girls.jpg).
	bush_back.clear()
	bush_front.clear()
	var bx := -620.0
	while bx < ARENA.x + 620.0:
		bush_back.append({"pos": Vector2(bx, 976.0 + rng.randf_range(-10.0, 8.0)), "r": rng.randf_range(34.0, 56.0)})
		bx += rng.randf_range(44.0, 74.0)
	bx = -600.0
	while bx < ARENA.x + 600.0:
		bush_front.append({"pos": Vector2(bx, 990.0 + rng.randf_range(-8.0, 8.0)), "r": rng.randf_range(28.0, 46.0)})
		bx += rng.randf_range(38.0, 66.0)

	# 6. Faceted geometric green meadow hills across bottom edge (download.jpg / PPG, lineless!).
	hill_facets = [
		{
			"poly": PackedVector2Array([
				Vector2(-640.0, 1002.0), Vector2(-120.0, 978.0), Vector2(440.0, 996.0),
				Vector2(1020.0, 972.0), Vector2(1580.0, 994.0), Vector2(2140.0, 974.0),
				Vector2(2560.0, 996.0), Vector2(2560.0, 1220.0), Vector2(-640.0, 1220.0),
			]),
			"color": Palette.HILL_TOP,
		},
		{
			"poly": PackedVector2Array([
				Vector2(-640.0, 1024.0), Vector2(140.0, 998.0), Vector2(720.0, 1028.0),
				Vector2(1380.0, 996.0), Vector2(1980.0, 1024.0), Vector2(2560.0, 1002.0),
				Vector2(2560.0, 1220.0), Vector2(-640.0, 1220.0),
			]),
			"color": Palette.HILL_MID,
		},
		{
			"poly": PackedVector2Array([
				Vector2(-640.0, 1046.0), Vector2(420.0, 1026.0), Vector2(1040.0, 1052.0),
				Vector2(1680.0, 1024.0), Vector2(2560.0, 1048.0),
				Vector2(2560.0, 1220.0), Vector2(-640.0, 1220.0),
			]),
			"color": Palette.HILL_DEEP,
		},
		{
			"poly": PackedVector2Array([
				Vector2(-640.0, 1066.0), Vector2(680.0, 1054.0), Vector2(1420.0, 1068.0),
				Vector2(2560.0, 1054.0), Vector2(2560.0, 1220.0), Vector2(-640.0, 1220.0),
			]),
			"color": Palette.HILL_SHADOW,
		},
	]

	# 7. Iconic lineless mid-century pink lollipop leaf-trees (ART.jpg).
	pink_trees = [
		{"base": Vector2(128.0, 996.0), "h": 92.0, "rx": 24.0, "ry": 44.0},
		{"base": Vector2(184.0, 998.0), "h": 72.0, "rx": 18.0, "ry": 34.0},
		{"base": Vector2(1140.0, 982.0), "h": 82.0, "rx": 20.0, "ry": 38.0},
		{"base": Vector2(1748.0, 990.0), "h": 96.0, "rx": 24.0, "ry": 45.0},
		{"base": Vector2(1804.0, 993.0), "h": 74.0, "rx": 18.0, "ry": 34.0},
	]

	# 8. Artisanal lineless clouds: sweeping ribbon (download.jpg), soft PPG puffs, & delicate UPA swirls (ART.jpg).
	clouds = [
		{"pos": Vector2(270.0, 195.0), "scale": 1.15, "kind": 0, "speed": 9.0},   # PPG flat-bottom puffy cloud
		{"pos": Vector2(880.0, 145.0), "scale": 1.05, "kind": 1, "speed": 13.0},  # sweeping download.jpg ribbon cloud
		{"pos": Vector2(1410.0, 265.0), "scale": 1.00, "kind": 2, "speed": 10.0}, # delicate ART.jpg UPA swirl cloud
		{"pos": Vector2(540.0, 410.0), "scale": 0.82, "kind": 2, "speed": 7.5},   # delicate ART.jpg UPA swirl cloud
		{"pos": Vector2(1760.0, 450.0), "scale": 0.90, "kind": 0, "speed": 6.5},  # distant PPG cloud
	]


func _draw_backdrop(t: float) -> void:
	# Silky GPU vertex-color vertical sky gradient (zero harsh stripe seams, ultrawide-safe).
	var x0 := -640.0
	var x1 := ARENA.x + 640.0
	_draw_grad_band(x0, x1, -220.0, 240.0, Palette.SKY_ZENITH, Palette.SKY_UPPER)
	_draw_grad_band(x0, x1, 240.0, 620.0, Palette.SKY_UPPER, Palette.SKY_LOWER)
	_draw_grad_band(x0, x1, 620.0, 960.0, Palette.SKY_LOWER, Palette.SKY_HORIZON)
	draw_rect(Rect2(x0, 960.0, x1 - x0, 260.0), Palette.SKY_HORIZON)

	# Soft luminous atmospheric sun radiance high on the right (lineless, never fights HUD).
	var sun := Vector2(1460.0, 190.0)
	for g in [[280.0, 0.08], [180.0, 0.14], [105.0, 0.24]]:
		var c := Palette.SUN_GLOW
		c.a = float(g[1])
		draw_circle(sun, float(g[0]), c)

	# Ultra-subtle warm diagonal sunlit sky beams (airy, low-contrast, zero clutter).
	var ray_col := Palette.SUN_RAY
	ray_col.a = 0.16
	for i in 5:
		var a0 := 0.55 + float(i) * 0.42 + sin(t * 0.12) * 0.03
		var a1 := a0 + 0.14
		draw_colored_polygon(PackedVector2Array([
			sun,
			sun + Vector2(cos(a0), sin(a0)) * 2200.0,
			sun + Vector2(cos(a1), sin(a1)) * 2200.0,
		]), ray_col)

	# Lineless drifting clouds.
	for c in clouds:
		var span := ARENA.x + 1100.0
		var cx := fposmod(float(c["pos"].x) + t * float(c["speed"]) + 550.0, span) - 550.0
		var pos := Vector2(cx, float(c["pos"].y))
		var s: float = float(c["scale"])
		var kind := int(c["kind"])
		if kind == 0:
			_draw_ppg_cloud(pos, s)
		elif kind == 1:
			_draw_ribbon_cloud(pos, s)
		else:
			_draw_upa_swirl_cloud(pos, s)

	# Distant two-tone mountain peaks (lineless!).
	for pk in mountain_peaks:
		draw_colored_polygon(pk["left"], Palette.PEAK_LIT)
		draw_colored_polygon(pk["right"], Palette.PEAK_SHADE)

	# Far pastel mid-century skyscrapers (lineless two-tone!).
	for b in far_buildings:
		var sx: float = float(b["spire_x"])
		if sx > -9000.0:
			draw_line(Vector2(sx, float(b["spire_y0"])), Vector2(sx, float(b["spire_y1"])), b["shade_col"], 3.0, true)
		draw_colored_polygon(b["lit"], b["lit_col"])
		draw_colored_polygon(b["shade"], b["shade_col"])

	# Mid Townsville skyline + Space-Needle observation tower (lineless two-tone!).
	_draw_observation_tower(Vector2(tower_x, ARENA.y))
	for b in mid_buildings:
		var lit_r: Rect2 = b["lit"]
		var shade_r: Rect2 = b["shade"]
		if bool(b["stepped"]):
			var crown := Rect2(lit_r.position.x + lit_r.size.x * 0.16, lit_r.position.y - 24.0, lit_r.size.x * 0.68, 26.0)
			draw_rect(crown, Palette.CITY_MID_LIT)
			draw_rect(Rect2(crown.end.x - crown.size.x * 0.25, crown.position.y + 4.0, crown.size.x * 0.25, 22.0), Palette.CITY_MID_SHADE)
		draw_rect(lit_r, Palette.CITY_MID_LIT)
		draw_rect(shade_r, Palette.CITY_MID_SHADE)
		for band in b["bands"]:
			draw_rect(band, Palette.CITY_MID_GLASS)
		var glint: PackedVector2Array = b["glint"]
		if glint.size() >= 3:
			var gc := Palette.CITY_MID_GLINT
			gc.a = 0.42
			draw_colored_polygon(glint, gc)

	# Near slate-teal buildings (lineless two-tone!).
	for b in near_buildings:
		var lit_r: Rect2 = b["lit"]
		var shade_r: Rect2 = b["shade"]
		var rk := int(b["roof_kind"])
		if rk == 1:
			draw_rect(Rect2(lit_r.position.x + 14.0, lit_r.position.y - 18.0, lit_r.size.x - 28.0, 20.0), Palette.CITY_NEAR_LIT)
		elif rk == 2:
			var ax := lit_r.position.x + lit_r.size.x * 0.5
			draw_line(Vector2(ax, lit_r.position.y), Vector2(ax, lit_r.position.y - 46.0), Palette.CITY_NEAR_SHADE, 3.5, true)
		draw_rect(lit_r, Palette.CITY_NEAR_LIT)
		draw_rect(shade_r, Palette.CITY_NEAR_SHADE)
		for wnd in b["windows"]:
			draw_rect(wnd, Palette.CITY_NEAR_WINDOW)
		for wnd in b["warm_windows"]:
			draw_rect(wnd, Palette.CITY_NEAR_WARM)

	# Lush scalloped park treeline behind meadow (The powerpuff girls.jpg, lineless!).
	for bb in bush_back:
		draw_circle(bb["pos"], float(bb["r"]), Palette.BUSH_BACK)
	for bf in bush_front:
		draw_circle(bf["pos"], float(bf["r"]), Palette.BUSH_FRONT)

	# Two-tone lineless mid-century pink leaf-trees (ART.jpg).
	for tr in pink_trees:
		_draw_pink_tree(tr["base"], float(tr["h"]), float(tr["rx"]), float(tr["ry"]))

	# Faceted geometric green park hills across bottom edge (download.jpg / PPG, lineless!).
	for f in hill_facets:
		draw_colored_polygon(f["poly"], f["color"])


func _draw_grad_band(x0: float, x1: float, y0: float, y1: float, c_top: Color, c_bot: Color) -> void:
	draw_polygon(
		PackedVector2Array([Vector2(x0, y0), Vector2(x1, y0), Vector2(x1, y1), Vector2(x0, y1)]),
		PackedColorArray([c_top, c_top, c_bot, c_bot])
	)


func _draw_ppg_cloud(c: Vector2, s: float) -> void:
	# Soft lineless flat-bottom cartoon cloud (The powerpuff girls.jpg).
	var puffs := [
		Vector2(-88.0, 12.0), Vector2(-42.0, -14.0), Vector2(18.0, -22.0),
		Vector2(68.0, -2.0), Vector2(102.0, 14.0),
	]
	var radii := [28.0, 44.0, 50.0, 34.0, 22.0]
	var base := Rect2(c + Vector2(-98.0, 4.0) * s, Vector2(204.0, 26.0) * s)
	draw_rect(base, Palette.CLOUD_SHADOW)
	for i in puffs.size():
		draw_circle(c + (puffs[i] + Vector2(0.0, 4.0)) * s, radii[i] * s, Palette.CLOUD_SHADOW)
	draw_rect(Rect2(base.position, Vector2(base.size.x, base.size.y * 0.62)), Palette.CLOUD_TOP)
	for i in puffs.size():
		draw_circle(c + puffs[i] * s, (radii[i] - 2.0) * s, Palette.CLOUD_TOP)


func _draw_ribbon_cloud(c: Vector2, s: float) -> void:
	# Smooth flowing mid-century vector ribbon cloud (download.jpg, lineless!).
	var upper := PackedVector2Array()
	var lower := PackedVector2Array()
	var steps := 24
	for i in steps + 1:
		var u := float(i) / float(steps)
		var x := lerpf(-185.0, 185.0, u)
		var arch := sin(u * PI)
		var wave := sin(u * TAU * 1.15) * 14.0 * arch
		var puff := maxf(sin(u * PI * 3.0), 0.0) * 14.0 * arch
		var y_top := wave - puff - 14.0 * arch
		var y_bot := wave + 10.0 * arch
		upper.append(c + Vector2(x, y_top) * s)
		lower.append(c + Vector2(x, y_bot) * s)
	var full_poly := PackedVector2Array()
	for pt in upper:
		full_poly.append(pt)
	for k in range(lower.size() - 1, -1, -1):
		full_poly.append(lower[k])
	draw_colored_polygon(full_poly, Palette.CLOUD_TOP)
	# Subtle pastel lavender lower shadow strip along bottom curve.
	var sh_poly := PackedVector2Array()
	for i in steps + 1:
		var u := float(i) / float(steps)
		sh_poly.append(upper[i].lerp(lower[i], 0.58 + 0.16 * sin(u * PI)))
	for k in range(lower.size() - 1, -1, -1):
		sh_poly.append(lower[k])
	draw_colored_polygon(sh_poly, Palette.CLOUD_LAVENDER)


func _draw_upa_swirl_cloud(c: Vector2, s: float) -> void:
	# Airy translucent puff + classic ART.jpg continuous scalloped cloud with curlicue loops!
	var puff_col := Palette.CLOUD_TOP
	puff_col.a = 0.88
	var puffs := [Vector2(-52.0, 10.0), Vector2(-18.0, -16.0), Vector2(28.0, -10.0), Vector2(56.0, 12.0), Vector2(2.0, 16.0)]
	var radii := [28.0, 38.0, 34.0, 26.0, 32.0]
	for i in puffs.size():
		draw_circle(c + puffs[i] * s, radii[i] * s, puff_col)
	# Hand-drawn-feel UPA scalloped loop contour (epitrochoid-style cloud lobes + little loops at valleys).
	var curl_col := Palette.CLOUD_SWIRL
	curl_col.a = 0.82
	var loop_pts := PackedVector2Array()
	var steps := 120
	for i in steps + 1:
		var a := TAU * float(i) / float(steps)
		var bx := cos(a) * 62.0
		var by := sin(a) * 30.0
		var lobe := a * 6.0
		var lx := cos(lobe) * 18.0
		var ly := sin(lobe) * 13.0
		loop_pts.append(c + Vector2(bx + lx, by + ly) * s)
	draw_polyline(loop_pts, curl_col, 2.2, true)


func _draw_observation_tower(base: Vector2) -> void:
	# Iconic lineless Townsville Space-Needle (The powerpuff girls.jpg).
	var shaft_lit := PackedVector2Array([
		base + Vector2(-20.0, 10.0), base + Vector2(-10.0, -345.0),
		base + Vector2(3.0, -345.0), base + Vector2(4.0, 10.0),
	])
	var shaft_shade := PackedVector2Array([
		base + Vector2(3.0, -345.0), base + Vector2(10.0, -345.0),
		base + Vector2(20.0, 10.0), base + Vector2(4.0, 10.0),
	])
	draw_colored_polygon(shaft_lit, Palette.CITY_MID_LIT)
	draw_colored_polygon(shaft_shade, Palette.CITY_MID_SHADE)
	# Sleek radio spire + twin crossbars.
	draw_line(base + Vector2(0.0, -396.0), base + Vector2(0.0, -478.0), Palette.CITY_MID_SHADE, 3.5, true)
	draw_line(base + Vector2(-18.0, -444.0), base + Vector2(18.0, -444.0), Palette.CITY_MID_SHADE, 2.8, true)
	# Layered saucer observation deck (two-tone shaded underside + sunlit crown + panoramic glass).
	draw_colored_polygon(_ellipse(base + Vector2(0.0, -360.0), Vector2(68.0, 22.0), 24), Palette.CITY_MID_SHADE)
	draw_colored_polygon(_ellipse(base + Vector2(0.0, -370.0), Vector2(64.0, 18.0), 24), Palette.CITY_MID_LIT)
	draw_colored_polygon(PackedVector2Array([
		base + Vector2(-50.0, -373.0), base + Vector2(50.0, -373.0),
		base + Vector2(45.0, -363.0), base + Vector2(-45.0, -363.0),
	]), Palette.CITY_MID_GLASS)
	# Top dome cap.
	draw_colored_polygon(_ellipse(base + Vector2(0.0, -386.0), Vector2(24.0, 10.0), 16), Palette.CITY_MID_LIT)


func _draw_pink_tree(base: Vector2, h: float, rx: float, ry: float) -> void:
	# Lineless two-tone mid-century pink leaf-tree (ART.jpg).
	var crown := base + Vector2(0.0, -h)
	draw_line(base + Vector2(0.0, 14.0), crown + Vector2(0.0, ry * 0.55), Palette.TREE_STEM, 4.5, true)
	var left_leaf := PackedVector2Array()
	var right_leaf := PackedVector2Array()
	for i in 15:
		var a := -PI * 0.5 + PI * float(i) / 14.0
		right_leaf.append(crown + Vector2(cos(a) * rx, sin(a) * ry))
		left_leaf.append(crown + Vector2(-cos(a) * rx, sin(a) * ry))
	draw_colored_polygon(left_leaf, Palette.TREE_PINK_LIT)
	draw_colored_polygon(right_leaf, Palette.TREE_PINK_SHADE)
	# Crisp central stem & diagonal mid-century leaf veins.
	draw_line(crown + Vector2(0.0, -ry * 0.78), crown + Vector2(0.0, ry * 0.90), Palette.TREE_STEM, 2.4, true)
	for vy in [-0.36, 0.04, 0.42]:
		var p0 := crown + Vector2(0.0, ry * vy)
		draw_line(p0, p0 + Vector2(-rx * 0.58, -ry * 0.22), Palette.TREE_STEM, 2.0, true)
		draw_line(p0, p0 + Vector2(rx * 0.58, -ry * 0.22), Palette.TREE_STEM, 2.0, true)


# ------------------------------------------------------------------ inked foreground cel actors

func _ink_poly(points: PackedVector2Array, fill: Color, line: float) -> void:
	var closed := points.duplicate()
	closed.append(points[0])
	draw_polyline(closed, Palette.INK, line * 2.0, true)
	draw_colored_polygon(points, fill)


func _ellipse(c: Vector2, r: Vector2, n := 22) -> PackedVector2Array:
	var pts := PackedVector2Array()
	for i in n:
		var a := TAU * float(i) / float(n)
		pts.append(c + Vector2(cos(a) * r.x, sin(a) * r.y))
	return pts


func _quad_curve(p0: Vector2, p1: Vector2, p2: Vector2, steps: int) -> PackedVector2Array:
	var out := PackedVector2Array()
	for i in steps:
		var u := float(i) / float(steps)
		var inv := 1.0 - u
		out.append(inv * inv * p0 + 2.0 * inv * u * p1 + u * u * p2)
	return out


func _draw_candy_trail(t: float) -> void:
	# Sweeping 3-stripe PPG rainbow flight banner (01.jpg & The powerpuff girls.jpg).
	if trail_pts.size() < 4:
		return
	var stripes := [
		{"col": Palette.RIBBON[0], "hi": Palette.RIBBON_HILITE[0], "off": -1.0},
		{"col": Palette.RIBBON[1], "hi": Palette.RIBBON_HILITE[1], "off": 0.0},
		{"col": Palette.RIBBON[2], "hi": Palette.RIBBON_HILITE[2], "off": 1.0},
	]
	var count := trail_pts.size()
	for st in stripes:
		var left_edge := PackedVector2Array()
		var right_edge := PackedVector2Array()
		var hi_pts := PackedVector2Array()
		for i in count:
			var p: Vector2 = trail_pts[i]
			var prev_p: Vector2 = trail_pts[maxi(i - 1, 0)]
			var next_p: Vector2 = trail_pts[mini(i + 1, count - 1)]
			var tangent := prev_p - next_p
			if tangent.length_squared() < 0.001:
				tangent = Vector2.UP
			var normal := Vector2(-tangent.y, tangent.x).normalized()
			var frac := 1.0 - float(i) / float(count - 1)
			# Jagged speed-cut taper at tail end (The powerpuff girls.jpg).
			var half_w := (10.5 * pow(frac, 0.7)) if i < count - 1 else 0.0
			var band_shift := float(st["off"]) * 21.0 * pow(frac, 0.75)
			var centre := p + normal * band_shift
			left_edge.append(centre - normal * half_w)
			right_edge.append(centre + normal * half_w)
			if i < count - 2:
				hi_pts.append(centre - normal * (half_w * 0.25))
		var poly := PackedVector2Array()
		for pt in left_edge:
			poly.append(pt)
		for k in range(right_edge.size() - 1, -1, -1):
			poly.append(right_edge[k])
		var col: Color = st["col"]
		col.a = 0.72
		draw_colored_polygon(poly, col)
		if hi_pts.size() >= 2:
			var hc: Color = st["hi"]
			hc.a = 0.75
			draw_polyline(hi_pts, hc, 2.8, true)

	# Delicate 4-point white sparkles drifting inside the flight streak (01.jpg).
	for idx in [3, 8, 13]:
		if idx < count:
			var sp: Vector2 = trail_pts[idx] + Vector2(sin(t * 4.0 + float(idx)) * 12.0, cos(t * 3.5 + float(idx)) * 8.0)
			var r := 5.5 + sin(t * 7.0 + float(idx) * 2.0) * 2.0
			_draw_four_point_star(sp, r, Palette.WHITE)


func _draw_four_point_star(c: Vector2, r: float, col: Color) -> void:
	var inn := r * 0.26
	draw_colored_polygon(PackedVector2Array([
		c + Vector2(0.0, -r), c + Vector2(inn, -inn),
		c + Vector2(r, 0.0), c + Vector2(inn, inn),
		c + Vector2(0.0, r), c + Vector2(-inn, inn),
		c + Vector2(-r, 0.0), c + Vector2(-inn, -inn),
	]), col)


func _draw_ribbon(pos: Vector2, angle: float, points: int, flutter: float, extra_scale := 1.0) -> void:
	var s := RIBBON_SCALE * extra_scale
	draw_set_transform(pos, angle + flutter, Vector2(s, s))
	var idx := clampi(points, 1, 3) - 1
	var fill: Color = Palette.RIBBON[idx]
	var hilite: Color = Palette.RIBBON_HILITE[idx]
	var shade: Color = Palette.RIBBON_SHADE[idx]

	# Smooth curved bow-tie wings + rounded central knot (union outline first, zero seams).
	var left_wing := PackedVector2Array()
	left_wing.append_array(_quad_curve(Vector2(-3.0, -3.5), Vector2(-12.5, -13.5), Vector2(-18.5, -6.5), 5))
	left_wing.append_array(_quad_curve(Vector2(-18.5, -6.5), Vector2(-20.0, 0.0), Vector2(-18.5, 6.5), 4))
	left_wing.append_array(_quad_curve(Vector2(-18.5, 6.5), Vector2(-12.5, 13.5), Vector2(-3.0, 3.5), 5))

	var right_wing := PackedVector2Array()
	right_wing.append_array(_quad_curve(Vector2(3.0, -3.5), Vector2(12.5, -13.5), Vector2(18.5, -6.5), 5))
	right_wing.append_array(_quad_curve(Vector2(18.5, -6.5), Vector2(20.0, 0.0), Vector2(18.5, 6.5), 4))
	right_wing.append_array(_quad_curve(Vector2(18.5, 6.5), Vector2(12.5, 13.5), Vector2(3.0, 3.5), 5))

	var knot := _ellipse(Vector2.ZERO, Vector2(5.4, 6.4), 14)

	# Union outline pass (all ink first, then fills).
	for part in [left_wing, right_wing, knot]:
		var closed: PackedVector2Array = part.duplicate()
		closed.append(part[0])
		draw_polyline(closed, Palette.INK, Palette.LINE_DETAILS * 2.0, true)
	draw_colored_polygon(left_wing, fill)
	draw_colored_polygon(right_wing, fill)
	# Subtle lower fold shade & upper glossy candy sheen.
	draw_colored_polygon(PackedVector2Array([Vector2(-4.0, 2.5), Vector2(-16.0, 7.5), Vector2(-17.0, 3.0), Vector2(-4.0, 0.5)]), shade)
	draw_colored_polygon(PackedVector2Array([Vector2(4.0, 2.5), Vector2(16.0, 7.5), Vector2(17.0, 3.0), Vector2(4.0, 0.5)]), shade)
	draw_colored_polygon(PackedVector2Array([Vector2(-4.0, -3.0), Vector2(-15.0, -8.5), Vector2(-16.0, -4.5), Vector2(-4.0, -1.0)]), hilite)
	draw_colored_polygon(PackedVector2Array([Vector2(4.0, -3.0), Vector2(15.0, -8.5), Vector2(16.0, -4.5), Vector2(4.0, -1.0)]), hilite)
	draw_colored_polygon(knot, fill)

	# Value cue: 1, 2 or 3 crisp white dots with ink rim (readable in grayscale).
	for i in points:
		var dx := (float(i) - float(points - 1) * 0.5) * 9.5
		draw_circle(Vector2(dx, 0.0), 3.6, Palette.INK)
		draw_circle(Vector2(dx, 0.0), 2.3, Palette.WHITE)
	draw_set_transform(Vector2.ZERO, 0.0)


func _draw_kite(pos: Vector2, heading_deg: float, t: float, rival_near: bool) -> void:
	var bob := sin(t * 4.5) * 2.5
	var sc := Vector2(KITE_SCALE * kite_stretch.x, KITE_SCALE * kite_stretch.y)
	draw_set_transform(pos + Vector2(0.0, bob), deg_to_rad(heading_deg), sc)

	# Smooth organic curved kite silhouette (Bezier shoulders & flanks — zero rigid octagon!).
	var body := PackedVector2Array()
	body.append_array(_quad_curve(Vector2(0.0, -48.0), Vector2(36.0, -36.0), Vector2(38.0, -4.0), 8))
	body.append_array(_quad_curve(Vector2(38.0, -4.0), Vector2(34.0, 26.0), Vector2(0.0, 50.0), 8))
	body.append_array(_quad_curve(Vector2(0.0, 50.0), Vector2(-34.0, 26.0), Vector2(-38.0, -4.0), 8))
	body.append_array(_quad_curve(Vector2(-38.0, -4.0), Vector2(-36.0, -36.0), Vector2(0.0, -48.0), 8))

	_ink_poly(body, Palette.KITE, Palette.LINE_SILHOUETTE)

	# Crisp upper-left cel highlight facet + subtle kite cross-spars.
	var lit_facet := PackedVector2Array()
	lit_facet.append_array(_quad_curve(Vector2(0.0, -45.0), Vector2(-32.0, -34.0), Vector2(-34.0, -5.0), 6))
	lit_facet.append(Vector2(-4.0, -5.0))
	draw_colored_polygon(lit_facet, Palette.KITE_LIGHT)
	draw_line(Vector2(0.0, -43.0), Vector2(0.0, 44.0), Palette.KITE_SHADE, 2.4, true)
	draw_line(Vector2(-33.0, -5.0), Vector2(33.0, -5.0), Palette.KITE_SHADE, 2.4, true)

	# Tapered white specular highlight crescent on upper-left shoulder.
	var hl := PackedVector2Array()
	hl.append_array(_quad_curve(Vector2(-6.0, -39.0), Vector2(-25.0, -29.0), Vector2(-28.0, -12.0), 6))
	var hl_in := _quad_curve(Vector2(-28.0, -12.0), Vector2(-19.0, -24.0), Vector2(-6.0, -39.0), 6)
	hl.append_array(hl_in)
	draw_colored_polygon(hl, Palette.WHITE)

	# Giant iconic 1998 PPG eyes!
	var squinting: bool = _squint_timer > 0.0 or bool(world.is_invulnerable())
	var blinking := fmod(t, 4.0) > 3.86
	for side in [-1.0, 1.0]:
		var c := Vector2(14.0 * side, 4.0)
		if squinting:
			draw_polyline(PackedVector2Array([
				c + Vector2(-7.5 * side, -6.5), c + Vector2(6.5 * side, 0.0), c + Vector2(-7.5 * side, 6.5),
			]), Palette.INK, Palette.LINE_PARTS, true)
		elif blinking:
			draw_arc(c + Vector2(0.0, 3.0), 10.0, PI + 0.3, TAU - 0.3, 10, Palette.INK, Palette.LINE_PARTS, true)
		else:
			_ink_poly(_ellipse(c, Vector2(12.2, 14.0), 22), Palette.WHITE, Palette.LINE_DETAILS)
			var look := Vector2(0.0, -2.5)
			if use_mouse:
				look = (get_global_mouse_position() - pos).rotated(-deg_to_rad(heading_deg)).limit_length(3.8)
			# Coloured iris band + huge glossy black pupil + iconic big + small white glints.
			draw_circle(c + look, 9.2, Palette.KITE)
			draw_circle(c + look, 6.8, Palette.INK)
			draw_circle(c + look + Vector2(-2.6, -3.2), 3.1, Palette.WHITE)
			draw_circle(c + look + Vector2(2.8, 2.8), 1.3, Palette.WHITE)
		# Tiny unoutlined cheek blush oval.
		draw_colored_polygon(_ellipse(c + Vector2(4.0 * side, 14.0), Vector2(4.5, 2.4), 10), Palette.KITE_BLUSH)

	# Authentic tiny PPG mouth (clean curved 'u', joyful 'D' with long tail, tiny 'o' when rival near).
	if rival_near or squinting:
		_ink_poly(_ellipse(Vector2(0.0, 26.5), Vector2(3.8, 4.6), 12), Palette.KITE_SHADE, 2.2)
	elif _last_tail_len >= 6:
		var happy := PackedVector2Array([Vector2(-6.5, 23.0), Vector2(6.5, 23.0)])
		happy.append_array(_quad_curve(Vector2(6.5, 23.0), Vector2(0.0, 35.0), Vector2(-6.5, 23.0), 8))
		_ink_poly(happy, Palette.KITE_SHADE, 2.2)
	else:
		draw_arc(Vector2(0.0, 22.5), 5.6, 0.25, PI - 0.25, 12, Palette.INK, Palette.LINE_DETAILS, true)
	draw_set_transform(Vector2.ZERO, 0.0)


func _draw_rival(pos: Vector2, heading_deg: float, chewing: bool, t: float, rid: int) -> void:
	draw_set_transform(pos, deg_to_rad(heading_deg), Vector2(KITE_SCALE, KITE_SCALE))

	# Flowing serrated hot-magenta lightning tail behind the villain.
	var zig := PackedVector2Array([Vector2(0.0, 42.0)])
	for k in 6:
		var sy := 54.0 + float(k) * 13.0
		var sway := sin(t * 15.0 + float(rid * 3 + k) * 0.9) * 3.5
		var sx := ((12.0 - float(k) * 1.1) if k % 2 == 0 else -(12.0 - float(k) * 1.1)) + sway
		zig.append(Vector2(sx, sy))
	draw_polyline(zig, Palette.INK, Palette.LINE_PARTS + 4.0, true)
	draw_polyline(zig, Palette.RIVAL_ACCENT, Palette.LINE_DETAILS, true)

	# Sculpted swept-back razor-wing villain silhouette (menacing vs hero's soft curves).
	var body := PackedVector2Array([
		Vector2(0.0, -52.0), Vector2(15.0, -20.0), Vector2(42.0, -6.0), Vector2(22.0, 12.0),
		Vector2(28.0, 34.0), Vector2(0.0, 46.0), Vector2(-28.0, 34.0), Vector2(-22.0, 12.0),
		Vector2(-42.0, -6.0), Vector2(-15.0, -20.0),
	])
	_ink_poly(body, Palette.RIVAL, Palette.LINE_SILHOUETTE)

	# Sculpted plum-violet upper wing planes so the dark silhouette has rich form.
	draw_colored_polygon(PackedVector2Array([
		Vector2(0.0, -46.0), Vector2(13.0, -18.0), Vector2(36.0, -6.0), Vector2(0.0, -2.0),
	]), Palette.RIVAL_PANEL)
	draw_colored_polygon(PackedVector2Array([
		Vector2(0.0, -46.0), Vector2(-13.0, -18.0), Vector2(-36.0, -6.0), Vector2(0.0, -2.0),
	]), Palette.RIVAL_PANEL)

	# Razor hot-magenta V-chevron trim & spine.
	draw_polyline(PackedVector2Array([Vector2(-32.0, -6.0), Vector2(0.0, 3.0), Vector2(32.0, -6.0)]), Palette.RIVAL_ACCENT, Palette.LINE_PARTS, true)
	draw_line(Vector2(0.0, -42.0), Vector2(0.0, 38.0), Palette.RIVAL_ACCENT, Palette.LINE_DETAILS, true)

	# Half-lidded glowing acid-lime eyes + heavy slanted brow plates.
	for side in [-1.0, 1.0]:
		var c := Vector2(11.5 * side, 12.0)
		if chewing:
			draw_arc(c + Vector2(0.0, 2.0), 6.5, PI + 0.2, TAU - 0.2, 8, Palette.TOXIC, Palette.LINE_PARTS, true)
		else:
			_ink_poly(_ellipse(c, Vector2(8.5, 5.8), 16), Palette.TOXIC, Palette.LINE_DETAILS)
			draw_circle(c + Vector2(-1.0 * side, 0.5), 2.6, Palette.INK)
			draw_circle(c + Vector2(-2.2 * side, -1.2), 1.1, Palette.WHITE)
		# Heavy tapered slanted villain brow cutting across top of eye.
		draw_colored_polygon(PackedVector2Array([
			c + Vector2(-11.0 * side, -10.0), c + Vector2(10.0 * side, -3.5),
			c + Vector2(10.5 * side, 0.5), c + Vector2(-9.5 * side, -5.5),
		]), Palette.INK)
	draw_set_transform(Vector2.ZERO, 0.0)


# ------------------------------------------------------------------ comic FX draw

func _draw_fx() -> void:
	# Crossing ink+white scissor-slash lines on SNIP!
	for sl in slashes:
		var prog := float(sl["age"]) / float(sl["dur"])
		var p: Vector2 = sl["pos"]
		var len_px := lerpf(32.0, 92.0, prog)
		var alpha := 1.0 - prog
		var ink_c := Palette.INK
		ink_c.a = alpha
		var w_c := Palette.WHITE
		w_c.a = alpha
		for ang in [-0.52, 0.52]:
			var d := Vector2(cos(ang), sin(ang)) * len_px
			draw_line(p - d, p + d, ink_c, Palette.LINE_SILHOUETTE + 4.0, true)
			draw_line(p - d, p + d, w_c, Palette.LINE_DETAILS, true)

	# Sparkling 4-point star clusters (01.jpg & illustration-outlined-cartoon).
	for sp in sparkles:
		var prog := float(sp["age"]) / float(sp["dur"])
		var pop := sin(prog * PI)
		var r := float(sp["size"]) * pop
		if r <= 1.5:
			continue
		var p: Vector2 = sp["pos"] + Vector2(0.0, -prog * 26.0)
		_draw_four_point_star(p, r + 3.5, Palette.INK)
		_draw_four_point_star(p, r, Palette.WHITE)

	# Asymmetric comic starbursts with double sticker rim & slanted display font.
	var dfont := _display_font if _display_font != null else ThemeDB.fallback_font
	for b in bursts:
		var prog := float(b["age"]) / float(b["dur"])
		var pop := 1.0 + sin(minf(prog * 3.2, 1.0) * PI) * 0.24
		var fade := clampf((1.0 - prog) * 3.2, 0.0, 1.0)
		var s := float(b["scale"]) * pop * fade
		if s <= 0.08:
			continue
		var p: Vector2 = b["pos"] + Vector2(0.0, -prog * 28.0)
		draw_set_transform(p, float(b["tilt"]), Vector2(s, s))
		_draw_asymmetric_starburst(b["fill"])
		var txt: String = b["text"]
		var fsize := 34
		var tsize := dfont.get_string_size(txt, HORIZONTAL_ALIGNMENT_CENTER, -1, fsize)
		var tp := Vector2(-tsize.x * 0.5, tsize.y * 0.28)
		draw_string_outline(dfont, tp + Vector2(3.0, 3.0), txt, HORIZONTAL_ALIGNMENT_LEFT, -1, fsize, 12, Palette.INK)
		draw_string_outline(dfont, tp, txt, HORIZONTAL_ALIGNMENT_LEFT, -1, fsize, 10, Palette.INK)
		draw_string(dfont, tp, txt, HORIZONTAL_ALIGNMENT_LEFT, -1, fsize, b["text_col"])
		draw_set_transform(Vector2.ZERO, 0.0)


func _draw_asymmetric_starburst(fill: Color) -> void:
	# Dynamic irregular comic burst with offset shadow + crisp white sticker rim + ink outline.
	var radii := [72.0, 38.0, 62.0, 34.0, 78.0, 40.0, 58.0, 35.0, 74.0, 38.0, 64.0, 34.0, 70.0, 36.0, 60.0, 36.0]
	var pts := PackedVector2Array()
	var sh_pts := PackedVector2Array()
	for i in radii.size():
		var a := TAU * float(i) / float(radii.size()) - PI * 0.48
		var v := Vector2(cos(a) * radii[i] * 1.18, sin(a) * radii[i] * 0.82)
		pts.append(v)
		sh_pts.append(v + Vector2(6.0, 7.0))
	var closed := pts.duplicate()
	closed.append(pts[0])
	var sh_closed := sh_pts.duplicate()
	sh_closed.append(sh_pts[0])

	draw_polyline(sh_closed, Palette.INK, 14.0, true)
	draw_colored_polygon(sh_pts, Palette.INK)
	draw_polyline(closed, Palette.WHITE, 14.0, true)
	draw_polyline(closed, Palette.INK, 8.0, true)
	draw_colored_polygon(pts, fill)


# ------------------------------------------------------------------ main frame draw

func _draw() -> void:
	var t := Time.get_ticks_msec() / 1000.0
	_draw_backdrop(t)

	var kite_pos := Vector2.ZERO
	var kite_heading := 0.0
	var tail_points := PackedVector2Array()
	var rival_positions: Array[Vector2] = []
	for i in range(0, snapshot.size() - SNAPSHOT_STRIDE + 1, SNAPSHOT_STRIDE):
		var kind := int(snapshot[i])
		var pos := Vector2(snapshot[i + 2], snapshot[i + 3])
		if kind == KIND_KITE:
			kite_pos = pos
			kite_heading = snapshot[i + 4]
			tail_points.append(pos)
		elif kind == KIND_TAIL:
			tail_points.append(pos)
		elif kind == KIND_RIVAL:
			rival_positions.append(pos)

	var rival_near := false
	for rp in rival_positions:
		if rp.distance_to(kite_pos) < 280.0:
			rival_near = true
			break

	# Active gust: crisp tapered comic speed streaks sweeping across the sky.
	if gust.size() >= 3 and gust[1] > 0.5:
		var dir := gust[2]
		for k in 12:
			var y := 70.0 + float(k) * 64.0
			var speed := 1050.0 + float(k % 3) * 220.0
			var phase := fmod(t * speed * dir + float(k) * 371.0, ARENA.x + 800.0)
			var x0 := phase - 400.0 if dir > 0.0 else ARENA.x + 400.0 + phase
			x0 = fposmod(x0 + 400.0, ARENA.x + 800.0) - 400.0
			var len_s := 155.0 + float(k % 3) * 48.0
			var wc := Palette.WHITE
			wc.a = 0.85
			draw_colored_polygon(PackedVector2Array([
				Vector2(x0, y),
				Vector2(x0 - len_s * 0.4 * dir, y - 3.2),
				Vector2(x0 - len_s * dir, y),
				Vector2(x0 - len_s * 0.4 * dir, y + 3.2),
			]), wc)

	# Sweeping 3-stripe PPG candy flight trail behind the kite.
	_draw_candy_trail(t)

	# Sky ribbons floating to catch.
	for i in range(0, snapshot.size() - SNAPSHOT_STRIDE + 1, SNAPSHOT_STRIDE):
		if int(snapshot[i]) == KIND_SKY:
			var p := Vector2(snapshot[i + 2], snapshot[i + 3])
			var bob := sin(t * 3.4 + snapshot[i + 1]) * 5.0
			_draw_ribbon(p + Vector2(0.0, bob), 0.0, int(snapshot[i + 5]), sin(t * 3.0 + snapshot[i + 1]) * 0.30)

	# Falling cut-off decoys tumble down.
	for i in range(0, snapshot.size() - SNAPSHOT_STRIDE + 1, SNAPSHOT_STRIDE):
		if int(snapshot[i]) == KIND_DECOY:
			var p := Vector2(snapshot[i + 2], snapshot[i + 3])
			_draw_ribbon(p, t * 5.2 + snapshot[i + 1] * 1.7, int(snapshot[i + 5]), 0.0)

	# Kite tail string + bow-tie ribbons.
	if tail_points.size() > 1:
		draw_polyline(tail_points, Palette.INK, Palette.LINE_DETAILS + 1.0, true)
	var tail_idx := 0
	for i in range(0, snapshot.size() - SNAPSHOT_STRIDE + 1, SNAPSHOT_STRIDE):
		if int(snapshot[i]) == KIND_TAIL:
			var p := Vector2(snapshot[i + 2], snapshot[i + 3])
			var pop := 1.0
			if tail_idx == _last_tail_len - 1 and _tail_pop_timer > 0.0:
				pop = 1.0 + (_tail_pop_timer / 0.24) * 0.30
			_draw_ribbon(p, deg_to_rad(snapshot[i + 4]) + PI * 0.5, int(snapshot[i + 5]), sin(t * 6.0 + snapshot[i + 1]) * 0.18, pop)
			tail_idx += 1

	# Spiky razor-wing rivals on top of bait.
	for i in range(0, snapshot.size() - SNAPSHOT_STRIDE + 1, SNAPSHOT_STRIDE):
		if int(snapshot[i]) == KIND_RIVAL:
			_draw_rival(
				Vector2(snapshot[i + 2], snapshot[i + 3]),
				snapshot[i + 4],
				snapshot[i + 5] > 0.5,
				t,
				int(snapshot[i + 1])
			)

	# Hero kite (flickers cleanly while invulnerable after a hit).
	if not (world.is_invulnerable() and fmod(t, 0.2) < 0.09):
		_draw_kite(kite_pos, kite_heading, t, rival_near)

	# Comic action bursts, slashes & sparkle clusters on top.
	_draw_fx()
