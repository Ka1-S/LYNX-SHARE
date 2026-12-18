# OSC and the phone remote

LYNX SHARE can be played from TouchOSC, Lemur, Open Stage Control or any other OSC app, and from a web page on a
phone or tablet on the same network (nothing to install). Both are LYNX SHARE's own; FL Studio has no OSC. Both are
**off by default**: turn them on in **Settings › General › Remote control › OSC and phone remote...**.

The local Remote API for scripts and agents ([REMOTE_CONTROL.md](REMOTE_CONTROL.md)) is separate and unchanged.

## Security

- Off until you turn it on. By default LYNX listens on this computer only (`127.0.0.1`). **Allow devices on this
  network** makes OSC and the phone page reachable from the local network (a phone, an iPad).
- **OSC:** a device that sends something is listed as *waiting*; nothing it sends does anything until you press
  **Allow** next to it (by its IP address; **Forget** takes it back, **Ignore** drops the request). Allowed devices
  are kept in `osc.txt` in the settings folder.
- **Phone remote:** the browser must type the 6-digit pairing code shown in the dialog. A new code is made every time
  the remote is turned on. A paired browser keeps a random token (at most 8 at a time; forgotten after 12 idle hours
  and when the remote is turned off). Five wrong codes within a minute lock pairing for a minute.
- The page is served only to requests whose `Host` is an address or `localhost` (no DNS rebinding); a POST from
  another page (`Origin`) is refused; the page has a strict Content-Security-Policy.
- Limits: an OSC packet over 4096 bytes, nested more than 4 bundles deep, with more than 64 messages or 16 arguments,
  OSC address patterns, arrays or unknown types are dropped whole. Each OSC device is rate-limited (400 messages a
  second, bursts of 800). HTTP requests are limited to 4 KiB of headers, 1 KiB of body and 2 seconds.
- Neither OSC nor the page can open, save, read or write a file. They reach only the transport, tempo, the mixer and
  the selected channel.
- OSC and plain HTTP are not encrypted: use them on a network you trust.

## OSC addresses

LYNX listens on UDP port **8000** (TouchOSC's default outgoing port) and sends values back to each allowed device at
its address, port **9000** (TouchOSC's default incoming port). Both can be changed in the dialog.

Channels are numbered from 1 as the Channel rack shows them; mixer tracks as the Mixer numbers them (0 = Master).
Continuous values are 0..1 as faders send them (pan 0.5 = centre).

| Address | Argument | Does |
| --- | --- | --- |
| `/lynx/play`, `/lynx/stop`, `/lynx/playpause`, `/lynx/record` | none or non-zero = press (0 = release, ignored) | transport; Record as the Record button with "ask what to record" off |
| `/lynx/tempo` | BPM (10..522) | sets the tempo |
| `/lynx/tempo/up`, `/lynx/tempo/down` | press | ±1 BPM |
| `/lynx/mixer/<n>/volume`, `/lynx/mixer/<n>/pan` | 0..1 | a mixer track's fader / pan |
| `/lynx/mixer/<n>/mute`, `/lynx/mixer/<n>/solo` | 0 / 1 (none = toggle) | mute / solo |
| `/lynx/channel/<n>/volume`, `/lynx/channel/<n>/pan` | 0..1 | a channel's volume / pan |
| `/lynx/channel/<n>/mute` | 0 / 1 (none = toggle) | mutes a channel |
| `/lynx/selected/volume`, `/lynx/selected/pan`, `/lynx/selected/mute` | as above | the selected channel |
| `/lynx/selected/param/<k>` | 0..1 | parameter *k* (from 1) of the selected channel's plugin or instrument |
| `/lynx/selected/next`, `/lynx/selected/prev` | press | selects the next / previous channel |
| `/lynx/sync` | press | sends every value back now |

Fader and knob moves go through the same path as a MIDI controller link: they are not undo steps, and a newer value
of the same control replaces older ones that have not run yet. Messages may come one by one or in bundles (the time
tag is ignored: everything runs at once).

Feedback (LYNX → device, when a value changes): `/lynx/playing`, `/lynx/recording` (0 / 1), `/lynx/tempo` (BPM),
`/lynx/mixer/<n>/volume|pan|mute|solo|name` for tracks 0..15, `/lynx/selected/name|volume|pan|mute`.

## TouchOSC layout

[`docs/remote/LYNX-SHARE.touchosc`](remote/LYNX-SHARE.touchosc) is an example layout for an iPad in landscape, made by
[`docs/remote/make-touchosc-layout.py`](remote/make-touchosc-layout.py) (TouchOSC's classic layout format, which the
current TouchOSC also opens): a **Mixer** page (Play / Stop / Record, tempo − / +, Master and inserts 1–8 with name,
pan, fader, mute and solo) and a **Channel** page (the selected channel and its plugin's parameters 1–8). In TouchOSC
set the host to the computer's address, the outgoing port to 8000 and the incoming port to 9000, then press any
control once and **Allow** the device in LYNX SHARE.

## The phone remote

Turn on **Phone remote (a web page)** (and **Allow devices on this network** for a phone). The dialog shows the
address to open (for example `http://192.168.0.12:8080/`) and the pairing code. The page has Play / Stop / Record,
the tempo, the selected channel (volume, pan, mute, previous / next) and the first 16 mixer tracks (volume, pan, mute,
solo). It shows the values LYNX has and follows changes made in LYNX about twice a second.

The page sends the same commands as OSC (`/lynx/...` addresses) and runs them through the same checks.
