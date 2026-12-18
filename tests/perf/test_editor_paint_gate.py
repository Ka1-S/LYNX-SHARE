"""Round 190zy-C: scripts/editor_paint_gate.py (the editor-paint gate's comparison)."""
import importlib.util
import os
import pathlib
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("editor_paint_gate", HERE.parent.parent / "scripts" / "editor_paint_gate.py")
gate = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gate)

HEADER = "slug\twidth\theight\tinstructions_median\tpaints\tcpu_us_median\n"


class EditorPaintGateTest(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()

    def tearDown(self):
        self.dir.cleanup()

    def write(self, name, rows, header=HEADER):
        path = os.path.join(self.dir.name, name)
        with open(path, "w", encoding="utf-8") as f:
            f.write(header)
            for r in rows:
                f.write("\t".join(str(c) for c in r) + "\n")
        return path

    def baseline(self, runs):
        path = os.path.join(self.dir.name, "baseline.tsv")
        self.assertEqual(gate.main(["x", "update", path] + runs), 0)
        return path

    def test_instructions_within_and_over_the_tolerance(self):
        base = self.baseline([self.write("a.tsv", [("fx-eq", 420, 282, 1000000, 15, 900.0), ("fx-delay", 420, 282, 2000000, 15, 1200.0)])])
        ok = self.write("b.tsv", [("fx-eq", 420, 282, 1015000, 15, 1900.0), ("fx-delay", 420, 282, 1990000, 15, 100.0)])
        self.assertEqual(gate.main(["x", "compare", base, ok]), 0) # (+1.5 %; times are not looked at when both counted)
        bad = self.write("c.tsv", [("fx-eq", 420, 282, 1030000, 15, 900.0), ("fx-delay", 420, 282, 2000000, 15, 1200.0)])
        self.assertEqual(gate.main(["x", "compare", base, bad]), 1)
        # the lowest of several runs counts
        self.assertEqual(gate.main(["x", "compare", base, bad, ok]), 0)

    def test_times_over_the_machine_factor(self):
        rows = [("fx-%d" % i, 400, 300, -1, 0, 1000.0 + 100 * i) for i in range(9)]
        base = self.baseline([self.write("a.tsv", rows)])
        # a machine 30 % slower: every editor alike passes
        slow = [(s, w, h, i, p, us * 1.3) for (s, w, h, i, p, us) in rows]
        self.assertEqual(gate.main(["x", "compare", base, self.write("b.tsv", slow)]), 0)
        # one editor 40 % dearer than the others fails
        slow[3] = (slow[3][0], 400, 300, -1, 0, slow[3][5] * 1.4)
        self.assertEqual(gate.main(["x", "compare", base, self.write("c.tsv", slow)]), 1)
        self.assertEqual(gate.compare(gate.read_tsv(base), gate.read_tsv(os.path.join(self.dir.name, "c.tsv")))[0], ["fx-3"])

    def test_size_change_missing_and_new_editors(self):
        base = self.baseline([self.write("a.tsv", [("fx-eq", 420, 282, 1000000, 15, 900.0), ("fx-delay", 420, 282, 2000000, 15, 1200.0)])])
        resized = self.write("b.tsv", [("fx-eq", 420, 300, 1000000, 15, 900.0), ("fx-delay", 420, 282, 2000000, 15, 1200.0)])
        self.assertEqual(gate.main(["x", "compare", base, resized]), 1)
        missing = self.write("c.tsv", [("fx-eq", 420, 282, 1000000, 15, 900.0)])
        self.assertEqual(gate.main(["x", "compare", base, missing]), 1)
        new = self.write("d.tsv", [("fx-eq", 420, 282, 1000000, 15, 900.0), ("fx-delay", 420, 282, 2000000, 15, 1200.0), ("inst-x", 300, 200, 5, 15, 1.0)])
        self.assertEqual(gate.main(["x", "compare", base, new]), 0)

    def test_older_paint_tsv_without_the_time_column(self):
        old = self.write("a.tsv", [("fx-eq", 420, 282, 1000000, 15)], header="slug\twidth\theight\tinstructions_median\tpaints\n")
        self.assertEqual(gate.read_tsv(old)["fx-eq"]["us"], -1.0)


if __name__ == "__main__":
    unittest.main()
