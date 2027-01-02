#!/usr/bin/env python3
"""Launch the built game executable against every e2e script."""
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
SCRIPTS = [
    "boot.txt",
    "briefing.txt",
    "move.txt",
    "detect.txt",
    "shoot.txt",
    "alert_evasion.txt",
    "disarm.txt",
    "gameover.txt",
]


def main() -> int:
    exe = Path(sys.argv[1] if len(sys.argv) > 1 else "build/bin/tactical-agent")
    out = Path(sys.argv[2] if len(sys.argv) > 2 else "e2e-out")
    if not exe.exists():
        print(f"missing executable: {exe}", file=sys.stderr)
        return 2
    failed = 0
    for name in SCRIPTS:
        dest = out / Path(name).stem
        dest.mkdir(parents=True, exist_ok=True)
        cmd = [
            str(exe),
            "--test-script",
            str(ROOT / name),
            "--dump-state",
            str(dest / "state.txt"),
            "--screenshot",
            str(dest / "shot.png"),
            "--width",
            "960",
            "--height",
            "720",
        ]
        print("RUN", name)
        proc = subprocess.run(cmd, capture_output=True, text=True)
        sys.stdout.write(proc.stdout)
        sys.stderr.write(proc.stderr)
        shot = dest / "shot.png"
        if proc.returncode != 0 or not shot.exists() or shot.stat().st_size < 800:
            print(f"FAIL {name} rc={proc.returncode}")
            failed += 1
        else:
            print(f"PASS {name}")
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
