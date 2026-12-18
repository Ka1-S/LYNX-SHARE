#!/usr/bin/env python3
# Writes docs/remote/LYNX-SHARE.touchosc (round 190zz-C): an example TouchOSC layout for LYNX SHARE's OSC endpoint
# (docs/REMOTE_OSC.md). The file is TouchOSC's classic (Mk1) layout format — a zip with index.xml, version 17, names and
# OSC addresses base64-encoded — which the current TouchOSC also opens. Two pages for an iPad in landscape:
#   Mixer:   Play / Stop / Record, tempo - / +, the playing / recording lights, Master + inserts 1-8 (name, pan,
#            fader, mute, solo; the names and values come back from LYNX as feedback)
#   Channel: the selected channel (name, fader, pan, mute, previous / next) and its plugin's parameters 1-8
# usage: python3 docs/remote/make-touchosc-layout.py [out.touchosc]
import base64, pathlib, sys, zipfile
from xml.sax.saxutils import quoteattr

def b64(s): return base64.b64encode(s.encode()).decode()

controls = {"Mixer": [], "Channel": []}
def add(page, name, kind, x, y, w, h, color, address, **extra):
    attrs = {"name": b64(name), "x": x, "y": y, "w": w, "h": h, "color": color, "scalef": "0.0", "scalet": "1.0",
             "type": kind, "osc_cs": b64(address)}
    if kind in ("push", "toggle"): attrs.update(local_off="false")
    if kind.startswith("fader") or kind.startswith("rotary"): attrs.update(response="absolute", inverted="false", centered="false")
    if kind.startswith("rotary"): attrs.update(norollover="true")
    if kind.startswith("label"): attrs.update(text=b64(extra.pop("text", "")), size="14", background="true", outline="false")
    attrs.update(extra)
    controls[page].append("<control " + " ".join(f"{k}={quoteattr(str(v))}" for k, v in attrs.items()) + " ></control>")

# --- Mixer page (1024 x 768) ---
add("Mixer", "play", "push", 20, 16, 110, 60, "green", "/lynx/play")
add("Mixer", "stop", "push", 140, 16, 110, 60, "gray", "/lynx/stop")
add("Mixer", "record", "push", 260, 16, 110, 60, "red", "/lynx/record")
add("Mixer", "playing", "led", 380, 36, 20, 20, "green", "/lynx/playing")
add("Mixer", "recording", "led", 410, 36, 20, 20, "red", "/lynx/recording")
add("Mixer", "tempo down", "push", 460, 16, 60, 60, "gray", "/lynx/tempo/down")
add("Mixer", "tempo", "labelh", 530, 16, 120, 60, "gray", "/lynx/tempo", text="BPM")
add("Mixer", "tempo up", "push", 660, 16, 60, 60, "gray", "/lynx/tempo/up")
add("Mixer", "sync", "push", 900, 16, 104, 60, "purple", "/lynx/sync")
for i, track in enumerate(range(0, 9)):
    x = 20 + i * 112
    base = f"/lynx/mixer/{track}/"
    add("Mixer", f"name {track}", "labelh", x, 96, 104, 30, "gray", base + "name", text="Master" if track == 0 else f"Insert {track}")
    add("Mixer", f"pan {track}", "rotaryh", x + 22, 132, 60, 60, "yellow", base + "pan")
    add("Mixer", f"volume {track}", "faderv", x + 27, 200, 50, 420, "red" if track == 0 else "orange", base + "volume")
    add("Mixer", f"mute {track}", "toggle", x, 632, 50, 50, "blue", base + "mute")
    if track > 0:
        add("Mixer", f"solo {track}", "toggle", x + 54, 632, 50, 50, "green", base + "solo")

# --- Channel page ---
add("Channel", "selected name", "labelh", 20, 16, 600, 60, "gray", "/lynx/selected/name", text="Selected channel")
add("Channel", "previous", "push", 640, 16, 100, 60, "gray", "/lynx/selected/prev")
add("Channel", "next", "push", 750, 16, 100, 60, "gray", "/lynx/selected/next")
add("Channel", "selected volume", "faderv", 40, 110, 70, 520, "red", "/lynx/selected/volume")
add("Channel", "selected pan", "rotaryh", 140, 110, 100, 100, "yellow", "/lynx/selected/pan")
add("Channel", "selected mute", "toggle", 140, 240, 100, 60, "blue", "/lynx/selected/mute")
for k in range(8):
    x = 300 + (k % 4) * 170
    y = 110 + (k // 4) * 260
    add("Channel", f"param {k + 1}", "rotaryh", x, y, 150, 150, "orange", f"/lynx/selected/param/{k + 1}")

pages = []
for page, items in controls.items():
    pages.append(f'<tabpage name="{b64(page)}" scalef="0.0" scalet="1.0" >' + "".join(items) + "</tabpage>")
xml = '<?xml version="1.0" encoding="UTF-8"?><layout version="17" mode="1" orientation="horizontal">' + "".join(pages) + "</layout>"
out = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else pathlib.Path(__file__).with_name("LYNX-SHARE.touchosc"))
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
    info = zipfile.ZipInfo("index.xml", date_time=(2026, 12, 17, 0, 0, 0))  # (fixed: the same bytes every run)
    info.compress_type = zipfile.ZIP_DEFLATED
    z.writestr(info, xml)
print(out, sum(len(v) for v in controls.values()), "controls")
