"""Print an actual deterministic executable demonstration in an owned scratch tree."""
from pathlib import Path
import subprocess
import tempfile
from test_integration import BINARY

with tempfile.TemporaryDirectory(prefix="p100-arena-demo-") as directory:
    result = subprocess.run([str(BINARY), "--demo"], cwd=Path(directory),
                            capture_output=True, text=True, timeout=5)
    print("$ arena-demo --demo")
    print(result.stdout, end="")
    if result.stderr:
        print(result.stderr, end="")
    print(f"exit status: {result.returncode}")
    if result.returncode:
        raise SystemExit(result.returncode)
