// LYNX's own factory presets for FL Studio's native effects (round 190tn, issue #363): the preset box of a native effect
// steps through these with ◀ ▶ (and lists them when clicked) on a computer without FL Studio; with FL Studio installed they
// follow FL's own presets in a "LYNX" group. Included by core/EffectPresets.cpp after EffectBanks168r.inc and parsed with it
// (same format: "[engine]", "<preset> | <parameter> = <value>; …", values as the editor shows them or "#0.25" normalised).
// Round 190tn adds one form: "{control} = <raw>" sets a control kept in the effect's own state (core/StateParams.h) to its
// raw value, on top of LYNX's own start of that effect (core/NativeSlots.h).
//
// Clean-room: every setting is designed for LYNX from the effect's own controls; nothing is taken or converted from FL's
// preset files, and the names describe the sound (none of FL's preset names is reused where it is a creative name).
// EQUO's curves and Fruity Convolver's rooms are built in code (core/EffectBanks190tnState.inc). Every preset is rendered by
// tests/Presets190tnTests.inc and --round190tntest: no NaN, not silent, not clipping.
namespace lynx::presets
{
namespace
{
const char* const effectBanks190tn = R"PRESETS(

[Fruity Filter]
Warm low-pass        | Cutoff = 2000 Hz; Resonance = 10 %; Low pass = 100 %; Band pass = 0 %; High pass = 0 %
Dark low-pass        | Cutoff = 600 Hz; Resonance = 20 %; Low pass = 100 %; Band pass = 0 %; High pass = 0 %
Resonant low-pass    | Cutoff = 1200 Hz; Resonance = 70 %; Low pass = 100 %; Band pass = 0 %; High pass = 0 %
Steep low-pass       | Cutoff = 1500 Hz; Resonance = 20 %; Low pass = 100 %; Band pass = 0 %; High pass = 0 %; x2 = On
Mid band-pass        | Cutoff = 1150 Hz; Resonance = 40 %; Low pass = 0 %; Band pass = 100 %; High pass = 0 %
Thin high-pass       | Cutoff = 800 Hz; Resonance = 10 %; Low pass = 0 %; Band pass = 0 %; High pass = 100 %
Notch                | Cutoff = 1000 Hz; Resonance = 30 %; Low pass = 100 %; Band pass = 0 %; High pass = 100 %

[Fruity Free Filter]
Low-pass 8 kHz       | Type = Low pass; Frequency = 8000 Hz; Q = 15 %
Low-pass 2 kHz       | Type = Low pass; Frequency = 2000 Hz; Q = 25 %
High-pass 120 Hz     | Type = High pass; Frequency = 120 Hz; Q = 15 %
Mid band-pass        | Type = Band pass; Frequency = 1200 Hz; Q = 40 %
Air shelf +4 dB      | Type = High shelf; Frequency = 8000 Hz; Q = 20 %; Gain = 4 dB
Low shelf +5 dB      | Type = Low shelf; Frequency = 120 Hz; Q = 20 %; Gain = 5 dB
Boxy cut             | Type = Peaking; Frequency = 400 Hz; Q = 35 %; Gain = -6 dB
Hum notch 60 Hz      | Type = Notch; Frequency = 60 Hz; Q = 70 %

[Parametric EQ]
Flat                 | B1 gain = 0 dB; B2 gain = 0 dB; B3 gain = 0 dB; B4 gain = 0 dB; B5 gain = 0 dB; B6 gain = 0 dB; B7 gain = 0 dB
Rumble cut           | B1 type = Low cut; B1 freq. = 35 Hz; B1 slope = 24 dB/oct
Low cut 100 Hz       | B1 type = Low cut; B1 freq. = 100 Hz; B1 slope = 24 dB/oct
Mud cut              | B3 freq. = 300 Hz; B3 gain = -4 dB; B3 Q = Q 1.00
Vocal clarity        | B1 type = Low cut; B1 freq. = 90 Hz; B3 freq. = 300 Hz; B3 gain = -3 dB; B5 freq. = 3.00 kHz; B5 gain = 3 dB; B7 gain = 2 dB
Kick punch           | B1 type = Low shelf; B1 freq. = 60 Hz; B1 gain = 4 dB; B3 freq. = 350 Hz; B3 gain = -5 dB; B5 freq. = 3.50 kHz; B5 gain = 3 dB
Bright air           | B7 type = High shelf; B7 freq. = 10.00 kHz; B7 gain = 4 dB
Warm                 | B1 type = Low shelf; B1 freq. = 150 Hz; B1 gain = 2 dB; B7 type = High shelf; B7 freq. = 8.00 kHz; B7 gain = -3 dB
Lo-fi band           | B1 type = Low cut; B1 freq. = 400 Hz; B1 slope = 24 dB/oct; B7 type = High cut; B7 freq. = 3.50 kHz; B7 slope = 24 dB/oct; B4 freq. = 1.20 kHz; B4 gain = 3 dB

[Fruity Limiter]
Safe ceiling         | Ceiling = -0.3 dB
Loud master          | Gain = 6 dB; Ceiling = -0.3 dB; Release = 85.5 ms
Gentle compressor    | Gain = 2 dB; Comp. threshold = -20 dB; Ratio = 2.5:1; Comp. attack = 7.5 ms; Comp. release = 248.2 ms; Knee = 50 %
Drum bus compressor  | Comp. threshold = -18 dB; Ratio = 4:1; Comp. attack = 10 ms; Comp. release = 120 ms; Gain = 3 dB
Vocal leveller       | Comp. threshold = -20 dB; Ratio = 2.5:1; Comp. attack = 20 ms; Comp. release = 300 ms; Knee = 60 %; Gain = 3 dB
Noise gate           | Gate threshold = -45 dB; Gate gain = -inf dB; Gate release = 120 ms

[Fruity Compressor]
Gentle glue          | Threshold = -12 dB; Ratio = 2:1; Gain = 2 dB; Attack = 30 ms; Release = 250 ms; Type = Soft
Vocal                | Threshold = -18 dB; Ratio = 3:1; Gain = 4 dB; Attack = 10 ms; Release = 150 ms; Type = Medium
Punchy drums         | Threshold = -15 dB; Ratio = 4:1; Gain = 3 dB; Attack = 25 ms; Release = 100 ms; Type = Hard
Bass control         | Threshold = -20 dB; Ratio = 5:1; Gain = 5 dB; Attack = 5 ms; Release = 200 ms; Type = Vintage
Heavy squash         | Threshold = -30 dB; Ratio = 10:1; Gain = 8 dB; Attack = 1 ms; Release = 60 ms; Type = Hard
Peak catcher         | Threshold = -6 dB; Ratio = 20:1; Gain = 0 dB; Attack = 0 ms; Release = 80 ms; Type = Hard

[Fruity Soft Clipper]
Light clip           | Threshold = -2.5 dB; Post = 0 dB
Medium clip          | Threshold = -6 dB; Post = 0 dB
Heavy clip           | Threshold = -11.8 dB; Post = 0 dB
Clip and lower       | Threshold = -11.8 dB; Post = -3.1 dB

[Fruity WaveShaper]
Gentle warmth        | Pre amp = 2 dB; Mix = 100 %; Post gain = -2 dB; Oversampling = x2
Hot drive            | Pre amp = 7 dB; Mix = 100 %; Post gain = -6 dB; Oversampling = x4
Parallel drive       | Pre amp = 7 dB; Mix = 40 %; Post gain = -2 dB; Oversampling = x2
Soft and smooth      | Pre amp = 4 dB; Mix = 100 %; Post gain = -4 dB; Smooth = On; Oversampling = x2
Low level boost      | Pre amp = -4 dB; Mix = 100 %; Post gain = 0 dB

[Fruity Chorus]
Subtle widen         | Delay = 10 ms; Depth = 3 ms; Stereo = 60 %; LFO 1 freq = 0.3 Hz; LFO 2 freq = 0.45 Hz; LFO 3 freq = 0.6 Hz
Classic chorus       | Delay = 15 ms; Depth = 8 ms; Stereo = 50 %; LFO 1 freq = 0.8 Hz; LFO 2 freq = 1.05 Hz; LFO 3 freq = 1.35 Hz
Deep slow chorus     | Delay = 22 ms; Depth = 15 ms; Stereo = 70 %; LFO 1 freq = 0.2 Hz; LFO 2 freq = 0.25 Hz; LFO 3 freq = 0.35 Hz
Fast shimmer         | Delay = 8 ms; Depth = 4 ms; Stereo = 50 %; LFO 1 freq = 2.5 Hz; LFO 2 freq = 3 Hz; LFO 3 freq = 3.5 Hz
Keep the bass mono   | Delay = 15 ms; Depth = 8 ms; Stereo = 60 %; Cross type = high; Cross cutoff = 320 Hz
Wet only             | Delay = 18 ms; Depth = 10 ms; Stereo = 80 %; Wet only = on

[Hyper Chorus]
Gentle               | Delay = 30; Feedback = 20; Mod rate = 25; Mod amount = 25; Dry/wet = 30 % wet
Lush                 | Delay = 45; Feedback = 40; Mod rate = 35; Mod amount = 50; Movement = 40; Dry/wet = 50 % wet
Wide and bright      | Delay = 35; Feedback = 30; Mod rate = 40; Mod amount = 40; High pass = 114 Hz; Dry/wet = 45 % wet
Dark and slow        | Delay = 55; Feedback = 45; Mod rate = 15; Mod amount = 60; Low pass = 3963 Hz; Dry/wet = 50 % wet
Fast wobble          | Delay = 25; Feedback = 25; Mod rate = 80; Mod amount = 35; Dry/wet = 40 % wet

[Vintage Chorus]
Mode 1 subtle        | Mode = Chorus 1; Wet/dry mix = 35 % wet
Mode 2 wide          | Mode = Chorus 2; Wet/dry mix = 50 % wet
Both modes           | Mode = Chorus 1; Link Chorus 1&2 = on; Wet/dry mix = 50 % wet
Slow custom          | Mode = custom; LFO speed = 0.25 Hz; Delay time 1 = 2.5 ms; Delay time 2 = 7.5 ms; Wet/dry mix = 50 % wet
Vibrato              | Mode = custom; LFO speed = 5.5 Hz; LFO wave = sine; Delay time 1 = 1.5 ms; Delay time 2 = 2.5 ms; Wet/dry mix = 100 % wet
Quiet tape-like      | Mode = Chorus 2; Hiss = off; Wet/dry mix = 45 % wet; Feedback = 0.20

[Fruity Flanger]
Slow jet             | Delay = 1.25 ms; Depth = 3.33 ms; Rate = 0.161 Hz; Feed = 60 %; Dry = 70 %; Wet = 60 %
Gentle sweep         | Delay = 1.25 ms; Depth = 2 ms; Rate = 0.3 Hz; Feed = 25 %; Dry = 80 %; Wet = 50 %
Fast flutter         | Delay = 0.5 ms; Depth = 1.25 ms; Rate = 2 Hz; Feed = 30 %; Dry = 70 %; Wet = 60 %
Metallic             | Delay = 3.33 ms; Depth = 1 ms; Rate = 0.2 Hz; Feed = 80 %; Dry = 60 %; Wet = 70 %
Chorus-like          | Delay = 7.5 ms; Depth = 3.33 ms; Rate = 0.6 Hz; Feed = 10 %; Dry = 80 %; Wet = 60 %
Wide stereo          | Delay = 1.25 ms; Depth = 3.33 ms; Rate = 0.25 Hz; Phase = 180°; Feed = 40 %; Dry = 70 %; Wet = 60 %

[Fruity Flangus]
Light flange         | Order = 3; Depth = 2.0 ms; Speed = 40 %; Delay = 1.6 ms; Spread = 80 %; Cross = -25 %; Dry =#0.875; Wet =#0.875
Thick chorus         | Order = 7; Depth = 5.7 ms; Speed = 30 %; Delay = 8.2 ms; Spread = 100 %; Cross = 0 %; Dry =#0.875; Wet =#0.875
Fast vibe            | Order = 4; Depth = 2.0 ms; Speed = 90 %; Delay = 1.6 ms; Spread = 100 %; Cross = -50 %; Dry =#0.875; Wet =#0.875
Deep sweep           | Order = 5; Depth = 12.5 ms; Speed = 25 %; Delay = 1.6 ms; Spread = 100 %; Cross = 50 %; Dry =#0.875; Wet =#0.875
Wide doubler         | Order = 2; Depth = 2.0 ms; Speed = 20 %; Delay = 23.2 ms; Spread = 100 %; Cross = 0 %; Dry =#0.875; Wet =#0.875

[Fruity Phaser]
Slow and gentle      | Sweep freq. = 0.108 Hz; Min depth = 10 %; Max depth = 70 %; Stages = 6; Feedback = 30 %; Dry-wet = 50 % wet; Out gain = 0 dB
Classic swirl        | Sweep freq. = 0.358 Hz; Min depth = 10 %; Max depth = 90 %; Stages = 8; Feedback = 50 %; Dry-wet = 50 % wet; Out gain = 0 dB
Deep resonant        | Sweep freq. = 0.149 Hz; Min depth = 0 %; Max depth = 100 %; Stages = 12; Feedback = 75 %; Freq. range = large; Dry-wet = 50 % wet; Out gain = 0 dB
Fast wobble          | Sweep freq. = 1.342 Hz; Min depth = 20 %; Max depth = 80 %; Stages = 6; Feedback = 40 %; Dry-wet = 50 % wet; Out gain = 0 dB
Wide stereo          | Sweep freq. = 0.202 Hz; Min depth = 10 %; Max depth = 80 %; Stereo = 180°; Stages = 8; Feedback = 40 %; Dry-wet = 50 % wet; Out gain = 0 dB
Subtle movement      | Sweep freq. = 0.076 Hz; Min depth = 20 %; Max depth = 60 %; Stages = 4; Feedback = 20 %; Dry-wet = 75 % wet; Out gain = 0 dB

[Vintage Phaser]
Slow sweep           | LFO speed = 15 %; Feedback = 40 %; Mix = 50 %
Medium swirl         | LFO speed = 35 %; Feedback = 55 %; Mix = 50 %
Fast vibe            | LFO speed = 70 %; Feedback = 30 %; Mix = 50 %; Sine = sine
Deep resonance       | LFO speed = 20 %; Feedback = 80 %; Mix = 50 %; Min freq. = 52 Hz; Max freq. = 3658 Hz
High sparkle         | LFO speed = 30 %; Feedback = 50 %; Mix = 50 %; Min freq. = 593 Hz; Max freq. = 6709 Hz
Stereo spin          | LFO speed = 25 %; Feedback = 45 %; Mix = 50 %; L/R phase = 50 %

[Fruity Delay 2]
Short slap           | Input volume = 100 %; Dry = 100 %; Feedback = 10 %; Time = 1:00; Mode = Normal; Cutoff = 80 %
Eighth echo          | Input volume = 80 %; Dry = 100 %; Feedback = 35 %; Time = 2:00; Mode = Normal; Cutoff = 70 %
Dotted eighth        | Input volume = 80 %; Dry = 100 %; Feedback = 40 %; Time = 3:00; Mode = Normal; Cutoff = 65 %
Quarter ping-pong    | Input volume = 70 %; Dry = 100 %; Feedback = 45 %; Time = 4:00; Mode = Ping pong; Cutoff = 70 %
Wide inverted        | Input volume = 70 %; Dry = 100 %; Feedback = 35 %; Time = 3:00; Mode = Invert; Stereo offset = 15.3 ms; Cutoff = 80 %
Dark long tail       | Input volume = 60 %; Dry = 100 %; Feedback = 70 %; Time = 6:00; Mode = Ping pong; Cutoff = 35 %

[Fruity Delay 3]
Slapback             | Delay type = Fake stereo; Time =#0.0623; Feedback = 15 %; Cutoff = 85 %; Wet = 60 %; Dry = 100 %
Eighth echo          | Delay type = True stereo; Time =#0.1245; Feedback = 40 %; Cutoff = 75 %; Wet = 50 %; Dry = 100 %
Dotted eighth        | Delay type = True stereo; Time =#0.1868; Feedback = 45 %; Cutoff = 70 %; Wet = 50 %; Dry = 100 %
Quarter ping-pong    | Delay type = Ping pong; Time =#0.249; Feedback = 50 %; Cutoff = 70 %; Wet = 50 %; Dry = 100 %
Warm tape echo       | Delay type = True stereo; Time =#0.1868; Feedback = 55 %; Mod amount = 15 %; Cutoff = 55 %; Distortion = 15 %; Wet = 50 %; Dry = 100 %
Diffuse space        | Delay type = True stereo; Time =#0.249; Feedback = 60 %; Diffusion = 70 %; Diffusion spread = 50 %; Cutoff = 60 %; Wet = 45 %; Dry = 100 %
Lo-fi echo           | Delay type = True stereo; Time =#0.1245; Feedback = 45 %; Rate reduce = 30 %; Bit reduce = 40 %; Wet = 50 %; Dry = 100 %
Band-pass echo       | Delay type = Ping pong; Time =#0.1868; Feedback = 50 %; Filter mode = Band pass; Cutoff = 55 %; Resonance = 30 %; Wet = 55 %; Dry = 100 %

[Reeverb 2]
Small room           | Room size = 20; Decay = 0.6 s; Predelay =#0; Wet = 25 %; Early ref. = 60 %; High damping = 8.0 kHz; Dry = 100 %
Medium room          | Room size = 40; Decay = 1.2 s; Wet = 30 %; Early ref. = 50 %; High damping = 6.0 kHz; Dry = 100 %
Bright plate         | Room size = 35; Decay = 1.8 s; Diffusion = 100; Wet = 30 %; Early ref. = 20 %; High damping = 14.0 kHz; High cut = off; Dry = 100 %
Large hall           | Room size = 85; Decay = 3.5 s; Predelay =#0.03; Wet = 35 %; Early ref. = 40 %; High damping = 5.5 kHz; Dry = 100 %
Dark space           | Room size = 70; Decay = 4.5 s; Wet = 35 %; Early ref. = 30 %; High damping = 2.0 kHz; High cut = 3.0 kHz; Dry = 100 %
Vocal ambience       | Room size = 30; Decay = 1.0 s; Predelay =#0.04; Low cut = 200 Hz; Wet = 25 %; Early ref. = 40 %; Dry = 100 %
Wide shimmerless     | Room size = 60; Decay = 2.5 s; Stereo sep. = 40; Mod depth = 30 %; Wet = 35 %; Dry = 100 %

[Reeverb]
Small room           | Room size = 20; Decay = 0.6 s; Wet = 20 %; High damping = 8.0 kHz; Dry = 100 %
Medium room          | Room size = 40; Decay = 1.2 s; Wet = 25 %; High damping = 6.0 kHz; Dry = 100 %
Large hall           | Room size = 85; Decay = 3.5 s; Predelay = 31 ms; Wet = 30 %; High damping = 5.5 kHz; Dry = 100 %
Warm chamber         | Room size = 50; Decay = 2.0 s; Color = Warm; Wet = 25 %; Dry = 100 %
Bright space         | Room size = 45; Decay = 1.6 s; Color = Bright; High damping = off; Wet = 25 %; Dry = 100 %
Vocal ambience       | Room size = 30; Decay = 1.0 s; Predelay = 31 ms; Low cut = 200 Hz; Wet = 20 %; Dry = 100 %

[LuxeVerb]
Small room           | Decay = 0.79 s; Size = 6 m; Pre-delay = 3.4 ms; Brightness = 0.70; Dry level = -0.7 dB; Wet level = -14.1 dB
Vocal plate          | Decay = 1.81 s; Size = 15 m; Pre-delay = 36.5 ms; Brightness = 0.85; Input low cut = 125 Hz; Dry level = -0.7 dB; Wet level = -10.4 dB
Concert hall         | Decay = 3.53 s; Size = 40 m; Pre-delay = 21.5 ms; Brightness = 0.60; Dry level = -0.7 dB; Wet level = -10.4 dB
Dark cathedral       | Decay = 7.64 s; Size = 76 m; Pre-delay = 36.5 ms; Brightness = 0.30; Dry level = -0.7 dB; Wet level = -14.1 dB
Ambient wash         | Decay = 11.56 s; Size = 51 m; Pre-delay = 55.3 ms; Brightness = 0.50; Mod amount = 0.40; Dry level = -3.8 dB; Wet level = -7.0 dB
Tight drum space     | Decay = 0.50 s; Size = 10 m; Brightness = 0.75; Input low cut = 234 Hz; Dry level = -0.7 dB; Wet level = -18.1 dB

[Fruity PanOMatic]
Slow auto-pan        | LFO target = Pan; LFO shape = Sine; LFO amount = 60 %; LFO speed = 5.59 s
Fast auto-pan        | LFO target = Pan; LFO shape = Triangle; LFO amount = 80 %; LFO speed = 0.66 s
Tremolo              | LFO target = Volume; LFO shape = Sine; LFO amount = 50 %; LFO speed = 0.31 s
Choppy gate          | LFO target = Volume; LFO shape = Square; LFO amount = 70 %; LFO speed = 0.31 s
Soft left            | Pan = 50% L; LFO target = Off
Soft right           | Pan = 50% R; LFO target = Off

[Fruity Balance]
Centre               | Balance = Centre; Volume = 0 dB
Left 50 %            | Balance = 50% L; Volume = 0 dB
Right 50 %           | Balance = 50% R; Volume = 0 dB
Quieter -6 dB        | Balance = Centre; Volume = -6 dB
Louder +3 dB         | Balance = Centre; Volume = 3 dB

[Fruity Blood Overdrive]
Light crunch         | Pre band = 0.3000; Color = 0.5000; Pre amp = 0.2500; x100 = Off; Post filter = 0.3000; Post gain = -0.2000
Warm drive           | Pre band = 0.5000; Color = 0.3500; Pre amp = 0.4500; x100 = Off; Post filter = 0.5000; Post gain = -0.3000
Bright edge          | Pre band = 0.6000; Color = 0.7500; Pre amp = 0.4000; x100 = Off; Post filter = 0.2000; Post gain = -0.3000
Heavy fuzz           | Pre band = 0.5000; Color = 0.5000; Pre amp = 0.6000; x100 = On; Post filter = 0.6000; Post gain = -0.6500
Bass grit            | Pre band = 0.2000; Color = 0.2500; Pre amp = 0.3500; x100 = Off; Post filter = 0.6000; Post gain = -0.2500

[Fruity Fast Dist]
Soft warmth          | Pre amp = 0 dB; Threshold = 8; Type = A; Mix = 50 %; Post gain = -2 dB
Crunch               | Pre amp = 5.6 dB; Threshold = 5; Type = A; Mix = 100 %; Post gain = -6 dB
Hard clip            | Pre amp = 8 dB; Threshold = 3; Type = B; Mix = 100 %; Post gain = -8 dB
Parallel grit        | Pre amp = 8 dB; Threshold = 4; Type = B; Mix = 35 %; Post gain = -3.1 dB
Fuzz                 | Pre amp = 11 dB; Threshold = 2; Type = A; Mix = 100 %; Post gain = -12.7 dB

[Stereo Shaper]
Mono                 | R > L = 100 %; Left = 100 %; Right = 100 %; L > R = 100 %
Swap left and right  | R > L = 100 %; Left = 0 %; Right = 0 %; L > R = 100 %
Wider                | R > L = -25 %; Left = 100 %; Right = 100 %; L > R = -25 %
Narrower             | R > L = 30 %; Left = 100 %; Right = 100 %; L > R = 30 %
Haas widen           | Delay = R 15.3 ms
Side only            | R > L = -100 %; Left = 100 %; Right = 100 %; L > R = -100 %

[Stereo Enhancer]
Subtle width         | Separation = 25 %
Wide                 | Separation = 50 %
Extra wide           | Separation = 75 %; Phase offset = R 15.3 ms
Mono-ish             | Separation = -60 %
Haas right           | Phase offset = R 15.3 ms

[Transient Processor]
More attack          | Attack = 50 %; Release = 0 %; Gain = 0 dB
Softer attack        | Attack = -50 %; Release = 0 %; Gain = 0 dB
More sustain         | Attack = 0 %; Release = 50 %; Gain = 0 dB
Tighter drums        | Attack = 40 %; Release = -50 %; Gain = 0 dB
Punch and drive      | Attack = 60 %; Drive = 30 %; Release = -20 %; Gain = -2 dB
Highs only shaping   | Attack = 50 %; Release = -30 %; Split freq. = 564.7 Hz; Split balance = 100% Dry/100% Wet

[Pitch Shifter]
Octave up            | Pitch = 12 st; Mix = 100 %; Channel = left + right
Octave down          | Pitch = -12 st; Mix = 100 %; Channel = left + right
Fifth up blend       | Pitch = 7 st; Mix = 40 %; Channel = left + right
Fourth down blend    | Pitch = -5 st; Mix = 40 %; Channel = left + right
Thicken (detune)     | Pitch = 0.12 st; Mix = 50 %; Channel = left + right
Deeper voice         | Pitch = -3 st; Formant = -2 st; Mix = 100 %; Channel = left + right
Brighter voice       | Pitch = 2 st; Formant = 2 st; Mix = 100 %; Channel = left + right

[Squeeze]
Gentle grit          | Volume = 120; Mix = 64; Steps =#0.55
Bit crunch           | Volume = 120; Mix = 128; Steps =#0.75
Gated chop           | Volume = 120; Mix = 128; Impact =#0.75; Preserve =#0.75; Amount =#0
Stutter gate         | Volume = 120; Mix = 128; Impact =#0.6; Preserve =#0.8; Amount =#0.3
Filtered crunch      | Volume = 120; Mix = 110; Steps =#0.6; Filter = 1; Filter type = 1; Cutoff =#0.45; Resonance =#0.55
Hard squeeze         | Volume = 100; Mix = 128; Steps =#0.85

[Vocoder]
Classic 16 bands     | Bands = 16; Order = 2; Listen = mix; Wet = 1.00
Detailed 32 bands    | Bands = 32; Order = 2; Listen = mix; Wet = 1.00
Lo-fi 8 bands        | Bands = 8; Order = 1; Listen = mix; Wet = 1.00
Smooth pad           | Bands = 32; Order = 3; Attack = 50 ms; Release = 300 ms; Listen = mix; Wet = 1.00
Formant up           | Bands = 32; Formant = 400 ct; Listen = mix; Wet = 1.00

[Effector]
Light distortion     | Type = Distort; Wet = 50 %; X = 30 %; Y = 50 %
Lo-fi crush          | Type = Lo-fi; Wet = 100 %; X = 60 %; Y = 40 %
Slow flanger         | Type = Flanger; Wet = 60 %; X = 50 %; Y = 50 %; Mod X = +25 %
Phaser sweep         | Type = Phaser; Wet = 70 %; X = 50 %; Y = 60 %; Mod X = +25 %
Filter wah           | Type = Filter; Wet = 100 %; X = 50 %; Y = 60 %; Mod X = +25 %
Short delay          | Type = Delay; Wet = 40 %; X = 40 %; Y = 40 %
Small reverb         | Type = Reverb; Wet = 35 %; X = 40 %; Y = 50 %
Stereo widen         | Type = Stereo; Wet = 100 %; X = 70 %; Y = 50 %

[Emphasizer]
Gentle               | Input gain = 3 dB; Emphasis = 30 %; Soft clipping = Soft; Output = -1 dB
Present              | Input gain = 6 dB; Emphasis = 80 %; Soft clipping = Soft; Output = -3.1 dB
Loud                 | Input gain = 6 dB; Emphasis = 70 %; Soft clipping = Soft; Output = -1 dB
Level matched        | Input gain = 0 dB; Emphasis = 60 %; Soft clipping = Soft; Level matching = On; Output = 0 dB

[Emphasis]
Transparent ceiling  | Mode = Versatile; Input gain = 0 dB; Emphasis = 50 %; Ceiling = -0.20 dB
Louder               | Mode = Loud; Input gain = 6 dB; Emphasis = 75 %; Ceiling = -0.20 dB
Transient focus      | Mode = Transient; Input gain = 9 dB; Emphasis = 60 %; Ceiling = -0.20 dB
Steady and smooth    | Mode = Steady; Input gain = 9 dB; Emphasis = 60 %; Ceiling = -0.20 dB
Soft clip            | Mode = Versatile; Input gain = 6 dB; Hardness = 2; Emphasis = 50 %; Ceiling = -0.50 dB

[Fruity Multiband Compressor]
Gentle mastering     | High threshold = -12 dB; High ratio = 25 %; Mid threshold = -12 dB; Mid ratio = 25 %; Low threshold = -12 dB; Low ratio = 25 %
Tight low end        | Low threshold = -24 dB; Low ratio = 70 %; Low attack = 25.1 ms; Mid mode = bypass; High mode = bypass
Tame harsh highs     | High threshold = -24 dB; High ratio = 60 %; High crossover = 5321 Hz; Mid upper crossover = 5321 Hz; Low mode = bypass; Mid mode = bypass
Vocal control        | Mid threshold = -20 dB; Mid ratio = 50 %; Mid lower crossover = 160 Hz; Low crossover = 160 Hz; High threshold = -18 dB; High ratio = 40 %
Loud and limited     | High threshold = -20 dB; Mid threshold = -20 dB; Low threshold = -20 dB; Limiter = on; Output gain = 2 dB

[Frequency Splitter]
Two bands at 500 Hz  | 3 bands = 2; Low/mid freq. = 500 Hz
Low boost            | Low level = 3 dB
High lift            | High level = 3 dB
Scoop the mids       | Mid level = -3 dB
Steep three bands    | Low/mid slope = 48 dB/oct; Mid/high slope = 48 dB/oct

[Hardcore]
Overdrive            | Box 1 pedal = Distortion; Box 1 knob 1 = 35 %; Box 1 knob 4 = 55 %; Cabinet = Model C; Output level = -6 dB
Heavy distortion     | Box 1 pedal = Distortion; Box 1 knob 1 = 75 %; Box 1 knob 3 = 30 %; Box 2 pedal = Noise Gate; Box 2 knob 3 = 40 %; Cabinet = Model F; Output level = -10 dB
Tube warmth          | Box 1 pedal = Tubedrive; Box 1 knob 1 = 55 %; Box 1 knob 2 = 50 %; Box 1 knob 3 = 30 %; Output level = -3 dB
Clean chorus         | Box 1 pedal = Compressor; Box 1 knob 1 = 60 %; Box 1 knob 2 = 40 %; Box 2 pedal = Chorus; Box 2 knob 1 = 50 %; Box 2 knob 2 = 30 %; Box 2 knob 3 = 50 %
Flanged lead         | Box 1 pedal = Distortion; Box 1 knob 1 = 50 %; Box 2 pedal = Flanger; Box 2 knob 1 = 40 %; Box 2 knob 2 = 25 %; Box 2 knob 3 = 50 %; Cabinet = Model H; Output level = -8 dB
Echo and room        | Box 1 pedal = Delay; Box 1 knob 1 = 40 %; Box 1 knob 2 = 45 %; Box 1 knob 3 = 40 %; Box 2 pedal = Reverb; Box 2 knob 1 = 50 %; Box 2 knob 2 = 50 %; Box 2 knob 3 = 30 %
Phased crunch        | Box 1 pedal = Distortion; Box 1 knob 1 = 40 %; Box 2 pedal = Phaser; Box 2 knob 1 = 30 %; Box 2 knob 2 = 50 %; Box 2 knob 3 = 50 %; Box 2 knob 4 = 60 %; Cabinet = Model K; Output level = -6 dB

[Transmitter]
Punchy transients    | Transient effect = Saturation; Transient saturation drive = 9 dB; Sustain effect = Off; Transient level = 2.8 dB; Sustain level = -9 dB
Airy sustain         | Transient effect = Off; Sustain effect = Diffusion; Sustain diffusion mix = 60 %; Sustain diffusion delay = 1.00 s; Transient level = 2.8 dB; Sustain level = 2.8 dB
Transient echo       | Transient effect = Delay; Transient delay time = 0.250 s; Transient delay feedback = 30 %; Transient delay mix = 50 %; Sustain effect = Off; Transient level = 2.8 dB; Sustain level = 2.8 dB
Warm body            | Transient effect = Off; Sustain effect = Saturation; Sustain saturation drive = 4.5 dB; Sustain saturation warmth = 60 %; Transient level = 0 dB; Sustain level = -3 dB
Bouncy hits          | Transient effect = Bounce; Transient bounce mix = 60 %; Sustain effect = Off; Transient level = 2.8 dB; Sustain level = 2.8 dB
Blurred sustain      | Transient effect = Off; Sustain effect = Blur; Transient level = 2.8 dB; Sustain level = 0 dB

[Transporter]
Gentle reverse       | Reverse probability = 25 %; Dry level = 0.0 dB; Loop A level = -12.7 dB; Loop B level = -12.7 dB
Octave sparkle       | Octave shift probability = 50 %; Octave down/up probability = 75 %; Dry level = 0.0 dB; Loop A level = -12.7 dB; Loop B level = -12.7 dB
Wide drift           | Spread / auto-pan = 75 %; Reverse probability = 20 %; Dry level = 0.0 dB; Loop A level = -6.0 dB; Loop B level = -6.0 dB
Tempo slices         | Loop mode = Tempo; Tempo length = 1/8; Reverse probability = 30 %; Dry level = 0.0 dB; Loop A level = -6.0 dB; Loop B level = -6.0 dB
Bouncing loops       | Loop mode = Bouncing; Bouncing rate = 0.50; Dry level = 0.0 dB; Loop A level = -6.0 dB; Loop B level = -12.7 dB

[Fruity Love Philter]
Low-pass             | Unit 1 cutoff = 35 %; Unit 1 resonance = 20 %
Resonant low-pass    | Unit 1 cutoff = 40 %; Unit 1 resonance = 75 %
Band-pass            | Unit 1 cutoff = 50 %; Unit 1 resonance = 40 %; Unit 1 low = 0 %; Unit 1 band = 100 %
High-pass            | Unit 1 cutoff = 45 %; Unit 1 resonance = 20 %; Unit 1 low = 0 %; Unit 1 high = 100 %
Panned filter        | Unit 1 cutoff = 45 %; Unit 1 resonance = 30 %; Unit 1 pan =#0.3

[Fruity Delay Bank]
Single echo          | {B1 Time} = 960; {B1 Feedback level} = 40; {B1 Mode} = 1
Dotted echo          | {B1 Time} = 1440; {B1 Feedback level} = 55; {B1 Mode} = 1; {B1 Filter 1 type} = 1; {B1 Filter 1 cutoff} = 45871; {B1 Filter 1 gain} = 128
Ping-pong quarter    | {B1 Time} = 1920; {B1 Feedback level} = 60; {B1 Mode} = 3
Short slap           | {B1 Time} = 480; {B1 Feedback level} = 10; {B1 Mode} = 1
Two-tap rhythm       | {B1 Time} = 960; {B1 Feedback level} = 30; {B1 Mode} = 1; {B2 On} = 1; {B2 Time} = 1440; {B2 Feedback level} = 30; {B2 Mode} = 1; {B2 Output volume} = 100
Wide stereo echo     | {B1 Time} = 1440; {B1 Feedback level} = 45; {B1 Mode} = 1; {B1 Stereo offset} = 256

[Multiband Delay]
Lows late            | Delay scale = 40 %; Mix =#0.75; {Bank 1 delay 1} = 322122546; {Bank 1 delay 2} = 268435456; {Bank 1 delay 3} = 214748364; {Bank 1 delay 4} = 161061273; {Bank 1 delay 5} = 107374182; {Bank 1 delay 6} = 53687091
Highs late           | Delay scale = 40 %; Mix =#0.75; {Bank 1 delay 11} = 53687091; {Bank 1 delay 12} = 107374182; {Bank 1 delay 13} = 161061273; {Bank 1 delay 14} = 214748364; {Bank 1 delay 15} = 268435456; {Bank 1 delay 16} = 322122546
Spectral smear       | Delay scale = 20 %; Mix =#0.75; {Bank 1 delay 2} = 107374182; {Bank 1 delay 4} = 214748364; {Bank 1 delay 6} = 107374182; {Bank 1 delay 8} = 214748364; {Bank 1 delay 10} = 107374182; {Bank 1 delay 12} = 214748364; {Bank 1 delay 14} = 107374182; {Bank 1 delay 16} = 214748364
Stereo band spread   | {Bank 1 pan 2} = 268435456; {Bank 1 pan 4} = 805306368; {Bank 1 pan 6} = 268435456; {Bank 1 pan 8} = 805306368; {Bank 1 pan 10} = 268435456; {Bank 1 pan 12} = 805306368; {Bank 1 pan 14} = 268435456; {Bank 1 pan 16} = 805306368
Echoing bands        | Delay scale = 60 %; Feedback = 40 %; Mix =#0.75; {Bank 1 delay 5} = 429496728; {Bank 1 delay 9} = 536870910; {Bank 1 delay 13} = 644245092
Cascading echo       | Delay scale = 50 %; Feedback = 30 %; Mix =#0.7; {Bank 1 delay 1} = 67108864; {Bank 1 delay 3} = 134217728; {Bank 1 delay 5} = 201326592; {Bank 1 delay 7} = 268435456; {Bank 1 delay 9} = 335544320; {Bank 1 delay 11} = 402653184; {Bank 1 delay 13} = 469762048; {Bank 1 delay 15} = 536870912

[Vocodex]
Clear voice          | {Bands} = 48; {Order} = 2
Robotic              | {Bands} = 16; {Order} = 1; {Release} = 2000
Smooth               | {Bands} = 64; {Order} = 3; {Release} = 5000
Wide ensemble        | {Unison} = 2; {Unison pitch} = 300; {Unison pan} = 200
Whisper              | {Noise} = 6400; {Car level} = 0

)PRESETS";
} // namespace
} // namespace lynx::presets
