extends Control
# Top-left Powerpuff sticker typography score HUD (no bulky box container).
# Event-driven: main.gd calls set_score() from C++ score_changed. Render only.

var score := 0
var _pop_scale := 1.0
var _pop_tw: Tween
var _display_font: Font


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_display_font = Palette.make_display_font(0.14)
	custom_minimum_size = Vector2(320.0, 96.0)


func set_score(value: int, animate := false) -> void:
	score = value
	if animate:
		_trigger_pop()
	queue_redraw()


func _trigger_pop() -> void:
	if _pop_tw != null and _pop_tw.is_valid():
		_pop_tw.kill()
	_pop_scale = 1.24
	_pop_tw = create_tween()
	_pop_tw.set_ignore_time_scale(true)
	_pop_tw.tween_method(_set_pop_scale, 1.24, 1.0, 0.22) \
		.set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)


func reset_pop() -> void:
	if _pop_tw != null and _pop_tw.is_valid():
		_pop_tw.kill()
	_pop_scale = 1.0
	queue_redraw()


func _set_pop_scale(v: float) -> void:
	_pop_scale = v
	queue_redraw()


func _draw() -> void:
	var font := _display_font if _display_font != null else ThemeDB.fallback_font
	# Compact slanted eyebrow tag with crisp ink outline.
	var eyebrow := "SCORE"
	var ey_pos := Vector2(12.0, 24.0)
	draw_string_outline(font, ey_pos + Vector2(2.0, 2.0), eyebrow, HORIZONTAL_ALIGNMENT_LEFT, -1, 18, 8, Palette.INK)
	draw_string_outline(font, ey_pos, eyebrow, HORIZONTAL_ALIGNMENT_LEFT, -1, 18, 7, Palette.INK)
	draw_string(font, ey_pos, eyebrow, HORIZONTAL_ALIGNMENT_LEFT, -1, 18, Palette.SUN)

	# Chunky double-rimmed sticker numerals (The powerpuff girls.jpg title treatment):
	# offset dark drop shadow -> crisp white outer sticker rim -> thick ink outline -> vibrant fill.
	var txt := str(score)
	var fsize := 56
	var origin := Vector2(10.0, 82.0)
	draw_set_transform(origin, 0.0, Vector2(_pop_scale, _pop_scale))
	var p := Vector2.ZERO
	draw_string_outline(font, p + Vector2(5.0, 6.0), txt, HORIZONTAL_ALIGNMENT_LEFT, -1, fsize, 22, Palette.INK)
	draw_string_outline(font, p, txt, HORIZONTAL_ALIGNMENT_LEFT, -1, fsize, 22, Palette.WHITE)
	draw_string_outline(font, p, txt, HORIZONTAL_ALIGNMENT_LEFT, -1, fsize, 12, Palette.INK)
	draw_string(font, p, txt, HORIZONTAL_ALIGNMENT_LEFT, -1, fsize, Palette.BURST_PINK)
	draw_set_transform(Vector2.ZERO, 0.0)
