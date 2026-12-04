# GUI examples

A Godot project (modules/declarative/demos) showing `.gui` components. Open it with the editor built from this repo; `.gui` files open in
the Script tab (with highlighting, live errors and the GUI Preview dock).

| Folder | Contents |
|---|---|
| `ui/components` | `Card` (with an `@children` slot), `InfoRow`, `LabeledSlider` (script with export vars + signal) |
| `ui/alerts` | `AlertBanner`, `ConfirmContent`, `DeleteDialog` (imports the content), `ErrorDialog` |
| `ui/panels` | `SettingsPanel` (tabs), `ProfileCard`, `StatsPanel`, `LoginForm`, `InventoryGrid` |
| `ui/showcases` | `ControlsShowcase`, `Dashboard` (composed from many components), `MainMenu` |

`main.tscn` is a runner: the sidebar switches showcases with `GUI.instance(name)` and opens dialogs with
`GUI.popup(name, params, wrapper_class)`.
