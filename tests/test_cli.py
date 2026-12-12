#!/usr/bin/env python3
"""End-to-end tests for the rr_boot probe. No game data is needed."""

from __future__ import annotations

import json
import os
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, ROOT)

from tools.make_fixture import build_xbe, make_disc  # noqa: E402

BIN = os.path.join(ROOT, "build", "rr_boot")


def run(*args: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run([BIN, *args], capture_output=True, text=True, check=False)


class ProbeTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        if not os.path.isfile(BIN):
            raise AssertionError(f"{BIN} is missing; run make host first")

    def test_json_ok(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            make_disc(folder)
            proc = run("--data", folder, "--json")
            self.assertEqual(proc.returncode, 0, proc.stderr)
            data = json.loads(proc.stdout)
            self.assertEqual(data["status"], "ok")
            self.assertEqual(data["xbe"]["title"], "The Simpsons: Road Rage")
            self.assertEqual(data["xbe"]["title_id"], "0x45410017")
            self.assertEqual(data["xbe"]["entry"], "0x00011040")
            self.assertEqual(data["xbe"]["entry_key"], "retail")
            self.assertEqual(data["xbe"]["kernel_imports"], 3)
            self.assertEqual(len(data["xbe"]["sections"]), 2)
            self.assertEqual(data["xbe"]["sections"][0]["name"], ".text")
            self.assertTrue(data["xbe"]["sections"][0]["executable"])
            self.assertEqual(data["xbe"]["libraries"][0]["name"], "D3D")
            self.assertEqual(data["xbe"]["libraries"][0]["version"], "1.0.4034.0")
            self.assertEqual(data["files"]["count"], 5)
            self.assertEqual(data["files"]["by_extension"]["xbe"], 1)
            self.assertEqual(data["files"]["by_extension"]["rcf"], 1)
            self.assertEqual(data["files"]["by_extension"]["bik"], 1)

    def test_text_report_and_file(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            make_disc(folder)
            report = os.path.join(folder, "report.txt")
            proc = run("--data", folder, "--report", report)
            self.assertEqual(proc.returncode, 0, proc.stderr)
            self.assertIn("kernel      3 imports", proc.stdout)
            self.assertIn("title       The Simpsons: Road Rage", proc.stdout)
            with open(report, "r", encoding="utf-8") as f:
                self.assertIn("Road Rage PS5 bring-up probe", f.read())

    def test_missing_xbe(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            proc = run("--data", folder, "--json")
            self.assertEqual(proc.returncode, 2)
            self.assertEqual(json.loads(proc.stdout)["status"], "missing_xbe")

    def test_bad_xbe(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            with open(os.path.join(folder, "default.xbe"), "wb") as f:
                f.write(b"not an xbe")
            proc = run("--data", folder, "--json")
            self.assertEqual(proc.returncode, 3)
            self.assertEqual(json.loads(proc.stdout)["status"], "bad_xbe")

    def test_missing_folder(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            missing = os.path.join(folder, "absent")
            proc = run("--data", missing, "--json")
            self.assertEqual(proc.returncode, 4)
            self.assertEqual(json.loads(proc.stdout)["status"], "missing_data_dir")

    def test_json_escapes_title(self) -> None:
        title = 'A "quote" and a \\ slash'
        with tempfile.TemporaryDirectory() as folder:
            with open(os.path.join(folder, "default.xbe"), "wb") as f:
                f.write(build_xbe(title=title))
            proc = run("--data", folder, "--json")
            self.assertEqual(proc.returncode, 0, proc.stderr)
            self.assertEqual(json.loads(proc.stdout)["xbe"]["title"], title)

    def test_fixture_is_stable(self) -> None:
        first = build_xbe()
        second = build_xbe()
        self.assertEqual(first, second)
        self.assertEqual(len(first), 0x2000)


if __name__ == "__main__":
    unittest.main(verbosity=2)
