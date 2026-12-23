"""scripts/window_paint_callgrind.py: each editor is measured in a process of its own (round 192b), and what compare says."""
import importlib.util
import os
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("window_paint_callgrind", os.path.join(HERE, "..", "..", "scripts", "window_paint_callgrind.py"))
gate = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gate)


class EditorsAlone(unittest.TestCase):
    def setUp(self):
        self.runs = []
        self.editors, self.real = gate.EDITORS, gate.callgrind
        gate.EDITORS = "3x-osc, fpc"

        def fake(app, out, name, args):
            # a stand-in for the app: what a process paints after its first picture is cheaper (warm caches)
            self.runs.append(args)
            if args[0] == "--windowshots":
                os.makedirs(args[2])
                with open(os.path.join(args[2], "index.tsv"), "w") as f:
                    f.write("window\tfile\twidth\theight\nbrowser\tb.png\t100\t200\n")
                return 0, [5000]
            os.makedirs(args[1])
            names = args[3].split(",")
            with open(os.path.join(args[1], "index.tsv"), "w") as f:
                f.write("kind\tslug\tname\tfile\twidth\theight\tnote\n")
                for n in names:
                    f.write("inst\tinst-%s\t%s\t%s.png\t10\t20\t\n" % (n, n, n))
            return 0, [1000 - 100 * i for i in range(len(names))]

        gate.callgrind = fake

    def tearDown(self):
        gate.EDITORS, gate.callgrind = self.editors, self.real

    def test_one_process_per_editor(self):
        with tempfile.TemporaryDirectory() as out:
            counts = gate.measure("LYNX", out)
        self.assertEqual([r[3] for r in self.runs if r[0] == "--editorshots"], ["3x-osc", "fpc"])
        self.assertEqual(counts["inst-3x-osc"], ("10x20", 1000))
        self.assertEqual(counts["inst-fpc"], ("10x20", 1000))  # (as the first of its process, not the second)
        self.assertEqual(counts["browser"], ("100x200", 5000))


class Compare(unittest.TestCase):
    def test_a_gated_window_missing_or_dearer_fails(self):
        base = {k: ("10x20", 10_000_000) for k in gate.GATED}
        with tempfile.TemporaryDirectory() as out:
            self.assertEqual(gate.compare(dict(base), base, out), 0)
            self.assertEqual(gate.compare({**base, "inst-fpc": ("10x20", 10_200_000)}, base, out), 1)
            self.assertEqual(gate.compare({k: v for k, v in base.items() if k != "inst-fpc"}, base, out), 1)


if __name__ == "__main__":
    unittest.main()
