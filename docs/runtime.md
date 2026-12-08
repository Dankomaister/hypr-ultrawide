# Test ultrawide on one Omarchy workspace

**Target environment:** Omarchy 4.6.0 with Hyprland 0.57.2 at `11cbc6c577b84ffb1edf4df3fc5b6128c3ae6947`. A native plugin runs in the compositor process. A failure can end the session and close applications on every workspace. Save your work before the host trial.

A live Omarchy 4.6.0 desktop trial matched the headers, executable and running compositor ABI and passed the native build, geometry, sanitizer and nested tests. After manual loading, `hyprctl -j activeworkspace` reported workspace 91 using `ultrawide`. Reloading the config cleared the temporary rule. The workspace query confirmed that no workspace was using the layout before unloading. Unload returned `ok`, the existing hyprbars plugin stayed loaded and `hyprctl configerrors` returned no errors.

On workspace 91 the tester used a physical mouse to resize horizontally, vertically and diagonally with both Super + right drag and direct border dragging. All six gestures felt smooth and the dividers held their positions on release. The v0.1.0 installation from GitHub through hyprpm also built, installed, enabled and loaded successfully on the 49-inch Omarchy desktop. The tester confirmed automatic distribution, opening and closing after manual resizing, moving clients between workspaces and coexistence with Hyprbars.

On the same desktop, `hyprpm update` found the repository update, built `build/hypr-ultrawide.so` and loaded v0.1.1. Two successive `hyprctl plugin list` queries showed hypr-ultrawide 0.1.1 and Hyprbars 1.0. The update completed without a separate disable/enable step.

The automated nested test used eight Wayland clients, with ultrawide on workspace 1 and Dwindle on workspace 2. It checked actual client rectangles, native keyboard resizing on both axes, reload, floating, fullscreen, groups, swaps, transfers, Dwindle fallback and a second load/unload cycle.

A separate host-backed Wayland virtual-pointer run exercised six native gestures with eight clients, 2-pixel borders and inner gaps of 4. Both Super + right drag and direct left-button border drag produced these measured changes:

| Motion | Client geometry observed before and after release |
| --- | --- |
| 24 logical pixels right | Both windows in column two widened by 24. Both windows in column three narrowed by 24. |
| 18 logical pixels down | The top window in column two grew by 18 and its lower sibling shrank by 18. |
| 24 right and 18 down | Both effects occurred together. Columns one and four retained their rectangles. |

In all six cases the last rectangles during the drag matched the rectangles after release. The pixel measurements above come from the virtual-pointer run.

## 1. Build and verify

Use Bash in a terminal in your Omarchy session. From the repository root:

```bash
python3 tools/check-abi.py && make -B && make test && make sanitize
```

Continue only after all four commands pass. The first reads the headers selected by pkg-config and compares their commit and dependency ABI with both the installed Hyprland executable and the running compositor. The module also checks the loader API version and compares the full ABI hash during initialization. A mismatch calls for matching packages and headers before loading.

### Developer regression tests

Run each command separately from the project root on a Wayland desktop with a rendering backend and Foot. Each run creates a private home, display and IPC directory, maps eight clients and terminates them on exit. Keep the parent compositor's nested window size steady during the tests.

```bash
python3 tests/nested.py
python3 tests/nested.py --pointer
python3 tests/nested.py --monitors
```

- The first run exercises the ordinary window lifecycle, including four directional moves and reversal to the original rectangles. On the same nested desktop the v0.1.0 binary failed the leftward move at a fractional divider. The v0.1.1 binary reached the adjacent tile.
- The pointer run builds a test-only Wayland client with a C compiler, pkg-config, wayland-scanner and libwayland-client. It uses wtype for Super and the bundled MIT-licensed wlr-virtual-pointer protocol for motion and buttons. It checks both signs on each axis, diagonal drags, minimum-size stops, neighbouring and unrelated rectangles, release and recalculation. The protocol and tools are only used by this test.
- The monitor run adds a headless output with a mode of 1800 × 1050, scale 1.25 and origin (−1440, 64). It moves a manually resized workspace there and back, verifies its proportions, exercises monitor fallback on and off, and resizes an independent destination workspace.
- To test a binary upgrade, pass a copy or path to an ABI-matched v0.1.0 module with `python3 tests/nested.py --upgrade-from /path/to/v0.1.0/hypr-ultrawide.so`. The rehearsal copies it into the private directory, opens clients, unloads it, replaces it at the same path and checks v0.1.1 registration, Lua settings and client survival.

