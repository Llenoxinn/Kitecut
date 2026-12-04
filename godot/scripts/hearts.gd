extends Node2D
# HUD hearts under the score. Event-driven: main.gd calls set_hearts() from the
# C++ hit_taken signal (and once at the start of a round). Render only.

const SIZE := 26.0
const STEP := 62.0
const ORIGIN := Vector2(70, 150)

var hearts := 3
var max_hearts := 3


func set_hearts(n: int, total: int) -> void:
	hearts = n
	max_hearts = total
	queue_redraw()


func _heart_points(c: Vector2, s: float) -> PackedVector2Array:
	# A heart from its classic parametric curve: chunky and flat-filled.
	var pts := PackedVector2Array()
	for i in 32:
		var t := TAU * i / 32.0
		var x := 16.0 * pow(sin(t), 3)
		var y := -(13.0 * cos(t) - 5.0 * cos(2.0 * t) - 2.0 * cos(3.0 * t) - cos(4.0 * t))
		pts.append(c + Vector2(x, y) * (s / 16.0))
	return pts


func _draw() -> void:
	for i in max_hearts:
		var pts := _heart_points(ORIGIN + Vector2(i * STEP, 0), SIZE)
		var closed := pts.duplicate()
		closed.append(pts[0])
		draw_polyline(closed, Palette.INK, Palette.LINE_SILHOUETTE * 2.0, true)
		draw_colored_polygon(pts, Palette.KITE if i < hearts else Palette.WHITE)
