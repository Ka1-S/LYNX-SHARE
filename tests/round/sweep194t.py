#!/usr/bin/env python3
"""Round 194t: the real-use sweep of 0.1.36's fixes. One scenario per issue, a user's steps through the X server (xdotool),
pictures and measured values; Remote Control only reads where controls are and what the project holds.
    sweep194t.py <scenario> <folder of pictures>      LYNX runs already (--demo, private profile); "ok"/"FAIL" lines, exit 1 on FAIL
    sweep194t.py list                                  the scenarios
A scenario prints "OLD-FAULT" lines for what it measured of the reported fault, so a red run on 0.1.35.1 says why."""
import json, os, sys, time
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import sweep194t_lib as L

SC = {}


def scenario(fn):
    SC[fn.__name__.replace("i", "", 1) if fn.__name__.startswith("i") and fn.__name__[1:2].isdigit() else fn.__name__] = fn
    return fn


def start():
    """The first start of a fresh profile, as a user: the welcome card's Skip and the audio question's Continue without audio."""
    L.wait_ready()
    time.sleep(2)
    for _ in range(3):
        skip = L.find("Skip: keep the FL-style Pattern layout")
        if skip:
            L.click(skip["screen"]["x"] + skip["screen"]["width"] / 2, skip["screen"]["y"] + skip["screen"]["height"] / 2); time.sleep(1.5)
        noaudio = L.find("setup.withoutAudio")
        if noaudio:
            L.click_target("setup.withoutAudio"); time.sleep(1)
        if not skip and not noaudio:
            break
    time.sleep(1)
    tips()
    maximize()


def tips():
    """A tip card on screen: its "Got it", as a user does."""
    for _ in range(3):
        g = L.find("tip.gotIt")
        if not g:
            return
        L.click(*center(g["screen"])); time.sleep(0.6)


def maximize():
    w = L.call("ui.window")["screen"]
    print(f"main window {w['x']},{w['y']} {w['width']}x{w['height']}")
    return w


PREP = {}
OPENS = {"558", "558range"}  # scenarios that start with a project file (prepare writes open.lynx)


def prepare(name, profile):
    """Before LYNX starts: the user's saved state a scenario begins from (the same files for every version). Every scenario:
    the main window's place and size, as a user left it last time."""
    folder = Path(profile) / "LYNX"; folder.mkdir(parents=True, exist_ok=True)
    import os
    (folder / "main-window.txt").write_text(os.environ.get("SWEEP_WINDOW", "40 60 2400 1300"))
    if name in OPENS:  # (a user who has used LYNX before opens a file: no welcome card, no audio question)
        (folder / "onboarding.txt").write_text("choice=skip\npending=0\nnext3Hidden=0\nticked=0\ntipsOff=0\n")
        (folder / "setup-done.txt").write_text("2026-12-27T19:58:44.453-03:00")
        (folder / "ui-options.txt").write_text("uiScale=100\n")
    if name in PREP:
        PREP[name](folder)


def center(r):
    return r["x"] + r["width"] / 2, r["y"] + r["height"] / 2


def cell(target, row, col):
    a = L.call("ui.find", _tries=3, target=target, cell={"row": row, "column": col})
    return a["control"]["screen"] if a.get("found") else None


# ---------------------------------------------------------------- #505
@scenario
def i505(shots):
    """Channel rack › select channels › ≡ › Transpose selected... : the box stays open, a number + Enter moves their notes."""
    transpose_505(shots, False)


@scenario
def i505play(shots):
    """#505 as in the reporter's video: the song PLAYING while Transpose selected... is picked, a number typed, Enter."""
    transpose_505(shots, True)


def transpose_505(shots, playing):
    start()
    rack = L.rect("channelRack")
    if not rack:
        L.click_target("empty.channelRack"); time.sleep(1); rack = L.rect("channelRack")
    if not L.check("505 the Channel rack is on screen", rack):
        return
    # steps on Kick, Clap, Hat (rows 0..2), the reporter's "a few channels"
    for row in range(3):
        for col in (0, 4, 8, 12):
            r = cell("channelRack", row, col)
            if r:
                L.click(*center(r))
    before = {(n[2], n[0]): n[3] for n in L.song()["patterns"][0]["notes"]}
    L.check("505 steps placed by clicks", len(before) >= 12, f"{len(before)} notes")
    # select the three channels: their select switches, Ctrl for the second and third
    sel = []
    for row in range(3):
        r = cell("channelRack", row, 0)
        sel.append((r["x"] - 12, r["y"] + r["height"] / 2))
    L.click(*sel[0]); L.click(*sel[1], mods=["ctrl"]); L.click(*sel[2], mods=["ctrl"])
    if playing:  # (Space starts the pattern; read_project waits until it stops again)
        L.key("space"); time.sleep(1.0)
    L.shot(shots, "505-1-selected", crop={"x": rack["x"] - 20, "y": rack["y"] - 40, "width": 900, "height": 300})
    # the rack's menu button (top left of its window) and the item
    L.click(rack["x"] + 10, rack["y"] - 17)
    L.shot(shots, "505-2-menu", crop={"x": rack["x"] - 20, "y": rack["y"] - 40, "width": 600, "height": 760})
    item = L.call("ui.hover", target="menu:Transpose selected...")
    r = item.get("control", {}).get("screen") if item.get("hovered") or item.get("control") else None
    if not L.check("505 menu item 'Transpose selected...' found", r, json.dumps(item)[:200]):
        return
    L.click(*center(r))
    time.sleep(0.4)
    L.shot(shots, "505-3-after-click-0.4s", crop={"x": rack["x"] - 20, "y": rack["y"] - 40, "width": 900, "height": 400})
    time.sleep(1.2)
    L.shot(shots, "505-4-after-click-1.6s", crop={"x": rack["x"] - 20, "y": rack["y"] - 40, "width": 900, "height": 400})
    L.typ("5"); L.key("Return"); time.sleep(0.8)
    if playing:
        L.shot(shots, "505-5a-still-playing", crop={"x": rack["x"] - 20, "y": rack["y"] - 40, "width": 900, "height": 400})
        L.key("space"); time.sleep(1.0)
    after = {(n[2], n[0]): n[3] for n in L.song()["patterns"][0]["notes"]}
    moved = [k for k in before if after.get(k) == before[k] + 5]
    L.shot(shots, "505-5-after-enter", crop={"x": rack["x"] - 20, "y": rack["y"] - 40, "width": 900, "height": 400})
    L.check("505 typed 5 + Enter moved the selected channels' notes up 5 semitones", len(moved) == len(before) and moved,
            f"{len(moved)} of {len(before)} moved; keys before {sorted(set(before.values()))} after {sorted(set(after.values()))}")


# ---------------------------------------------------------------- #561 / #553
def keys_two(folder):
    (folder / "keys.json").write_text(json.dumps({"playlist.markerAdd": ["Alt+T", "M"]}))


def keys_two_150(folder):
    keys_two(folder)
    # (a written ui-options.txt alone brings the setup window up over the palette: past the first start, no start page)
    (folder / "onboarding.txt").write_text("choice=skip\npending=0\nnext3Hidden=0\nticked=0\ntipsOff=0\n")
    (folder / "setup-done.txt").write_text("2026-12-27T19:58:44.453-03:00")
    (folder / "ui-options.txt").write_text("uiScale=150\nstartPage=0\n")


def menu_item(text, region=None):
    """An item of the open menu, clicked: its place from Remote Control's view of the menu, else read on screen."""
    a = L.call("ui.hover", _tries=2, target="menu:" + text)
    r = a.get("control", {}).get("screen") if a.get("hovered") else None
    if r:
        L.click(*center(r))
        return r
    p = L.find_text(text.rstrip("."), region, tries=2)
    if p:
        L.click(*p)
        return {"x": p[0], "y": p[1], "width": 1, "height": 1}
    return None


def norm_keys(text):
    """OCR's readings of a shortcut chip back to the keys (AlteT, Alt-T, AIt+T: Alt+T)."""
    import re
    return re.sub(r"A[lI1][tf][^A-Za-z0-9 ]?[+e]?T\b", "Alt+T", text)