These are local compositor tests. The hosted CI jobs cover geometry, sanitizers and native compilation. Transfers between physical monitors remain unverified.

## 2. Back up and inspect the baseline

Keep this terminal open on your normal workspace as a control terminal. The commands below assume **native workspace 91** is unused. It can differ from the workspace numbers shown by Omarchy per monitor.

```bash
plugin=$(realpath build/hypr-ultrawide.so)
hypr_config=${XDG_CONFIG_HOME:-$HOME/.config}/hypr
state_dir=${XDG_STATE_HOME:-$HOME/.local/state}
mkdir -p "$state_dir/hypr-ultrawide"
backup=$(mktemp -d "$state_dir/hypr-ultrawide/trial-XXXXXXXX")
cp -a "$hypr_config/." "$backup/hypr"
# A standalone copy also preserves the content of a symlinked main config.
cp -L "$hypr_config/hyprland.lua" "$backup/main.lua"
if test -d "$state_dir/omarchy/workspace-layouts"; then
    cp -a "$state_dir/omarchy/workspace-layouts" "$backup/workspace-layouts"
fi
hyprctl -j workspaces > "$backup/workspaces.json"
hyprctl -j workspacerules > "$backup/rules.json"
hyprctl -j version > "$backup/version.json"
hyprctl -j monitors > "$backup/monitors.json"
printf 'Backup for recovery: %s\n' "$backup"
hyprctl -j getoption general.layout | jq -r .str
jq '.[] | {id, name, tiledLayout}' "$backup/workspaces.json"
cat "$backup/rules.json"
hyprctl plugin list
hyprpm list
hyprctl configerrors
```

For the Dwindle baseline, verify the global layout and existing ordinary workspaces report `dwindle`, workspace 91 is free, and its selector has no custom rule. Check for saved Omarchy floating modes if you use workspace cycling. Start with a clean config error report and the plugin unloaded. If you have intentionally different workspace modes, use a test login for the all-Dwindle baseline. This trial uses one temporary workspace rule and leaves the global layout alone.

## 3. Load manually and enter workspace 91

These commands load the absolute path from the build. Leave hyprpm enablement and login-time plugin loading out of the trial. A regular login will then start with the original configuration.

```bash
hyprctl plugin load "$plugin"
hyprctl plugin list
hyprctl layouts
hyprctl -j getoption plugin.ultrawide.max_columns
hyprctl configerrors
```

Expect `ok` from load, `hypr-ultrawide` in the plugin list, `ultrawide` among the available layouts and an integer value of 4. Resolve any error before selecting the layout.

```bash
hyprctl -r eval 'hl.workspace_rule({workspace = "91", layout = "ultrawide"})'
hyprctl dispatch 'hl.dsp.focus({workspace = "91"})'
hyprctl -j activeworkspace | jq '{id, tiledLayout}'
hyprctl -j workspaces | jq '.[] | {id, tiledLayout}'
```

Expect `91` and `ultrawide` on the test workspace. Other ordinary workspaces keep Dwindle. The rule exists only in compositor memory. A configuration reload clears this trial rule. The optional reload check below explains how to retain it for that test.

Open the first terminal on 91 before navigating away, so the empty workspace is kept alive. Open ordinary tiled terminals on 91 one at a time. Number them in opening order. For a terminal with an identifiable app ID and title, use e.g. `foot --app-id=uw-trial-1 -T uw-trial-1` and increment the number for each new client. On 91, an existing terminal used to launch another also counts as a tile. To inspect rectangles from the control terminal:

```bash
hyprctl -j clients | jq '[.[] | select(.workspace.id == 91 and (.floating | not)) |
    {class, title, at, size}] | sort_by(.at[0], .at[1])'
hyprctl -j getoption general.resize_on_border
```

The client rectangles exclude native gaps, borders and decorations. Compare shared tile edges with a one-logical-pixel rounding allowance. A single client's visible width can also be limited by an enabled single-window aspect-ratio override.

## 4. Manual acceptance record

