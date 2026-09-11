#!/usr/bin/env python3
"""Generate the GoPro preset protobuf sources with nanopb.

Prerequisites:
    python -m pip install nanopb==0.4.9.2

The nanopb generator also needs a working protoc implementation. The current
nanopb releases can use grpcio-tools as the protoc backend.
"""

from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
PROTO_DIR = ROOT / "proto"
OUT_DIR = ROOT / "src" / "protobuf" / "generated"


def find_generator() -> list[str]:
    executable = shutil.which("nanopb_generator")
    if executable:
        return [executable]

    # The PyPI package installs the generator as a console script. This
    # fallback also gives a useful error if only the package is missing.
    return [sys.executable, "-m", "nanopb.generator.nanopb_generator"]


def main() -> int:
    OUT_DIR.mkdir(parents=True, exist_ok=True)

    generator = find_generator()
    command = generator + [
        "-I",
        str(PROTO_DIR),
        "-T",
        "--error-on-unmatched",
        "--output-dir",
        str(OUT_DIR),
        str(PROTO_DIR / "preset_status.proto"),
    ]

    print("Generating nanopb sources:")
    print(" ".join(command))
    try:
        subprocess.run(command, cwd=ROOT, check=True)
    except FileNotFoundError:
        print(
            "ERROR: nanopb_generator not found. Install nanopb with "
            "'python -m pip install nanopb==0.4.9.2'.",
            file=sys.stderr,
        )
        return 1
    except subprocess.CalledProcessError as exc:
        return exc.returncode

    print(f"Generated sources are in {OUT_DIR}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
