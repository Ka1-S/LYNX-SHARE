"""Tests of scripts/perf_gate.py (round perfgate190id): python3 -m unittest discover -s tests/perf -p 'test_*.py'."""
import json
import os
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPT = os.path.join(HERE, "..", "..", "scripts", "perf_gate.py")
sys.path.insert(0, os.path.dirname(SCRIPT))
import perf_gate  # noqa: E402


def write(d, name, text):
    with open(os.path.join(d, name), "w") as f:
        f.write(text)


def bench_line(cpu, rss=100.0, instr=-1, build=10.0):
    return ("GATE scenario=big200 block=256 threads=0 seconds=8.00 cpu_pct=%.3f ns_per_sample=1 instr_per_sample=%d import_ms=2 "
            "build_ms=%.2f rebuild_ms=5 rss_mb=%.1f hash=00ff hash_stable=1\n" % (cpu, instr, build, rss))


def paint_report(ms, instr=None):
    return ("open: 500.0 ms wall, 450.0 ms message thread CPU, working set 300 MB\nmixer, whole frame: median %.3f ms, p90 1 ms%s\nresult=OK\n"
            % (ms, "" if instr is None else ", wall median 1 ms, pixels 00ff, instructions median %d" % instr))


class PerfGateTests(unittest.TestCase):
    def results(self, cpu=50.0, calib=10.0, rss=100.0, paint=2.0, instr=None):
        d = tempfile.mkdtemp()
        write(d, "calib-1-a.txt", "GATE scenario=calibrate calib_ms=%.3f\n" % calib)
        write(d, "bench-big200@256-1.txt", "load 1\n" + bench_line(cpu, rss))
        write(d, "paint-big200-1.txt", paint_report(paint, instr))
        return d

    def baseline(self, d):
        path = os.path.join(d, "baseline.json")
        perf_gate.update(d, path)
        return path

    def test_same_numbers_pass_and_the_metrics_are_normalised(self):
        d = self.results()
        b = self.baseline(d)
        self.assertEqual(perf_gate.compare(d, b), 0)
        m = json.load(open(b))["metrics"]
        self.assertAlmostEqual(m["bench/big200@256/cpu_norm"], 5.0)
        self.assertAlmostEqual(m["bench/big200@256/rss_mb"], 100.0)
        self.assertAlmostEqual(m["paint/big200/mixer/paint_norm"], 0.2)
        self.assertAlmostEqual(m["app/big200/open_rss_mb"], 300.0)
        self.assertNotIn("bench/big200@256/instr_per_sample", m)  # (no CPU counter: -1 is not a value)

    def test_a_slower_machine_is_not_a_regression(self):
        b = self.baseline(self.results())
        d = self.results(cpu=80.0, calib=16.0, paint=3.2)  # everything 60 % slower, the calibration too
        self.assertEqual(perf_gate.compare(d, b), 0)

    def test_a_cpu_regression_fails_and_names_the_cell(self):
        b = self.baseline(self.results())
        d = self.results(cpu=65.0)  # +30 %
        self.assertEqual(perf_gate.compare(d, b), 1)
        self.assertIn("bench:big200@256", open(os.path.join(d, "retry.txt")).read())
        self.assertIn("FAIL", open(os.path.join(d, "summary.md")).read())

    def test_the_best_run_counts(self):
        b = self.baseline(self.results())
        d = self.results(cpu=65.0)
        write(d, "bench-big200@256-2.txt", bench_line(51.0))  # the retry: a busy moment, not a regression
        self.assertEqual(perf_gate.compare(d, b), 0)

    def test_small_absolute_changes_stay_under_the_floor(self):
        b = self.baseline(self.results(rss=20.0))
        d = self.results(rss=28.0)  # +40 % but only 8 MB (floor 12 MB)
        self.assertEqual(perf_gate.compare(d, b), 0)

    # round 192d: a save is timed in memory and its write and sync calls are counted
    def saves(self, memory=5.0, disk=7.0, syncs=2, name="perfgen-1.txt", d=None):
        d = d or self.results()
        write(d, name, "big200: lynx_kb=1547.1 save_ms=%.2f load_ms=4.00 save_mem_ms=%.2f save_writes=3 save_syncs=%d save_sync_ms=%.2f "
                       "roundtrip=OK text_hash=0a\nresult=OK\n" % (disk, memory, syncs, max(0.0, disk - memory)))
        return d

    def test_a_slow_disk_is_not_a_slower_save(self):
        b = self.baseline(self.saves())
        self.assertAlmostEqual(json.load(open(b))["metrics"]["project/big200/save_norm"], 0.5)
        d = self.saves(disk=70.0)
        self.assertEqual(perf_gate.compare(d, b), 0)
        self.assertIn("big200 70.00 ms, 65.00 waiting", open(os.path.join(d, "summary.md")).read())

    def test_a_slower_save_fails_and_is_measured_again(self):
        b = self.baseline(self.saves())
        d = self.saves(memory=9.0)
        self.assertEqual(perf_gate.compare(d, b), 1)
        self.assertEqual(open(os.path.join(d, "retry.txt")).read(), "perfgen\n")
        self.assertEqual(perf_gate.compare(self.saves(memory=5.1, name="perfgen-2.txt", d=d), b), 0)

    def test_one_more_sync_fails_and_a_save_without_counts_too(self):
        b = self.baseline(self.saves())
        self.assertEqual(perf_gate.compare(self.saves(syncs=3), b), 1)
        d = self.results()
        write(d, "perfgen-1.txt", "big200: save_ms=5.00 load_ms=4.00 text_hash=0a\nresult=OK\n")
        self.assertEqual(perf_gate.compare(d, b), 1)

    def test_a_processor_without_reference_values_is_said(self):
        def on(cpu, **kw):
            d = self.saves(**kw)
            write(d, "machine.txt", "Linux x86_64, %s, 4 threads, abc\n" % cpu)
            return d
        b = self.baseline(on("CPU A"))
        j = json.load(open(b))
        j["memory_timed"] = ["CPU A"]
        j["machines"]["CPU B"] = j["machines"]["CPU A"]
        json.dump(j, open(b, "w"))
        for cpu, said in (("CPU A", ""), ("CPU B", "no save times in memory yet for this processor (CPU B)"), ("CPU C", "no reference values for this processor (CPU C)")):
            d = on(cpu)
            self.assertEqual(perf_gate.compare(d, b), 0)
            self.assertIn(said, open(os.path.join(d, "warning.txt")).read())
            self.assertEqual("WARNING" in open(os.path.join(d, "summary.md")).read(), said != "")
        perf_gate.update(on("CPU B"), b)
        self.assertEqual(json.load(open(b))["memory_timed"], ["CPU A", "CPU B"])

    def test_a_missing_metric_fails(self):
        b = self.baseline(self.results())
        d = self.results()
        os.remove(os.path.join(d, "paint-big200-1.txt"))
        self.assertEqual(perf_gate.compare(d, b), 1)
        self.assertIn("paint:big200", open(os.path.join(d, "retry.txt")).read())

    def test_a_project_left_out_is_skipped(self):
        d0 = self.results()
        write(d0, "bench-thief@256-1.txt", bench_line(50.0))
        b = self.baseline(d0)
        self.assertEqual(perf_gate.compare(self.results(), b), 0)  # (no thief at all in this run: FL=0)

    def test_baseline_thresholds_override_the_defaults(self):
        b = self.baseline(self.results())
        base = json.load(open(b))
        base["thresholds"] = {"cpu_norm": [0.5, 0.0]}
        json.dump(base, open(b, "w"))
        self.assertEqual(perf_gate.compare(self.results(cpu=65.0), b), 0)

    def test_another_cpu_model_gets_wider_thresholds_and_its_own_numbers_once_added(self):
        b = self.baseline(self.results())
        d = self.results(cpu=65.0)  # +30 %: a regression on this model...
        write(d, "machine.txt", "Linux x86_64, Other CPU, 4 threads, abc\n")
        self.assertEqual(perf_gate.compare(d, b), 0)  # ...within 20 % x 1.5 on another one
        os.environ["PERF_GATE_ADD_MACHINE"] = "1"
        try:
            perf_gate.update(d, b)
        finally:
            del os.environ["PERF_GATE_ADD_MACHINE"]
        base = json.load(open(b))
        self.assertIn("Other CPU", base["machines"])
        self.assertAlmostEqual(base["metrics"]["bench/big200@256/cpu_norm"], 5.0)  # (the default set stays)
        d2 = self.results(cpu=90.0)
        write(d2, "machine.txt", "Linux x86_64, Other CPU, 4 threads, def\n")
        self.assertEqual(perf_gate.compare(d2, b), 1)  # +38 % on its own numbers

    def test_the_command_line(self):
        d = self.results()
        b = os.path.join(d, "b.json")
        self.assertEqual(subprocess.call([sys.executable, SCRIPT, "update", d, b], stdout=subprocess.DEVNULL), 0)
        self.assertEqual(subprocess.call([sys.executable, SCRIPT, "compare", d, b], stdout=subprocess.DEVNULL), 0)

    # rollup 0.1.30 step 9: the paint cells' instruction count (the stable measure)
    def test_paint_instructions_are_collected(self):
        d = self.results(instr=12345678)
        m = perf_gate.collect(d)["metrics"]
        self.assertAlmostEqual(m["paint/big200/mixer/paint_instr"], 12345678.0)
        self.assertAlmostEqual(m["paint/big200/mixer/paint_norm"], 0.2)

    def test_counted_paint_time_alone_does_not_fail(self):
        b = self.baseline(self.results(instr=10000000))
        d = self.results(paint=3.0, instr=10100000)  # time +50 %, the same drawing (+1 % instructions)
        self.assertEqual(perf_gate.compare(d, b), 0)
        self.assertIn("time only", open(os.path.join(d, "summary.md")).read())

    def test_more_paint_instructions_fail(self):
        b = self.baseline(self.results(instr=10000000))
        d = self.results(instr=11000000)  # +10 %
        self.assertEqual(perf_gate.compare(d, b), 1)
        self.assertIn("paint:big200", open(os.path.join(d, "retry.txt")).read())

    def test_paint_time_still_gates_without_a_counted_baseline(self):
        b = self.baseline(self.results())  # (a baseline without instruction counts)
        d = self.results(paint=3.0, instr=10000000)
        self.assertEqual(perf_gate.compare(d, b), 1)

    # round 191h-C (L-perfGates 4e22ae): Windows' perfbench reports the thread's CPU cycles, never as instructions
    def test_windows_cycle_counts_are_collected_apart_from_instructions(self):
        d = self.results()
        write(d, "bench-big200@256-1.txt", "load 1\n" + bench_line(50.0).rstrip("\n") + " edit_ms=1 edit_cycles=4000000 cycles_per_sample=2500\n")
        m = perf_gate.collect(d)["metrics"]
        self.assertAlmostEqual(m["bench/big200@256/cycles_per_sample"], 2500.0)
        self.assertAlmostEqual(m["bench/big200@256/edit_cycles"], 4000000.0)
        self.assertNotIn("bench/big200@256/instr_per_sample", m)
        self.assertNotIn("bench/big200@256/edit_instr", m)
        b = self.baseline(d)
        write(d, "bench-big200@256-1.txt", "load 1\n" + bench_line(50.0).rstrip("\n") + " edit_ms=1 edit_cycles=4000000 cycles_per_sample=3500\n")
        self.assertEqual(perf_gate.compare(d, b), 1)  # (+40 %: past the cycle cell's +15 %)
        self.assertIn("bench:big200@256", open(os.path.join(d, "retry.txt")).read())

    def test_only_named_metrics_are_added_to_a_cpu_models_baseline(self):
        b = self.baseline(self.results(cpu=50.0))
        d = self.results(cpu=70.0, instr=10000000)
        os.environ["PERF_GATE_ONLY_METRICS"] = "paint_instr"
        try:
            perf_gate.update(d, b)
        finally:
            del os.environ["PERF_GATE_ONLY_METRICS"]
        base = json.load(open(b))
        own = base["machines"][perf_gate.cpu_model(open(os.path.join(d, "machine.txt")).read().strip())] if os.path.exists(os.path.join(d, "machine.txt")) else None
        for numbers in [base["metrics"]] + ([own] if own else []):
            self.assertAlmostEqual(numbers["bench/big200@256/cpu_norm"], 5.0)  # (kept)
            self.assertAlmostEqual(numbers["paint/big200/mixer/paint_instr"], 10000000.0)  # (added)


