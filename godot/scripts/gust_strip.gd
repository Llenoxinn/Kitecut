extends Node2D
# HUD strip on the right edge: the next 3 gusts from the C++ gust Queue, front first.
# Each card shows the direction (big arrow) and the strength (1-3 chevrons), so
# nothing depends on colour alone. The front card is highlighted and counts down.
# Render only: the data comes from KiteWorld.get_gust_forecast().

const CARD := Vector2(210, 104)
const GAP := 18.0
const MARGIN := Vector2(40, 40)

var forecast := PackedFloat32Array()   # [t_next, active, active_dir, dir0, str0, dir1, str1, dir2, str2]
var _box_front := StyleBoxFlat.new()
var _box_rest := StyleBoxFlat.new()


func _ready() -> void:
	for box in [_box_front, _box_rest]:
		box.border_color = Palette.INK
		box.set_border_width_all(int(Palette.LINE_SILHOUETTE))
		box.set_corner_radius_all(22)
	_box_front.bg_color = Palette.SUN
	_box_rest.bg_color = Palette.WHITE


func set_forecast(f: PackedFloat32Array) -> void:
	forecast = f
	queue_redraw()


static func strength_tier(strength: float) -> int:
	if strength < 155.0:
		return 1
	if strength < 190.0:
		return 2
	return 3


func _draw() -> void:
	if forecast.size() < 3:
		return
	var screen := get_viewport_rect().size
	var x := screen.x - MARGIN.x - CARD.x
	var font := ThemeDB.fallback_font
	draw_string(font, Vector2(x + 6, MARGIN.y + 30), "NEXT GUSTS", HORIZONTAL_ALIGNMENT_LEFT, -1, 30, Palette.INK)
	var count := (forecast.size() - 3) / 2
	for i in count:
		var dir := int(forecast[3 + i * 2])
		var tier := strength_tier(forecast[4 + i * 2])
		var top := MARGIN.y + 48 + i * (CARD.y + GAP)
		var rect := Rect2(Vector2(x, top), CARD)
		draw_style_box(_box_front if i == 0 else _box_rest, rect)
		_draw_arrow(rect.position + Vector2(64, CARD.y * 0.5), dir)
		for c in tier:
			_draw_chevron(rect.position + Vector2(128 + c * 22, CARD.y * 0.5 - 8), dir)
		if i == 0:
			var secs := maxf(forecast[0], 0.0)
			draw_string(font, rect.position + Vector2(CARD.x - 74, 30), "%.1fs" % secs, HORIZONTAL_ALIGNMENT_LEFT, -1, 24, Palette.INK)


func _draw_arrow(c: Vector2, dir: int) -> void:
	var s := float(dir)
	var pts := PackedVector2Array([
		c + Vector2(-34 * s, -10), c + Vector2(6 * s, -10), c + Vector2(6 * s, -24),
		c + Vector2(36 * s, 0), c + Vector2(6 * s, 24), c + Vector2(6 * s, 10), c + Vector2(-34 * s, 10)])
	var closed := pts.duplicate()
	closed.append(pts[0])
	draw_polyline(closed, Palette.INK, Palette.LINE_PARTS * 2.0, true)
	draw_colored_polygon(pts, Palette.SKY_LOW)


func _draw_chevron(p: Vector2, dir: int) -> void:
	var s := float(dir)
	draw_polyline(PackedVector2Array([p + Vector2(-6 * s, 0), p + Vector2(6 * s, 14), p + Vector2(-6 * s, 28)]), Palette.INK, Palette.LINE_PARTS, true)
