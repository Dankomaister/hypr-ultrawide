# hypr-ultrawide

A native Hyprland tiling layout for wide monitors. Open three terminals and each gets one third of the workspace. Open a fifth with the default four-column limit and it shares the rightmost column. Drag a divider to give a browser more width or a terminal more height.

**v0.1.1 is experimental.** The supported environment is Omarchy 4.6.0 with Hyprland 0.57.2 at upstream commit `11cbc6c577b84ffb1edf4df3fc5b6128c3ae6947`. This maintenance version fixes directional moves at fractional tile boundaries. The original release was installed through hyprpm and tested on a 49-inch ultrawide alongside Hyprbars. [One-workspace test and recovery guide](docs/runtime.md) · [Changelog](CHANGELOG.md)

## How windows are placed

![One through eight windows, numbered in opening order. New windows are highlighted.](docs/distribution.svg)

Dwindle divides an existing tile at each split. On a wide screen, splitting one of two equal tiles can produce widths of 50%, 25% and 25%. Ultrawide gives all three columns equal width. The fourth window creates a fourth column. Further windows start below existing windows, filling each new row from right to left. At nine windows the column heights in window counts are **2, 2, 2, 3**. At ten they are **2, 2, 3, 3**.

Closing a window expands the remaining tiles to fill the space. If another column must donate a window to keep that distribution, its bottom window moves. Surviving windows retain their order within each column. Each workspace has its own grid.

## Resizing and moving

![Before and after a corner resize. The third column widens, its top window grows taller, and the first two columns keep their dimensions.](docs/resize.svg)

| Input | Effect |
| --- | --- |
| Super + right drag | Moves the shared dividers at the grabbed corner. A left or right divider resizes both adjoining columns, including every row in them. |
| Drag a border | Moves the corresponding divider when `general.resize_on_border` is enabled. A top or bottom divider affects two rows within one column. |
| Native keyboard resize | Uses the right or bottom divider where available, then the left or top at the workspace edge. Positive size deltas grow the focused tile. |
| Super + left drag | Hyprland manages the drag and group drop. A tile dropped over a slot takes that slot. |
| Directional move or swap | Exchanges positions with a neighbouring tile. The slot keeps its dimensions. Native focus, workspace and monitor dispatchers still apply. |
| Float, fullscreen, group | Floating windows leave the grid. Hyprland supplies fullscreen geometry and represents a group as one tile. |
| `equalize` or `reset` | Restores equal widths and equal heights within each column on the receiving workspace. |

The mouse bindings above are Omarchy defaults. Omarchy also provides Super + arrows for focus and Super + Shift + arrows for swaps. The plugin installs no bindings. To try a relative keyboard resize or equalize the current layout from a terminal:

```sh
hyprctl dispatch 'hl.dsp.window.resize({ x = 80, y = 0, relative = true })'
hyprctl dispatch 'hl.dsp.layout("equalize")'
```

## Install with hyprpm

Use the Hyprland supplied by your distribution. The build needs its matching development headers, GCC with C++26 support, GNU Make and pkg-config. On Omarchy, use the normal Omarchy update path for compositor updates. The plugin has no third-party layout dependencies.

```sh
hyprpm add https://github.com/Dankomaister/hypr-ultrawide
hyprpm enable hypr-ultrawide
hyprpm reload
```

Check `hyprpm list` for enablement and `hyprctl plugin list` for the module loaded in the current compositor. If hyprpm reports missing or stale headers, run `hyprpm update` and retry. Both enabling and reloading can load native code into the current session. For an initial trial, use the disposable session test below.

To restore enabled plugins at login, add this to `~/.config/hypr/autostart.lua` if your setup does not already run `hyprpm reload`:

```lua
hl.on("hyprland.start", function()
    hl.exec_cmd("hyprpm reload")
end)
```

### Select the layout

For a temporary trial, follow the [workspace 91 procedure](docs/runtime.md). To persist the selection on **workspace 2 only**, put this in your user `~/.config/hypr/looknfeel.lua`. The selector is the native Hyprland workspace ID. Omarchy may assign different IDs to the numbered workspaces on each monitor. See `hyprctl workspaces` for their IDs.

```lua
hl.workspace_rule({ workspace = "2", layout = "ultrawide" })
```

For a **global default**, use this instead. A workspace-specific layout rule takes precedence. Omarchy's built-in layout cycling shortcut can apply its own workspace rules.

```lua
hl.config({ general = { layout = "ultrawide", resize_on_border = true } })
```

One tile receives the full work area. If you have enabled Omarchy's single-window aspect-ratio override and want the client to use that entire tile, disable the override in your look-and-feel configuration:

```lua
hl.config({ layout = { single_window_aspect_ratio = { 0, 0 } } })
```