Mark each row **pass**, **fail**, or **untested**, and record the monitor mode, scale and relevant before/after rectangles. Start resizing with eight tiled windows and enough room above the configured minima. Use an interior column. For a right-button drag, start inside the tile near the edge or corner being tested and move with Super held. For a direct border drag, use the left button on the resize border with no modifier and `general.resize_on_border` enabled.

| Check | Action and expected observation |
| --- | --- |
| ☐ One to four | Open windows 1–4. Expect one full-width tile, two equal columns, three equal columns, then four equal columns. Earlier columns redistribute on each opening. |
| ☐ Five to eight | Add 5–8. Bottom rows appear under 4, 3, 2 and 1 in that order. The four columns now contain **[1,8] [2,7] [3,6] [4,5]**, top to bottom. |
| ☐ Beyond eight | Add 9 and 10. Expect column counts **[2,2,2,3]** and **[2,2,3,3]**. Close 10 and 9 to restore eight tiles. |
| ☐ Horizontal mouse resize | Super + right-drag the right side of window 2 horizontally. Window 2 and its sibling 7 widen together when dragged right. Windows 3 and 6 narrow by the same amount. The outside columns and all row heights stay fixed. Reverse direction and release. |
| ☐ Vertical mouse resize | Super + right-drag downward from the lower half of window 2. Keep the pointer's x coordinate steady. Window 2 grows taller and 7 shrinks. All widths, the column's outer edges and the row divider in adjacent columns stay fixed. Repeat from the upper half of 7. |
| ☐ Corner mouse resize | From the lower-right corner of 2, drag down and right. Its column widens and its top row grows. Verify the horizontal and vertical effects above happen together. Repeat using the opposite sides of an internal divider. |
| ☐ Direct border resize | Drag an internal side border horizontally, a row border vertically, and a corner diagonally. Expect the same affected neighbours as the modifier drags. A pure edge drag changes one axis only. |
| ☐ Interaction and limits | Make slow, fast and reversing drags. Watch the affected siblings during the drag. The shared boundary should follow the pointer, stop at the feasible minimum and stay put on release. No jump, overlap, flicker or resizing of an unrelated column should occur. |
| ☐ Native keyboard resize | In window 2 run `hyprctl dispatch 'hl.dsp.window.resize({x=50,y=20,relative=true})'`. Its adjoining dividers move on both axes. Previously adjusted unrelated splits stay fixed. |
| ☐ Persistence | Record rectangles after resizing. Change focus, switch away and back and compare. All tiled rectangles should return to the same values. |
| ☐ Open/close after resizing | With eight manually resized tiles, open 9. Column widths remain fixed. Only column four's row heights equalize. Close 9 and check its space is reclaimed. Close down to four, resize a column, then close one more tile. The new three-column layout has equal widths. |
| ☐ Drag to move | Super + left-drag a tile to another occupied slot and release. The dropped tile occupies the selected slot. Its neighbour remains reachable. On a drop back into the same unchanged workspace, unrelated slots and manual splits retain their dimensions. |
| ☐ Directional focus and swap | Use Super + arrows, then Super + Shift + arrows. Focus follows visible neighbours. Swapping exchanges tile occupants while retaining slot dimensions. Check both axes. |
| ☐ Floating and fullscreen | Toggle floating with Super + T, then retile. The grid reclaims space and readmits the tile. Toggle Super + F twice. The window fills the monitor and returns to a tiled rectangle with no stale or missing tile. |
| ☐ Groups | Group a test window, add a second member, switch members, then dissolve the group. One group occupies one tile. After ungrouping, both individual clients are reachable. |
| ☐ Workspace transfer and isolation | Move a client from 91 to an ordinary Dwindle workspace and back. It appears once in its destination. Resize a tile on 91, visit and resize on the Dwindle workspace, then return. The grid on 91 retains its proportions and the other workspace keeps Dwindle. Account for membership changes during transfers. |
| ☐ Monitor transfer | With two real outputs, move a test client to a workspace on the second output and back. Then move workspace 91 between outputs. Check focus, reserved areas, widths and row shares on each scale/origin. Record this as untested with one output. |
| ☐ Equalize | In a focused terminal on 91 run `hyprctl dispatch 'hl.dsp.layout("equalize")'`. All columns and the rows within each column become equal. The members, ordering and other workspaces stay unchanged. Super + Ctrl + E still opens Emojis. |
| ☐ Configuration reload | Follow the optional retained-rule test below. A reload with the same layout selected should preserve manually adjusted proportions. The config error report should remain empty. |
| ☐ Layout switch | Apply the Dwindle rule from rollback below, then reapply the ultrawide rule. The same clients remain visible. Dwindle can move/resize them. Switching back creates a fresh equal grid. |
| ☐ Unload and reload | Roll back, unload and verify the module disappears. Load it again and repeat the workspace-91 selection. There should be one plugin entry, working resize and a fresh grid. Finish with rollback and unload. |

