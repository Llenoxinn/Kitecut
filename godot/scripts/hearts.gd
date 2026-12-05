extends Control
# Top-right floating glossy sticker hearts (no bulky capsule frame).
# Event-driven: main.gd calls set_hearts() from C++ hit_taken. Render only.

const HEART_SIZE := 24.0
const STEP := 60.0

var hearts := 3
var max_hearts := 3
var _pop_scale := 1.0
var _pop_tw: Tween


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	custom_minimum_size = Vector2(196.0, 66.0)


func set_hearts(n: int, total: int, animate := false) -> void:
	var lost := animate and n < hearts
	hearts = n
	max_hearts = total
	custom_minimum_size = Vector2(maxf(196.0, float(total) * STEP + 16.0), 66.0)
	if lost:
		_trigger_pop()
	queue_redraw()


func _trigger_pop() -> void:
	if _pop_tw != null and _pop_tw.is_valid():
		_pop_tw.kill()
	_pop_scale = 1.32
	_pop_tw = create_tween()
	_pop_tw.set_ignore_time_scale(true)
	_pop_tw.tween_method(_set_pop_scale, 1.32, 1.0, 0.24) \
		.set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)


func _set_pop_scale(v: float) -> void:
	_pop_scale = v
	queue_redraw()


func _heart_points(c: Vector2, s: float) -> PackedVector2Array:
	var pts := PackedVector2Array()
	for i in 32:
		var a := TAU * float(i) / 32.0
		var x := 16.0 * pow(sin(a), 3)
		var y := -(13.0 * cos(a) - 5.0 * cos(2.0 * a) - 2.0 * cos(3.0 * a) - cos(4.0 * a))
		pts.append(c + Vector2(x, y) * (s / 16.0))
	return pts


func _draw() -> void:
	var total_w := float(maxi(max_hearts - 1, 0)) * STEP
	var start_x := size.x - 34.0 - total_w
	var cy := size.y * 0.5 + 2.0
	for i in max_hearts:
		var centre := Vector2(start_x + float(i) * STEP, cy)
		var s := HEART_SIZE * (_pop_scale if i == hearts else 1.0)
		var pts := _heart_points(centre, s)
		var closed := pts.duplicate()
		closed.append(pts[0])

		# Sticker drop shadow -> crisp white outer sticker halo -> thick ink outline -> fill.
		var shadow_pts := _heart_points(centre + Vector2(4.0, 5.0), s)
		var shadow_closed := shadow_pts.duplicate()
		shadow_closed.append(shadow_pts[0])
		draw_polyline(shadow_closed, Palette.INK, (Palette.LINE_PARTS + 4.0) * 2.0, true)
		draw_colored_polygon(shadow_pts, Palette.INK)

		draw_polyline(closed, Palette.WHITE, (Palette.LINE_PARTS + 4.0) * 2.0, true)
		draw_polyline(closed, Palette.INK, Palette.LINE_PARTS * 2.0, true)
		var filled := i < hearts
		draw_colored_polygon(pts, Palette.KITE if filled else Palette.HEART_EMPTY)
		if filled:
			# Tapered glossy white highlight sliver on upper-left lobe.
			var k := s / HEART_SIZE
			draw_colored_polygon(PackedVector2Array([
				centre + Vector2(-11.5, -6.5) * k,
				centre + Vector2(-6.0, -11.5) * k,
				centre + Vector2(-3.8, -7.8) * k,
				centre + Vector2(-9.5, -2.8) * k,
			]), Palette.WHITE)
