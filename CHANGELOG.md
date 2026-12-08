# Changelog

## v0.1.0 (experimental) — 2026-12-08

Initial prerelease for Hyprland 0.57.2 on Omarchy 4.6.0.

- Added the native `ultrawide` tiled layout with equal-width columns, a configurable four-column default and additional rows filling from right to left.
- Added per-workspace normalized widths and row heights, shared-divider resizing, configurable logical-pixel minima and the `equalize` layout message.
- Integrated native target movement, swaps, groups and the Hyprland fullscreen handler.
- Added hyprpm packaging, Make targets, geometry and sanitizer tests, pinned native build CI, and a disposable nested compositor test.
- Added a one-workspace Omarchy trial with ABI preflight, manual mouse acceptance checks and rollback instructions.

The live workspace 91 trial confirmed manual loading, layout selection and a clean rollback and unload. Horizontal, vertical and corner resizing felt smooth and held on release with both Super + right drag and direct border dragging. The nested compositor tests also passed. Physical monitor transfers and end-to-end hyprpm installation remain unverified. [Runtime acceptance record](docs/runtime.md)
