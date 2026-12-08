# Changelog

## Unreleased — v0.1.0 experimental

Initial release candidate for Hyprland 0.57.2 on Omarchy 4.6.0.

- Added the native `ultrawide` tiled layout with equal-width columns, a configurable four-column default and additional rows filling from right to left.
- Added per-workspace normalized widths and row heights, shared-divider resizing, configurable logical-pixel minima and the `equalize` layout message.
- Integrated native target movement, swaps, groups and the Hyprland fullscreen handler.
- Added hyprpm packaging, Make targets, geometry and sanitizer tests, pinned native build CI, and a disposable nested compositor test.
- Added a one-workspace Omarchy trial with ABI preflight, manual mouse acceptance checks and rollback instructions.

The nested compositor test and six virtual-pointer resize gestures passed on the target environment. Physical input, smoothness and physical monitor transfers remain open in the [runtime acceptance record](docs/runtime.md). Publication of the v0.1.0 tag and release awaits graphical sign-off.
