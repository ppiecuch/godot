# Renders example VGamePadDesign buttons to PNG files.
#
#   bin/godot.osx.opt.tools.arm64 --no-window -s \
#       modules/gdextensions/submodules/vgamepaddesign/tools/make_examples.gd \
#       [--out=<dir>] [--size=<px>] [--debug=<flags>] [--glyphs=A,LB,START] [--effects=printed,bevel] [--styles=glass]
#
# --debug: VGamePadDesign.debug_draw flags (1 label box, 2 centre, 4 grid, 8 face; 15 = all).
# Long labels make pill-shaped buttons, so a sheet column is as wide as its widest button.
#
# Writes into <dir> (default: user://vgamepad_examples):
#   <style>_<effect>_<glyph>[_pressed].png  one file per button
#   sheet.png                                every style x effect x glyph, normal + pressed
#   joy_<device>.png                         face/shoulder/menu buttons as each pad family labels them
extends SceneTree

const GLYPHS = ["A", "B", "C", "D", "X", "Y", "#cross", "#circle", "#square", "#triangle",
		"LB", "RT", "ZL", "START", "SELECT", "#up", "#left", "#menu", "#plus", "Jump"]
const STYLES = {"metal": VGamePadDesign.BUTTON_STYLE_1, "glass": VGamePadDesign.BUTTON_STYLE_2}
const EFFECTS = {"engraved": VGamePadDesign.GLYPH_ENGRAVED, "embossed": VGamePadDesign.GLYPH_EMBOSSED,
		"printed": VGamePadDesign.GLYPH_PRINTED, "bevel": VGamePadDesign.GLYPH_BEVEL, "neon": VGamePadDesign.GLYPH_NEON,
		"gold": VGamePadDesign.GLYPH_GOLD, "carved": VGamePadDesign.GLYPH_CARVED, "outline": VGamePadDesign.GLYPH_OUTLINE}
const DEVICES = ["xbox", "playstation", "switch", "steamdeck"]
const JOY_BUTTONS = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 12, 13, 14, 15]
const BACKGROUND = Color(0.18, 0.2, 0.24)


func _init():
	var out = "user://vgamepad_examples"
	var size = 128
	var debug = 0
	var glyphs = GLYPHS
	var styles = STYLES.keys()
	var effects = EFFECTS.keys()
	for arg in OS.get_cmdline_args():
		if arg.begins_with("--out="):
			out = arg.substr(6)
		elif arg.begins_with("--size="):
			size = int(arg.substr(7))
		elif arg.begins_with("--debug="):
			debug = int(arg.substr(8))
		elif arg.begins_with("--glyphs="):
			glyphs = Array(arg.substr(9).split(","))
		elif arg.begins_with("--styles="):
			styles = Array(arg.substr(9).split(","))
		elif arg.begins_with("--effects="):
			effects = Array(arg.substr(10).split(","))
	var dir = Directory.new()
	if dir.make_dir_recursive(out) != OK and not dir.dir_exists(out):
		printerr("cannot create ", out)
		quit(1)
		return

	var design = VGamePadDesign.new()
	design.debug_draw = debug
	# column offsets: each column is as wide as the glyph's widest button (pills are wider than tall)
	var columns = []
	var sheet_w = 0
	for g in glyphs:
		var w = 0
		for style_name in styles:
			w = max(w, design.get_button_width(g, STYLES[style_name], size))
		columns.append(sheet_w)
		sheet_w += w
	var rows = styles.size() * effects.size() * 2
	var sheet = Image.new()
	sheet.create(sheet_w, size * rows, false, Image.FORMAT_RGBA8)
	sheet.fill(BACKGROUND)
	var row = 0
	var files = 0
	for style_name in styles:
		for effect_name in effects:
			design.glyph_effect = EFFECTS[effect_name]
			for pressed in [false, true]:
				for i in glyphs.size():
					var img = design.make_button_image(glyphs[i], STYLES[style_name], pressed, size)
					sheet.blend_rect(img, Rect2(Vector2(), img.get_size()), Vector2(columns[i], row * size))
					var name = "%s_%s_%s%s.png" % [style_name, effect_name, _file_name(glyphs[i]), "_pressed" if pressed else ""]
					img.save_png(out.plus_file(name))
					files += 1
				row += 1
	sheet.save_png(out.plus_file("sheet.png"))

	# Device-aware: the same joypad buttons as each pad family labels them.
	design.glyph_effect = VGamePadDesign.GLYPH_PRINTED
	for device in DEVICES:
		var images = []
		var strip_w = 0
		for b in JOY_BUTTONS:
			var img = design.make_button_image(design.get_joy_glyph(b, device), VGamePadDesign.BUTTON_STYLE_2, false, size)
			images.append(img)
			strip_w += img.get_width()
		var strip = Image.new()
		strip.create(strip_w, size, false, Image.FORMAT_RGBA8)
		strip.fill(BACKGROUND)
		var x = 0
		for img in images:
			strip.blend_rect(img, Rect2(Vector2(), img.get_size()), Vector2(x, 0))
			x += img.get_width()
		strip.save_png(out.plus_file("joy_%s.png" % device))

	print("vgamepad examples: %d buttons + sheet.png + %d joy strips in %s" % [files, DEVICES.size(), ProjectSettings.globalize_path(out)])
	quit()


func _file_name(glyph):
	return glyph.replace("#", "sym_").replace(" ", "_").to_lower()
