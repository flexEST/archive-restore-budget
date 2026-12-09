import pathlib
import subprocess
import sys
import tempfile
import unittest

BIN = sys.argv.pop()
A = "a" * 64

def run(lines, target="s", b=999, f=999):
    with tempfile.TemporaryDirectory() as t:
        p = pathlib.Path(t, "manifest")
        p.write_text(lines)
        return subprocess.run([BIN, p, target, str(b), str(f)], capture_output=True, text=True, check=False)

class CLI(unittest.TestCase):
    def test_demo(self):
        for name, code in [("target", 1), ("complete", 0)]:
            r = subprocess.run([BIN, "examples/chain.tsv", name, "1360", "5"], capture_output=True, text=True)
            self.assertEqual(r.returncode, code)
            self.assertIn("stage_bytes\t620\n", r.stdout)
            self.assertEqual("missing\tmedia/shot.jpg" in r.stdout, code == 1)
    def test_dual_budget(self):
        for b, f, byte, file in [(1,2,"exceeded","fit"),(2,1,"fit","exceeded"),(2,2,"fit","fit")]:
            r = run(f"S\ts\t-\nF\ta\t{A}\t1\tready\n", b=b,f=f)
            self.assertEqual(r.returncode, int("exceeded" in (byte,file)))
            self.assertIn(f"file_budget\t{file}\nbyte_budget\t{byte}\n",r.stdout)
    def test_delete_retains_source_evidence(self):
        r = run(f"S\tbase\t-\nF\ta\t{A}\t5\tready\nS\ts\tbase\nD\ta\nF\tb\t{A}\t5\tmissing\n")
        self.assertEqual(r.returncode,0)
        self.assertIn("final_files\t1\n",r.stdout)
    def test_empty(self):
        self.assertEqual(run("S\ts\t-\n",b=0,f=0).returncode,0)
    def test_overflow(self):
        r = run(f"S\ts\t-\nF\ta\t{A}\t18446744073709551615\tready\n")
        self.assertEqual(r.returncode,2)
        self.assertIn("total exceeds",r.stderr)
    def test_invalid_trees(self):
        for data in ["S\ts\tunknown\n","S\ts\t-\nD\ta\n",f"S\ts\t-\nF\ta\t{A}\t1\tready\nF\ta/b\t{A}\t1\tready\n"]:
            self.assertEqual(run(data).returncode,2)
    def test_invalid_records(self):
        for path in ("../a","/a","a//b","a/."):
            self.assertEqual(run(f"S\ts\t-\nF\t{path}\t{A}\t1\tready\n").returncode,2)
        self.assertEqual(run(f"S\ts\t-\nF\ta\t{A}\t1\tready\nF\tb\t{A}\t2\tready\n").returncode,2)
    def test_zero_size_missing_reports_all_paths(self):
        r = run(f"S\ts\t-\nF\tz\t{A}\t0\tmissing\nF\ta\t{A}\t0\tmissing\n")
        self.assertEqual(r.returncode,1)
        self.assertTrue(r.stdout.endswith("missing\ta\nmissing\tz\n"))
        self.assertIn("peak_files\t3\n",r.stdout)

if __name__ == "__main__":
    unittest.main()
