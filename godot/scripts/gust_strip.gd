extends Control
# Compact right-edge gust forecast rail: next 3 gusts from C++ Queue, front first.
# Clean sticker badges with direction arrow, 1-3 strength chevrons, and countdown
# so strength and direction never rely on colour alone. Render only.

const CARD := Vector2(168.0, 74.0)
const GAP := 12.0
const HEADER_H := 28.0

var forecast := PackedFloat32Array()   # [t_next, active, active_dir, dir0, tier0, ...]
var _slide_offset := 0.0
var _slide_tw: Tween
var _display_font: Font
var _ui_font: Font
var _shadow := StyleBoxFlat.new()
var _rim := StyleBoxFlat.new()
var _box_front := StyleBoxFlat.new()
var _box_active := StyleBoxFlat.new()
var _box_rest := StyleBoxFlat.new()


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_display_font = Palette.make_display_font(0.12)
	_ui_font = Palette.make_ui_font()
	custom_minimum_size = Vector2(CARD.x + 14.0, HEADER_H + 3.0 * CARD.y + 2.0 * GAP + 16.0)

	_shadow.bg_color = Palette.INK
	_shadow.set_corner_radius_all(18)

	_rim.bg_color = Palette.WHITE
	_rim.set_corner_radius_all(20)

	for box in [_box_front, _box_active, _box_rest]:
		box.border_color = Palette.INK
		box.set_border_width_all(int(Palette.LINE_PARTS))
		box.set_corner_radius_all(16)
	_box_front.bg_color = Palette.SUN
	_box_active.bg_color = Palette.TOXIC
	_box_rest.bg_color = Palette.WHITE


func set_forecast(f: PackedFloat32Array) -> void:
	forecast = f
	queue_redraw()


func on_gust_arrived() -> void:
	if _slide_tw != null and _slide_tw.is_valid():
		_slide_tw.kill()
	_slide_offset = 24.0
	_slide_tw = create_tween()
	_slide_tw.set_ignore_time_scale(true)
	_slide_tw.tween_method(_set_slide_offset, 24.0, 0.0, 0.24) \
		.set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)


func _set_slide_offset(v: float) -> void:
	_slide_offset = v
	queue_redraw()


func _draw() -> void:
	if forecast.size() < 3:
		return
	var dfont := _display_font if _display_font != null else ThemeDB.fallback_font
	var ufont := _ui_font if _ui_font != null else ThemeDB.fallback_font
	var active := forecast[1] > 0.5

	# Clean floating eyebrow label (no boxy dark header bar).
	var title := "GUST NOW!" if active else "NEXT GUSTS"
	var title_col := Palette.TOXIC if active else Palette.WHITE
	var tx := size.x - CARD.x - 2.0
	draw_string_outline(dfont, Vector2(tx + 2.0, 22.0), title, HORIZONTAL_ALIGNMENT_LEFT, -1, 18, 8, Palette.INK)
	draw_string(dfont, Vector2(tx + 2.0, 22.0), title, HORIZONTAL_ALIGNMENT_LEFT, -1, 18, title_col)

	var count := (forecast.size() - 3) / 2
	for i in count:
		var dir := int(forecast[3 + i * 2])
		var tier := clampi(int(forecast[4 + i * 2]), 1, 3)
		var top := HEADER_H + 8.0 + float(i) * (CARD.y + GAP) + (_slide_offset if i == 0 else _slide_offset * 0.35)
		var rect := Rect2(Vector2(tx, top), CARD)

		# Subtle sticker depth: solid offset shadow + crisp white halo on front card + inked card.
		draw_style_box(_shadow, Rect2(rect.position + Vector2(5.0, 5.0), rect.size))
		if i == 0:
			draw_style_box(_rim, rect.grow(3.0))
		var style := _box_rest
		if i == 0:
			style = _box_active if active else _box_front
		draw_style_box(style, rect)

		# Direction arrow (colour + unambiguous geometric arrow).
		var arrow_fill := Palette.TOXIC if tier == 3 and i > 0 else Palette.SKY_UPPER
		if i == 0 and active:
			arrow_fill = Palette.WHITE
		_draw_arrow(rect.position + Vector2(44.0, CARD.y * 0.52), dir, arrow_fill)

		# 1-3 strength chevrons (readable without colour).
		for c in tier:
			_draw_chevron(rect.position + Vector2(96.0 + float(c) * 18.0, CARD.y * 0.54 - 9.0), dir)

		# Countdown on front card.
		if i == 0:
			var secs := maxf(forecast[0], 0.0)
			var tag := "LIVE" if active else "%.1fs" % secs
			draw_string(ufont, rect.position + Vector2(CARD.x - 58.0, 23.0), tag, HORIZONTAL_ALIGNMENT_LEFT, -1, 18, Palette.INK)


func _draw_arrow(c: Vector2, dir: int, fill: Color) -> void:
	var s := float(dir)
	var pts := PackedVector2Array([
		c + Vector2(-24.0 * s, -7.5), c + Vector2(3.0 * s, -7.5), c + Vector2(3.0 * s, -17.5),
		c + Vector2(27.0 * s, 0.0), c + Vector2(3.0 * s, 17.5), c + Vector2(3.0 * s, 7.5), c + Vector2(-24.0 * s, 7.5),
	])
	var closed := pts.duplicate()
	closed.append(pts[0])
	draw_polyline(closed, Palette.INK, Palette.LINE_DETAILS * 2.0, true)
	draw_colored_polygon(pts, fill)


func _draw_chevron(p: Vector2, dir: int) -> void:
	var s := float(dir)
	draw_polyline(
		PackedVector2Array([p + Vector2(-5.0 * s, 0.0), p + Vector2(5.0 * s, 9.5), p + Vector2(-5.0 * s, 19.0)]),
		Palette.INK, Palette.LINE_PARTS, true
	)
