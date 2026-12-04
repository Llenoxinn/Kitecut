extends Node2D
# Render and input only. All flight rules live in the C++ KiteWorld (core/sim/KiteSim.hpp).
# M2 placeholder look: a gray triangle over a faint grid, camera follows the kite.

const SNAPSHOT_STRIDE := 6  # kind, id, x, y, heading_deg, state
const GRID := 100.0

var use_mouse := false
var snapshot := PackedFloat32Array()

@onready var world = $KiteWorld
@onready var camera: Camera2D = $Camera2D


func _ready() -> void:
	var size := get_viewport_rect().size
	world.reset(size.x * 0.5, size.y * 0.5, 0.0)
	snapshot = world.get_snapshot()


func _input(event: InputEvent) -> void:
	if event is InputEventMouseMotion:
		use_mouse = true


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
	if snapshot.size() >= SNAPSHOT_STRIDE:
		camera.position = Vector2(snapshot[2], snapshot[3])
	queue_redraw()


func _draw() -> void:
	var center := camera.position
	var half := get_viewport_rect().size
	var x0 := floorf((center.x - half.x) / GRID) * GRID
	var y0 := floorf((center.y - half.y) / GRID) * GRID
	var x := x0
	while x <= center.x + half.x:
		draw_line(Vector2(x, center.y - half.y), Vector2(x, center.y + half.y), Color(1, 1, 1, 0.08))
		x += GRID
	var y := y0
	while y <= center.y + half.y:
		draw_line(Vector2(center.x - half.x, y), Vector2(center.x + half.x, y), Color(1, 1, 1, 0.08))
		y += GRID

	for i in range(0, snapshot.size() - SNAPSHOT_STRIDE + 1, SNAPSHOT_STRIDE):
		var pos := Vector2(snapshot[i + 2], snapshot[i + 3])
		draw_set_transform(pos, deg_to_rad(snapshot[i + 4]))
		draw_colored_polygon(
			PackedVector2Array([Vector2(0, -22), Vector2(15, 16), Vector2(-15, 16)]),
			Color(0.6, 0.6, 0.62)
		)
	draw_set_transform(Vector2.ZERO, 0.0)
