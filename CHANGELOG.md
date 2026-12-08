# Changelog

## v0.1.2 (experimental) — 2026-12-08

- Changed the project license from MIT to BSD 3-Clause to match Hyprland. The v0.1.0 and v0.1.1 tags carry the original MIT project license.

## v0.1.1 (experimental)

- Fixed directional movement at fractional dividers. A left or upward move could select the source tile and reach monitor fallback. The layout now uses adjacent slots and the source row's midpoint to choose a neighbour in an uneven stack.
- Added geometry regressions for all four directions, manual splits, minimum-height clamping, offset workspaces and workspace edges.
- Added reproducible nested pointer, two-output and binary-upgrade tests. The native build, Lua settings, keybindings and plugin ABI checks retain their v0.1.0 interfaces.
- Updated the GitHub Actions checkout step to the Node.js 24 runtime.
- Confirmed an in-place upgrade from v0.1.0 on the 49-inch Omarchy desktop. `hyprpm update` built and loaded v0.1.1, and the compositor listed both hypr-ultrawide and Hyprbars after the update. Transfers between physical monitors remain unverified. [Validation and test procedure](docs/runtime.md)

## v0.1.0 (experimental) — 2026-12-08

Initial prerelease for Hyprland 0.57.2 on Omarchy 4.6.0.

- Added the native `ultrawide` tiled layout with equal-width columns, a configurable four-column default and additional rows filling from right to left.
- Added per-workspace normalized widths and row heights, shared-divider resizing, configurable logical-pixel minima and the `equalize` layout message.
- Integrated native target movement, swaps, groups and the Hyprland fullscreen handler.
- Added hyprpm packaging, Make targets, geometry and sanitizer tests, pinned native build CI, and a disposable nested compositor test.
- Added a one-workspace Omarchy trial with ABI preflight, manual mouse acceptance checks and rollback instructions.

The live workspace 91 trial confirmed manual loading, layout selection and a clean rollback and unload. Horizontal, vertical and corner resizing felt smooth and held on release with both Super + right drag and direct border dragging. The nested compositor tests also passed. Subsequent use confirmed installation through hyprpm on the 49-inch monitor. [Runtime acceptance record](docs/runtime.md)