if __name__ == "__main__":
    unittest.main()


class OutputLevelTests(unittest.TestCase):
    """Round 190ve: a scenario whose exact output hash depends on the CPU (big200: AMD and Intel round SSE's approximate
    reciprocals differently) compares its RMS and peak within the baseline's level_tolerance instead."""

    def run_dir(self, h, rms, peak, scenario="big200"):
        d = tempfile.mkdtemp()
        write(d, "calib-1-a.txt", "GATE scenario=calibrate calib_ms=10.000\n")
        write(d, "bench-%s@256-1.txt" % scenario,
              "GATE scenario=%s block=256 threads=0 seconds=4.00 cpu_pct=50.000 ns_per_sample=1 instr_per_sample=-1 import_ms=2 "
              "build_ms=10.00 rebuild_ms=5 rss_mb=100.0 hash=%s hash_stable=1 out_rms_db=%.5f out_peak_db=%.5f\n" % (scenario, h, rms, peak))
        return d

    def summary(self, d, base):
        path = os.path.join(d, "base.json")
        json.dump(base, open(path, "w"))
        perf_gate.compare(d, path)
        return open(os.path.join(d, "summary.md")).read()

    def base(self, scenario="big200", tolerance=True):
        b = {"calib_ms": 10.0, "metrics": {}, "info": {"hash/%s@256" % scenario: "aaaa", "rms_db/%s@256" % scenario: -20.0,
                                                      "peak_db/%s@256" % scenario: -3.0}}
        if tolerance:
            b["level_tolerance"] = {"scenarios": ["big200"], "db": 0.001, "reason": "CPU rounding."}
        return b

    def test_the_level_is_collected(self):
        info = perf_gate.collect(self.run_dir("bbbb", -20.00012, -3.0))["info"]
        self.assertAlmostEqual(info["rms_db/big200@256"], -20.00012)
        self.assertAlmostEqual(info["peak_db/big200@256"], -3.0)

    def test_another_hash_with_the_same_level_is_rounding(self):
        text = self.summary(self.run_dir("bbbb", -20.0004, -3.0003), self.base())
        self.assertNotIn("Output hash changed", text)
        self.assertIn("level the same within 0.001 dB (RMS and peak): big200@256", text)

    def test_a_level_change_is_still_a_changed_output(self):
        text = self.summary(self.run_dir("bbbb", -20.01, -3.0), self.base())
        self.assertIn("Output hash changed (not a performance failure; a sound change must be intended): hash/big200@256", text)

    def test_other_scenarios_compare_the_hash_exactly(self):
        text = self.summary(self.run_dir("bbbb", -20.0, -3.0, scenario="synth100"), self.base(scenario="synth100"))
        self.assertIn("Output hash changed (not a performance failure; a sound change must be intended): hash/synth100@256", text)

    def test_without_a_tolerance_or_a_level_the_hash_decides(self):
        self.assertIn("Output hash changed", self.summary(self.run_dir("bbbb", -20.0, -3.0), self.base(tolerance=False)))
        b = self.base()
        del b["info"]["rms_db/big200@256"]
        self.assertIn("Output hash changed", self.summary(self.run_dir("bbbb", -20.0, -3.0), b))
        self.assertNotIn("Output hash", self.summary(self.run_dir("aaaa", -25.0, -3.0), self.base()))

    def test_update_keeps_the_tolerance(self):
        d = self.run_dir("bbbb", -20.0, -3.0)
        path = os.path.join(d, "base.json")
        json.dump(self.base(), open(path, "w"))
        perf_gate.update(d, path)
        b = json.load(open(path))
        self.assertEqual(b["level_tolerance"]["scenarios"], ["big200"])
        self.assertAlmostEqual(b["info"]["rms_db/big200@256"], -20.0)


