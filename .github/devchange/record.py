#!/usr/bin/env python3
"""Round 192e (issue #493), throw-away: records a capture endpoint (WASAPI shared) for the whole run.
  record.py <endpoint name part> <out.raw> <stop file>
out.raw: float32 mono (the first channel); out.raw.clock: "<perf_counter at the callback> <frames written so far> <status>"
per block; out.raw.log: opens, losses, reopens; out.raw.rate: the sample rate. A lost stream (the device away) is opened
again as soon as the endpoint is back (PortAudio is restarted to see the device list anew)."""
import os, queue, sys, time
import sounddevice as sd

NEEDLE, RAW, STOP = sys.argv[1], sys.argv[2], sys.argv[3]
log = open(RAW + '.log', 'w', buffering=1)
def say(s): log.write('%.6f %s\n' % (time.perf_counter(), s))
def find():                                     # the exact name first, else the first that holds it
    found = [(i, d) for i, d in enumerate(sd.query_devices())
             if d['max_input_channels'] > 0 and NEEDLE in d['name'] and sd.query_hostapis(d['hostapi'])['name'] == 'Windows WASAPI']
    exact = [p for p in found if p[1]['name'] == NEEDLE]
    return (exact or found or [(None, None)])[0]
say('devices:\n' + str(sd.query_devices()))
f, clock = open(RAW, 'wb'), open(RAW + '.clock', 'w', buffering=1 << 16)
total, rate_written, first = 0, False, True
while not os.path.exists(STOP):
    try:
        if not first:
            sd._terminate(); sd._initialize()
        first = False
        idx, d = find()
        if idx is None:
            time.sleep(0.2); continue
        rate = int(d['default_samplerate'])
        if not rate_written:
            open(RAW + '.rate', 'w').write(str(rate)); rate_written = True
        q = queue.Queue()
        def cb(indata, frames, ti, status, q=q): q.put((time.perf_counter(), indata[:, 0].copy(), str(status) if status else ''))
        with sd.InputStream(device=idx, channels=min(2, d['max_input_channels']), samplerate=rate, dtype='float32', latency='low', callback=cb):
            say('open %d %r at %d Hz' % (idx, d['name'], rate))
            last = time.perf_counter()
            while not os.path.exists(STOP):
                try:
                    t, x, st = q.get(timeout=0.1)
                except queue.Empty:
                    if time.perf_counter() - last > 0.8:
                        say('no audio for 0.8 s: reopen'); break
                    continue
                last = t
                f.write(x.tobytes()); total += len(x)
                clock.write('%.6f %d %s\n' % (t, total, st.replace(' ', '_') or '-'))
    except Exception as e:
        say('error: %r' % (e,)); time.sleep(0.3)
f.close(); clock.close(); say('stop, %d frames' % total)
