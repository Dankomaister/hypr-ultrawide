"""Pointer acceptance checks for the private session created by nested.py."""
import json
import math
import select
import subprocess
import time

CONFIG = """
hl.config({general = {resize_on_border = true, border_size = 2, gaps_in = 4}})
hl.bind("SUPER + mouse:273", hl.dsp.window.resize(), {mouse = true})
"""


def exercise(env, processes, helper, ctl, dispatch, slots, wait):
    mon, = json.loads(ctl("-j", "monitors"))
    width, height = (round(mon[key] / mon["scale"]) for key in ("width", "height"))
    initial = slots()
    target = "uw-test-2"
    pointer = subprocess.Popen([helper], env=env, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                               text=True, start_new_session=True)
    processes.append(pointer)

    def send(command):
        pointer.stdin.write(command + "\n")
        pointer.stdin.flush()
        if not select.select([pointer.stdout], [], [], 5)[0] or pointer.stdout.readline().strip() != "ok":
            raise RuntimeError(f"Virtual pointer did not acknowledge {command}")
        time.sleep(0.06)  # Deliver distinct input frames through native drag throttling.

    def check_drag(button, dx, dy, limit=False):
        before = slots()
        x, y, w, h = before[target]
        if button == 273:
            start = (x + w - 12, y + h - 12)
        else:
            start = (x + w + 1 if dx else x + w // 2, y + h + 1 if dy else y + h // 2)
        send(f"abs {start[0]} {start[1]} {width} {height}")
        if button == 273:
            keyboard = subprocess.Popen(["wtype", "-M", "logo", "-s", "1100", "-m", "logo"],
                                        env=env, start_new_session=True)
            processes.append(keyboard)
            time.sleep(0.12)
        send(f"button {button} 1")
        if limit:
            send(f"rel {dx} {dy}")
        else:
            for _ in range(3):
                send(f"rel {dx // 3} {dy // 3}")

        if limit:
            # Convert from allocated tile sizes to native client sizes using
            # the decoration and gap insets measured in the equal grid.
            pixel = lambda v: math.floor(v + 0.5)
            tile_w = pixel(width / 2) - pixel(width / 4)
            tile_h = pixel(height / 2)
            dw = 128 - tile_w
            dh = 96 - tile_h
        else:
            dw, dh = dx, dy

        def drag_result():
            observed = slots()
            mx, my = observed[target][2] - w, observed[target][3] - h
            # A fractional boundary can round either way. All siblings and
            # untouched axes must still match the measured movement exactly.
            if abs(mx - dw) > (1 if dx else 0) or abs(my - dh) > (1 if dy else 0):
                return None
            expected = before.copy()
            expected[target] = (x, y, w + mx, h + my)
            bx, by, bw, bh = before["uw-test-7"]
            expected["uw-test-7"] = (bx, by + my, bw + mx, bh - my)
            for name in ("uw-test-3", "uw-test-6"):
                bx, by, bw, bh = before[name]
                expected[name] = (bx + mx, by, bw - mx, bh)
            return observed if observed == expected else None

        label = f"button {button} motion ({dx}, {dy})"
        try:
            during = wait(drag_result, label + " during drag")
        except RuntimeError as err:
            raise RuntimeError(f"{err}: expected delta {(dw, dh)}, before {before}, observed {slots()}") from err
        if limit:
            send("rel -12 -12")  # Further pressure at the minimum cannot move another divider.
        send(f"button {button} 0")
        if button == 273 and keyboard.wait(timeout=5) != 0:
            raise RuntimeError("Virtual keyboard failed")
        if slots() != during:
            raise RuntimeError(f"Client rectangles shifted at release: {label}")
        if ctl("reload") != "ok" or ctl("configerrors") or slots() != during:
            raise RuntimeError(f"Client rectangles changed on reload: {label}")

    for button in (273, 272):
        for dx, dy in ((24, 0), (0, 18), (24, 18)):
            check_drag(button, dx, dy)
            check_drag(button, -dx, -dy)
        dispatch('layout("equalize")')
        wait(lambda: slots() == initial, "equal starting point for the minimum test")
        check_drag(button, -width, -height, limit=True)
        dispatch('layout("equalize")')
        wait(lambda: slots() == initial, "restoring the equal grid after reaching the minima")
    pointer.stdin.close()
    if pointer.wait(timeout=5) != 0:
        raise RuntimeError("Virtual pointer failed")
