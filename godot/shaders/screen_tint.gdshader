shader_type canvas_item;

// Graphic comic screen-flash / hit-tint overlay (M4 juice).
// Flat stepped frame tint — no soft blur or noisy grain (art-direction rule 2).
uniform vec4 tint_color : source_color = vec4(0.714, 1.0, 0.231, 1.0);
uniform float intensity : hint_range(0.0, 1.0) = 0.0;
uniform float calm_mode : hint_range(0.0, 1.0) = 0.0;

void fragment() {
	vec2 centered = abs(SCREEN_UV - vec2(0.5)) * 2.0;
	float edge = max(centered.x, centered.y);
	// Crisp graphic comic frame border when active, plus lighter full-screen wash.
	float border = step(0.90, edge);
	float alpha_flash = mix(0.18, 0.58, border) * intensity;
	float alpha_calm = mix(0.08, 0.26, border) * intensity;
	float a = mix(alpha_flash, alpha_calm, calm_mode);
	COLOR = vec4(tint_color.rgb, a);
}