class StrictAbTests(unittest.TestCase):
    """Round 191c: perf-gate.sh lto (0.1.34 vs this build, LTO on both sides) holds the instruction cells to "lower"."""

    def side(self, top, name, instr, cpu=50.0):
        d = os.path.join(top, name)
        os.makedirs(d)
        write(d, "calib-1-a.txt", "GATE scenario=calibrate calib_ms=10.000\n")
        write(d, "bench-big200@256-1.txt", "load 1\n" + bench_line(cpu, instr=instr))

    def ab(self, base_instr, new_instr, strict):
        top = tempfile.mkdtemp()
        self.side(top, "base", base_instr)
        self.side(top, "new", new_instr)
        old = os.environ.get("PERF_GATE_AB_STRICT")
        os.environ["PERF_GATE_AB_STRICT"] = "1" if strict else "0"
        try:
            rc = perf_gate.ab(top)
        finally:
            if old is None:
                del os.environ["PERF_GATE_AB_STRICT"]
            else:
                os.environ["PERF_GATE_AB_STRICT"] = old
        return rc, open(os.path.join(top, "summary-ab.md")).read()

    def test_a_few_more_instructions_pass_the_plain_ab_but_not_the_strict_one(self):
        self.assertEqual(self.ab(10000, 10020, strict=False)[0], 0)
        rc, text = self.ab(10000, 10020, strict=True)
        self.assertEqual(rc, 1)
        self.assertIn("FAIL (not lower)", text)

    def test_strictly_fewer_instructions_pass_with_their_margin(self):
        rc, text = self.ab(10000, 9980, strict=True)
        self.assertEqual(rc, 0)
        self.assertIn("lower by 20", text)

    def test_the_same_count_is_not_lower(self):
        self.assertEqual(self.ab(10000, 10000, strict=True)[0], 1)

    def test_a_machine_without_the_counter_says_the_instruction_cells_were_not_checked(self):
        # (round 191e: the CPU counter read as unavailable gives no instruction cell on either side)
        rc, text = self.ab(-1, -1, strict=True)
        self.assertEqual(rc, 0)
        self.assertIn("No instruction counter on this machine", text)
        self.assertNotIn("No instruction counter", self.ab(10000, 9980, strict=True)[1])


