#!/usr/bin/env python3
"""Generate the GoPro preset protobuf sources with nanopb.

Prerequisites:
    python -m pip install nanopb==0.4.9.1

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
OPTIONS_FILE = PROTO_DIR / "preset_status.options"
GENERATED_HEADER = OUT_DIR / "preset_status.pb.h"
PROTO_FILES = (
    PROTO_DIR / "response_generic.proto",
    PROTO_DIR / "preset_status.proto",
)


def find_generator() -> list[str]:
    executable = shutil.which("nanopb_generator")
    if executable:
        return [executable]

    return [sys.executable, "-m", "nanopb.generator.nanopb_generator"]


def verify_static_layout() -> None:
    """Fail early if nanopb generated callbacks instead of static storage."""
    header = GENERATED_HEADER.read_text(encoding="utf-8")
    required_markers = (
        "preset_group_array_count",
        "preset_group_array[4]",
        "preset_array_count",
        "preset_array[8]",
        "mode_array_count",
        "mode_array[16]",
        "setting_array_count",
        "setting_array[8]",
        "char custom_name[17]",
    )

    missing = [marker for marker in required_markers if marker not in header]
    if missing:
        raise RuntimeError(
            "Nanopb did not generate the required static preset layout. "
            "Missing: " + ", ".join(missing)
        )


def generate_proto(generator: list[str], proto_file: Path) -> None:
    command = generator + [
        "-I",
        str(PROTO_DIR),
        "-T",
        "-L",
        "quote",
        "-Q",
        "quote",
        "--error-on-unmatched",
        "--output-dir",
        str(OUT_DIR),
    ]

    if proto_file == PROTO_DIR / "preset_status.proto":
        command += ["-f", str(OPTIONS_FILE)]

    command.append(str(proto_file))

    print("Generating nanopb sources:")
    print(" ".join(command))
    subprocess.run(command, cwd=ROOT, check=True)


def main() -> int:
    OUT_DIR.mkdir(parents=True, exist_ok=True)

    if not OPTIONS_FILE.is_file():
        print(f"ERROR: missing Nanopb options file: {OPTIONS_FILE}", file=sys.stderr)
        return 1

    for proto_file in PROTO_FILES:
        if not proto_file.is_file():
            print(f"ERROR: missing proto file: {proto_file}", file=sys.stderr)
            return 1

    generator = find_generator()
    try:
        for proto_file in PROTO_FILES:
            generate_proto(generator, proto_file)
        verify_static_layout()
    except FileNotFoundError:
        print(
            "ERROR: nanopb_generator not found. Install nanopb with "
            "'python -m pip install nanopb==0.4.9.1'.",
            file=sys.stderr,
        )
        return 1
    except subprocess.CalledProcessError as exc:
        return exc.returncode
    except (OSError, RuntimeError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1

    print(f"Generated static nanopb sources are in {OUT_DIR}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
