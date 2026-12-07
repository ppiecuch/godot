# al_gui demo

A Godot 3 project for the `algfx` module (`AlGuiControl` and `GdAlBitmapGfx`; open it with an editor
built with `gdextensions`):

- `mixer.rc`: the mixer panel from the al_gfx project's demo11. It is imported as an
  `AlGuiScript`, opens as text in the Script editor (errors show while you type), and saving
  reimports it.
- `main.tscn`: an `AlGuiControl` showing the `mixer` dialog, a theme picker filled from
  `get_theme_names()`, a pixel-scale box, and an output meter drawn with `GdAlBitmapGfx` into an
  `AlBitmapGfxNode` (`auto_update` off, `mark_dirty()` after drawing).
- File > Quit asks with `alert()`; OK closes the dialog, which is reopened.

Self test (after the editor has imported the project once):

    godot --path . -- --selftest      # prints SELFTEST OK / FAILED, exit code 0 / 1

It clicks Mute and Apply through `_gui_input`, switches through every theme in the build, and
saves a screenshot to `user://selftest.png`.