### Configure proportions

| Setting under `plugin.ultrawide` | Default | Meaning |
| --- | ---: | --- |
| `max_columns` | 4 | Maximum columns. One gives a single vertical stack. |
| `min_column_width` | 320 | Smallest column allocation in logical pixels, before client insets. |
| `min_row_height` | 180 | Smallest row allocation in logical pixels, before client insets. |

All three settings take positive integers. The defaults need no configuration. To customize them, use this block in `looknfeel.lua`. The guard allows the same file to load at startup before hyprpm has registered the plugin settings. Hyprland reloads the config after plugin registration.

```lua
for _, plugin in ipairs(hl.get_loaded_plugins()) do
    if plugin.name == "hypr-ultrawide" then
        hl.config({ plugin = { ultrawide = {
            max_columns = 4,
            min_column_width = 320,
            min_row_height = 180,
        } } })
    end
end
```

Changing the actual column count resets widths. Adding or removing a row equalizes only the columns whose membership changes. Moving a divider changes the two adjoining allocations and keeps other visible dividers fixed. An ordinary recalculation retains the proportions. Smaller work areas clamp displayed allocations to the feasible minimum. If the area cannot accommodate all minima, the constrained axis uses equal shares.

### Bind equalize

Omarchy 4.6 uses **Super + Ctrl + E** for the emoji picker. The 4.6.0 test host had **Super + Ctrl + U** free. Check your current bindings before adding the optional line below to `~/.config/hypr/bindings.lua`. An empty result means the chord was free in the queried keymap. The terminal command works without a binding.

```sh
hyprctl -j binds | jq '.[] | select(.modmask == 68 and ((.key | ascii_downcase) == "u" or .keycode == 30))'
hyprctl dispatch 'hl.dsp.layout("equalize")'
```

```lua
hl.bind("SUPER + CTRL + U", hl.dsp.layout("equalize"))
```

## Manual build and installation

```sh
git clone https://github.com/Dankomaister/hypr-ultrawide
cd hypr-ultrawide
make
make test
```

The native artifact is `build/hypr-ultrawide.so`. To install your own build, copy it to a persistent path:

```sh
install -Dm755 build/hypr-ultrawide.so "$HOME/.local/lib/hyprland/hypr-ultrawide.so"
```

For a session using that manual installation, add this line to the user Lua configuration. Choose one loader for the module, either this line or hyprpm.

```lua
hl.plugin.load(os.getenv("HOME") .. "/.local/lib/hyprland/hypr-ultrawide.so")
```

### Updates and rollback

For an existing, enabled hyprpm installation tracking the official repository, run these commands from your Omarchy session. The update checks all installed plugin repositories. Inspect the running module's version afterwards.

```sh
hyprpm update && hyprctl plugin list
```

If the running `hypr-ultrawide` still reports `0.1.0`, reload that plugin individually and verify it reports `0.1.1`.

```sh
hyprpm disable hypr-ultrawide && hyprpm enable hypr-ultrawide && hyprctl plugin list
```

Hyprpm 0.57.2's ordinary reload skips an already-loaded enabled module. Your Lua settings, workspace rules and bindings carry forward. Reloading a native layout creates fresh in-memory proportions. [Hyprpm load-state implementation](https://github.com/hyprwm/Hyprland/blob/v0.57.2/hyprpm/src/core/PluginManager.cpp)

After an Omarchy update, check `Hyprland --version` and `hyprctl version`. Native plugins use the running compositor's C++ ABI. The supported version is 0.57.2. For a different release, use a plugin revision targeting that release. For matching package or dependency updates, run `hyprpm update` and `hyprpm reload` once the session runs the updated compositor. For manual installs, unload the old module first, then run `make clean && make` and repeat the installation. The loader API version and the full compositor/header ABI hash are checked.

To roll back:

1. Restore `dwindle` in the global selection and any workspace rules that selected `ultrawide`. Remove the optional plugin settings, equalize binding and any manual load line. Reload your configuration and check `hyprctl configerrors`.
2. For hyprpm, run the commands below. Keep a shared login-time `hyprpm reload` if you use other plugins.
3. For a manual install, check `hyprctl plugin list`. If it is still loaded, run `hyprctl plugin unload "$HOME/.local/lib/hyprland/hypr-ultrawide.so"` before removing that file.

```sh
hyprpm disable hypr-ultrawide
hyprpm reload
hyprpm remove https://github.com/Dankomaister/hypr-ultrawide
```

## Build, tests and validation

```sh
make                 # Native shared object, GCC and matching Hyprland headers
make test            # Standalone C++20 geometry suite
make sanitize        # AddressSanitizer and UndefinedBehaviorSanitizer
python3 tests/nested.py  # Separate nested Hyprland, requires Wayland, a usable graphics backend and foot
python3 tests/nested.py --pointer    # Native Super + right drag and direct border drag
python3 tests/nested.py --monitors   # Add a second virtual output at a different scale and origin
make clean
```

