class_name Palette
# The only place colours live (docs/specs/art-direction.md, section 2).
# Design inspiration: The Powerpuff Girls - flat candy colours, thick ink lines.

const INK := Color("1e1b1b")          # every outline; never pure black
const WHITE := Color("ffffff")
const KITE := Color("ff3d7f")         # player kite, hot pink-red
const KITE_SHADE := Color("c21f5b")
const RIBBON := [Color("ff8cc6"), Color("4fc3f7"), Color("7ed957")]   # 1, 2, 3 points: pink, blue, green
const RIVAL := Color("2b2525")
const RIVAL_ACCENT := Color("c2187a")
const TOXIC := Color("b6ff3b")
const SKY_TOP := Color("ff9ccf")      # bubblegum
const SKY_MID := Color("d9b8ff")      # lilac
const SKY_LOW := Color("bfe6ff")      # pale blue
const SUN := Color("ffe14d")
const SKYLINE := Color("3b2a5a")
const SKYLINE_FAR := Color("6a4f8f")
const CLOUD := Color("fff4fb")

# Outline weights at the 1920x1080 reference (art direction, section 4).
const LINE_SILHOUETTE := 6.0
const LINE_PARTS := 4.0
const LINE_DETAILS := 3.0
