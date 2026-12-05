extends Node2D
# Render and input only. All game rules live in the C++ KiteWorld (core/sim/).
# Look: docs/specs/art-direction.md (Powerpuff Girls-inspired: flat candy colours,
# ink outlines drawn FIRST and fills on top, big cartoon eyes).

const SNAPSHOT_STRIDE := 6  # kind, id, x, y, angle_deg, state
const KIND_KITE := 0
const KIND_TAIL := 1
const KIND_SKY := 2
const KIND_DECOY := 3
const KIND_RIVAL := 4
const HEARTS := 3
const ARENA := Vector2(1920, 1080)
# Screen layout, not a game rule: this is where the art draws the rooftops, so the
# scene tells the sim how big the sky is. The rules for the edge (steer back,
# hard border) live in C++ (KiteSim::step).
const SKY_FLOOR := 820.0
const KITE_SCALE := 1.4
const RIBBON_SCALE := 1.6

var use_mouse := false
var snapshot := PackedFloat32Array()
var far_buildings: Array = []   # [Rect2]
var near_buildings: Array = []  # [Rect2, windows: Array[Rect2]]
var clouds: Array = []          # [Vector2 centre, float scale]
var blink_at := 0.0

@onready var world = $KiteWorld
@onready var camera: Camera2D = $Camera2D
@onready var score_label: Label = $HUD/Score
@onready var gust_strip = $HUD/GustStrip
@onready var hearts_hud = $HUD/Hearts
@onready var game_over_label: Label = $HUD/GameOver
@onready var telemetry_label: Label = $HUD/Telemetry
var gust := PackedFloat32Array()     # latest gust forecast from the C++ queue


func _ready() -> void:
	camera.position = ARENA * 0.5            # fixed camera: the whole arena is the screen
	for label in [score_label, game_over_label, telemetry_label]:
		label.add_theme_color_override("font_color", Palette.WHITE)
		label.add_theme_color_override("font_outline_color", Palette.INK)
	var panel := StyleBoxFlat.new()                # solid backing so the overlay reads over the skyline
	panel.bg_color = Palette.SKYLINE
	panel.border_color = Palette.INK
	panel.set_border_width_all(int(Palette.LINE_PARTS))
	panel.set_corner_radius_all(16)
	panel.set_content_margin_all(18)
	telemetry_label.add_theme_stylebox_override("normal", panel)
	world.set_arena(ARENA.x, SKY_FLOOR)
	world.set_rivals_enabled(true)
	world.score_changed.connect(_on_score_changed)
	world.hit_taken.connect(_on_hit_taken)
	world.game_over.connect(_on_game_over)
	_build_backdrop()
	_new_round()


# Start (or restart) a round. The C++ reset clears tail, sky, decoys, gusts,
# rivals, score and hearts; signals do not replay starting values, so the HUD
# is set once here.
func _new_round() -> void:
	world.set_seed(randi())                  # the sim is deterministic per seed; each run differs
	world.reset(ARENA.x * 0.5, SKY_FLOOR * 0.6, 0.0)
	_on_score_changed(world.get_score())
	_on_hit_taken(world.get_hearts())
	game_over_label.visible = false
	snapshot = world.get_snapshot()


func _on_score_changed(score: int) -> void:
	score_label.text = "SCORE  %d" % score


func _on_hit_taken(hearts: int) -> void:
	hearts_hud.set_hearts(hearts, HEARTS)


func _on_game_over(score: int) -> void:
	game_over_label.text = "GAME OVER\nscore %d  -  press R to fly again" % score
	game_over_label.visible = true


func _input(event: InputEvent) -> void:
	if event is InputEventMouseMotion:
		use_mouse = true
	elif event is InputEventKey and event.pressed and not event.echo and event.physical_keycode == KEY_SPACE:
		world.snip()                                           # cut after the middle ribbon
	elif event is InputEventKey and event.pressed and not event.echo and event.physical_keycode == KEY_R and world.is_game_over():
		_new_round()
	elif event is InputEventKey and event.pressed and not event.echo and event.physical_keycode == KEY_F2:
		world.demo_setup()                                     # class demo: 14-ribbon tail + 2 rivals
		game_over_label.visible = false
	elif event is InputEventKey and event.pressed and not event.echo and event.physical_keycode == KEY_F3:
		telemetry_label.visible = not telemetry_label.visible  # data-structure overlay
	elif event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT:
		world.snip_at_point(get_global_mouse_position())       # cut after the clicked ribbon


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
	if telemetry_label.visible:
		_update_telemetry()
	queue_redraw()