| Check | Validation |
| --- | --- |
| Native build | Compiled with GCC 16.2.1, warnings treated as errors, against Omarchy's Hyprland 0.57.2 headers. |
| Geometry | Passed deterministic cases and 20,000 seeded mutations under GCC and Clang. Coverage includes empty workspaces, a 2,049-window stress case, fractional scales, offset and negative origins, reserved work areas, extreme resizes, swaps, transfers and repeated calculations. Six monitor modes from 1920 × 1080 to 7680 × 2160 are tested. |
| Sanitizers | AddressSanitizer and UndefinedBehaviorSanitizer passed for the geometry suite. LeakSanitizer process inspection was unavailable in the initial build environment. |
| Lua | Native layout selection, dispatchers and binding examples were checked with the installed configuration parser. The nested test also read back a non-default plugin setting after registration. |
| Nested compositor | Verified native loading, workspace-specific selection, eight-window geometry, keyboard resize, equalize, swaps, groups, fullscreen, floating, workspace transfer, config reload, layout switching and unloading/reloading. Six virtual-pointer gestures also produced the expected changes in client rectangles. |
| Live Omarchy desktop (v0.1.0) | Installation and compilation from GitHub with hyprpm, enabling, loading, layout selection and automatic distribution passed. Horizontal, vertical and corner dragging, opening and closing after resizing, workspace transfers and coexistence with Hyprbars were verified on a 49-inch monitor. |
| Live upgrade to v0.1.1 | On the same desktop, `hyprpm update` rebuilt and loaded the plugin. Two successive compositor queries listed hypr-ultrawide 0.1.1 alongside Hyprbars 1.0. |
| CI | Workflow supplied for GCC and Clang geometry tests, sanitizers and a native build using the exact upstream Hyprland revision. |

The v0.1.1 nested tests cover directional moves, mouse drags in both directions, minimum sizes, config reloads, virtual output transfers and replacement of a v0.1.0 module. Transfers between physical monitors remain unverified. [Developer test instructions and runtime acceptance checks](docs/runtime.md)

### Design and limitations

- `src/geometry.cpp` stores ordered tile IDs and normalized divider positions. One geometry engine instance belongs to each native layout space. Monitor size and position are inputs to each calculation. Switching away from this layout, destroying a workspace or unloading the plugin discards that instance's proportions.
- `src/plugin.cpp` implements `ITiledAlgorithm`, registers a factory with `addTiledAlgo`, and registers typed configuration values. It holds weak references to window or group targets. Core input handling supplies drag deltas. Core target geometry applies borders, inner gaps, decorations and fullscreen state. [Hyprland tiled layouts](https://github.com/hyprwm/Hyprland/tree/v0.57.2/src/layout/algorithm/tiled) · [Native target geometry](https://github.com/hyprwm/Hyprland/blob/v0.57.2/src/layout/target/WindowTarget.cpp)
- Outer gaps and panel reservations are already included in the native work area. Shared tile edges are rounded together. Some columns or rows can differ by one logical pixel. At densities beyond one drawable pixel per tile, or when decoration insets exceed a tile, individual clients have physical rendering limits.
- A workspace edge has no adjoining tile on its outside. Drag an interior divider to resize. If every tile is at the effective minimum, reduce the minimum or the column count to obtain resizing room.

### Troubleshooting

| Symptom | Check |
| --- | --- |
| Dwindle appears after selection | Check `hyprctl plugin list`, `hyprctl configerrors` and workspace-specific layout rules. A saved Omarchy layout can override the default. |
| Unknown plugin setting at login | Use the guarded settings block. Confirm the settings are under `plugin.ultrawide` and the loaded module name is `hypr-ultrawide`. |
| ABI mismatch or missing headers | Compare the running version, `Hyprland --version` and `pkg-config --modversion hyprland`. Rebuild against matching headers. |
| A border drag has no effect | Enable `general.resize_on_border`, use an interior edge and check the configured minima. |
| Super + Ctrl + E opens emojis | This is the Omarchy default. Use the equalize command or the optional Super + Ctrl + U binding. |

## License

hypr-ultrawide uses the BSD 3-Clause License. Binary distributions must include both the project's license notice and Hyprland's notice for inline code compiled from its headers. [Project license](LICENSE) · [Hyprland notice](LICENSES/Hyprland-BSD-3-Clause.txt)

The virtual-pointer protocol used by the tests carries its own MIT notice. [Protocol license](tests/pointer/wlr-virtual-pointer-unstable-v1.xml)
