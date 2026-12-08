#!/usr/bin/env python3
"""Exercise the plugin in a newly launched disposable Hyprland instance."""
import json
import os
from pathlib import Path
import signal
import socket
import subprocess
import tempfile
import time

PLUGIN = Path(__file__).resolve().parents[1] / "build/hypr-ultrawide.so"
CONFIG = """
hl.config({
    general = {layout = "dwindle", gaps_in = 0, gaps_out = 0, border_size = 0},
    animations = {enabled = false}, xwayland = {enabled = false},
    layout = {single_window_aspect_ratio = {0, 0}},
})
for _, p in ipairs(hl.get_loaded_plugins()) do
    if p.name == "hypr-ultrawide" then
        hl.workspace_rule({workspace = "1", layout = "ultrawide"})
        hl.config({plugin = {ultrawide = {max_columns = 4, min_column_width = 16, min_row_height = 16}}})
    end
end
"""


def require(value, message):
    if not value:
        raise RuntimeError(message)
    return value


def until(probe, description, server):
    deadline = time.monotonic() + 10
    while time.monotonic() < deadline:
        require(server.poll() is None, "Nested compositor exited")
        if result := probe():
            return result
        time.sleep(0.05)
    raise RuntimeError(f"Timed out waiting for {description}")


def exercise(root, server, env, processes):
    def private_sockets():
        ipc = list(root.glob("hypr/*/.socket.sock"))
        displays = [p for p in root.glob("wayland-*") if p.is_socket()]
        if len(ipc) == len(displays) == 1:
            return ipc[0].parent.name, displays[0].name
        return None

    signature, display = until(private_sockets, "private IPC and Wayland sockets", server)
    client_env = dict(env, HYPRLAND_INSTANCE_SIGNATURE=signature, WAYLAND_DISPLAY=display)

    def ctl(*args):
        return subprocess.check_output(["hyprctl", "-i", signature, *args], env=client_env,
                                       text=True, timeout=5).strip()

    def dispatch(expr):
        result = ctl("dispatch", "hl.dsp." + expr)
        require(result.lower() == "ok", f"Dispatcher returned {result!r} for {expr}")

    def clients():
        return {w["class"]: w for w in json.loads(ctl("-j", "clients")) if w["class"].startswith("uw-test-")}

    def slots():
        return {name: (*w["at"], *w["size"]) for name, w in clients().items()}

    require(ctl("plugin", "load", str(PLUGIN)).lower() == "ok", "Plugin load failed")
    until(lambda: "hypr-ultrawide" in ctl("plugin", "list"), "plugin registration", server)
    until(lambda: json.loads(ctl("-j", "getoption", "plugin.ultrawide.min_column_width")).get("int") == 16,
          "plugin configuration after registration", server)
    config_errors = ctl("configerrors")
    require(not config_errors, f"Nested Lua configuration errors: {config_errors}")

    for i in range(1, 9):
        name = f"uw-test-{i}"
        processes.append(subprocess.Popen(["foot", "--app-id", name, "sleep", "180"],
                                          env=client_env, start_new_session=True,
                                          stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
        until(lambda: name in clients(), name, server)
    initial = slots()
    columns = sorted({x for x, _, _, _ in initial.values()})
    require(len(columns) == 4, f"Expected four columns, got {initial}")
    for col in columns:
        rows = [r for r in initial.values() if r[0] == col]
        require(len(rows) == 2 and abs(rows[0][3] - rows[1][3]) <= 1, "Expected two equal rows")
    require(max(r[2] for r in initial.values()) - min(r[2] for r in initial.values()) <= 1,
            "Unequal initial columns")

    first, last = "uw-test-1", "uw-test-8"
    addr = "address:" + clients()[first]["address"]
    dispatch(f'focus({{window = "{addr}"}})')
    dispatch('window.resize({x = 24, y = 16, relative = true})')
    until(lambda: slots()[first][2] > initial[first][2] and slots()[first][3] > initial[first][3],
          "keyboard resize on both axes", server)
    resized = slots()
    require(resized[last][2] == resized[first][2], "Column siblings must share the resized width")
    require(resized["uw-test-4"] == initial["uw-test-4"], "Unrelated column changed")
    ctl("reload")
    until(lambda: not ctl("configerrors") and slots() == resized,
          "retained proportions after reload", server)
    dispatch('layout("equalize")')
    until(lambda: slots() == initial, "equalization", server)

    dispatch('window.swap({direction = "d"})')
    until(lambda: slots()[first] == initial[last], "vertical swap", server)
    dispatch(f'window.fullscreen({{window = "{addr}", mode = "fullscreen", action = "set"}})')
    until(lambda: clients()[first]["fullscreen"] != 0, "fullscreen", server)
    dispatch(f'window.fullscreen({{window = "{addr}", mode = "fullscreen", action = "unset"}})')
    until(lambda: clients()[first]["fullscreen"] == 0, "fullscreen exit", server)
    dispatch(f'window.float({{window = "{addr}", action = "on"}})')
    until(lambda: clients()[first]["floating"], "floating", server)
    dispatch(f'window.float({{window = "{addr}", action = "off"}})')
    until(lambda: not clients()[first]["floating"], "retiling", server)
    dispatch(f'focus({{window = "{addr}"}})')
    dispatch('group.toggle()')
    until(lambda: clients()[first]["grouped"], "creating a group", server)
    dispatch('group.toggle()')
    until(lambda: not clients()[first]["grouped"], "dissolving the group", server)
    dispatch(f'window.move({{window = "{addr}", workspace = "2", follow = true}})')
    until(lambda: clients()[first]["workspace"]["id"] == 2, "workspace transfer", server)
    require(json.loads(ctl("-j", "activeworkspace"))["tiledLayout"] == "dwindle", "Workspace 2 lost Dwindle")
    dispatch('focus({workspace = "1"})')
    until(lambda: json.loads(ctl("-j", "activeworkspace"))["id"] == 1, "workspace switch", server)
    def layout_is(name):
        return json.loads(ctl("-j", "activeworkspace"))["tiledLayout"] == name

    until(lambda: layout_is("ultrawide"), "workspace-specific layout", server)
    for name in ("dwindle", "ultrawide"):
        ctl("-r", "eval", f'hl.workspace_rule({{workspace = "1", layout = "{name}"}})')
        until(lambda: layout_is(name), f"switch to {name}", server)
    require(ctl("plugin", "unload", str(PLUGIN)).lower() == "ok", "Plugin unload failed")
    until(lambda: "hypr-ultrawide" not in ctl("plugin", "list"), "clean unload", server)
    until(lambda: layout_is("dwindle"), "Dwindle fallback", server)
    require(ctl("plugin", "load", str(PLUGIN)).lower() == "ok", "Plugin reload failed")
    until(lambda: layout_is("ultrawide"), "fresh layout after plugin reload", server)
    require(ctl("plugin", "unload", str(PLUGIN)).lower() == "ok", "Final plugin unload failed")
    until(lambda: layout_is("dwindle"), "final rollback", server)
    require(len(clients()) == 8, "Lost a client on unload")


def main():
    require(PLUGIN.is_file(), "Build the plugin with make first")
    parent = Path(os.environ["XDG_RUNTIME_DIR"]) / os.environ["WAYLAND_DISPLAY"]
    require(parent.is_absolute() and parent.is_socket(), "Run from a Wayland session")
    with tempfile.TemporaryDirectory(prefix="uw-", dir="/tmp") as tmp:
        root = Path(tmp)
        # No fallback to a pre-existing runtime directory or IPC instance.
        with socket.socket(socket.AF_UNIX) as probe:
            probe.bind(str(root / "probe"))
        home = root / "home"
        home.mkdir()
        config = home / "nested.lua"
        config.write_text(CONFIG)
        env = {
            "PATH": os.environ["PATH"], "USER": os.environ["USER"], "LANG": "C.UTF-8",
            "HOME": str(home), "XDG_RUNTIME_DIR": tmp, "WAYLAND_DISPLAY": str(parent),
            "AQ_DRM_DEVICES": "/dev/null", "LIBSEAT_BACKEND": "seatd",
            "SEATD_SOCK": str(root / "no-seat"), "DBUS_SESSION_BUS_ADDRESS": f"unix:path={root}/no-bus",
            "HYPRLAND_NO_SD_NOTIFY": "1", "HYPRLAND_NO_CRASHREPORTER": "1",
        }
        processes = []
        log_path = root / "nested.log"
        with log_path.open("w") as log:
            server = subprocess.Popen(["Hyprland", "-c", str(config)], env=env, cwd=home,
                                      stdout=log, stderr=log, start_new_session=True)
            processes.append(server)
            try:
                exercise(root, server, env, processes)
            except Exception:
                print(log_path.read_text()[-4000:])
                raise
            finally:
                for p in reversed(processes):
                    if p.poll() is None:
                        os.killpg(p.pid, signal.SIGTERM)
                        try:
                            p.wait(timeout=3)
                        except subprocess.TimeoutExpired:
                            os.killpg(p.pid, signal.SIGKILL)
                            p.wait()
    print("Nested compositor checks passed")


if __name__ == "__main__":
    try:
        main()
    except (KeyError, OSError, RuntimeError, subprocess.SubprocessError) as err:
        raise SystemExit(f"Nested check could not complete: {err}") from err
