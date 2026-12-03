"""Exercise the installed executable using only isolated synthetic workloads."""
from __future__ import annotations

import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
BINARY = Path(os.environ.get("ARENA_BIN", ROOT / "build/arena-demo")).resolve()


class ArenaIntegration(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory(prefix="p100-arena-")
        self.addCleanup(self.temp.cleanup)
        self.scratch = Path(self.temp.name)

    def invoke(self, *arguments: str) -> subprocess.CompletedProcess[str]:
        return subprocess.run([str(BINARY), *arguments], cwd=self.scratch,
                              capture_output=True, text=True, timeout=5)

    def test_default_demo(self) -> None:
        result = self.invoke()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stderr, "")
        self.assertIn("invariant=ok", result.stdout)

    def test_explicit_demo_matches_default(self) -> None:
        default = self.invoke()
        explicit = self.invoke("--demo")
        self.assertEqual(explicit.returncode, 0, explicit.stderr)
        self.assertEqual(explicit.stdout, default.stdout)

    def test_fragmentation_refuses_request_despite_total_free_space(self) -> None:
        result = self.invoke("--demo")
        self.assertEqual(result.returncode, 0, result.stderr)
        fragment = re.search(r"fragmented: requested=(\d+) reserved=(\d+) free=(\d+) blocks=(\d+) largest=(\d+) invariant=ok", result.stdout)
        request = re.search(r"request=(\d+) with separated holes: refused", result.stdout)
        self.assertIsNotNone(fragment)
        self.assertIsNotNone(request)
        assert fragment is not None and request is not None
        total_free, blocks, largest = map(int, fragment.group(3, 4, 5))
        requested = int(request.group(1))
        self.assertGreaterEqual(total_free, requested)
        self.assertLess(largest, requested)
        self.assertEqual(blocks, 2)

    def test_coalescing_recovers_and_all_live_bytes_freed(self) -> None:
        result = self.invoke("--demo")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("same request after coalescing: allocated", result.stdout)
        recovered = re.search(r"recovered: requested=0 reserved=0 free=(\d+) blocks=1 largest=(\d+) invariant=ok", result.stdout)
        self.assertIsNotNone(recovered)
        assert recovered is not None
        self.assertEqual(recovered.group(1), recovered.group(2))

    def test_repeat_output_is_deterministic(self) -> None:
        outputs = []
        for _ in range(3):
            result = self.invoke("--demo")
            self.assertEqual(result.returncode, 0, result.stderr)
            outputs.append(result.stdout)
        self.assertEqual(len(set(outputs)), 1)

    def test_help(self) -> None:
        result = self.invoke("--help")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("usage: arena-demo", result.stdout)
        self.assertIn("--demo", result.stdout)

    def test_invalid_arguments(self) -> None:
        for arguments in [("--unknown",), ("--realloc",), ("--demo", "extra"), ("--help", "extra")]:
            with self.subTest(arguments=arguments):
                result = self.invoke(*arguments)
                self.assertEqual(result.returncode, 2)
                self.assertIn("usage:", result.stderr)

    def test_demo_does_not_create_files(self) -> None:
        self.assertEqual(list(self.scratch.iterdir()), [])
        result = self.invoke("--demo")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(list(self.scratch.iterdir()), [])


if __name__ == "__main__":
    unittest.main()
