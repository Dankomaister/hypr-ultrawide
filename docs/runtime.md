# Compositor acceptance checks

**Status for 0.1.0 preparation.** The module compiled against Hyprland 0.57.2 on Omarchy 4.6.0. The installed configuration verifier accepted the documented Lua examples. A private compositor launch stopped at Aquamarine backend creation. The build environment exposed no render device and rejected creation of Unix sockets. Plugin registration, live window operations and unloading still require a graphical run.

## Automated nested check

Build with `make`, then run `python3 tests/nested.py` from a Wayland session with Hyprland 0.57.2, foot and an accessible rendering backend. The test creates a short-lived nested display. It uses a fresh home directory, denies access to a seat through its seatd settings, and gives every hyprctl invocation the nested instance's signature and private runtime directory. It exits if it cannot establish that instance. Closing the test terminates the child compositor and test clients.

The test checks native module loading, a non-default configuration value, eight client rectangles, keyboard resizing on both axes, equalization, swap, fullscreen entry and exit, floating and retiling, creating and dissolving a group, workspace transfer, config reload and unloading while clients remain mapped. A success message appears only after these checks finish.

## Manual checks in a disposable graphical session

Use a test login or VM for the remaining checks. Use its terminal for every command in this table. Omarchy's usual mouse bindings and `general.resize_on_border` should be active. A parent compositor can intercept modifier chords sent to a nested window.

| Exercise | Expected observation |
| --- | --- |
| Open ten identifiable windows one at a time | The fifth appears below window four. Windows six through eight complete the second row in reverse column order. Nine and ten start the third row at the right. |
| Drag the right edge of a middle column using Super + right mouse, then drag the border directly | Only the two adjoining columns change width. Every row follows its column. Motion follows the pointer without a jump at release. |
| Drag a horizontal divider, then a corner | Only two neighbouring rows change height. A corner also moves the adjacent column divider. Try all four corner orientations and the fixed workspace perimeter. |
| Drag a tile over a different slot with Super + left mouse | The dragged window occupies the destination slot. Directional focus and swaps follow the new visual positions. |
| Adjust widths and heights, switch workspaces and reload the config | Each workspace recovers its own dimensions. Equalizing one workspace leaves the others alone. |
| Close a row, close an entire column, then reopen windows | Surviving columns retain widths while their count stays fixed. A column-count change equalizes widths. Unaffected stacks retain their row splits. |
| Float and retile, enter and exit fullscreen, then move windows into and out of a group | Native focus remains usable, the remaining grid fills the area, and a group occupies one slot. |
| Use two outputs at different scales and offsets. Move windows and a workspace between them | Transferred clients appear exactly once. Native gaps and panel reservations apply on the receiving output. No window extends onto the adjacent monitor. |
| Change resolution or scale with asymmetric gaps and a reserved panel | Shared edges remain aligned within pixel rounding. Minimum sizes relax when the new work area requires it. |
| Use hyprpm to add, enable, reload, disable and remove | The plugin list, selected layout and remaining clients agree with each step. After rollback, Dwindle can still resize and move all surviving clients. |

Record the running commit and ABI from `Hyprland --version` and `hyprctl version`, the monitor mode and scale, the test result and any config errors. Re-run these checks when changing the supported Hyprland revision.
