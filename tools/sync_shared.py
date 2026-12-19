#!/usr/bin/env python3
"""Copy firmware/shared/* into each sketch's src/shared/ folder.

The Arduino build only compiles files inside the sketch folder, so each sketch
carries a copy of the shared protocol / signal code. firmware/shared/ is the
canonical source. Usage:
    python3 tools/sync_shared.py          # copy
    python3 tools/sync_shared.py --check  # exit 1 if any copy differs (CI)
"""
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SHARED = ROOT / "firmware" / "shared"
SKETCHES = {
    "Main_ESP32_UserUnit": ["nc_protocol.h", "nc_protocol.cpp", "nc_signal.h", "nc_signal.cpp"],
    "Secondary_ESP32_SpeakerUnit": ["nc_protocol.h", "nc_protocol.cpp"],
}


def main() -> int:
    check = "--check" in sys.argv
    stale = []
    for sketch, files in SKETCHES.items():
        dst_dir = ROOT / "firmware" / sketch / "src" / "shared"
        dst_dir.mkdir(parents=True, exist_ok=True)
        for name in files:
            src = SHARED / name
            dst = dst_dir / src.name
            data = src.read_bytes()
            if dst.exists() and dst.read_bytes() == data:
                continue
            if check:
                stale.append(str(dst.relative_to(ROOT)))
            else:
                dst.write_bytes(data)
                print(f"updated {dst.relative_to(ROOT)}")
    if stale:
        print("out of sync (run python3 tools/sync_shared.py):\n  " + "\n  ".join(stale))
        return 1
    if check:
        print("shared code in sync")
    return 0


if __name__ == "__main__":
    sys.exit(main())
