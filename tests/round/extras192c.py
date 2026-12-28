"""The LYNX extra "Remember drawn plugin window sizes" turned on or off as a user does it (grow192c.py, fxsize192c.py; Linux): Settings (F10) > LYNX extras,
its box found with the page's own search, which frames it, or the FL-exact button above the list. ui-options.txt has to follow."""
import time


def switch(way, on, out, told, until, named, shot, main):
    """the extra's box in Settings (F10) > LYNX extras, found with the page's own search, which frames it; or the FL-exact button above the list"""
    from PIL import Image
    told("windowactivate", "--sync", main); time.sleep(0.5); told("key", "76")  # (F10 by its code: xdotool holds Alt with a function key's name)
    s = until(lambda: named("^Settings"), 15); time.sleep(1.5); s = named("^Settings")
    if not s:
        print("FAIL Settings did not open"); shot("no-settings"); raise SystemExit(2)
    def at(x, y):
        told("mousemove", s[1] + x, s[2] + y); time.sleep(0.4); told("click", 1); time.sleep(1.2)
    at(595, 15)  # (the tab "LYNX extras")
    if way == "exact":
        at(119, 142)
    else:
        at(190, 639); told("type", "--delay", 40, "Remember drawn plugin"); time.sleep(1.5); shot("switch-found")
        page = Image.open(out / "switch-found.png").convert("RGB").crop((s[1], s[2] + 166, s[1] + s[3], s[2] + s[4] - 50))
        lines = [y for y in range(page.height) if sum(1 for x in range(page.width) if page.getpixel((x, y))[0] > 170 and page.getpixel((x, y))[1] < 110) > page.width // 2]
        if not lines:
            print("FAIL the switch is not in Settings > LYNX extras"); raise SystemExit(2)
        at(30, 166 + (lines[0] + lines[-1]) // 2)
    shot(f"switch-{'on' if on else 'off'}")
    told("windowactivate", "--sync", s[0]); time.sleep(0.3); told("key", "alt+F4"); until(lambda: named("^Settings") is None, 10); time.sleep(1.5)
    options = out / "profile/LYNX/ui-options.txt"
    has = options.exists() and "rememberDrawnSizes=0" in options.read_text(encoding="utf-8").split()
    print("ok  " if has != on else "FAIL", "the switch turned", "on" if on else "off", "with", "the FL-exact button" if way == "exact" else "its box", "- ui-options.txt", "has" if has else "has not", "rememberDrawnSizes=0", flush=True)
    if has == on:
        raise SystemExit(1)
