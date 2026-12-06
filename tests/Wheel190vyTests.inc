TEST (issue437_a_wheel_gesture_begins_after_a_pause)
{
    // #437: the Theme page's knobs turned while the page scrolled under the pointer. A gesture is the wheel events less than
    // 300 ms apart; only its first event decides what owns it.
    lynx::controls::WheelGestureLatch latch;
    CHECK (latch.begins (10000.0));        // the first event ever starts one
    CHECK (! latch.begins (10016.0));      // a trackpad's events, 16 ms apart
    CHECK (! latch.begins (10032.0));
    CHECK (! latch.begins (10290.0));      // inertia tail, 258 ms after the last one: still the gesture
    CHECK (! latch.begins (10580.0));      // (each event renews the hold)
    CHECK (latch.begins (10900.0));        // 320 ms of nothing: a new gesture
    CHECK (latch.begins (11300.0));        // a mouse wheel's separate notches, 400 ms apart: each its own
    CHECK (latch.begins (5000.0));         // a clock that went back starts over
}
