# Renders example VGamePadDesign buttons to PNG files.
#
#   bin/godot.osx.opt.tools.arm64 --no-window -s \
#       modules/gdextensions/submodules/vgamepaddesign/tools/make_examples.gd \
#       [--out=<dir>] [--size=<px>]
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


func _init():
	var out = "user://vgamepad_examples"
	var size = 128
	for arg in OS.get_cmdline_args():
		if arg.begins_with("--out="):
			out = arg.substr(6)
		elif arg.begins_with("--size="):
			size = int(arg.substr(7))
	var dir = Directory.new()
	if dir.make_dir_recursive(out) != OK and not dir.dir_exists(out):
		printerr("cannot create ", out)
		quit(1)
		return

	var design = VGamePadDesign.new()
	var rows = STYLES.size() * EFFECTS.size() * 2
	var sheet = Image.new()
	sheet.create(size * GLYPHS.size(), size * rows, false, Image.FORMAT_RGBA8)
	sheet.fill(Color(0.18, 0.2, 0.24))
	var row = 0
	var files = 0
	for style_name in STYLES:
		for effect_name in EFFECTS:
			design.glyph_effect = EFFECTS[effect_name]
			for pressed in [false, true]:
				for i in GLYPHS.size():
					var img = design.make_button_image(GLYPHS[i], STYLES[style_name], pressed, size)
					sheet.blend_rect(img, Rect2(Vector2(), img.get_size()), Vector2(i * size, row * size))
					var name = "%s_%s_%s%s.png" % [style_name, effect_name, _file_name(GLYPHS[i]), "_pressed" if pressed else ""]
					img.save_png(out.plus_file(name))
					files += 1
				row += 1
	sheet.save_png(out.plus_file("sheet.png"))

	# Device-aware: the same joypad buttons as each pad family labels them.
	design.glyph_effect = VGamePadDesign.GLYPH_PRINTED
	for device in DEVICES:
		var strip = Image.new()
		strip.create(size * JOY_BUTTONS.size(), size, false, Image.FORMAT_RGBA8)
		strip.fill(Color(0.18, 0.2, 0.24))
		for i in JOY_BUTTONS.size():
			var glyph = design.get_joy_glyph(JOY_BUTTONS[i], device)
			var img = design.make_button_image(glyph, VGamePadDesign.BUTTON_STYLE_2, false, size)
			strip.blend_rect(img, Rect2(Vector2(), img.get_size()), Vector2(i * size, 0))
		strip.save_png(out.plus_file("joy_%s.png" % device))

	print("vgamepad examples: %d buttons + sheet.png + %d joy strips in %s" % [files, DEVICES.size(), ProjectSettings.globalize_path(out)])
	quit()


func _file_name(glyph):
	return glyph.replace("#", "sym_").to_lower()
