#!/usr/bin/env python3
"""Run host-side tests of the RTL conversion and drawing bounds."""

import os
from pathlib import Path
import subprocess
import sys
import tempfile


root = Path(__file__).resolve().parents[1]
sdk = Path(sys.argv[1]).resolve()
vendor = root / "vendor" / "SheenBidi"
with tempfile.TemporaryDirectory() as work:
    executable = Path(work) / "display-test"
    subprocess.run(
        [
            os.environ.get("HOST_CC", "cc"),
            "-std=c99",
            "-g",
            "-fsanitize=address,undefined",
            "-DSB_CONFIG_UNITY",
            "-I",
            str(root),
            "-I",
            str(sdk),
            "-I",
            str(vendor / "Headers"),
            str(vendor / "Source" / "SheenBidi.c"),
            str(root / "metadata_draw.c"),
            str(root / "hebrew_visual.c"),
            str(root / "tests" / "display.c"),
            "-o",
            str(executable),
        ],
        check=True,
    )
    subprocess.run([str(executable)], check=True)