# F3 overlay: the live numbers behind each data structure (render only).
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


# ------------------------------------------------------------------ backdrop

func _build_backdrop() -> void:
	var rng := RandomNumberGenerator.new()
	rng.seed = 7                                     # same skyline every run
	var x := -40.0
	while x < ARENA.x + 40.0:
		var w := rng.randf_range(120.0, 220.0)
		far_buildings.append(Rect2(x, ARENA.y - rng.randf_range(200.0, 330.0), w, 400.0))
		x += w * 0.8
	x = -30.0
	while x < ARENA.x + 30.0:
		var w := rng.randf_range(140.0, 240.0)
		var h := rng.randf_range(120.0, 230.0)
		var body := Rect2(x, ARENA.y - h, w, h + 20.0)
		var windows: Array = []
		var wy := body.position.y + 26.0
		while wy < ARENA.y - 30.0:
			var wx := body.position.x + 22.0
			while wx < body.end.x - 34.0:
				if rng.randf() < 0.55:
					windows.append(Rect2(wx, wy, 16.0, 20.0))
				wx += 34.0
			wy += 40.0
		near_buildings.append([body, windows])
		x += w + rng.randf_range(10.0, 40.0)
	clouds = [[Vector2(320, 210), 1.0], [Vector2(980, 140), 0.8], [Vector2(1300, 380), 1.15]]


func _draw_backdrop(t: float) -> void:
	# Sky: three flat bands, no gradient (art direction rule 2).
	draw_rect(Rect2(0, 0, ARENA.x, 360), Palette.SKY_TOP)
	draw_rect(Rect2(0, 360, ARENA.x, 360), Palette.SKY_MID)
	draw_rect(Rect2(0, 720, ARENA.x, 360), Palette.SKY_LOW)

	# Sun: ink disc first, fill on top.
	var sun := Vector2(1560, 230)
	draw_circle(sun, 116.0 + Palette.LINE_SILHOUETTE, Palette.INK)
	draw_circle(sun, 116.0, Palette.SUN)

	# Clouds drift slowly; union outline = all ink puffs first, then all fills.
	for c in clouds:
		var centre: Vector2 = c[0] + Vector2(fmod(t * 12.0, ARENA.x + 400.0) - 200.0, 0.0)
		centre.x = fmod(centre.x + 200.0, ARENA.x + 400.0) - 200.0
		var s: float = c[1]
		var puffs := [Vector2(-60, 10), Vector2(-20, -18), Vector2(28, -10), Vector2(62, 12), Vector2(0, 16)]
		var radii := [36.0, 46.0, 42.0, 32.0, 40.0]
		for i in puffs.size():
			draw_circle(centre + puffs[i] * s, radii[i] * s + Palette.LINE_PARTS, Palette.INK)
		for i in puffs.size():
			draw_circle(centre + puffs[i] * s, radii[i] * s, Palette.CLOUD)

	for r in far_buildings:
		_ink_rect(r, Palette.SKYLINE_FAR, Palette.LINE_PARTS)
	for b in near_buildings:
		_ink_rect(b[0], Palette.SKYLINE, Palette.LINE_SILHOUETTE)
		for wnd in b[1]:
			draw_rect(wnd, Palette.SUN)


# ------------------------------------------------------------------ shapes

func _ink_rect(r: Rect2, fill: Color, line: float) -> void:
	draw_rect(r.grow(line), Palette.INK)
	draw_rect(r, fill)


func _ink_poly(points: PackedVector2Array, fill: Color, line: float) -> void:
	var closed := points.duplicate()
	closed.append(points[0])
	draw_polyline(closed, Palette.INK, line * 2.0, true)   # ink first, twice as wide...
	draw_colored_polygon(points, fill)                    # ...then the fill covers the inner half


func _ellipse(c: Vector2, r: Vector2, n := 20) -> PackedVector2Array:
	var pts := PackedVector2Array()
	for i in n:
		var a := TAU * i / n
		pts.append(c + Vector2(cos(a) * r.x, sin(a) * r.y))
	return pts