class AaNoiseFloorTests(unittest.TestCase):
    """Round 193r (27 Dec 2026, coordinator's approved design): `perf-gate.sh ab` measures a third side, base2, a byte-identical
    copy of the base binary, in rotating order, and `perf_gate.py ab` judges every row against that A/A spread. A Windows run
    (52204440084) measured the SAME perfbench on both sides and still read stream@256 +2.8 % and automation@64 +6.4 % with no
    overlap, so a two-sided A/B can be fooled by the runner either way."""

    def side(self, top, name, cpus, instr=-1, rss=100.0):
        d = os.path.join(top, name)
        os.makedirs(d)
        write(d, "calib-1-a.txt", "GATE scenario=calibrate calib_ms=10.000\n")
        for i, cpu in enumerate(cpus, 1):
            write(d, "bench-big200@256-%d.txt" % i, "load 1\n" + bench_line(cpu, instr=instr, rss=rss))

    def run_ab(self, base, base2, new, **kw):
        top = tempfile.mkdtemp()
        self.side(top, "base", base, **kw.get("b", {}))
        self.side(top, "base2", base2, **kw.get("b2", {}))
        self.side(top, "new", new, **kw.get("n", {}))
        rc = perf_gate.ab(top)
        return rc, open(os.path.join(top, "summary-ab.md")).read()

    def row(self, text, key):
        return next((l for l in text.splitlines() if l.startswith("| " + key + " |")), "")

    def test_an_order_shift_the_aa_pair_shows_too_is_within_noise(self):
        rc, text = self.run_ab([50.0, 50.5, 50.0], [51.5, 51.0, 51.5], [51.5, 52.0, 51.5])
        self.assertEqual(rc, 0)
        self.assertIn("within noise", self.row(text, "bench/big200@256/cpu_norm"))

    def test_a_real_ten_percent_is_a_regression_although_under_the_old_limit(self):
        # (the old A/B's limit for cpu_norm is +20 %: it said "ok" here)
        rc, text = self.run_ab([50.0, 50.2, 49.9], [50.1, 50.0, 50.2], [55.0, 55.2, 55.1])
        self.assertEqual(rc, 1)
        self.assertIn("regression", self.row(text, "bench/big200@256/cpu_norm"))

    def test_a_real_gain_is_an_improvement(self):
        rc, text = self.run_ab([50.0, 50.2, 49.9], [50.1, 50.0, 50.2], [45.0, 45.2, 45.1])
        self.assertEqual(rc, 0)
        self.assertIn("improvement", self.row(text, "bench/big200@256/cpu_norm"))

    def test_an_unsteady_machine_is_inconclusive_never_passed(self):
        rc, text = self.run_ab([50.0, 50.2, 49.9], [65.0, 66.0, 64.0], [50.0, 50.1, 50.2])
        self.assertEqual(rc, 3)
        self.assertIn("INCONCLUSIVE", text.splitlines()[0])
        self.assertNotIn("passed", text.splitlines()[0])

    def test_counted_instructions_must_be_equal_in_aa(self):
        rc, text = self.run_ab([50.0] * 3, [50.0] * 3, [50.0] * 3, b={"instr": 10000}, b2={"instr": 10010}, n={"instr": 10000})
        self.assertEqual(rc, 3)
        self.assertIn("measurement broken", self.row(text, "bench/big200@256/instr_per_sample"))

    def test_one_more_counted_instruction_than_one_is_a_regression(self):
        rc, text = self.run_ab([50.0] * 3, [50.0] * 3, [50.0] * 3, b={"instr": 10000}, b2={"instr": 10000}, n={"instr": 10020})
        self.assertEqual(rc, 1)
        self.assertIn("regression", self.row(text, "bench/big200@256/instr_per_sample"))

    def test_memory_under_half_a_megabyte_is_within_noise(self):
        rc, text = self.run_ab([50.0] * 3, [50.0] * 3, [50.0] * 3, b={"rss": 135.1}, b2={"rss": 135.1}, n={"rss": 135.3})
        self.assertEqual(rc, 0)
        self.assertIn("within noise", self.row(text, "bench/big200@256/rss_mb"))

    def test_the_summary_shows_the_aa_difference_beside_each_row(self):
        rc, text = self.run_ab([50.0, 50.5, 50.0], [51.5, 51.0, 51.5], [51.5, 52.0, 51.5])
        self.assertIn("A/A", text)
        self.assertRegex(self.row(text, "bench/big200@256/cpu_norm"), r"A/A [+-][0-9.]+%")

    def test_a_cell_in_timer_steps_is_not_measurable_never_inconclusive(self):
        # (the user-like check 52210740458 on Windows: paint_norm takes 0 or one 15.6 ms clock step (0.987 after the
        # calibration), so base / base2 read 0.987 / 0 and the run ended inconclusive although the machine was steady)
        top = tempfile.mkdtemp()
        for name, ms, calib in (("base", [15.625, 0, 15.625], 15.83), ("base2", [0, 0, 15.625], 15.82), ("new", [15.625, 15.625, 0], 15.85)):
            d = os.path.join(top, name)
            os.makedirs(d)
            write(d, "calib-1-a.txt", "GATE scenario=calibrate calib_ms=%.3f\n" % calib)
            for i, v in enumerate(ms, 1):
                write(d, "paint-big200-%d.txt" % i, paint_report(v))
        rc = perf_gate.ab(top)
        text = open(os.path.join(top, "summary-ab.md")).read()
        self.assertEqual(rc, 0, text)
        self.assertIn("not measurable", self.row(text, "paint/big200/mixer/paint_norm"))

    def test_a_timer_step_cell_that_moves_from_zero_to_a_tick_is_shown(self):
        # (192d's reading: base and base2 always 0, the new side always one tick: the one pattern a coarse clock does show)
        top = tempfile.mkdtemp()
        for name, ms, calib in (("base", [0, 0, 0], 15.83), ("base2", [0, 0, 0], 15.82), ("new", [15.625, 15.625, 15.625], 15.85)):
            d = os.path.join(top, name)
            os.makedirs(d)
            write(d, "calib-1-a.txt", "GATE scenario=calibrate calib_ms=%.3f\n" % calib)
            for i, v in enumerate(ms, 1):
                write(d, "paint-big200-%d.txt" % i, paint_report(v))
        rc = perf_gate.ab(top)
        text = open(os.path.join(top, "summary-ab.md")).read()
        self.assertIn("likely regression (timer steps)", self.row(text, "paint/big200/mixer/paint_norm"))
        self.assertIn("Likely regressions in timer steps", text)

    def test_the_recorded_windows_control_run_finds_no_regression(self):
        # (control run 52207098225: 0.1.35.1's perfbench against its copy, 9 rounds, and R5's from the same runner; the
        # stream +1.6..1.9 % and inserts50 import -1.5 % lie inside the A/A spread; the files keep their GATE lines only)
        top = tempfile.mkdtemp()
        import shutil
        shutil.copytree(os.path.join(HERE, "data", "aa-windows-193r"), top, dirs_exist_ok=True)
        rc = perf_gate.ab(top)
        text = open(os.path.join(top, "summary-ab.md")).read()
        self.assertEqual(rc, 0, text)
        self.assertNotIn("| regression", text)
        self.assertIn("within noise", self.row(text, "bench/stream@256/cpu_norm"))
