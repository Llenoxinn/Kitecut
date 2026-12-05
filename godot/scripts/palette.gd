class_name Palette
# Single source of truth for colours, outline weights, and typography
# (docs/specs/art-direction.md, section 2).
# Design inspiration: The Powerpuff Girls (1998) & UPA mid-century animation
# (assets/insp/ references): lineless luminous daytime backdrops behind bold
# ink-outlined cel gameplay actors and double-rimmed comic sticker HUD.

# Ink & neutrals (thick ink is reserved for gameplay actors, comic bursts & HUD)
const INK := Color("1e1b1b")               # warm near-black cel ink; never pure #000
const WHITE := Color("ffffff")             # eye whites, sticker halos, highlights, sparkles

# Luminous daytime sky gradient (The powerpuff girls.jpg, ART.jpg, download.jpg)
const SKY_ZENITH := Color("208fe6")        # rich Powerpuff daytime cerulean
const SKY_UPPER := Color("43bcf9")         # bright mid-sky cyan
const SKY_LOWER := Color("8be0ff")         # airy sunlit sky blue
const SKY_HORIZON := Color("dcf6ff")       # soft glowing horizon mist
const SUN_GLOW := Color("fff9d6")          # delicate sunlit atmospheric glow (lineless)
const SUN_RAY := Color("ccefff")           # ultra-subtle sunlit sky beams

# Clouds (lineless painterly/graphic UPA puffs + ribbon clouds + ART.jpg swirls)
const CLOUD_TOP := Color("ffffff")         # crisp sunlit cloud white
const CLOUD_SHADOW := Color("cde8fa")      # cool sky-blue cloud underside
const CLOUD_LAVENDER := Color("e4dcf7")    # soft lavender ribbon-cloud underside (download.jpg / 01.jpg)
const CLOUD_SWIRL := Color("36a0d4")       # delicate sky-blue UPA spiral loop stroke (ART.jpg)

# Atmospheric lineless skyline & park (ZERO black outlines on background!)
const PEAK_LIT := Color("73c5eb")          # sunlit distant mountain facet
const PEAK_SHADE := Color("52a3d4")        # shaded distant mountain facet
const CITY_FAR_LIT := Color("a8daf5")      # far misty blue tower lit face
const CITY_FAR_SHADE := Color("7cb5de")    # far misty blue tower shaded face
const CITY_FAR_WARM := Color("ffd6a8")     # pastel sunlit amber/peach tower (download.jpg)
const CITY_FAR_WARM_SHADE := Color("eda685")
const CITY_FAR_LILAC := Color("cbc3ed")    # pastel mid-century lilac tower (download.jpg / 01.jpg)
const CITY_FAR_LILAC_SHADE := Color("9f97cc")
const CITY_MID_LIT := Color("5399d1")      # Townsville mid-tier sunlit facade (The powerpuff girls.jpg)
const CITY_MID_SHADE := Color("3870a6")    # Townsville mid-tier shaded facade
const CITY_MID_GLASS := Color("bceeff")    # modernist horizontal glass ribbon windows
const CITY_MID_GLINT := Color("fff8db")    # sharp diagonal sun-glint on glass (download.jpg)
const CITY_NEAR_LIT := Color("2d5887")     # near slate-teal silhouette lit face
const CITY_NEAR_SHADE := Color("1f3f69")   # near slate-teal silhouette shaded face
const CITY_NEAR_WINDOW := Color("87d6f7")  # cool sunlit glass panes
const CITY_NEAR_WARM := Color("ffec9e")    # occasional warm sunlit glass glint
const BUSH_BACK := Color("266e5c")         # lush scalloped treeline behind park
const BUSH_FRONT := Color("1b5449")        # deep teal foreground treeline
const HILL_TOP := Color("6ec456")          # sunlit geometric meadow facet (download.jpg / PPG)
const HILL_MID := Color("4fa346")          # mid-tone meadow facet
const HILL_DEEP := Color("347d3b")         # shaded meadow slope
const HILL_SHADOW := Color("245c30")       # deep foreground meadow shadow
const TREE_PINK_LIT := Color("ff8cb2")     # lineless mid-century pink leaf-tree sunlit half (ART.jpg)
const TREE_PINK_SHADE := Color("ee5d8c")   # shaded half
const TREE_STEM := Color("c7426d")         # crisp central trunk & leaf veins

# Foreground gameplay actors (bold cel-ink outlined, high contrast against cool sky)
const KITE := Color("ff3b7d")              # player kite, Blossom hot pink-red
const KITE_LIGHT := Color("ff78a8")        # upper-left cel highlight facet
const KITE_SHADE := Color("c71c57")        # cross-spars & lower cel shade
const KITE_BLUSH := Color("ff9bc0")        # unoutlined cheek blush ovals
const RIBBON := [Color("ff6ab5"), Color("38bfff"), Color("7ce043")]        # 1, 2, 3 pt: pink, blue, green
const RIBBON_HILITE := [Color("ffc7e6"), Color("baefff"), Color("d1ffad")] # candy bow sheen & trail shine
const RIBBON_SHADE := [Color("d43f8e"), Color("188fd4"), Color("4eb024")]  # lower wing fold depth
const RIVAL := Color("221e2b")             # spiky villain dark charcoal-plum
const RIVAL_PANEL := Color("3b274a")       # sculpted angular wing facet
const RIVAL_ACCENT := Color("eb1e84")      # hot-magenta chevron & lightning tail
const TOXIC := Color("b8ff38")             # villain eyes, active gust badge & hit flash tint

# Comic bursts & HUD sticker accents
const SUN := Color("ffe042")               # POW! comic burst & next-gust card highlight
const BURST_PINK := Color("ff5ca8")        # SNIP! comic burst & score sticker fill
const HEART_EMPTY := Color("d6eaf8")       # empty heart fill
const PANEL_BG := Color("1d3254")          # telemetry / subtle dark backing

# Outline weights at the 1920x1080 reference (art direction, section 4).
const LINE_SILHOUETTE := 6.0
const LINE_PARTS := 4.0
const LINE_DETAILS := 3.0


# Shared chunky comic display font (bold geometric sans + playful forward slant, zero binary assets).
static func make_display_font(slant := 0.14) -> Font:
	var sys := SystemFont.new()
	sys.font_names = PackedStringArray(["Arial Black", "Impact", "Segoe UI Black", "Franklin Gothic Heavy", "Arial"])
	sys.font_weight = 900
	sys.oversampling = 2.0
	if slant == 0.0:
		return sys
	var fv := FontVariation.new()
	fv.base_font = sys
	fv.variation_transform = Transform2D(Vector2(1.0, 0.0), Vector2(-slant, 1.0), Vector2.ZERO)
	fv.spacing_glyph = 1
	return fv


# Clean readable UI font for labels/buttons.
static func make_ui_font() -> Font:
	var sys := SystemFont.new()
	sys.font_names = PackedStringArray(["Segoe UI", "Bahnschrift", "Arial"])
	sys.font_weight = 700
	sys.oversampling = 2.0
	return sys


# Crisp monospace font for the F3 DSA telemetry readout.
static func make_mono_font() -> Font:
	var sys := SystemFont.new()
	sys.font_names = PackedStringArray(["Cascadia Mono", "Consolas", "Courier New"])
	sys.font_weight = 600
	sys.oversampling = 2.0
	return sys