### Optional retained-rule reload check

A config reload re-reads the saved rules. To exercise a reload that **keeps ultrawide selected**, temporarily append the following guarded rule to the end of `hyprland.lua`. Only workspace 91 is selected, and only while this manually loaded module is present. Use the backup from step 2. Do this once, in the control terminal, and avoid concurrent edits to the main config during this check.

```bash
cat >> "$hypr_config/hyprland.lua" <<'LUA'

-- Temporary ultrawide acceptance check
for _, plugin in ipairs(hl.get_loaded_plugins()) do
    if plugin.name == "hypr-ultrawide" then
        hl.workspace_rule({workspace = "91", layout = "ultrawide"})
    end
end
LUA
hyprctl reload
hyprctl configerrors
```

Verify 91 still reports `ultrawide`. Resize a tile, record the client rectangles, run `hyprctl reload` again, wait for animations to settle and compare. The rectangles should match. If the optional block was the only change, restore the original contents with `cat "$backup/main.lua" > "$hypr_config/hyprland.lua"`. If you made other edits, remove only the marked block in your editor. Continue with rollback.

## 5. Roll back and unload

Run the following from the control terminal with the same `plugin` variable. First restore the saved config if you ran the optional retained-rule check.

```bash
hyprctl -r eval 'hl.workspace_rule({workspace = "91", layout = "dwindle"})'
hyprctl -j workspaces | jq '.[] | {id, tiledLayout}'
hyprctl reload
hyprctl configerrors
hyprctl -j workspaces | jq -e 'all(.[]; .tiledLayout != "ultrawide")'
```

Once the last command prints `true`, unload the same path that was loaded:

```bash
hyprctl plugin unload "$plugin"
hyprctl plugin list
hyprctl layouts
hyprctl configerrors
```

Expect `ok`, disappearance of the module and layout, and an empty error report. Check that the surviving test windows can still be resized and moved under Dwindle. Keep the backup until you have finished the trial.

## 6. Recover after a crash or bad configuration

The basic trial makes no persistent layout or load changes. After a compositor crash, a fresh normal login starts without the manually loaded module. If the desktop is inaccessible, switch to a text console with Ctrl + Alt + F3 and log in. A TTY shell has fresh variables. Locate the backup and select the directory printed in step 2:

```bash
state_dir=${XDG_STATE_HOME:-$HOME/.local/state}
hypr_config=${XDG_CONFIG_HOME:-$HOME/.config}/hypr
ls -dt "$state_dir"/hypr-ultrawide/trial-*
# Replace this suffix with the exact backup you selected.
backup="$state_dir/hypr-ultrawide/trial-XXXXXXXX"
diff -u "$backup/main.lua" "$hypr_config/hyprland.lua"
```

If the diff shows only the temporary test block, restore it with `cat "$backup/main.lua" > "$hypr_config/hyprland.lua"`. If there are unrelated changes, remove just the test block. If you previously configured a persistent manual load separately, remove its `hl.plugin.load(...)` line. If you separately enabled hyprpm, remove its plugin enablement before another trial. This procedure itself never enables hyprpm. Preserve other enabled plugins and user rules. The full config and saved workspace-mode backup are available under `$backup` if individual files need comparison.

Validate with `Hyprland --verify-config -c "$hypr_config/hyprland.lua"` before returning to the normal graphical login. If the session is still up, run `hyprctl reload` and `hyprctl configerrors` from a terminal inside it after fixing the config. For a crash report, retain the version and monitor JSON from the backup, the failed checklist row, and relevant entries from `coredumpctl info Hyprland` or `journalctl --user -b`.