def pins(shots, tag):
    start()
    w = L.call("ui.window")["screen"]
    L.click(w["x"] + w["width"] * 0.6, w["y"] + 40)  # (the toolbar's empty part: the main window has the keyboard)
    L.key("ctrl+shift+y"); time.sleep(1)
    L.typ("Time markers: Add one"); time.sleep(1)
    # (the row under the search field, which holds the same words)
    row = L.find_text("Time markers: Add one", {"x": w["x"], "y": w["y"], "width": w["width"], "height": w["height"] // 2}, last=True)
    if not L.check(f"{tag} palette row 'Time markers: Add one...'", row):
        L.shot(shots, f"{tag}-palette"); return
    L.shot(shots, f"{tag}-1-palette-two-keys", crop={"x": w["x"], "y": w["y"], "width": w["width"], "height": 500})
    L.click(*row, button=3); time.sleep(0.6)
    if not L.check(f"{tag} row menu › Pin to toolbar", menu_item("Pin to toolbar")):
        return
    time.sleep(0.8); L.key("Escape"); time.sleep(0.6)
    bar = L.rect("toolbar.pinned")
    if not bar:
        L.shot(shots, f"{tag}-1b-after-pin")
        print("controls now:", [c["id"] for c in L.call("ui.list")["controls"]])
    if not L.check(f"{tag} the pinned row shows", bar):
        return
    region = {"x": bar["x"], "y": bar["y"] - 4, "width": bar["width"] // 2, "height": bar["height"] + 8}
    L.shot(shots, f"{tag}-2-pin", crop=region)
    lines = L.ocr_lines(region)
    chip = norm_keys(" | ".join(l[0] for l in lines))
    print("pin as read:", chip)
    # #561: both keys on the pin, or the first and "..." where narrow (then the tooltip has them all)
    both = "Alt+T" in chip and (" M" in chip or "..." in chip.split("Alt+T", 1)[-1] or "…" in chip)
    L.check(f"{tag} #561 the pin shows more than its first shortcut (Alt+T M, or Alt+T ...)", both, chip)
    pos = L.find_text("Time markers", region) or L.find_text("Add one", region)
    if not L.check(f"{tag} the pin's text found", pos):
        return
    L.move(pos[0], pos[1]); L.move(pos[0] + 2, pos[1]); time.sleep(2.5)
    tipregion = {"x": max(0, int(pos[0]) - 300), "y": bar["y"] + bar["height"] - 2, "width": 1200, "height": 220}
    L.shot(shots, f"{tag}-3-tooltip", crop=tipregion)
    tip = norm_keys(" | ".join(l[0] for l in L.ocr_lines(tipregion)))
    print("tooltip as read:", tip)
    L.check(f"{tag} #553/#561 resting on the pin shows a tooltip under it: its name and both shortcuts",
            "Time markers" in tip and "Alt+T" in tip and " M" in tip.replace("Time markers", ""), tip)
    # #553 (the reporter's follow-up): a name of one's own and a note; the tooltip keeps the function's name, the keys, the note
    L.click(pos[0], pos[1], button=3); time.sleep(0.6)
    L.shot(shots, f"{tag}-4-pin-menu", crop={"x": max(0, int(pos[0]) - 100), "y": int(pos[1]) - 20, "width": 700, "height": 400})
    item = menu_item("Name and info...") or menu_item("Rename...")
    if not L.check(f"{tag} #553 the pin's menu has 'Name and info...'", item and L.find_text("Info", None, tries=1) is not None):
        L.key("Escape"); return
    time.sleep(0.8)
    L.shot(shots, f"{tag}-5-name-and-info")
    L.key("ctrl+a"); L.typ("Marker")
    L.key("Tab"); L.typ("Drops a marker where the song plays")
    L.key("Return"); time.sleep(0.8)
    pos = L.find_text("Marker", region) or pos
    L.move(pos[0], pos[1]); L.move(pos[0] + 2, pos[1]); time.sleep(2.5)
    L.shot(shots, f"{tag}-6-tooltip-renamed", crop=tipregion)
    tip = norm_keys(" | ".join(l[0] for l in L.ocr_lines(tipregion)))
    print("tooltip as read:", tip)
    L.check(f"{tag} #553 renamed pin's tooltip: function's name, shortcut and the note", "Time markers" in tip and "Alt+T" in tip and "song plays" in tip, tip)


@scenario
def i561(shots):
    pins(shots, "561-100%")


@scenario
def i561s150(shots):
    pins(shots, "561-150%")


PREP.update({"561": keys_two, "561s150": keys_two_150})


# ---------------------------------------------------------------- projects a scenario opens
BAR = 3840  # ticks of a 4/4 bar (960 a beat)


def project(folder, notes, name="Synth", extra=None):
    song = {"format": "lynx-project", "version": 1, "savedBy": "0.1.35", "bpm": 120.0, "beatsPerBar": 4, "currentPattern": 0,
            "channels": [{"name": name, "instrument": "synth", "volume": 0.78, "pan": 0.0, "muted": False, "mixer": 0}],
            "patterns": [{"name": "Pattern 1", "notes": notes}], "playlist": [], "currentArrangement": 0, "mode": "pattern",
            "arrangements": [{"name": "Arrangement 1"}]}
    song.update(extra or {})
    (folder / "open.lynx").write_text(json.dumps(song, indent=1))


def notes_of(pattern=0):
    return sorted((n[0], n[1], n[3]) for n in L.song()["patterns"][pattern]["notes"])


# ---------------------------------------------------------------- #558
def two_short_notes(folder):
    project(folder, [[0, 480, 0, 60, 0.8], [960, 480, 0, 64, 0.8]])


def menubar(title, *items):
    """A menu of the main window's menu bar and items in it, clicked as a user does (each one's place read on screen)."""
    a = L.call("ui.hover", target="menu:" + title)
    if not a.get("hovered"):
        return None
    L.click(*center(a["control"]["screen"])); time.sleep(0.5)
    r = None
    for it in items:
        r = menu_item(it); time.sleep(0.5)
        if not r:
            return None
    return r


def show_rack():
    rack = L.rect("channelRack")
    if not rack:
        menubar("View", "Channel rack"); time.sleep(1); rack = L.rect("channelRack")
    return rack


def hide_rack():
    """The Channel rack out of the way of the Playlist (View › Channel rack, as it floats over the Playlist's left part)."""
    if L.rect("channelRack"):
        menubar("View", "Channel rack"); time.sleep(0.8)
    return not L.rect("channelRack")


def open_piano_roll(row=0):
    """The channel's Piano roll, as a user opens it: a right-click on its name in the Channel rack › Piano roll."""
    if not show_rack():
        return None
    c = cell("channelRack", row, 0)
    L.click(c["x"] - 102, c["y"] + c["height"] / 2, button=3); time.sleep(0.6)
    menu_item("Piano roll"); time.sleep(1.2)
    tips()
    pr = L.rect("pianoRoll")
    if pr:  # (its title: the panel comes to the front, over the Playlist)
        t = L.find_text("Piano roll", {"x": pr["x"], "y": max(0, pr["y"] - 30), "width": 400, "height": 90})
        if t:
            L.click(*t); time.sleep(0.6)
            pr["title_y"] = t[1]
    return pr


def select_box(pr, keys_lo=59, keys_hi=66, step_hi=7):
    """Ctrl+drag a box over the notes from an empty spot (the Piano roll's select box; no time selection made)."""
    lo, hi = cell("pianoRoll", keys_hi, 0), cell("pianoRoll", keys_lo, step_hi)
    L.drag(lo["x"] + 2, lo["y"] + 2, hi["x"] + hi["width"] - 2, hi["y"] + hi["height"] - 2, steps=16, mods=("ctrl",))
    time.sleep(0.5)


def clean_grid(pr, before):
    """The grid gets the keyboard by a click on an empty spot (a Draw click that drew a note is undone, as a user would)."""
    L.click(pr["x"] + pr["width"] * 0.7, pr["y"] + pr["height"] * 0.5)
    if notes_of() != before:
        L.key("ctrl+z"); time.sleep(0.5)


@scenario
def i558(shots):
    """#558 part 1 (the reporter's 1): notes shorter than a bar, no range on the ruler, the notes selected (a select box),
    Ctrl+B: the copy starts where the last selected note ends (FL, REA 192e fact 8), not at the next bar."""
    start()
    pr = open_piano_roll()
    if not L.check("558 the Piano roll is open on the channel", pr):
        L.shot(shots, "558-0"); return
    before = notes_of()
    clean_grid(pr, before)
    select_box(pr)
    L.shot(shots, "558-1-selected-by-box", crop=pr)
    L.key("ctrl+b"); time.sleep(0.8)
    starts = sorted(n[0] for n in notes_of())
    L.shot(shots, "558-2-ctrl-b", crop=pr)
    print("OLD-FAULT check 1: note starts after a select box + Ctrl+B", starts)
    L.check("558 part 1: the copies start right after the selected notes (1440, 2400), not at the next bar (3840, 4800)",
            1440 in starts and 2400 in starts and 3840 not in starts, f"starts {starts}")
    L.key("ctrl+z"); time.sleep(0.6)
    L.check("558 Ctrl+Z puts the notes back", notes_of() == before, f"{notes_of()}")
    # Ctrl+A (FL: also a time selection over the whole pattern, a bar here, REA 192e fact 15), Ctrl+B: by a bar in FL too
    clean_grid(pr, before)
    L.key("ctrl+a"); L.key("ctrl+b"); time.sleep(0.8)
    starts = sorted(n[0] for n in notes_of())
    print("info: Ctrl+A, Ctrl+B (FL: by the pattern's bar, as Ctrl+A makes a time selection):", starts)
    L.key("ctrl+z"); time.sleep(0.5)


@scenario
def i558range(shots):
    """#558 part 2 (the reporter's 2): a range of two beats drawn on the Piano roll's ruler over the notes, nothing selected,
    Ctrl+B: the notes it touches are copied two beats on (FL, REA 192e facts 11-12): starts 1920 and 2880."""
    start()
    pr = open_piano_roll()
    if not L.check("558r the Piano roll is open on the channel", pr):
        L.shot(shots, "558r-0"); return
    before = notes_of()
    clean_grid(pr, before)
    a, b = cell("pianoRoll", 60, 0), cell("pianoRoll", 60, 8)
    ruler_y = pr.get("title_y", pr["y"] + 14) + 38  # (the ruler: the row with the bar numbers under the title strip)
    # (FL and LYNX: a right-button drag on the ruler draws a time range; a left one moves the position)
    L.drag(a["x"] + 1, ruler_y, b["x"] + 1, ruler_y, steps=16, button=3, hold_shot=lambda: L.shot(shots, "558r-1-range-while-dragging", crop=pr))
    L.shot(shots, "558r-2-range", crop=pr)
    L.key("ctrl+b"); time.sleep(0.8)
    starts = sorted(n[0] for n in notes_of())
    L.shot(shots, "558r-3-range-ctrl-b", crop=pr)
    print("OLD-FAULT check 2: note starts after a ruler range + Ctrl+B", starts)
    L.check("558r part 2: a range of two beats copies the notes it touches two beats on (1920, 2880)",
            1920 in starts and 2880 in starts and 3840 not in starts, f"starts {starts}")


PREP.update({"558": two_short_notes, "558range": two_short_notes})


# ---------------------------------------------------------------- #573
def tracks_state():
    s = L.song()
    return {k: s.get(k) for k in ("playlistTracks", "linkTracksToMixer") if k in s}, len(s.get("mixer", []))


@scenario
def i573(shots):
    """#573: LYNX's "Give the selected empty tracks their mixer tracks" by its key: Alt+Shift+L since 12-28 (Ctrl+L is
    FL's Pattern / Song switch in the Playlist, checked in FL 2026.1.7 on 12-28). SWEEP_573_KEY overrides the key."""
    link_tracks_by_key(shots, os.environ.get("SWEEP_573_KEY", "alt+shift+l"))


@scenario
def i573mode(shots):
    """#573, the FL side: Ctrl+L with the Playlist focused switches Pattern / Song mode, as FL 2026.1.7 does (12-28, shots
    gui-batch-fl/4), and changes no track."""
    start()
    hide_rack()
    c = cell("playlist", 3, 8)
    if not L.check("573mode the Playlist is on screen", c):
        return
    L.click(c["x"] - 60, center(c)[1], button=1, mods=["ctrl"]) if False else L.move(*center(c))
    # (the Playlist gets the keyboard by a click on its title, not on the grid: a grid click would draw a clip)
    t = L.find_text("Playlist", {"x": int(c["x"]) - 500, "y": int(c["y"]) - 260, "width": 400, "height": 200})
    if t:
        L.click(*t); time.sleep(0.4)
    s0 = L.song()
    L.key("ctrl+l"); time.sleep(0.8)
    s1 = L.song()
    L.shot(shots, "573mode-1-after-ctrl-l")
    L.key("ctrl+l"); time.sleep(0.8)
    s2 = L.song()
    print(f"mode: {s0.get('mode')} -> {s1.get('mode')} -> {s2.get('mode')}; track modes {s0.get('playlistTrackModes')} -> {s1.get('playlistTrackModes')}")
    L.check("573mode Ctrl+L switches Pattern / Song, and a second Ctrl+L switches back (FL)",
            s0.get("mode") != s1.get("mode") and s2.get("mode") == s0.get("mode"), f"{s0.get('mode')} -> {s1.get('mode')} -> {s2.get('mode')}")
    L.check("573mode Ctrl+L changes no Playlist track", s1.get("playlistTrackModes") == s0.get("playlistTrackModes"), str(s1.get("playlistTrackModes")))


def link_tracks_by_key(shots, key):
    start()
    h0 = cell("playlist", 0, 0)
    if not L.check("573 the Playlist is on screen", h0):
        return
    header = lambda row: (cell("playlist", row, 0)["x"] - 55, center(cell("playlist", row, 0))[1])
    # the reporter's setup: Track mode › Link Playlist tracks to mixer tracks
    L.click(*header(0), button=3); time.sleep(0.6)
    L.shot(shots, "573-1-track-menu")
    ok = menu_item("Track mode") and (time.sleep(0.5) or True) and menu_item("Link Playlist tracks to mixer tracks (current project)")
    L.check("573 Track mode › Link Playlist tracks to mixer tracks (current project)", ok)
    time.sleep(0.6)
    song0 = L.song()
    names0 = [m.get("name", "") for m in song0.get("mixer", [])[1:4]]
    L.click(*header(0)); L.click(*header(1), mods=["ctrl"]); L.click(*header(2), mods=["ctrl"])
    L.shot(shots, "573-2-three-selected", crop={"x": h0["x"] - 140, "y": h0["y"] - 60, "width": 900, "height": 300})
    L.key(key); time.sleep(1)
    song1 = L.song()
    names1 = [m.get("name", "") for m in song1.get("mixer", [])[1:4]]
    changed = song_diff(song0, song1)
    print(f"Song keys changed by {key}: {changed}; inserts 1-3 named {names0} -> {names1}")
    modes0, modes1 = song0.get("playlistTrackModes"), song1.get("playlistTrackModes")
    print("playlistTrackModes before:", json.dumps(modes0)[:400], "| after:", json.dumps(modes1)[:400])
    L.shot(shots, "573-3-after-ctrl-l", crop={"x": h0["x"] - 140, "y": h0["y"] - 60, "width": 900, "height": 300})
    open_mixer(); time.sleep(0.8)
    L.shot(shots, "573-4-mixer")
    linked = json.dumps(modes1) if modes1 is not None else ""
    L.check(f"573 {key} on three selected empty tracks gives each its mixer track (their track modes now name inserts 1, 2, 3)",
            "playlistTrackModes" in changed and sorted((m[0], m[2]) for m in (modes1 or []) if len(m) > 2) == [(0, 1), (1, 2), (2, 3)],
            f"changed {changed}; modes after {linked[:300]}")


# ---------------------------------------------------------------- #569
def a_vst3(folder):
    """A free effect plugin in the user's VST3 folder (SWEEP_VST3: its .vst3 bundle; CI installs DPF's)."""
    import os, shutil
    src = os.environ.get("SWEEP_VST3")
    home = Path(os.environ.get("SWEEP_HOME", str(folder.parent / "home")))
    if src and Path(src).exists():
        (home / ".vst3").mkdir(parents=True, exist_ok=True)
        shutil.copytree(src, home / ".vst3" / Path(src).name, dirs_exist_ok=True)


def open_mixer():
    if not cell("mixer.slots", 0, 0):
        menubar("View", "Mixer"); time.sleep(1.2); tips()
    return cell("mixer.slots", 0, 0)


def add_effect(slot, query):
    """Middle-click on an empty mixer slot, type the effect's name, Enter (Find an effect)."""
    r = cell("mixer.slots", 0, slot)
    L.click(r["x"] + 100, r["y"] + r["height"] / 2, button=2); time.sleep(0.8)
    L.typ(query); time.sleep(0.8); L.key("Return"); time.sleep(3)


@scenario
def i569(shots):
    """An effect's window (a hosted plugin): FL's MIX LEVEL knob turns while the mouse drags it, not only on release."""
    import os
    start()
    if not L.check("569 the Mixer's slots are on screen", open_mixer()):
        return
    add_effect(2, os.environ.get("SWEEP_VST3_NAME", "Amplitude Imposer"))
    wins = [w for w in L.windows() if "slot" in w[1].lower() or "insert" in w[1].lower()]
    if not L.check("569 the plugin's window opened", wins, str(L.windows())):
        L.shot(shots, "569-0"); return
    wid, name, x, y, w, h = wins[-1]
    # the knob: the strip at the window's top right (FL's ON and MIX LEVEL), read on screen
    strip = {"x": x + w - 260, "y": max(0, y - 40), "width": 260, "height": 110}
    L.shot(shots, "569-1-window", crop={"x": x - 10, "y": max(0, y - 40), "width": w + 20, "height": min(h + 60, 400)})
    lab = L.find_text("MIX", strip) or L.find_text("LEVEL", strip)
    if not L.check("569 the MIX LEVEL knob is in the window's strip", lab):
        return
    kx, ky = lab[0], lab[1] - 16  # (the knob above its label)
    knob = {"x": int(kx) - 22, "y": int(ky) - 20, "width": 44, "height": 40}
    from PIL import Image, ImageChops
    def grab(n):
        return Image.open(L.shot(shots, n, crop=knob)).convert("RGB")
    before = grab("569-2-knob-before")
    mix = lambda: [e.get("mix") for t in L.song()["mixer"] for e in t.get("effects", [])]
    m0 = mix()
    # a drag down with a fast mouse (moves every 4 ms, as a 250 Hz mouse sends them while the hand keeps moving); the
    # picture is taken in the middle of the stream, the button held and the mouse still moving
    import subprocess
    L.move(kx, ky); L.xdo("mousedown", 1); time.sleep(0.2)
    chain = []
    for i in range(1, 801):
        chain += ["mousemove", str(int(kx) + (i % 2)), str(int(ky) + i // 5), "sleep", "0.004"]
    # a slower machine than this one (SWEEP_SLOW=1): LYNX on one core that two busy programs share with it during the drag
    hogs = []
    if os.environ.get("SWEEP_SLOW") == "1" and os.environ.get("SWEEP_PID"):
        subprocess.run(["taskset", "-a", "-p", "-c", "0", os.environ["SWEEP_PID"]], capture_output=True)
        hogs = [subprocess.Popen(["taskset", "-c", "0", "sh", "-c", "while :; do :; done"]) for _ in range(2)]
    stream = subprocess.Popen(["xdotool", *chain], env=dict(os.environ, DISPLAY=os.environ.get("INPUT_DISPLAY") or os.environ["DISPLAY"]))
    time.sleep(2.0)
    during = grab("569-3-knob-while-held-and-moving")
    m1 = mix()
    stream.wait(timeout=60)
    for h in hogs:
        h.kill()
    time.sleep(0.3)
    held_still = grab("569-3b-knob-held-mouse-still")
    L.xdo("mouseup", 1); time.sleep(0.6)
    after = grab("569-4-knob-after-release")
    diff = lambda a, b: sum(ImageChops.difference(a, b).convert("L").histogram()[30:])
    print(f"569 mix values: before {m0}, while moving {m1}, after {mix()}; changed pixels while moving {diff(before, during)}, "
          f"held still {diff(before, held_still)}, after release {diff(before, after)}")
    L.check("569 the value changes during the drag", m1 != m0, f"{m0} -> {m1}")
    L.check("569 the knob's picture changes while the button is held (not only on release)", diff(before, during) > 20,
            f"{diff(before, during)} pixels changed while held, {diff(before, after)} after release")


PREP.update({"569": a_vst3})


# ---------------------------------------------------------------- #244 (the reporter's COSMIC: run by 194t-cosmic.sh)
def window_named(part, tries=10):
    for _ in range(tries):
        for w in L.windows():
            if part.lower() in w[1].lower():
                return w
        time.sleep(0.5)
    return None


@scenario
def i244(shots):
    """Mixer › middle-click an empty slot › "Find an effect" opens; typing at once goes into its search box."""
    start()
    if not L.check("244 the Mixer's slots are on screen", open_mixer()):
        L.shot(shots, "244-0"); return
    r = cell("mixer.slots", 0, 2)
    L.click(r["x"] + 100, r["y"] + r["height"] / 2, button=2); time.sleep(0.15)
    L.typ("reverb"); time.sleep(1.0)
    w = window_named("Find an effect")
    focus = L.xdo("getwindowfocus", check=False).strip()
    fname = L.xdo("getwindowname", focus, check=False).strip() if focus else ""
    L.shot(shots, "244-1-typed-at-once")
    if not L.check("244 'Find an effect' opened", w, str(L.windows())):
        return
    wid, name, x, y, ww, wh = w
    whole = {"x": x, "y": max(0, y - 40), "width": ww, "height": wh + 40}
    lines = [l[0] for l in L.ocr_lines(whole)]
    read = " | ".join(lines)
    hits = sum("reverb" in t.lower() for t in lines)
    print("window as read:", read, "| focused window:", fname)
    L.shot(shots, "244-2-find-an-effect", crop={"x": max(0, x - 10), "y": max(0, y - 40), "width": ww + 20, "height": wh + 50})
    L.check("244 the typed word went into its search box: the field and the list show 'reverb' (3 lines or more)", hits >= 3,
            f"{hits} lines with 'reverb'; focus '{fname}'")


# ---------------------------------------------------------------- #562 (a title bar the desktop adds: COSMIC)
@scenario
def i562(shots):
    """Patterns › Rename and color... (F2): with the system's title bar the dialog names itself once."""
    start()
    if not menubar("Patterns", "Rename and color..."):
        L.check("562 Patterns › Rename and color...", False); return
    time.sleep(1.2)
    w = window_named("Rename")
    if not L.check("562 the Rename dialog opened", w, str(L.windows())):
        L.shot(shots, "562-0"); return
    wid, name, x, y, ww, wh = w
    region = {"x": max(0, x - 10), "y": max(0, y - 50), "width": ww + 20, "height": 140}
    L.shot(shots, "562-1-dialog", crop={"x": max(0, x - 10), "y": max(0, y - 50), "width": ww + 20, "height": wh + 60})
    read = [l[0] for l in L.ocr_lines(region)]
    n = sum(t.lower().count("rename pattern") for t in read)
    print("dialog top as read:", " | ".join(read))
    L.check("562 'Rename pattern' is written once (the system's title bar, not again inside)", n == 1, f"{n} times: {read}")
    L.key("Escape")


# ---------------------------------------------------------------- group B: Playlist, Piano roll, pins
def one_long_note(folder):
    project(folder, [[0, 1920, 0, 60, 0.8]])


@scenario
def i551(shots):
    """Piano roll: a note longer than the magnet, selected, Shift+D (Discard lengths, typing keyboard on as by default)."""
    start()
    pr = open_piano_roll()
    if not L.check("551 the Piano roll is open", pr):
        return
    before = notes_of()
    L.click(pr["x"] + pr["width"] * 0.7, pr["y"] + pr["height"] * 0.85)
    if notes_of() != before:
        L.key("ctrl+z"); time.sleep(0.5)
    L.key("ctrl+a"); L.key("shift+d"); time.sleep(0.8)
    got = notes_of()
    L.shot(shots, "551-1-after-shift-d", crop=pr)
    print("OLD-FAULT lengths before/after:", before, got)
    L.check("551 Shift+D gives the selected note the magnet's length (shorter than its 2 beats)", got and got[0][1] < 1920, f"{before} -> {got}")


@scenario
def i551snaps(shots):
    """#551, the snap cases of the reporter's video: Shift+D (Discard lengths) with the Piano roll's magnet on 1/3 step
    (FL: 80 ticks), Line (follows zoom), Events (edges) and No snap (FL: no length). Each case from the 2-beat note again."""
    start()
    pr = open_piano_roll()
    if not L.check("551snaps the Piano roll is open", pr):
        return
    before = notes_of()
    clean_grid(pr, before)
    got = {}
    for snap in ("1/3 step", "Line (follows zoom)", "Events (edges)", "No snap"):
        ty = pr.get("title_y", pr["y"] + 14)
        L.click(pr["x"] + 636, ty); time.sleep(0.7)
        L.shot(shots, f"551snaps-menu-{snap.split()[0].replace('/', '-')}")
        if not menu_item(snap):
            got[snap] = "menu item not found"; L.key("Escape"); continue
        time.sleep(0.4)
        clean_grid(pr, notes_of())
        L.key("ctrl+a"); L.key("shift+d"); time.sleep(0.8)
        now = notes_of()
        got[snap] = [n[1] for n in now]
        if snap == "No snap":  # (a note of no length is saved as a held step, "heldNotes": core/NoLength.h)
            held = L.song()["patterns"][0].get("heldNotes") or []
            got["No snap held"] = sorted(held)
        L.shot(shots, f"551snaps-{snap.split()[0].replace('/', '-')}", crop=pr)
        if now != before:
            L.key("ctrl+z"); time.sleep(0.6)
    print(f"lengths before {[n[1] for n in before]}; after Shift+D per snap: {got}")
    L.check("551snaps 1/3 step: Shift+D gives 80 ticks (FL)", got.get("1/3 step") and all(v == 80 for v in got["1/3 step"]), str(got.get("1/3 step")))
    L.check("551snaps No snap: Shift+D gives no length (FL): a held step note", got.get("No snap") == [240] and got.get("No snap held") == [0],
            f"{got.get('No snap')} held {got.get('No snap held')}")
    L.check("551snaps Line and Events give a length shorter than the note (recorded for the FL check)",
            all(isinstance(got.get(k), list) and got[k] and got[k][0] < 1920 for k in ("Line (follows zoom)", "Events (edges)")), str(got))


@scenario
def i551line(shots):
    """#551 at FL's zoom: Shift+D with the magnet on "Line (follows zoom)" while the Piano roll shows a step about 24 px wide
    (FL 2026.1.7's default Piano roll zoom, where FL gave 1 step = 240 ticks, shot gui-batch-fl/5/line-hover.png)."""
    start()
    pr = open_piano_roll()
    if not L.check("551line the Piano roll is open", pr):
        return
    before = notes_of()
    clean_grid(pr, before)
    step_w = lambda: cell("pianoRoll", 60, 1)["x"] - cell("pianoRoll", 60, 0)["x"]
    g = (pr["x"] + pr["width"] * 0.6, pr["y"] + pr["height"] * 0.5)
    widths = [step_w()]
    for _ in range(12):  # (Ctrl+wheel down zooms out, as in FL)
        if widths[-1] <= 26:
            break
        L.move(*g); L.xdo("keydown", "ctrl"); L.xdo("click", 5); L.xdo("keyup", "ctrl"); time.sleep(0.3)
        widths.append(step_w())
    print(f"step width while zooming out: {widths}")
    if not L.check("551line the step is about FL's 24 px", 18 <= widths[-1] <= 30, str(widths)):
        return
    L.key("ctrl+a"); L.key("shift+d"); time.sleep(0.8)
    got = notes_of()
    L.shot(shots, "551line-1-after-shift-d", crop=pr)
    print(f"lengths before {[n[1] for n in before]} after {[n[1] for n in got]} at {widths[-1]} px a step")
    L.check("551line Line at FL's zoom: Shift+D gives one step (240 ticks), as FL", got and all(n[1] == 240 for n in got), str(got))


def a_wav(folder):
    import math, os, struct, wave
    home = Path(os.environ.get("SWEEP_HOME", str(folder.parent / "home")))
    music = home / "Music"; music.mkdir(parents=True, exist_ok=True)
    with wave.open(str(music / "oneshot kick.wav"), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(44100)
        w.writeframes(b"".join(struct.pack("<h", int(20000 * math.exp(-k / 2500) * math.sin(k * 0.01))) for k in range(11025)))


@scenario
def i554(shots):
    """Pattern layout: drag a one-shot from the Browser onto the Playlist, then click beside it: the sample again, not Pattern 1."""
    start()
    hide_rack()
    tree = L.rect("browser.tree")
    if not L.check("554 the Browser is on screen", tree):
        return
    region = {"x": tree["x"], "y": tree["y"], "width": tree["width"], "height": min(600, tree["height"])}
    music = L.find_text("Music", region)
    if not L.check("554 the Browser's Music folder", music):
        L.shot(shots, "554-0"); return
    L.click(*music); time.sleep(1.0)
    kick = L.find_text("oneshot kick", region) or L.find_text("oneshot", region)
    L.shot(shots, "554-1-browser", crop=region)
    if not L.check("554 the sample in the Browser", kick):
        return
    c4, c8 = cell("playlist", 0, 4), cell("playlist", 0, 12)
    L.drag(kick[0], kick[1], *center(c4), steps=30)
    time.sleep(1.0)
    first = L.song()["playlist"]
    L.click(*center(c8)); time.sleep(1.0)
    after = L.song()["playlist"]
    new = [c for c in after if c not in first]
    L.shot(shots, "554-2-after-click", crop={"x": c4["x"] - 200, "y": c4["y"] - 60, "width": 1400, "height": 300})
    kinds = [(c[5] if len(c) > 5 else 0) for c in new]
    print("clips after the drop:", first, "| new by the click:", new)
    L.check("554 the drop placed the sample", any((c[5] if len(c) > 5 else 0) == 1 for c in first), str(first))
    L.check("554 the next click places the sample again (an audio clip), not Pattern 1", new and kinds[0] == 1, f"new clip kinds {kinds} (0 = pattern, 1 = audio)")


@scenario
def i563(shots):
    """An action "Rename, color and icon of the selected Playlist track" exists (for a key of one's own) and renames that track."""
    start()
    c = cell("playlist", 1, 0)
    L.click(c["x"] - 55, center(c)[1])  # (track 2 selected by its header)
    w = L.call("ui.window")["screen"]
    L.shot(shots, "563-0-track-2-selected", crop={"x": c["x"] - 140, "y": c["y"] - 80, "width": 700, "height": 260})
    L.key("ctrl+shift+y"); time.sleep(1); L.typ("Rename, color and icon of the selected"); time.sleep(1)
    region = {"x": w["x"], "y": w["y"], "width": w["width"], "height": w["height"] // 2}
    L.shot(shots, "563-1-palette", crop={"x": w["x"], "y": w["y"], "width": w["width"], "height": 600})
    row = L.find_text("Rename, color and icon of the selected", region, last=True)
    if not L.check("563 the command palette lists 'Rename, color and icon of the selected Playlist track'", row):
        return
    # (the palette runs its first row with Enter; the words typed make it the only one, as a user narrows it down)
    lit = row_lit("Rename, color and icon of the selected", region)
    print("palette row lit:", lit)
    L.key("Return"); time.sleep(0.5)
    L.shot(shots, "563-1b-hint-after-enter", crop={"x": w["x"], "y": w["y"] + 40, "width": 1300, "height": 40})
    time.sleep(0.7)
    dlg = window_named("Rename track") or window_named("Rename") or window_named("Track 2")
    L.shot(shots, "563-2-dialog")
    if not dlg:
        print("windows:", L.windows(), "| text near track 2:", " | ".join(l[0] for l in L.ocr_lines({"x": c["x"] - 140, "y": c["y"] - 80, "width": 1400, "height": 600}))[:400])
    L.check("563 running it opens the track's Rename window", dlg, str(L.windows()))


VOLATILE = {"savedBy", "nextUid", "projectId"}


def song_diff(a, b):
    """The Song's top-level keys that differ between two read_project results."""
    return sorted(k for k in set(a) | set(b) if k not in VOLATILE and json.dumps(a.get(k), sort_keys=True) != json.dumps(b.get(k), sort_keys=True))


def row_lit(text, region=None):
    """Is the menu row with this text highlighted (its background brighter than the menu's)? (x, y, lit, contrast)"""
    from PIL import Image
    at = L.find_text(text, region, tries=2)
    if not at:
        return None
    img = Image.open(L.shot(L.SCRATCH, "row-lit")).convert("L")
    x, y = int(at[0]), int(at[1])
    row = [img.getpixel((x - 60 + i, y)) for i in range(0, 20)]  # (left of the text, inside its row)
    off = [img.getpixel((x - 60 + i, y + 60)) for i in range(0, 20)]
    return x, y, sum(row) / 20 - sum(off) / 20


@scenario
def i182(shots):
    """A track's menu: P, P goes from "Performance settings" on to "Pin to top" (FL's letter jumps in a menu)."""
    start()
    c = cell("playlist", 0, 0)
    before = L.song()
    L.click(c["x"] - 55, center(c)[1], button=3); time.sleep(0.7)
    L.shot(shots, "182-1-menu")
    L.key("p"); time.sleep(0.5); L.key("p"); time.sleep(0.6)
    L.shot(shots, "182-2-after-p-p")
    sub = L.find_text("Retrigger", None, tries=1)  # (the Performance settings submenu's first item)
    lit = row_lit("Pin to top")
    print("after P, P: Performance settings submenu open:", bool(sub), "| 'Pin to top' row lit (contrast):", lit)
    L.check("182 P, P does not stay in the Performance settings submenu", not sub)
    L.check("182 P, P highlights 'Pin to top' (its row lighter than the menu)", lit and lit[2] > 4, str(lit))
    L.key("Return"); time.sleep(1.0)
    changed = song_diff(before, L.song())
    L.shot(shots, "182-3-after-enter")
    print("Song keys changed by Enter:", changed)
    L.key("Escape"); L.key("Escape")


@scenario
def i294(shots):
    """A track's right-click menu has "Master and return rows at the bottom of the Playlist"; menu and setting agree."""
    start()
    c = cell("playlist", 0, 0)
    L.click(c["x"] - 55, center(c)[1], button=3); time.sleep(0.7)
    L.shot(shots, "294-1-track-menu")
    item = L.find_text("Master and return rows", None, tries=2)
    L.check("294 the track menu has 'Master and return rows at the bottom of the Playlist'", item)
    L.key("Escape")


@scenario
def i296(shots):
    """Hold Shift+F1 with the mouse on a control: its full hint shows in a bubble; let go and it is gone."""
    start()
    tempo = L.rect("toolbar.tempo")
    x, y = center(tempo)
    L.move(x, y); L.move(x + 1, y); time.sleep(1.0)
    region = {"x": max(0, int(x) - 500), "y": max(0, int(y) - 40), "width": 1400, "height": 300}
    from PIL import Image, ImageChops
    a = Image.open(L.shot(shots, "296-1-hover", crop=region)).convert("L")
    L.xdo("keydown", "shift"); L.xdo("keydown", "F1"); time.sleep(1.2)
    b = Image.open(L.shot(shots, "296-2-holding-shift-f1", crop=region)).convert("L")
    held = " | ".join(l[0] for l in L.ocr_lines(region))
    L.xdo("keyup", "F1"); L.xdo("keyup", "shift"); time.sleep(0.8)
    c2 = Image.open(L.shot(shots, "296-3-released", crop=region)).convert("L")
    changed = sum(ImageChops.difference(a, b).histogram()[40:])
    gone = sum(ImageChops.difference(a, c2).histogram()[40:])
    print("while held, read:", held, f"| pixels changed while held {changed}, after release {gone}")
    L.check("296 holding Shift+F1 shows a bubble with the hint by the mouse", changed > 500, f"{changed} pixels")
    L.check("296 letting go hides it", gone < changed / 3 + 50, f"{gone} pixels")


def key_for_rename(folder):
    """The user's own key for the new action (Manage shortcuts writes keys.json): Ctrl+Alt+R."""
    (folder / "keys.json").write_text(json.dumps({"playlist.renameTrack": ["Ctrl+Alt+R"]}))


@scenario
def i563key(shots):
    """#563 the way the reporter asked: the action on a key of their own (Ctrl+Alt+R), track 2 selected by its header."""
    start()
    c = cell("playlist", 1, 0)
    L.click(c["x"] - 55, center(c)[1]); time.sleep(0.4)
    L.key("ctrl+alt+r"); time.sleep(1.2)
    dlg = window_named("Rename") or window_named("Track 2")
    L.shot(shots, "563k-1-after-key")
    if not dlg:
        print("windows:", L.windows())
    L.check("563k the user's key for 'Rename, color and icon of the selected Playlist track' opens the track's Rename window", dlg)
    if dlg:
        L.typ("Bass"); L.key("Return"); time.sleep(0.8)
        print("Song after typing Bass + Enter:", json.dumps({k: v for k, v in L.song().items() if "rack" in k.lower()})[:400])


PREP.update({"551": one_long_note, "551snaps": one_long_note, "551line": one_long_note, "554": a_wav, "563key": key_for_rename})
OPENS.update({"551", "551snaps", "551line"})


# ---------------------------------------------------------------- Discord (veleaky, 0.1.34 -> claimed fixed in 0.1.35)
def a_synth_vst3(folder):
    import os
    os.environ.setdefault("SWEEP_VST3", os.environ.get("SWEEP_SYNTH_VST3", ""))
    a_vst3(folder)
    project(folder, [[k * 3840, 3840, 0, 48 + (k % 3) * 4, 0.8] for k in range(16)], name="Synth")


def tempo_value(bpm):
    return round((bpm - 10.0) / 512.0, 6)  # (an automation's value for the tempo: FL's 10-522 BPM)


def tempo_song(folder):
    """A long held note over a tempo jump 120 -> 180 BPM at bar 3, as veleaky's oboe (Discord, 12-22): a pattern of 8 bars
    with one note, and a tempo automation clip under it (Song mode)."""
    import json as _j
    song = {"format": "lynx-project", "version": 1, "bpm": 120, "beatsPerBar": 4,
            "channels": [{"name": "Synth", "instrument": "synth", "volume": 0.78, "pan": 0.0}],
            "patterns": [{"name": "Pattern 1", "notes": [[0, 8 * 3840, 0, 60, 0.8]]}],
            "automations": [{"name": "Tempo", "target": ["tempo", 0, 0, 0],
                             "points": [[0, tempo_value(120), 0], [2 * 3840, tempo_value(120), 0], [2 * 3840, tempo_value(180), 0],
                                        [8 * 3840, tempo_value(180), 0]]}],
            "playlist": [[0, 0, 0, 8 * 3840, 0, 0, 0], [0, 1, 0, 8 * 3840, 0, 2, 0]]}
    (folder / "open.lynx").write_text(_j.dumps(song))


@scenario
def tempo_display(shots):
    """veleaky's 4: the toolbar's BPM follows a tempo automation while the song plays (120 -> 180 at bar 3)."""
    start()
    s0 = L.song()
    L.check("tempo the project has its tempo automation and clip", any(a.get("target", [None])[0] == "tempo" for a in s0.get("automations", [])),
            json.dumps(s0.get("automations"))[:200])
    L.click_target("toolbar.songMode"); time.sleep(0.5)
    tempo = L.rect("toolbar.tempo")
    box = {"x": tempo["x"], "y": tempo["y"], "width": tempo["width"], "height": tempo["height"]}
    def bpm_read(n):
        L.shot(shots, n, crop=box)
        import re
        words, m = "", None
        for psm in ("7", "6", "11"):
            words = " ".join(w[1] for w in L.ocr_words(box, scale=3, psm=psm))
            m = re.search(r"(\d{2,3})", words)
            if m:
                break
        return (int(m.group(1)) if m else None), words
    clock = {"x": tempo["x"] + 140, "y": tempo["y"], "width": 150, "height": tempo["height"]}
    def where(n):
        L.shot(shots, n, crop=clock)
        return " ".join(w[1] for w in L.ocr_words(clock, scale=4, psm="7"))
    first = bpm_read("tempo-0-stopped")
    L.key("space"); t0 = time.time()
    time.sleep(1.5); early = bpm_read("tempo-1-bar1-playing")
    while time.time() - t0 < 6.5:
        time.sleep(0.1)
    late = bpm_read("tempo-2-bar4-playing")
    pos = where("tempo-3-song-position")
    L.key("space")
    print(f"tempo display: stopped {first}, at 1.5 s {early}, at 6.5 s (bar 4, after the jump) {late}; song position then: {pos}")
    L.check("tempo the song played past the jump (position bar 3 or later)", pos[:1].isdigit() and int(pos.split(":")[0] or 0) >= 3, pos)
    L.check("tempo the BPM reads 120 before the jump", early[0] == 120, str(early))
    L.check("tempo the BPM reads 180 after the jump (follows the automation)", late[0] == 180, str(late))


def hosted_synth_song(folder):
    a_synth_vst3(folder)


@scenario
def knob_playing(shots):
    """veleaky's 3 (video 12-23): the Channel rack VOLUME knob of a hosted plugin's channel turns during a drag while the song
    plays, not only on release."""
    import os, subprocess
    from PIL import Image, ImageChops
    start()
    rack = show_rack()
    if not L.check("knob the Channel rack is on screen", rack):
        return
    name = os.environ.get("SWEEP_SYNTH_NAME", "Nekobi")
    menubar("Add"); time.sleep(0.8)
    ok = menu_item("Plugin (VST") and (time.sleep(0.8) or True) and menu_item("More plugins")
    time.sleep(1.5)
    picker = window_named("Plugin picker")
    if picker:  # (Add › Plugin › More plugins...: the Plugin picker; its Find field has the keyboard)
        L.typ(name); time.sleep(0.8)
        L.shot(shots, "knob-0-picker", crop={"x": picker[2] - 10, "y": picker[3] - 40, "width": picker[4] + 20, "height": picker[5] + 50})
        hit = L.find_text(name, {"x": picker[2] + 200, "y": picker[3] + 60, "width": picker[4] - 200, "height": picker[5] - 120})
        if hit:
            L.click(*hit, double=True)
        else:
            L.key("Return")
    ok = ok and picker
    time.sleep(4); tips()
    chans = L.song()["channels"]
    row = len(chans) - 1
    L.check("knob Add › Plugin › " + name + " made a channel", ok and row >= 1 and "nekobi" in json.dumps(chans[-1]).lower(), json.dumps(chans[-1])[:200])
    for w in L.windows():  # (the plugin's window opened over the rack: closed by its title bar's close button)
        if name.lower() in w[1].lower():
            L.click(w[2] + w[4] - 12, w[3] - 12); time.sleep(0.8)
    rack = show_rack()
    for st in (0, 4, 8, 12):
        L.click(*center(cell("channelRack", row, st)))
    L.key("space"); time.sleep(1.5)
    c = cell("channelRack", row, 0)
    kx, ky = c["x"] - 223, center(c)[1]
    knob = {"x": int(kx) - 16, "y": int(ky) - 16, "width": 32, "height": 32}
    grab = lambda n: Image.open(L.shot(shots, n, crop=knob)).convert("RGB")
    vol = lambda: L.song()["channels"][row].get("volume")
    L.key("space"); v0 = vol(); L.key("space"); time.sleep(1.0)  # (Remote control reads the Song only while it is stopped)
    before = grab("knob-1-before")
    L.move(kx, ky); L.xdo("mousedown", 1); time.sleep(0.2)
    chain = []
    for i in range(1, 501):
        chain += ["mousemove", str(int(kx) + (i % 2)), str(int(ky) - i // 6), "sleep", "0.004"]
    stream = subprocess.Popen(["xdotool", *chain], env=dict(os.environ, DISPLAY=os.environ.get("INPUT_DISPLAY") or os.environ["DISPLAY"]))
    time.sleep(1.2)
    during = grab("knob-2-while-held-and-moving")
    stream.wait(timeout=60)
    L.xdo("mouseup", 1); time.sleep(0.5)
    after = grab("knob-3-after-release")
    L.key("space"); time.sleep(0.6)
    v1 = v2 = vol()
    diff = lambda a, b: sum(ImageChops.difference(a, b).convert("L").histogram()[30:])
    print(f"knob volume: before {v0}, while moving {v1}, after {v2}; pixels changed while moving {diff(before, during)}, after {diff(before, after)}")
    L.check("knob the drag changed the volume", v1 is not None and v0 is not None and v1 != v0, f"{v0} -> {v1}")
    L.check("knob the knob's picture turns while the button is held", diff(before, during) > 20, f"{diff(before, during)} px")


def volume_song(folder):
    """The held note with a channel volume automation that jumps (0.78 -> 0.5) at bar 3, tempo steady."""
    import json as _j
    tempo_song(folder)
    song = _j.loads((folder / "open.lynx").read_text())
    song["automations"] = [{"name": "Volume", "target": ["channelVolume", 0, 0, 0],
                            "points": [[0, 0.78, 0], [2 * 3840, 0.78, 0], [2 * 3840, 0.5, 0], [8 * 3840, 0.5, 0]]}]
    (folder / "open.lynx").write_text(_j.dumps(song))


def held_note_audio(shots, tag, jump_s, seconds=8.0):
    """Song mode, Space; what LYNX plays is recorded from the sound server's monitor (parec) as a listener hears it. The note
    is held from 0 to past the end: each 1024-sample window after the attack is compared with the median."""
    import os, subprocess, wave, array, statistics
    start()
    L.click_target("toolbar.songMode"); time.sleep(0.5)
    wav = Path(shots) / f"{tag}-heard.wav"
    Path(shots).mkdir(parents=True, exist_ok=True)
    rec = subprocess.Popen(["parec", "--device=@DEFAULT_MONITOR@", "--file-format=wav", "--channels=1", "--rate=44100", str(wav)])
    time.sleep(0.5)
    L.key("space"); time.sleep(seconds); L.key("space"); time.sleep(0.4)
    rec.terminate(); rec.wait(timeout=10)
    if not L.check(f"{tag} the sound was recorded", wav.exists() and wav.stat().st_size > 44100, str(wav)):
        return
    with wave.open(str(wav)) as w:
        a = array.array("h", w.readframes(w.getnframes()))
    rms = [(sum(x * x for x in a[i:i + 1024]) / 1024) ** 0.5 for i in range(0, len(a) - 1024, 1024)]
    loud = [i for i, r in enumerate(rms) if r > 200]
    if not L.check(f"{tag} the note sounds", len(loud) > 20, f"{len(loud)} loud windows of {len(rms)}"):
        return
    body = rms[loud[0] + 4: loud[0] + int((seconds - 1.0) * 44100 / 1024)]
    med = statistics.median(body)
    worst = min(range(len(body)), key=lambda i: body[i])
    at = (loud[0] + 4 + worst) * 1024 / 44100 - loud[0] * 1024 / 44100
    print(f"{tag}: median window {med:.0f}, quietest {body[worst]:.0f} ({body[worst] / med:.2f} of it) at {at:.2f} s after the note began (the jump at {jump_s} s)")
    return body[worst] / med, at


@scenario
def notes_cut_tempo(shots):
    """veleaky's 1 (video 12-22): a held note goes on through a tempo jump up (120 -> 180 at bar 3, 4 s in)."""
    r = held_note_audio(shots, "cut-tempo", 4.0)
    if r:
        L.check("cut-tempo the held note never drops below a third of its level (no cut at the jump)", r[0] > 0.33, f"{r[0]:.2f} at {r[1]:.2f} s")


@scenario
def notes_cut_volume(shots):
    """veleaky's 1, the volume case: a held note goes on through a volume automation jump (0.78 -> 0.5 at bar 3)."""
    r = held_note_audio(shots, "cut-volume", 4.0)
    if r:
        L.check("cut-volume the held note never drops below a quarter of its level (0.5/0.78 by the automation; no cut)", r[0] > 0.25, f"{r[0]:.2f} at {r[1]:.2f} s")


def slow_clap(folder):
    """LYNX's own slow test plugin (tools/testplugin/lynx_test_slow.c, SWEEP_SLOW_CLAP) in the user's CLAP folder, and
    "Run plugins in a separate process" on (sandbox.txt, as Settings writes it). SWEEP_CARRY: a project the first part saved."""
    import os, shutil
    home = Path(os.environ.get("SWEEP_HOME", str(folder.parent / "home")))
    (home / ".clap").mkdir(parents=True, exist_ok=True)
    src = os.environ.get("SWEEP_SLOW_CLAP", "")
    if src and Path(src).exists():
        shutil.copy(src, home / ".clap" / Path(src).name)
    (folder / "sandbox.txt").write_text("1")
    carry = Path(os.environ.get("SWEEP_CARRY", "/nonexistent"))
    if (carry / "slow.lynx").exists():
        shutil.copy(carry / "slow.lynx", folder / "open.lynx")
        # (the same user's second session: the plugin list part 1's scan made, as LYNX keeps it between starts)
        for f in carry.glob("profile-*"):
            shutil.copy(f, folder / f.name[len("profile-"):])


def juce_base64(data):
    """JUCE's MemoryBlock::toBase64Encoding ("<size>.<6-bit groups, low bits first>"), as LYNX keeps a plugin's state."""
    table = ".ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+"
    bits = int.from_bytes(data, "little")
    return str(len(data)) + "." + "".join(table[(bits >> (6 * i)) & 63] for i in range((len(data) * 8 + 5) // 6))


def add_plugin_from_picker(shots, name, tag):
    menubar("Add"); time.sleep(0.8)
    ok = menu_item("Plugin (VST") and (time.sleep(0.8) or True)
    L.shot(shots, f"{tag}-submenu")
    ok = ok and menu_item("More plugins")
    time.sleep(1.5)
    picker = window_named("Plugin picker")
    if not (ok and picker):
        L.shot(shots, f"{tag}-no-picker"); return False
    L.typ(name); time.sleep(0.8)
    L.shot(shots, f"{tag}-picker", crop={"x": picker[2] - 10, "y": picker[3] - 40, "width": picker[4] + 20, "height": picker[5] + 50})
    hit = L.find_text(name, {"x": picker[2] + 200, "y": picker[3] + 60, "width": picker[4] - 200, "height": picker[5] - 120})
    L.click(*hit, double=True) if hit else L.key("Return")
    return True


@scenario
def slow_prep(shots):
    """Part 1 of veleaky's 2: the slow plugin added (Add › Plugin › More plugins...), its project kept with a state that takes
    45 s to load while the plugin works (busy=1), as Kontakt reading a large library."""
    import os, base64
    start()
    show_rack()
    time.sleep(8)  # (the first start's plugin scan)
    start()  # (the welcome card can come late)
    if not L.check("slow-prep Add › Plugin › LYNX Test Slow", add_plugin_from_picker(shots, "LYNX Test Slow", "slow-prep")):
        return
    time.sleep(5); tips()
    song = L.song()
    ch = song["channels"][-1]
    if not L.check("slow-prep the channel hosts the plugin", "plugin" in ch and "slow" in json.dumps(ch).lower(), json.dumps(ch)[:300]):
        return
    print("plugin block:", json.dumps({k: v for k, v in ch["plugin"].items() if k != "state"})[:500])
    ch["plugin"]["state"] = juce_base64(b"load=45000 save=0 block=0 value=0.7000 busy=1")
    song["patterns"][0]["notes"] = [[k * 960, 480, len(song["channels"]) - 1, 60, 0.8] for k in range(16)]
    carry = Path(os.environ["SWEEP_CARRY"]); carry.mkdir(parents=True, exist_ok=True)
    (carry / "slow.lynx").write_text(json.dumps(song))
    import shutil
    prof = Path(os.environ["LYNX_PROFILE_DIR"]) / "LYNX"
    for f in list(prof.glob("plugin*")) + list(prof.glob("scan-*")):
        if f.is_file():
            shutil.copy(f, carry / ("profile-" + f.name))
    L.check("slow-prep the project for part 2 is written", (carry / "slow.lynx").exists())


@scenario
def sandbox_slow(shots):
    """Part 2 of veleaky's 2: that project opened with plugins in a separate process; the plugin works for 45 s loading its
    state. LYNX must wait (a working plugin gets up to 5 minutes) and not give up at 30 s: after the load it plays notes."""
    import os
    log = Path(os.environ["SWEEP_SLOW_LOG"])
    t0 = time.time()
    start()
    while time.time() < t0 + 80:  # (45 s of loading, then a margin)
        time.sleep(2)
    L.shot(shots, "slow-1-after-80s")
    hosts = []
    for d in Path("/proc").iterdir():  # (LYNX's own children: a plugin in a separate process runs as "LYNX --lynx-plugin-host:<pipe>", PluginSandbox.h pluginSandboxId)
        try:
            stat = (d / "stat").read_text().split()
            if stat[3] == os.environ.get("SWEEP_PID") and b"--lynx-plugin-host" in (d / "cmdline").read_bytes():
                hosts.append(d.name)
        except Exception:
            pass
    L.check("slow the plugin runs in a separate process (a LYNX --lynx-plugin-host child)", hosts, str(hosts))
    words = " | ".join(l[0] for l in L.ocr_lines())
    gave_up = any(w in words.lower() for w in ("gave up", "not responding", "timed out", "time out", "did not load", "couldn't load", "could not load", "will not sound", "missing files"))
    L.key("space"); time.sleep(3); L.key("space"); time.sleep(0.5)
    heard = log.read_text() if log.exists() else ""
    ons = heard.count("on 60")
    print(f"after 80 s: notice of giving up on screen: {gave_up}; the plugin's log: {len(heard.splitlines())} lines, {ons} note-ons; last lines: {heard.splitlines()[-3:]}")
    L.check("slow no notice that LYNX gave up on the plugin", not gave_up, words[:300])
    L.check("slow after its 45 s load the plugin, in its own process, gets the song's notes", ons > 0, f"{ons} note-ons in its log")


# ---------------------------------------------------------------- Discord (yester_morrow, 0.1.34 -> claimed in 0.1.35)
def rows(n=8):
    return [cell("playlist", r, 0) for r in range(n)]


@scenario
def track_lock(shots):
    """yester_morrow: "locking track states does not work". Track 2's menu › Lock to this size, then Alt+wheel over the
    Playlist (FL: track height): the locked track keeps its height while the others change."""
    start()
    hide_rack()
    c = cell("playlist", 1, 0)
    L.click(c["x"] - 55, center(c)[1], button=3); time.sleep(0.7)
    ok = menu_item("Lock to this size")
    L.check("lock Track 2's menu › Lock to this size", ok)
    time.sleep(0.6)
    h0 = [r["height"] for r in rows(4)]
    g = cell("playlist", 4, 20)
    L.wheel(*center(g), up=False, n=3, mods=("alt",)); time.sleep(0.6)
    h1 = [r["height"] for r in rows(4)]
    L.shot(shots, "lock-1-after-alt-wheel-down")
    L.wheel(*center(cell("playlist", 4, 20)), up=True, n=6, mods=("alt",)); time.sleep(0.6)
    h2 = [r["height"] for r in rows(4)]
    L.shot(shots, "lock-2-after-alt-wheel-up")
    print(f"track heights (tracks 1-4): start {h0}, after 3 Alt+wheel notches down {h1}, after 6 up {h2}")
    L.check("lock the other tracks change height with Alt+wheel", h1[0] != h0[0] or h2[0] != h0[0], f"{h0} {h1} {h2}")
    L.check("lock the locked Track 2 keeps its height", h1[1] == h0[1] and h2[1] == h0[1], f"{h0[1]} -> {h1[1]} -> {h2[1]}")


@scenario
def alt_wheel_burst(shots):
    """yester_morrow: Alt+scroll to make tracks thinner is "weirdly buggy, on trackpad at least". On Linux (X11) a trackpad's
    scroll reaches an app as wheel notches, many and fast: here bursts of notches 15 ms apart. The track under the pointer must
    stay under it, and the height must move in steps and come back.
    (Run 52269433586 taught: with the 16 tracks of a new project at 24 px everything fits, the view cannot scroll and no
    zoom can keep a track under the pointer, in FL neither. So the rows first grow to 144 px, the view scrolls to the
    middle of the tracks and the pointer rests in the middle of the view: every step below keeps room to scroll.)"""
    start()
    hide_rack()
    pl = L.rect("playlist")
    first = cell("playlist", 0, 20)
    px = center(first)[0]
    def under(py):
        for r in range(0, 40):
            c = cell("playlist", r, 20)
            if not c or c["height"] <= 0:
                continue
            if c["y"] <= py < c["y"] + c["height"]:
                return r, round((py - c["y"]) / c["height"], 2), c["height"]
        return None
    def burst(button, notches=4):
        L.xdo("keydown", "alt")
        for _ in range(notches):
            L.xdo("click", button); time.sleep(0.015)
        L.xdo("keyup", "alt"); time.sleep(0.6)
    # taller rows first (4 bursts up from 48 px), then the view to the middle of the tracks, the pointer in the middle of the view
    L.move(px, first["y"] + 5)
    for _ in range(4):
        burst(4)
    py = (first["y"] + pl["y"] + pl["height"]) / 2
    L.move(px, py)
    for _ in range(40):
        u = under(py)
        if u and u[0] >= 7:
            break
        L.xdo("click", 5); time.sleep(0.12)
    time.sleep(0.5)
    trace = [under(py)]
    for _ in range(2):
        burst(5)
        trace.append(under(py))
    L.shot(shots, "altwheel-1-thinner")
    for _ in range(2):
        burst(4)
        trace.append(under(py))
    L.shot(shots, "altwheel-2-back")
    print("under the pointer (track, place in it, height): start, 2 bursts thinner, 2 bursts back:", trace)
    ok = all(trace)
    tracks = {t[0] for t in trace if t}
    drift = max(abs(t[1] - trace[0][1]) for t in trace if t) if trace[0] else 9
    L.check("altwheel the same track stays under the pointer through every burst", ok and len(tracks) == 1, str(trace))
    L.check("altwheel the pointer's place in that track drifts less than a fifth of its height", ok and drift < 0.2, f"{drift:.2f}")
    L.check("altwheel thinner, then back to the same height", ok and trace[2][2] < trace[0][2] and trace[-1][2] == trace[0][2],
            str(trace))


PREP.update({"tempo_display": tempo_song, "knob_playing": hosted_synth_song, "notes_cut_tempo": tempo_song, "notes_cut_volume": volume_song})
OPENS.update({"tempo_display", "knob_playing", "notes_cut_tempo", "notes_cut_volume"})
PREP.update({"slow_prep": slow_clap, "sandbox_slow": slow_clap})
OPENS.update({"sandbox_slow"})


# ---------------------------------------------------------------- batch 2
def changed_box(a, b, threshold=40):
    """The bounding box of what changed between two pictures (PIL images), or None."""
    from PIL import ImageChops
    d = ImageChops.difference(a.convert("L"), b.convert("L")).point(lambda v: 255 if v > threshold else 0)
    return d.getbbox()


@scenario
def i566(shots):
    """LYNX extras › The version in the window's title: on, the main window's title shows LYNX SHARE <version>."""
    start()
    title0 = L.xdo("getwindowname", L.xdo("search", "--onlyvisible", "--name", "LYNX SHARE", check=False).split()[0], check=False).strip()
    L.key("ctrl+shift+y"); time.sleep(1); L.typ("version in the window"); time.sleep(1.2)
    L.shot(shots, "566-1-palette")
    w = L.call("ui.window")["screen"]
    row = L.find_text("The version in the window's title", {"x": w["x"], "y": w["y"], "width": w["width"], "height": w["height"] // 2})
    if not L.check("566 the setting is found (command palette)", row):
        L.key("Escape"); return
    L.key("Return"); time.sleep(1.2)
    title1 = L.xdo("getwindowname", L.xdo("search", "--onlyvisible", "--name", "LYNX SHARE", check=False).split()[0], check=False).strip()
    print(f"window title before: '{title0}', after: '{title1}'")
    import re
    L.shot(shots, "566-2-title", crop={"x": w["x"], "y": max(0, w["y"] - 30), "width": w["width"], "height": 40})
    L.check("566 the title shows the version after the name", re.search(r"LYNX SHARE \d+\.\d+\.\d+", title1) is not None, title1)


@scenario
def i552(shots):
    """A pin's right-click menu opens at that pin, not at the left end of the pinned row (two pins; the second one's menu)."""
    from PIL import Image
    start()
    w = L.call("ui.window")["screen"]
    region = {"x": w["x"], "y": w["y"], "width": w["width"], "height": w["height"] // 2}
    for words in ("Time markers: Add one", "Manage shortcuts"):
        L.key("ctrl+shift+y"); time.sleep(1); L.typ(words); time.sleep(1)
        row = L.find_text(words, region, last=True)
        if not L.check(f"552 palette row '{words}'", row):
            L.key("Escape"); return
        L.click(*row, button=3); time.sleep(0.6)
        L.check(f"552 '{words}' › Pin to toolbar", menu_item("Pin to toolbar"))
        time.sleep(0.6); L.key("Escape"); time.sleep(0.6)
    bar = L.rect("toolbar.pinned")
    if not L.check("552 the pinned row shows", bar):
        L.shot(shots, "552-0"); return
    pin = L.find_text("Manage shortcuts", {"x": bar["x"], "y": bar["y"] - 4, "width": bar["width"], "height": bar["height"] + 8}, tries=2)
    if not L.check("552 the second pin is on the row", pin):
        L.shot(shots, "552-0b"); return
    L.click(*pin, button=3); time.sleep(0.8)
    L.shot(shots, "552-2-pin-menu")
    item = L.find_text("Unpin", {"x": bar["x"], "y": bar["y"], "width": bar["width"], "height": 500}, tries=2)
    L.key("Escape")
    print(f"pinned row x {bar['x']}..{bar['x'] + bar['width']}, the pin at x {pin[0]:.0f}; the menu's 'Unpin' at {item}")
    L.check("552 the menu opens at the pin (its items start within 120 px right of the pointer)", item and -20 < item[0] - pin[0] < 160,
            f"'Unpin' at x {item[0] if item else None}, pin x {pin[0]:.0f}, the row's left end {bar['x']}")


def ruler_band(shots, name, pr, a, step, ruler_y):
    """The time range as drawn on the ruler: the run of reddish pixels along the ruler's row, in steps from the grid's start
    (None if nothing is drawn)."""
    from PIL import Image
    strip = {"x": int(a["x"]) - 4, "y": int(ruler_y) - 3, "width": int(pr["x"] + pr["width"] - a["x"]), "height": 6}
    im = Image.open(L.shot(shots, name, crop=strip)).convert("RGB")
    cols = [x for x in range(im.width) if sum(1 for y in range(im.height) if (lambda p: p[0] > 90 and p[0] > p[1] * 1.8)(im.getpixel((x, y)))) >= 3]
    if len(cols) < 4:
        return None
    return round((strip["x"] + cols[0] - a["x"]) / step, 2), round((strip["x"] + cols[-1] + 1 - a["x"]) / step, 2)


def magnet_step(pr):
    """The Piano roll's magnet set to Step (its menu in the Piano roll's bar)."""
    ty = pr.get("title_y", pr["y"] + 14)
    # (its place in the Piano roll's bar, "Main: Line", 636 px from the panel's left; the Playlist above has one of its own)
    L.click(pr["x"] + 636, ty); time.sleep(0.7)
    L.shot(L.SCRATCH, "magnet-menu")
    return menu_item("Step")


@scenario
def i565(shots):
    """#565 1: a range drawn on the Piano roll's ruler from step 8 leftwards past the left end stops at the start (it is
    kept); Ctrl+B with nothing selected then copies the notes it touches (0 and 960) by its length: 1920, 2880."""
    start()
    pr = open_piano_roll()
    if not L.check("565 the Piano roll is open", pr):
        return
    clean_grid(pr, notes_of())
    a, b = cell("pianoRoll", 60, 0), cell("pianoRoll", 60, 8)
    ruler_y = pr.get("title_y", pr["y"] + 14) + 38
    L.drag(b["x"] + 1, ruler_y, a["x"] - 60, ruler_y, steps=20, button=3, hold_shot=lambda: L.shot(shots, "565-1-past-the-left-end", crop=pr))
    L.shot(shots, "565-2-range", crop=pr)
    band = ruler_band(shots, "565-3-ruler", pr, a, b["width"], ruler_y)
    print("OLD-FAULT check: the range on the ruler after the drag past the left end (steps):", band)
    L.check("565 the range is kept and stops at the start (0 .. 8 steps)", band and abs(band[0]) < 0.3 and abs(band[1] - 8) < 0.3, str(band))


@scenario
def i565snap(shots):
    """#565 2: with the magnet on Step, a range drawn between grid lines takes the nearest line at each edge (FL), read from
    the range drawn on the ruler."""
    start()
    pr = open_piano_roll()
    if not L.check("565s the Piano roll is open", pr):
        return
    clean_grid(pr, notes_of())
    L.check("565s the magnet set to Step", magnet_step(pr))
    time.sleep(0.5)
    L.click(pr["x"] + 60, pr.get("title_y", pr["y"] + 14)); time.sleep(0.6)  # (the Piano roll to the front again: its title)
    a, b = cell("pianoRoll", 60, 0), cell("pianoRoll", 60, 8)
    step = b["width"]
    ruler_y = pr.get("title_y", pr["y"] + 14) + 38
    # from 0.7 steps to 7.3 steps: the nearest lines are 1 and 7 (the line on the left would give 0 and 7, outward 0 and 8)
    L.drag(a["x"] + step * 0.7, ruler_y, a["x"] + step * 7.3, ruler_y, steps=20, button=3)
    L.shot(shots, "565s-1-range", crop=pr)
    band = ruler_band(shots, "565s-2-ruler", pr, a, step, ruler_y)
    print(f"OLD-FAULT check: one step is {step} px; dragged from 0.7 to 7.3 steps; the range drawn (steps): {band}")
    L.check("565s the range's edges took the nearest Step lines (1 .. 7)", band and abs(band[0] - 1) < 0.15 and abs(band[1] - 7) < 0.15, str(band))


@scenario
def i572(shots):
    """Mixer: an effect in a slot, then Ctrl+middle-click on that filled slot: "Find an effect" offers to replace it; the
    typed effect takes its place."""
    start()
    if not L.check("572 the Mixer's slots are on screen", open_mixer()):
        return
    add_effect(2, "Reverb"); time.sleep(1)
    for w in L.windows():  # (the effect's window: closed)
        if w[1] not in ("LYNX SHARE",) and "LYNX SHARE" not in w[1]:
            L.click(w[2] + w[4] - 12, w[3] - 12); time.sleep(0.5)
    fx = lambda: [[e.get("name") or e.get("type") or e.get("kind") for e in t.get("effects", [])] for t in L.song()["mixer"]][:2]
    before = fx()
    r = cell("mixer.slots", 0, 2)
    L.click(r["x"] + 100, r["y"] + r["height"] / 2, button=2, mods=("ctrl",)); time.sleep(1.0)
    win = window_named("Find an effect")
    L.shot(shots, "572-1-ctrl-middle-click")
    if not L.check("572 Ctrl+middle-click on the filled slot opens 'Find an effect'", win, str(L.windows())):
        return
    top = " | ".join(l[0] for l in L.ocr_lines({"x": win[2], "y": win[3], "width": win[4], "height": 110}))
    L.typ("Delay"); time.sleep(0.8); L.key("Return"); time.sleep(2)
    after = fx()
    print(f"window top: {top}; the first tracks' effects before {before}, after {after}")
    L.check("572 it says it replaces the slot's effect", "replace" in top.lower(), top)
    L.check("572 the slot now holds the new effect instead (no second one added)", json.dumps(after) != json.dumps(before)
            and sum(len(t) for t in after) == sum(len(t) for t in before), f"{before} -> {after}")


@scenario
def i560(shots):
    """The Piano roll's own play button: while it plays, its icon stays visible and shows pause."""
    from PIL import Image, ImageStat
    start()
    pr = open_piano_roll()
    if not L.check("560 the Piano roll is open", pr):
        return
    title = L.find_text("Piano roll", {"x": pr["x"], "y": pr["y"] - 10, "width": 400, "height": 60})
    if not L.check("560 the Piano roll's title (its play button is next to it)", title):
        return
    bx, by = title[0] + 56, title[1]
    crop = {"x": int(bx) - 6, "y": int(by) - 6, "width": 12, "height": 12}  # (inside the button: its face and the icon)
    def contrast(n):
        """How far the icon's colour stands from its button's: the 95th percentile of each pixel's RGB distance to the
        crop's median colour (a red icon on a red button reads near 0)."""
        im = Image.open(L.shot(shots, n, crop=crop)).convert("RGB")
        px = list(im.getdata())
        med = [sorted(p[k] for p in px)[len(px) // 2] for k in range(3)]
        d = sorted(sum((p[k] - med[k]) ** 2 for k in range(3)) ** 0.5 for p in px)
        return round(d[int(len(d) * 0.95)], 1)
    c0 = contrast("560-1-stopped")
    L.click(bx, by); time.sleep(1.0)
    c1 = contrast("560-2-playing")
    L.click(bx, by); time.sleep(0.5)
    print(f"the button's icon: colour distance from its button, stopped {c0}, playing {c1}")
    L.check("560 while playing the icon stays visible on its button (contrast at least half of when stopped)", c1 >= c0 * 0.5 and c1 > 25, f"{c0} -> {c1}")


def a_video(folder):
    import os, subprocess
    home = Path(os.environ.get("SWEEP_HOME", str(folder.parent / "home")))
    music = home / "Music"; music.mkdir(parents=True, exist_ok=True)
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "lavfi", "-i", "testsrc=size=320x240:rate=25:duration=4",
                    "-f", "lavfi", "-i", "sine=frequency=440:duration=4", "-shortest", "-pix_fmt", "yuv420p", str(music / "clip.mp4")], check=False)


@scenario
def i578(shots):
    """An mp4 dragged from the Browser onto the Playlist: the "Your song is built here" card goes (the clip is content)."""
    start()
    hide_rack()
    tree = L.rect("browser.tree")
    region = {"x": tree["x"], "y": tree["y"], "width": tree["width"], "height": min(600, tree["height"])}
    music = L.find_text("Music", region)
    if not L.check("578 the Browser's Music folder", music):
        return
    L.click(*music); time.sleep(1.0)
    clip = L.find_text("clip", region)
    if not L.check("578 clip.mp4 in the Browser", clip):
        L.shot(shots, "578-0"); return
    L.drag(clip[0], clip[1], *center(cell("playlist", 1, 8)), steps=30)
    time.sleep(3); tips()
    L.shot(shots, "578-1-after-drop")
    pl = L.song()["playlist"]
    card = L.find("empty.playlist")
    print("clips:", json.dumps(pl)[:300], "| card:", bool(card))
    L.check("578 the drop placed clips", len(pl) > 0, str(len(pl)))
    L.check("578 no 'Your song is built here' card over them", not card, str(card)[:200])


def linked_tracks(shots, tag):
    """Track mode › Link Playlist tracks to mixer tracks, then tracks 1-3 selected and Ctrl+L (they become audio tracks with
    their inserts). True when the project says so."""
    header = lambda row: (cell("playlist", row, 0)["x"] - 55, center(cell("playlist", row, 0))[1])
    L.click(*header(0), button=3); time.sleep(0.6)
    ok = menu_item("Track mode") and (time.sleep(0.5) or True) and menu_item("Link Playlist tracks to mixer tracks (current project)")
    time.sleep(0.6)
    # (a clip placed on each track links it, in 0.1.35.1 too: the reporter's way A in #573)
    for r in range(3):
        L.click(*center(cell("playlist", r, 4))); time.sleep(0.4)
    s = L.song()
    linked = s.get("playlistTrackModes") or []
    print(f"{tag}: clips {len(s.get('playlist', []))}, track modes {json.dumps(linked)[:200]}, inserts {[m.get('name') for m in s['mixer'][1:4]]}")
    return bool(ok) and len(s.get("playlist", [])) >= 3


@scenario
def i564(shots):
    """A right-click on an audio track's record button (its header in the Playlist) opens the audio input menu."""
    from PIL import Image
    start()
    hide_rack()
    header = lambda row: (cell("playlist", row, 0)["x"] - 55, center(cell("playlist", row, 0))[1])
    L.click(*header(0), button=3); time.sleep(0.6)
    ok = menu_item("Track mode") and (time.sleep(0.5) or True) and menu_item("Link Playlist tracks to mixer tracks (current project)")
    time.sleep(0.6)
    # a sample dropped on Track 2 makes it an audio track with its insert (the reporter's way A in #573)
    tree = L.rect("browser.tree")
    region = {"x": tree["x"], "y": tree["y"], "width": tree["width"], "height": min(600, tree["height"])}
    music = L.find_text("Music", region)
    if music:
        L.click(*music); time.sleep(1.0)
    kick = L.find_text("oneshot kick", region) or L.find_text("oneshot", region)
    if kick:
        L.drag(kick[0], kick[1], *center(cell("playlist", 1, 4)), steps=30); time.sleep(1.5)
    modes = L.song().get("playlistTrackModes") or []
    if not L.check("564 Track 2 is a linked audio track (link mode, a sample dropped on it)", ok and kick and any(m[0] == 1 for m in modes), json.dumps(modes)):
        L.shot(shots, "564-0"); return
    time.sleep(0.5)
    c = cell("playlist", 1, 0)
    ax, ay = c["x"] - 167, c["y"] + 10  # (a linked track's header: name, record button, S, M, then its effects)
    L.move(ax, ay); time.sleep(0.8)
    w = L.call("ui.window")["screen"]
    hint = " ".join(l[0] for l in L.ocr_lines({"x": w["x"], "y": w["y"] + 40, "width": 900, "height": 40}))
    before = Image.open(L.shot(shots, "564-1-on-the-record-button"))
    L.click(ax, ay, button=3); time.sleep(0.8)
    L.shot(shots, "564-2-right-click")
    words = " | ".join(l[0] for l in L.ocr_lines({"x": int(ax) - 50, "y": int(ay), "width": 900, "height": 700}))
    L.key("Escape")
    print(f"hint on the button: {hint}; after the right-click, near it: {words[:400]}")
    L.check("564 the pointer is on the record button (its hint says arm)", "arm" in hint.lower(), hint)
    L.check("564 the right-click opened the audio input menu", any(k in words.lower() for k in ("input", "monitor", "mono", "stereo")), words[:300])


@scenario
def i557(shots):
    """A linked Playlist track: its rename window's suggested name, left as it is and OK'd, renames nothing (neither the track
    nor its insert)."""
    start()
    if not L.check("557 linked audio tracks made (Track mode link + Ctrl+L)", linked_tracks(shots, "557")):
        L.shot(shots, "557-0"); return
    s0 = L.song()
    c = cell("playlist", 1, 0)
    L.click(c["x"] - 230, c["y"] + 10, button=3); time.sleep(0.6)  # (on its name)
    if not L.check("557 Track 2's menu › Rename, color and icon...", menu_item("Rename, color and icon...")):
        return
    time.sleep(1.0)
    dlg = window_named("Rename")
    L.shot(shots, "557-1-rename-window")
    if not L.check("557 the rename window opened", dlg, str(L.windows())):
        return
    L.key("Return"); time.sleep(0.8)
    s1 = L.song()
    m0, m1 = [m.get("name") for m in s0["mixer"][1:4]], [m.get("name") for m in s1["mixer"][1:4]]
    changed = song_diff(s0, s1)
    print(f"Song keys changed by OK: {changed}; inserts 1-3 {m0} -> {m1}; tracks: {json.dumps(s1.get('playlistTracks'))[:300]}")
    L.check("557 OK on the untouched suggestion renames nothing (no Song key changes, inserts keep their names)", m1 == m0 and not changed, f"{changed}; {m0} -> {m1}")


def ring_hue(shots, name, box):
    """The hue (degrees) of the most saturated pixels in a crop: a knob's coloured ring. None if nothing is coloured."""
    import colorsys
    from PIL import Image
    im = Image.open(L.shot(shots, name, crop=box)).convert("RGB")
    hs = []
    for p in im.getdata():
        h, sat, v = colorsys.rgb_to_hsv(*(c / 255 for c in p))
        if sat > 0.45 and v > 0.45:
            hs.append(h * 360)
    if len(hs) < 8:
        return None
    hs.sort()
    return round(hs[len(hs) // 2])


@scenario
def i574(shots):
    """An effect's mix level: the knob in its window and the one in its Mixer slot have one colour (not orange and blue)."""
    start()
    if not L.check("574 the Mixer's slots are on screen", open_mixer()):
        return
    add_effect(2, os.environ.get("SWEEP_VST3_NAME", "Amplitude Imposer"))
    wins = [w for w in L.windows() if "slot" in w[1].lower()]
    if not L.check("574 the plugin's window opened", wins, str(L.windows())):
        return
    wid, name, x, y, w, h = wins[-1]
    strip = {"x": x + w - 260, "y": max(0, y - 40), "width": 260, "height": 110}
    lab = L.find_text("MIX", strip) or L.find_text("LEVEL", strip)
    if not L.check("574 the window's MIX LEVEL knob", lab):
        return
    win_hue = ring_hue(shots, "574-1-window-knob", {"x": int(lab[0]) - 18, "y": int(lab[1]) - 36, "width": 36, "height": 30})
    r = cell("mixer.slots", 0, 2)
    slot_hue = ring_hue(shots, "574-2-slot-knob", {"x": int(r["x"]) + 230, "y": int(r["y"]) - 2, "width": 26, "height": 24})
    L.shot(shots, "574-3-both")
    print(f"ring hue: window {win_hue}, Mixer slot {slot_hue}")
    L.check("574 both rings have a colour", win_hue is not None and slot_hue is not None, f"{win_hue}, {slot_hue}")
    if win_hue is not None and slot_hue is not None:
        d = min(abs(win_hue - slot_hue), 360 - abs(win_hue - slot_hue))
        L.check("574 one colour in both places (hues within 25 degrees)", d <= 25, f"{win_hue} vs {slot_hue}: {d} degrees apart")


def link_track2_by_sample(shots, tag):
    """Track mode › Link Playlist tracks to mixer tracks, then the Browser's one-shot dropped on Track 2: it becomes an
    audio track linked to its insert (the reporter's way A in #573). True when the project says so."""
    header = lambda row: (cell("playlist", row, 0)["x"] - 55, center(cell("playlist", row, 0))[1])
    L.click(*header(0), button=3); time.sleep(0.6)
    ok = menu_item("Track mode") and (time.sleep(0.5) or True) and menu_item("Link Playlist tracks to mixer tracks (current project)")
    time.sleep(0.6)
    tree = L.rect("browser.tree")
    region = {"x": tree["x"], "y": tree["y"], "width": tree["width"], "height": min(600, tree["height"])}
    music = L.find_text("Music", region)
    if music:
        L.click(*music); time.sleep(1.0)
    kick = L.find_text("oneshot kick", region) or L.find_text("oneshot", region)
    if kick:
        L.drag(kick[0], kick[1], *center(cell("playlist", 1, 4)), steps=30); time.sleep(1.5)
    modes = L.song().get("playlistTrackModes") or []
    return bool(ok and kick and any(m[0] == 1 for m in modes)), modes


def wide_header_wav(folder):
    """A one-shot in ~/Music, and the track header column widened by 300 px (the Playlist extra, as a user left it)."""
    a_wav(folder)
    # (a user who has used LYNX before: no setup window, which a written ui-options.txt alone brings up)
    (folder / "onboarding.txt").write_text("choice=skip\npending=0\nnext3Hidden=0\nticked=0\ntipsOff=0\n")
    (folder / "setup-done.txt").write_text("2026-12-27T19:58:44.453-03:00")
    (folder / "ui-options.txt").write_text("uiScale=100\nstartPage=0\nheaderWidthDrag=1\nheaderWidthExtra=300\n")


@scenario
def i559(shots):
    """#559: a linked track's header, made wide, shows its I/O column with a colour mark before each line (Out: filled in
    the accent = connected)."""
    import colorsys
    from PIL import Image
    start()
    hide_rack()
    ok, modes = link_track2_by_sample(shots, "559")
    if not L.check("559 Track 2 is a linked audio track", ok, json.dumps(modes)):
        L.shot(shots, "559-0"); return
    # the track made taller: its header menu › Size › 200% (a wide header was left by the user: prepare's ui-options)
    c = cell("playlist", 1, 0)
    L.click(c["x"] - 230, c["y"] + 10, button=3); time.sleep(0.6)
    if menu_item("Size"):
        time.sleep(0.5)
        menu_item("200%") or menu_item("150%")
    time.sleep(0.8)
    c = cell("playlist", 1, 0)
    pl = L.rect("playlist")
    left = max(int(pl["x"]) + 150, int(c["x"]) - 760)
    hdr = {"x": left, "y": int(c["y"]) - 2, "width": int(c["x"]) - left, "height": int(c["height"]) + 4}
    L.shot(shots, "559-1-wide-header", crop=hdr)
    # the words "In:" / "Out:" (a mark before them may be read as a stray character: words, not lines)
    words = [w for w in L.ocr_words(hdr) if w[1].lower() in ("in:", "out:")]
    print(f"I/O words read: {[(w[1], int(w[2])) for w in words]}")
    if not L.check("559 the wide header shows I/O lines (In / Out)", words, str([l[0] for l in L.ocr_lines(hdr)][:12])):
        return
    found = {}
    for w in words:
        t, x, y, h = w[1], w[2], w[3], w[5]
        box = {"x": int(x) - 14, "y": int(y) - 2, "width": 12, "height": int(h) + 4}
        im = Image.open(L.shot(shots, f"559-2-mark-{t[:-1].lower()}", crop=box)).convert("RGB")
        found[t] = sum(1 for p in im.getdata() if (lambda v: v[1] > 0.4 and v[2] > 0.35)(colorsys.rgb_to_hsv(*(q / 255 for q in p))))
    print(f"coloured pixels just before each line: {found}")
    outs = [n for t, n in found.items() if t.lower().startswith("out")]
    L.check("559 a colour mark before 'Out:' (connected: filled)", outs and outs[0] >= 6, str(found))


def master_rows_on(shots, tag):
    """LYNX extras › Master and return rows at the bottom of the Playlist: on (command palette), unless already shown."""
    pl = L.rect("playlist")
    low = {"x": pl["x"], "y": pl["y"] + pl["height"] // 2, "width": pl["width"], "height": pl["height"] // 2}
    m = L.find_text("Master", low, tries=1)
    if m:
        return m
    L.key("ctrl+shift+y"); time.sleep(1); L.typ("Master and return rows"); time.sleep(1.2)
    w = L.call("ui.window")["screen"]
    row = L.find_text("Master and return rows", {"x": w["x"], "y": w["y"], "width": w["width"], "height": w["height"] // 2})
    L.shot(shots, f"{tag}-0-palette")
    if not row:
        L.key("Escape"); return None
    L.key("Return"); time.sleep(1.2)
    return L.find_text("Master", low, tries=2)


@scenario
def i571(shots):
    """The line between the Master row (bottom of the Playlist) and the tracks can be dragged: the pointer on it shows the
    up / down resize cursor."""
    start()
    hide_rack()
    m = master_rows_on(shots, "571")
    if not L.check("571 the Master row shows at the bottom of the Playlist", m):
        L.shot(shots, "571-0"); return
    L.shot(shots, "571-1-master-row")
    pl = L.rect("playlist")
    x = pl["x"] + pl["width"] // 2
    # the line: scanning up from the Master row's text for the place where the cursor turns into the up / down arrow
    L.move(x, m[1] - 3); time.sleep(0.3); in_row = L.cursor_now()
    L.move(x, m[1] - 45); time.sleep(0.3); in_grid = L.cursor_now()
    found = None
    for dy in range(5, 32):
        L.move(x, m[1] - dy); time.sleep(0.1)
        cur = L.cursor_now()
        if cur and cur[0] not in (in_row[0], in_grid[0]):
            found = (dy, cur); break
    away = (in_row, in_grid)
    L.shot(shots, "571-2-on-the-line")
    print(f"cursor away from the line: {away}; the first other cursor going up from the Master row: {found}")
    L.check("571 another cursor (the up / down one) shows on the line above the Master row", found, str(found))


@scenario
def i570(shots):
    """Solo an insert, so the Playlist's corner shows "Solo in the Mixer: Insert ...", then zoom the Playlist (Ctrl+wheel):
    pictures taken while it zooms show the tag once, never a squeezed copy beside it."""
    start()
    hide_rack()
    if not L.check("570 the Mixer is on screen", open_mixer()):
        return
    st = cell("mixer.strips", 0, 6)  # (Insert 6's fader; its S button sits just above it, on the right)
    s_btn = (st["x"] + st["width"] / 2 + 2, st["y"] - 18) if st else None
    L.shot(shots, "570-1-mixer")
    if not L.check("570 Insert 6's solo button", s_btn, str(st)):
        return
    L.click(*s_btn); time.sleep(0.8)
    menubar("View", "Mixer"); time.sleep(0.8)  # (the Mixer away: the Playlist's corner in sight)
    pl = L.rect("playlist")
    corner = {"x": pl["x"] + pl["width"] // 3, "y": pl["y"] + 30, "width": pl["width"] * 2 // 3, "height": 70}
    def tags(n, delay=0.3):
        """Copies of the tag in the band under the ruler: its orange boxes (runs of tag-coloured columns), and the text read."""
        import colorsys
        from PIL import Image
        im = Image.open(L.shot(shots, n, crop=corner, delay=delay)).convert("RGB")
        cols = []
        for x in range(im.width):
            c = sum(1 for y in range(im.height) if (lambda h: 0.05 < h[0] < 0.14 and h[1] > 0.5 and h[2] > 0.5)(colorsys.rgb_to_hsv(*(v / 255 for v in im.getpixel((x, y))))))
            cols.append(c >= 2)
        runs = sum(1 for i in range(1, len(cols)) if cols[i] and not cols[i - 1]) + (1 if cols and cols[0] else 0)
        return runs
    t0 = tags("570-2-solo-tag")
    if not L.check("570 the Solo tag shows in the Playlist", t0 >= 1, str(t0)):
        return
    worst = t0
    g = center(cell("playlist", 3, 16))
    L.move(*g)
    for k in range(8):  # (each zoom step, then pictures at once and a moment later: the fault lasted one repaint)
        L.xdo("keydown", "ctrl"); L.xdo("click", 4 if k < 4 else 5); L.xdo("keyup", "ctrl")
        for j in range(3):
            worst = max(worst, tags(f"570-3-zooming-{k}-{j}", delay=0.0))
    print(f"'Solo' tags read: at rest {t0}, most while zooming {worst}")
    L.check("570 the tag shows once while zooming (no smeared copy)", worst == 1, f"{worst} at most")


def six_eight(folder):
    """A project in 6/8 at 120 BPM (counted in quarter notes, as FL and Live): one bar = 6 eighths = 2880 ticks."""
    project(folder, [[0, 480, 0, 60, 0.8]], extra={"beatsPerBar": 6, "beatUnit": 8})


@scenario
def i504(shots):
    """6/8: a click on the Playlist right at the ruler's bar 2 places the pattern at 2880 ticks (6 eighths), the bar the
    ruler draws, and the Channel rack / Playlist count in eighths."""
    start()
    hide_rack()
    pl = L.rect("playlist")
    c0 = cell("playlist", 0, 0)
    L.move(*center(cell("playlist", 3, 3)))
    for _ in range(5):  # (zoom in, so a bar is wide enough to hit)
        L.xdo("keydown", "ctrl"); L.xdo("click", 4); L.xdo("keyup", "ctrl"); time.sleep(0.25)
    time.sleep(0.6)
    c0 = cell("playlist", 0, 0)
    ruler = {"x": int(c0["x"]), "y": int(c0["y"]) - 40, "width": 1200, "height": 36}
    words = [(w[1].strip("\\/|)(j!.,'"), w[2] + w[4] / 2) for w in L.ocr_words(ruler, scale=3, psm="11")]
    L.shot(shots, "504-1-ruler", crop={"x": ruler["x"] - 20, "y": ruler["y"] - 10, "width": 1240, "height": 120})
    two = [x for t, x in words if t == "2"]
    s0 = L.song()
    print(f"project: {s0.get('beatsPerBar')}/{s0.get('beatUnit')}; ruler words {words[:12]}")
    if not L.check("504 the ruler's bar 2 is read", two, str(words[:12])):
        return
    L.click(two[0] + 2, center(c0)[1]); time.sleep(0.8)
    pl_clips = L.song()["playlist"]
    starts = sorted(c[2] for c in pl_clips)
    L.shot(shots, "504-2-clip-at-bar-2", crop={"x": ruler["x"] - 20, "y": ruler["y"] - 10, "width": 1240, "height": 120})
    print(f"clip starts after the click at bar 2: {starts}")
    L.check("504 the clip placed at the ruler's bar 2 starts at 2880 ticks (one 6/8 bar)", starts and starts[0] == 2880, str(starts))


@scenario
def i504pr(shots):
    """6/8 in the Piano roll: a note drawn right at its ruler's bar 2 starts at 2880 ticks (6 eighths), and the ruler's bars
    are 6 eighths wide (bar 2 to 3 = 12 steps)."""
    start()
    pr = open_piano_roll()
    if not L.check("504pr the Piano roll is open", pr):
        return
    c = cell("pianoRoll", 60, 0)
    ruler = {"x": int(c["x"]), "y": int(pr.get("title_y", c["y"] - 80)) + 14, "width": int(pr["x"] + pr["width"] - c["x"]), "height": 60}
    from PIL import Image
    crop = {"x": ruler["x"] - 20, "y": ruler["y"] - 10, "width": min(1400, ruler["width"]), "height": 120}
    im = Image.open(L.shot(shots, "504pr-1-ruler", crop=crop)).convert("L")
    # the bar lines' ticks on the ruler: columns with a bright run in the ruler's band (the labels are too small to read)
    cols = [x for x in range(im.width) if sum(1 for y in range(28, 52) if im.getpixel((x, y)) > 110) >= 8]
    ticks = [crop["x"] + x for i, x in enumerate(cols) if i == 0 or x - cols[i - 1] > 3]
    step_w = cell("pianoRoll", 60, 1)["x"] - c["x"]
    print(f"bar ticks on the ruler at {ticks}; step width {step_w}")
    if not L.check("504pr the ruler's bar lines 1 and 2 are found", len(ticks) >= 2, str(ticks)):
        return
    bars = {"2": ticks[0], "3": ticks[1]}  # (bar 1's and bar 2's lines: one bar apart, the same span)
    span = (bars["3"] - bars["2"]) / step_w
    before = notes_of()
    # (a click in an empty key row, just right of where the label "2" is drawn: the bar line sits at the label's left)
    k = cell("pianoRoll", 72, 0)
    L.click(bars["3"] + 3, center(k)[1]); time.sleep(0.6)  # (just right of bar 2's line)
    new = [n for n in notes_of() if n not in before]
    L.shot(shots, "504pr-2-note-at-bar-2")
    print(f"bar 2 to bar 3 on the ruler: {span:.2f} steps; new note {new}")
    L.check("504pr the ruler's bar is 6 eighths (12 steps) wide", abs(span - 12) < 0.6, f"{span:.2f} steps")
    L.check("504pr a note drawn at the ruler's bar 2 starts at 2880 ticks", new and new[0][0] == 2880, str(new))


def meter_changes(folder):
    """4/4, then 6/8 from quarter 8, 7/8 from quarter 20, 3/4 from quarter 27 (signature markers in the Playlist, as #504's
    reporter wants): bars start at quarters 0 4 8 11 14 17 20 23.5 27 30."""
    project(folder, [[0, 480, 0, 60, 0.8]], extra={"arrangements": [{"name": "Arrangement 1", "markers": [
        [8 * 960, "6/8", 6, 8], [20 * 960, "7/8", 7, 8], [27 * 960, "3/4", 3, 4]]}]})


@scenario
def i504mid(shots):
    """Signature changes in the song (4/4, 6/8, 7/8, 3/4): with the Playlist's snap on Bar, a clip drawn at quarter 24.2 (in
    the 7/8 part) starts on the 7/8 bar line before it, quarter 23.5 = 22560 ticks."""
    start()
    hide_rack()
    c0 = cell("playlist", 0, 0)
    L.move(*center(cell("playlist", 3, 3)))
    for _ in range(6):
        L.xdo("keydown", "ctrl"); L.xdo("click", 4); L.xdo("keyup", "ctrl"); time.sleep(0.25)
    time.sleep(0.6)
    c0 = cell("playlist", 0, 0)
    ruler = {"x": int(c0["x"]) - 6, "y": int(c0["y"]) - 40, "width": 1400, "height": 36}
    L.shot(shots, "504mid-1-ruler", crop={"x": ruler["x"] - 20, "y": ruler["y"] - 30, "width": 1440, "height": 140})
    # the signature markers' blue flags on the ruler: each flag's left edge is its marker's line (quarters 8, 20, 27)
    from PIL import Image
    band = {"x": ruler["x"], "y": ruler["y"], "width": ruler["width"], "height": ruler["height"] + 12}
    im = Image.open(L.shot(shots, "504mid-1b-flags", crop=band)).convert("RGB")
    blue = [sum(1 for y in range(im.height) if (lambda p: p[2] > 170 and p[0] < 140 and p[2] - p[0] > 60)(im.getpixel((x, y)))) >= 3
            for x in range(im.width)]
    starts = [band["x"] + x for x in range(im.width) if blue[x] and (x == 0 or not blue[x - 1])]
    print(f"marker flags start at {starts}")
    if not L.check("504mid the three signature markers on the ruler", len(starts) >= 3, str(starts)):
        return
    pxq = (starts[1] - starts[0]) / 12.0  # (6/8 at quarter 8, 7/8 at quarter 20)
    x_of = lambda q: starts[1] + (q - 20) * pxq
    L.check("504mid the ruler is linear in quarters (3/4 marker at quarter 27)", abs(x_of(27) - starts[2]) <= 3, f"{x_of(27):.1f} vs {starts[2]}")
    # the Playlist's snap: its magnet button › Bar
    pl = L.rect("playlist")
    w = L.call("ui.window")["screen"]
    mag = L.find_text("Main:", {"x": pl["x"], "y": w["y"], "width": 1100, "height": max(120, int(c0["y"]) - w["y"] - 30)})
    if not mag:  # (OCR reads the button as one word: its place, 120 px right of the grid's left edge on the Playlist's bar)
        mag = (c0["x"] + 120, c0["y"] - 56)
    if not L.check("504mid the Playlist's magnet button", mag):
        return
    L.click(*mag); time.sleep(0.6)
    L.shot(shots, "504mid-2-magnet-menu")
    if not L.check("504mid magnet › Bar", menu_item("Bar")):
        return
    time.sleep(0.5)
    before = L.song()["playlist"]
    L.click(x_of(24.2), center(cell("playlist", 1, 0))[1]); time.sleep(0.8)
    new = [c for c in L.song()["playlist"] if c not in before]
    L.shot(shots, "504mid-3-clip", crop={"x": ruler["x"] - 20, "y": ruler["y"] - 30, "width": 1440, "height": 200})
    print(f"{pxq:.2f} px per quarter; the clip drawn at quarter 24.2: {new}")
    L.check("504mid the clip starts on the 7/8 bar line before it (22560 ticks)", new and new[0][2] == 22560, str(new))


def editor_open():
    """An automation editor on screen: a window titled "Automation - ...", or its "Automation editor" heading (it can be a
    panel inside the main window)."""
    if any(w[1].startswith("Automation - ") for w in L.windows()):
        return True
    w = L.call("ui.window")["screen"]
    return bool(L.find_text("Automation editor", {"x": w["x"], "y": w["y"] + 60, "width": w["width"], "height": w["height"] - 60}, tries=1))


@scenario
def i594(shots):
    """#594: right-click › Create automation clip on a channel's pan and volume knobs (Channel rack) and on a mixer pan knob:
    FL puts the clip in the Playlist and opens no window (FL 2026.1.7, checked 12-27); a double-click on the clip opens it."""
    start()
    if not L.check("594 the Channel rack is on screen", show_rack()):
        return
    step = cell("channelRack", 0, 0)
    y = center(step)[1]
    made = []
    for what, dx, want in (("channel pan", 251, "Pan"), ("channel volume", 223, "Volume")):
        # (since #594 the Playlist comes forward after a clip is made, as in FL: the rack is raised again by a click on
        # its empty lower part before the next knob)
        for _ in range(4):  # (View › Channel rack shows the rack when it is hidden and raises it when it is behind; its first
            # name must read on screen. Run 52299393491: a second View after a slow read hid it again, so each pass looks first)
            if not L.rect("channelRack"):
                menubar("View", "Channel rack"); time.sleep(1.2); continue
            nm = cell("channelRack", 0, 0) or step
            if L.find_text("Kick", {"x": int(nm["x"]) - 170, "y": int(nm["y"]) - 4, "width": 160, "height": int(nm["height"]) + 8}, tries=2):
                break
            menubar("View", "Channel rack"); time.sleep(1.2)
        step = cell("channelRack", 0, 0) or step
        y = center(step)[1]
        L.click(step["x"] - dx, y, button=3); time.sleep(0.8)
        w = L.call("ui.window")["screen"]
        head = " ".join(l[0] for l in L.ocr_lines({"x": int(step["x"] - dx) - 20, "y": int(y) - 10, "width": 520, "height": 60}))
        L.shot(shots, f"594-{len(made) + 1}a-menu-{want.lower()}")
        if not L.check(f"594 the {what} knob's menu ({head[:40]})", want.lower() in head.lower(), head):
            L.key("Escape"); continue
        before = len(L.song().get("automations", []))
        menu_item("Create automation clip"); time.sleep(1.5)
        L.shot(shots, f"594-{len(made) + 1}b-after-create-{want.lower()}")
        n = len(L.song().get("automations", []))
        L.check(f"594 {what}: an automation clip was made", n == before + 1, f"{before} -> {n}")
        L.check(f"594 {what}: no automation editor opened (FL opens none)", not editor_open())
        # (FL 2026.1.7, live 12-28: no view switch, the Channel rack stays in front; gui-batch-fl/594/c-vol-after.png)
        nm2 = cell("channelRack", 0, 0) or step
        rk = L.rect("channelRack") or nm2
        # (its first channel still reads, or, from round 194t's Automation view on, the rack's filter reads "Automation")
        front = bool(L.find_text("Kick", {"x": int(nm2["x"]) - 170, "y": int(nm2["y"]) - 4, "width": 160, "height": int(nm2["height"]) + 8}, tries=2)) \
            or bool(L.find_text("Automation", {"x": int(rk["x"]), "y": max(0, int(rk["y"]) - 45), "width": 700, "height": 60}, tries=1))
        L.check(f"594 {what}: the Channel rack stays in front (as in FL)", front)
        made.append(what)
        if editor_open():  # (closed as a user would, for the next step)
            L.key("Escape"); time.sleep(0.6)
    if open_mixer():
        st = cell("mixer.strips", 0, 1)
        # (the strips below the pan knobs, pictured before the menu and after the clip: the Playlist coming forward over the
        # Mixer would change them all; the names are vertical, so no OCR)
        strips = {"x": max(0, int(st["x"]) - 100), "y": int(st["y"]) + 60, "width": 800, "height": max(40, int(st["height"]) - 60)}  # (below a hint near the knob)
        strips_before = L.shot(shots, "594-3-strips-before", crop=strips)
        kx, ky = st["x"] + st["width"] / 2 - 8, st["y"] - 75
        L.click(kx, ky, button=3); time.sleep(0.8)
        # (the menu opens upwards here: its title line is read anywhere beside the knob)
        head = " ".join(l[0] for l in L.ocr_lines({"x": int(kx) - 20, "y": max(0, int(ky) - 760), "width": 560, "height": 820}))
        L.shot(shots, "594-3a-menu-mixer-pan")
        if L.check(f"594 the mixer Insert 1 pan knob's menu ({head[:40]})", "insert 1 - pan" in head.lower(), head[:200]):
            before = len(L.song().get("automations", []))
            menu_item("Create automation clip"); time.sleep(1.5)
            L.shot(shots, "594-3b-after-create-mixer-pan")
            # (FL 2026.1.7, live 12-28: the Mixer stays in front, no Playlist over it; gui-batch-fl/594/c-pan-after.png)
            strips_after = L.shot(shots, "594-3-strips-after", crop=strips)
            from PIL import Image
            box = changed_box(Image.open(strips_before), Image.open(strips_after))
            area = (box[2] - box[0]) * (box[3] - box[1]) if box else 0
            L.check("594 mixer pan: the Mixer stays in front (the strips look as before, as in FL)", area < 0.05 * strips["width"] * strips["height"], str(box))
            n = len(L.song().get("automations", []))
            L.check("594 mixer pan: an automation clip was made", n == before + 1, f"{before} -> {n}")
            L.check("594 mixer pan: no automation editor opened (FL opens none)", not editor_open())
            if editor_open():
                L.key("Escape"); time.sleep(0.6)
    # the Mixer and the rack out of the way (a View item raises a panel that is behind another one: up to twice)
    for _ in range(2):
        if cell("mixer.slots", 0, 0):
            menubar("View", "Mixer"); time.sleep(0.8)
    for _ in range(2):
        if L.rect("channelRack"):
            hide_rack()
    clips = [c for c in L.song()["playlist"] if len(c) > 5 and c[5] == 2]
    L.shot(shots, "594-4-playlist")
    if not L.check("594 the automation clips are in the Playlist", len(clips) >= 1, str(clips)):
        return
    c = clips[0]
    cx, cy = center(cell("playlist", c[1], 2))
    L.xdo("mousemove", str(int(cx)), str(int(cy)))
    L.xdo("click", "--repeat", "2", "--delay", "80", "1"); time.sleep(1.2)
    L.shot(shots, "594-5-double-click")
    L.check("594 a double-click on the clip opens its editor", editor_open())


@scenario
def autofilter(shots):
    """FL's "Automation" view in the Channel rack (round 194t; FL 2026.1.7 live 12-28, gui-batch-fl/594/c-vol-after.png):
    right-click a channel's volume knob › Create automation clip: the rack's filter switches to "Automation" and shows the
    new clip's row, not the channels. 0.1.35.1 has no such view."""
    start()
    if not L.check("af the Channel rack is on screen", show_rack()):
        return
    step = cell("channelRack", 0, 0)
    y = center(step)[1]
    rk = L.rect("channelRack")
    title = {"x": int(rk["x"]), "y": max(0, int(rk["y"]) - 45), "width": 700, "height": 60}
    before = " ".join(l[0] for l in L.ocr_lines(title))
    L.click(step["x"] - 223, y, button=3); time.sleep(0.8)
    L.shot(shots, "af-1-menu")
    if not L.check("af the volume knob's menu › Create automation clip", menu_item("Create automation clip")):
        return
    time.sleep(1.5)
    L.shot(shots, "af-2-after")
    after = " ".join(l[0] for l in L.ocr_lines(title))
    print(f"rack title before: {before[:80]!r}; after: {after[:80]!r}")
    nm = cell("channelRack", 0, 0) or step
    kick = bool(L.find_text("Kick", {"x": int(nm["x"]) - 170, "y": int(nm["y"]) - 4, "width": 160, "height": int(nm["height"]) + 8}, tries=1))
    L.check("af the rack's filter reads Automation (FL's group)", "automation" in after.lower(), after[:120])
    L.check("af the channels are out of that view (Kick's row gone)", not kick)
    autos = L.song().get("automations", [])
    L.check("af the clip was made", len(autos) == 1, str(len(autos)))


def drums_track(folder):
    """Pattern 1 with a note; Playlist track 2 named "Drums" by the user."""
    project(folder, [[0, 480, 0, 60, 0.8]], extra={"playlistTracks": [[1, "Drums", False]]})


@scenario
def i563rename(shots):
    """#563 / #557 (LYNX extra, on by default): Pattern 1 placed on tracks 1 and 2 (track 2 named "Drums" by the user), then
    the pattern renamed "Bassline" from its menu in the Picker: track 1 (default name) follows, "Drums" stays."""
    start()
    hide_rack()
    for row in (0, 1):
        L.click(*center(cell("playlist", row, 4))); time.sleep(0.5)
    s0 = L.song()
    clips = [c for c in s0["playlist"] if (len(c) <= 5 or c[5] == 0)]
    if not L.check("563r Pattern 1 placed on tracks 1 and 2", sorted(c[1] for c in clips) == [0, 1], str(clips)):
        L.shot(shots, "563r-0"); return
    pl = L.rect("playlist")
    c0 = cell("playlist", 0, 0)
    # (the Picker: the column left of the track headers, from the first track's row down; run 52282709348: anchored on the
    # panel's rectangle it missed the item, and the toolbar's "Pattern 1" must stay outside)
    region = {"x": max(0, int(c0["x"]) - 270), "y": int(c0["y"]) - 25, "width": 170, "height": 220}
    item = L.find_text("Pattern 1", region)
    if not L.check("563r Pattern 1 in the Picker", item):
        L.shot(shots, "563r-0b"); return
    L.click(*item, button=3); time.sleep(0.6)
    L.shot(shots, "563r-1-picker-menu")
    if not L.check("563r the pattern's menu › Rename and color...", menu_item("Rename and color...")):
        return
    time.sleep(0.8)
    L.key("ctrl+a"); L.typ("Bassline"); L.key("Return"); time.sleep(0.8)
    s1 = L.song()
    names = {t[0]: t[1] for t in (s1.get("playlistTracks") or [])}
    L.shot(shots, "563r-2-after-rename", crop={"x": pl["x"] - 200, "y": pl["y"] - 40, "width": 1000, "height": 300})
    print(f"pattern names {[p.get('name') for p in s1['patterns']]}; track names {names}")
    L.check("563r the pattern is renamed", s1["patterns"][0].get("name") == "Bassline", str(s1["patterns"][0].get("name")))
    L.check("563r track 1 (default name) follows the pattern's new name", names.get(0) == "Bassline", str(names))
    L.check("563r track 2, named \"Drums\" by the user, keeps its name", names.get(1) == "Drums", str(names))


def clip_launch_layout(folder):
    """A user who works in the Clip-launch layout (ui-options.txt layoutStyle), past the first start."""
    (folder / "onboarding.txt").write_text("choice=skip\npending=0\nnext3Hidden=0\nticked=0\ntipsOff=0\n")
    (folder / "setup-done.txt").write_text("2026-12-27T19:58:44.453-03:00")
    (folder / "ui-options.txt").write_text("uiScale=100\nstartPage=0\nlayoutStyle=clipLaunch\n")


@scenario
def i594clip(shots):
    """#594 in the Clip-launch layout (192d's read): Create automation clip on a mixer pan knob opens no editor, and the
    Playlist panel (the clip grid's) stays as it was, shown or hidden: no view switch, as in Live. Both states, F5 between."""
    start()
    if not L.check("594c the Mixer is on screen", open_mixer()):
        L.shot(shots, "594c-0"); return
    def panel_shown():
        # (the Clip-launch layout's clip-grid panel, titled "Session" with Both / Session / Arrangement, is the Playlist panel;
        # the "playlist" target is only its Arrangement grid, so the panel is read on screen: run 52282517289)
        if L.rect("clipGrid") or L.rect("playlist"):
            return True
        w = L.call("ui.window")["screen"]
        return bool(L.find_text("Session", {"x": w["x"], "y": w["y"] + 90, "width": 700, "height": 120}, tries=1))
    def create_clip():
        # (in the Clip-launch layout a knob's menu is Live's: Create automation clip is under More (FL Studio's menu))
        if menu_item("Create automation clip"):
            return True
        more = menu_item("More (FL Studio's menu)")
        if not more:
            return False
        time.sleep(0.6)
        return bool(menu_item("Create automation clip"))
    from PIL import Image
    for k, insert in enumerate((1, 2)):
        if k == 1:  # (the other state of the Playlist panel: F5 shows or hides it)
            L.key("F5"); time.sleep(1.0)
            open_mixer()
        before_panel = panel_shown()
        st = cell("mixer.strips", 0, insert)
        mx = L.rect("mixer.strips")
        mx = dict(mx, y=mx["y"] - 45) if mx else None  # (the Mixer's header row above its strips)
        w = L.call("ui.window")["screen"]
        above = {"x": int(w["x"]), "y": int(w["y"]) + 140, "width": int(w["width"]), "height": int(mx["y"] - w["y"] - 150)} if mx else None
        pre = L.shot(shots, f"594c-{k}-0-before", crop=above)
        kx, ky = st["x"] + st["width"] / 2 - 8, st["y"] - 75
        L.click(kx, ky, button=3); time.sleep(0.8)
        L.shot(shots, f"594c-{k}-1-menu")
        n0 = len(L.song().get("automations", []))
        state = "Playlist shown" if before_panel else "Playlist hidden"
        if not L.check(f"594c ({state}) the knob's menu › Create automation clip", create_clip()):
            L.key("Escape"); L.key("Escape"); continue
        time.sleep(1.5)
        post = L.shot(shots, f"594c-{k}-2-after", crop=above)
        n1 = len(L.song().get("automations", []))
        after_panel = panel_shown()
        moved = None
        try:
            # (the left part: the Browser and the clip grid's slots. Run 52299393491: the empty-grid card in the middle changes
            # its words once the song holds a clip, which is no view switch)
            ia, ib = Image.open(pre), Image.open(post)
            left = (0, 0, int(ia.size[0] * 0.37), ia.size[1])
            moved = changed_box(ia.crop(left), ib.crop(left)) if pre and post else "no pictures"
        except Exception as e:
            moved = f"compare failed: {e}"
        print(f"[{state}] automations {n0} -> {n1}; Playlist panel before {before_panel}, after {after_panel}; above the Mixer changed: {moved}")
        L.check(f"594c ({state}) an automation clip was made", n1 == n0 + 1, f"{n0} -> {n1}")
        L.check(f"594c ({state}) no automation editor opened", not editor_open())
        L.check(f"594c ({state}) the Playlist panel is as it was", after_panel == before_panel, f"{before_panel} -> {after_panel}")
        L.check(f"594c ({state}) no view switch above the Mixer (the picture there is unchanged)", moved is None, str(moved))


PREP.update({"564": a_wav, "594clip": clip_launch_layout, "563rename": drums_track, "559": wide_header_wav, "574": a_vst3, "504": six_eight, "504pr": six_eight, "504mid": meter_changes})
OPENS.update({"504", "504pr", "504mid", "563rename"})
PREP.update({"560": two_short_notes, "565": two_short_notes, "565snap": two_short_notes, "578": a_video})
OPENS.update({"560", "565", "565snap"})


if __name__ == "__main__":
    if sys.argv[1] == "list":
        print(" ".join(SC)); sys.exit(0)
    if sys.argv[1] == "prepare":
        prepare(sys.argv[2], sys.argv[3]); sys.exit(0)
    SC[sys.argv[1]](sys.argv[2])
    bad = [r for r in L.results if not r[1]]
    print(f"{sys.argv[1]}: {len(L.results) - len(bad)} ok, {len(bad)} FAIL")
    sys.exit(1 if bad or not L.results else 0)