func _draw_ribbon(pos: Vector2, angle: float, points: int, flutter: float) -> void:
	draw_set_transform(pos, angle + flutter, Vector2(RIBBON_SCALE, RIBBON_SCALE))
	var body := PackedVector2Array([Vector2(-13, -9), Vector2(13, -9), Vector2(15, 0), Vector2(13, 9), Vector2(-13, 9), Vector2(-15, 0)])
	_ink_poly(body, Palette.RIBBON[clampi(points, 1, 3) - 1], Palette.LINE_DETAILS)
	# Value dots: 1, 2 or 3 white dots, so the value never depends on colour alone.
	for i in points:
		var dx := (i - (points - 1) * 0.5) * 8.0
		draw_circle(Vector2(dx, 0), 2.6, Palette.WHITE)
	draw_set_transform(Vector2.ZERO, 0.0)


func _draw_kite(pos: Vector2, heading_deg: float, t: float) -> void:
	draw_set_transform(pos, deg_to_rad(heading_deg), Vector2(KITE_SCALE, KITE_SCALE))
	# Diamond with a fat top (heading points "up" in local space).
	var body := PackedVector2Array([Vector2(0, -46), Vector2(34, -8), Vector2(0, 48), Vector2(-34, -8)])
	_ink_poly(body, Palette.KITE, Palette.LINE_SILHOUETTE)
	draw_line(Vector2(0, -42), Vector2(0, 44), Palette.KITE_SHADE, Palette.LINE_DETAILS)
	draw_line(Vector2(-30, -8), Vector2(30, -8), Palette.KITE_SHADE, Palette.LINE_DETAILS)
	# Highlight sliver on the upper-left edge (tapered: swells in the middle).
	draw_colored_polygon(PackedVector2Array([Vector2(-6, -36), Vector2(-20, -18), Vector2(-24, -12), Vector2(-14, -20)]), Palette.WHITE)

	# Big cartoon eyes; they blink every few seconds.
	var blinking := fmod(t, 4.0) > 3.86
	for side in [-1.0, 1.0]:
		var c := Vector2(13.0 * side, 6.0)
		if blinking:
			draw_line(c + Vector2(-9, 0), c + Vector2(9, 0), Palette.INK, Palette.LINE_PARTS)
			continue
		_ink_poly(_ellipse(c, Vector2(10, 12.5)), Palette.WHITE, Palette.LINE_DETAILS)
		var look := Vector2(0, -4)
		if use_mouse:
			look = (get_global_mouse_position() - pos).rotated(-deg_to_rad(heading_deg)).limit_length(4.5)
		draw_circle(c + look, 5.0, Palette.INK)
		draw_circle(c + look + Vector2(1.8, -2.0), 1.6, Palette.WHITE)
	# Little smile.
	draw_arc(Vector2(0, 26), 7.0, 0.3, PI - 0.3, 10, Palette.INK, Palette.LINE_DETAILS, true)
	draw_set_transform(Vector2.ZERO, 0.0)


# ------------------------------------------------------------------ frame

