"""Cross-output tests inside the disposable nested compositor."""
import json


def exercise(config, ctl, dispatch, clients, slots, wait):
    def monitors():
        return json.loads(ctl("-j", "monitors"))

    primary, = monitors()
    reply = ctl("output", "create", "headless")
    if reply != "ok":
        raise RuntimeError(f"Nested headless output creation failed: {reply}")
    wait(lambda: len(monitors()) == 2, "second virtual output")
    secondary, = [m for m in monitors() if m["id"] != primary["id"]]
    with config.open("a") as out:
        out.write(f'\nhl.monitor({{output={json.dumps(secondary["name"])}, mode="1800x1050@60", '
                  'position="-1440x64", scale=1.25})\n')
        out.write('hl.config({binds={window_direction_monitor_fallback=true}})\n')
    ctl("reload")
    if errors := ctl("configerrors"):
        raise RuntimeError(errors)
    def secondary_configured():
        return next((m for m in monitors() if m["id"] == secondary["id"]
                     and (m["x"], m["y"], m["width"], m["height"], m["scale"])
                     == (-1440, 64, 1800, 1050, 1.25)), None)

    secondary = wait(secondary_configured, "scaled 1800x1050 virtual output at -1440,64")
    primary, = [m for m in monitors() if m["id"] != secondary["id"]]
    first = "uw-test-1"
    addr = "address:" + clients()[first]["address"]
    dispatch(f'focus({{window="{addr}"}})')
    equal = slots()
    dispatch('window.resize({x=41,y=23,relative=true})')
    wait(lambda: slots() != equal, "manual splits on the primary output")
    before = slots()
    dispatch(f'workspace.move({{workspace="1",monitor="{secondary["name"]}"}})')
    wait(lambda: all(w["monitor"] == secondary["id"] for w in clients().values()), "workspace on scaled output")
    def scaled_boxes():
        sx = (secondary["width"] / secondary["scale"]) / (primary["width"] / primary["scale"])
        sy = (secondary["height"] / secondary["scale"]) / (primary["height"] / primary["scale"])
        for name, (x, y, w, h) in slots().items():
            bx, by, bw, bh = before[name]
            expected = (secondary["x"] + (bx - primary["x"]) * sx,
                        secondary["y"] + (by - primary["y"]) * sy, bw * sx, bh * sy)
            if any(abs(a - b) > 2 for a, b in zip((x, y, w, h), expected)):
                return False
        return True

    wait(scaled_boxes, "normalized splits on the scaled output")
    dispatch(f'workspace.move({{workspace="1",monitor="{primary["name"]}"}})')
    wait(lambda: slots() == before, "restoring every rectangle on the original output")

    # The focused window moves within the grid before native monitor fallback applies.
    def move(direction):
        dispatch(f'window.move({{window="{addr}",direction="{direction}"}})')

    for direction, other in (("r", 2), ("d", 7), ("l", 8), ("u", 1)):
        move(direction)
        wait(lambda: slots()[first] == before[f"uw-test-{other}"], f"move {direction} inside the grid")
    ctl("-r", "eval", 'hl.config({binds={window_direction_monitor_fallback=false}})')
    at_edge = slots()
    move("l")
    if slots() != at_edge or clients()[first]["monitor"] != primary["id"]:
        raise RuntimeError("Crossed the workspace edge with monitor fallback disabled")
    ctl("-r", "eval", 'hl.config({binds={window_direction_monitor_fallback=true}})')
    move("l")
    wait(lambda: clients()[first]["monitor"] == secondary["id"], "moving left across the output boundary")
    ws = clients()[first]["workspace"]["id"]
    ctl("-r", "eval", f'hl.workspace_rule({{workspace="{ws}",layout="ultrawide"}})')
    other = "uw-test-5"
    other_addr = "address:" + clients()[other]["address"]
    dispatch(f'window.move({{window="{other_addr}",workspace="{ws}"}})')
    wait(lambda: clients()[other]["monitor"] == secondary["id"], "second tile on destination workspace")
    remaining = slots()
    dispatch(f'focus({{window="{addr}"}})')
    dispatch('window.resize({x=24,y=18,relative=true})')
    wait(lambda: slots()[first][2] != remaining[first][2], "resizing the destination grid")
    resized = slots()
    if any(resized[name] != box for name, box in remaining.items() if name not in (first, other)):
        raise RuntimeError("Resizing on another workspace changed the source grid")
    for window in (addr, other_addr):
        dispatch(f'window.move({{window="{window}",workspace="1"}})')
    wait(lambda: all(w["monitor"] == primary["id"] for w in clients().values()), "transfer back to workspace 1")