func _draw() -> void:
	var t := Time.get_ticks_msec() / 1000.0
	_draw_backdrop(t)

	var kite_pos := Vector2.ZERO
	var kite_heading := 0.0
	var tail_points := PackedVector2Array()
	for i in range(0, snapshot.size() - SNAPSHOT_STRIDE + 1, SNAPSHOT_STRIDE):
		var kind := int(snapshot[i])
		var pos := Vector2(snapshot[i + 2], snapshot[i + 3])
		if kind == KIND_KITE:
			kite_pos = pos
			kite_heading = snapshot[i + 4]
			tail_points.append(pos)
		elif kind == KIND_TAIL:
			tail_points.append(pos)

	# While a gust blows: white wind streaks sweep across the sky in its direction.
	if gust.size() >= 3 and gust[1] > 0.5:
		var dir := gust[2]
		for k in 9:
			var y := 90.0 + k * 80.0
			var phase := fmod(t * 900.0 * dir + k * 371.0, ARENA.x + 400.0)
			var x0 := phase - 200.0 if dir > 0.0 else ARENA.x + 200.0 + phase
			x0 = fposmod(x0 + 200.0, ARENA.x + 400.0) - 200.0
			draw_line(Vector2(x0, y), Vector2(x0 - 140.0 * dir, y), Palette.WHITE, Palette.LINE_PARTS, true)

	# Sky ribbons first (behind the kite).
	for i in range(0, snapshot.size() - SNAPSHOT_STRIDE + 1, SNAPSHOT_STRIDE):
		if int(snapshot[i]) == KIND_SKY:
			var p := Vector2(snapshot[i + 2], snapshot[i + 3])
			_draw_ribbon(p, 0.0, int(snapshot[i + 5]), sin(t * 3.0 + snapshot[i + 1]) * 0.35)

	# Cut-off decoys tumble as they fall.
	for i in range(0, snapshot.size() - SNAPSHOT_STRIDE + 1, SNAPSHOT_STRIDE):
		if int(snapshot[i]) == KIND_DECOY:
			var p := Vector2(snapshot[i + 2], snapshot[i + 3])
			_draw_ribbon(p, t * 5.0 + snapshot[i + 1] * 1.7, int(snapshot[i + 5]), 0.0)

	# Tail string, then the tail ribbons on it.
	if tail_points.size() > 1:
		draw_polyline(tail_points, Palette.INK, Palette.LINE_DETAILS, true)
	for i in range(0, snapshot.size() - SNAPSHOT_STRIDE + 1, SNAPSHOT_STRIDE):
		if int(snapshot[i]) == KIND_TAIL:
			var p := Vector2(snapshot[i + 2], snapshot[i + 3])
			_draw_ribbon(p, deg_to_rad(snapshot[i + 4]) + PI * 0.5, int(snapshot[i + 5]), sin(t * 6.0 + snapshot[i + 1]) * 0.2)

	# Rivals on top of the bait they chase.
	for i in range(0, snapshot.size() - SNAPSHOT_STRIDE + 1, SNAPSHOT_STRIDE):
		if int(snapshot[i]) == KIND_RIVAL:
			_draw_rival(Vector2(snapshot[i + 2], snapshot[i + 3]), snapshot[i + 4], snapshot[i + 5] > 0.5)

	# While the kite is safe after a hit it flickers (render only; the timer is in C++).
	if not (world.is_invulnerable() and fmod(t, 0.2) < 0.1):
		_draw_kite(kite_pos, kite_heading, t)


func _draw_rival(pos: Vector2, heading_deg: float, chewing: bool) -> void:
	# Spiky villain shape (art direction: spikes vs our round kite), near-black with magenta trim.
	draw_set_transform(pos, deg_to_rad(heading_deg), Vector2(KITE_SCALE, KITE_SCALE))
	var body := PackedVector2Array([
		Vector2(0, -48), Vector2(12, -24), Vector2(36, -12), Vector2(16, 4), Vector2(22, 30),
		Vector2(0, 46), Vector2(-22, 30), Vector2(-16, 4), Vector2(-36, -12), Vector2(-12, -24)])
	_ink_poly(body, Palette.RIVAL, Palette.LINE_SILHOUETTE)
	draw_polyline(PackedVector2Array([Vector2(-26, -10), Vector2(0, -2), Vector2(26, -10)]), Palette.RIVAL_ACCENT, Palette.LINE_PARTS, true)
	draw_line(Vector2(0, -40), Vector2(0, 38), Palette.RIVAL_ACCENT, Palette.LINE_DETAILS)
	for side in [-1.0, 1.0]:
		var c := Vector2(10.0 * side, 10.0)
		if chewing:
			draw_line(c + Vector2(-6, 0), c + Vector2(6, 0), Palette.TOXIC, Palette.LINE_PARTS)   # eyes shut, munching
		else:
			_ink_poly(_ellipse(c, Vector2(7, 4.5)), Palette.TOXIC, Palette.LINE_DETAILS)          # narrow mean eyes
		# Thick angry brow: a tapered sliver slanting down toward the middle.
		draw_colored_polygon(PackedVector2Array([c + Vector2(-9 * side, -9), c + Vector2(8 * side, -4), c + Vector2(9 * side, -1), c + Vector2(-8 * side, -6)]), Palette.INK)
	draw_set_transform(Vector2.ZERO, 0.0)
