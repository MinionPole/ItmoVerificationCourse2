#!/usr/bin/env python3
"""Check immutable DUT files and report the actually verified execution route."""
import argparse
import hashlib
import json
import platform
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]


def environment():
    distro = {}
    path = Path("/etc/os-release")
    if path.exists():
        distro = dict(line.split("=", 1) for line in path.read_text().splitlines() if "=" in line)
    return {"system": platform.system(), "architecture": platform.machine(),
            "libc": " ".join(platform.libc_ver()),
            "distribution": distro.get("ID", "").strip('"'),
            "distribution_version": distro.get("VERSION_ID", "").strip('"')}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--all-files", action="store_true", help="also verify editable starter files")
    parser.add_argument("--image-id", help="actual docker image inspect .Id, checked on host")
    args = parser.parse_args()
    artifact = json.loads((ROOT / "artifact.json").read_text())
    names = artifact["files"] if args.all_files else ("lib/libhuffman_dut.so", "include/huffman/dut.hpp")
    for name in names:
        actual = hashlib.sha256((ROOT / name).read_bytes()).hexdigest()
        if actual != artifact["files"][name]:
            raise ValueError("Changed/missing original file: " + name)
    record = artifact.get("runtime_validation", {"status": "pending"})
    print(f"Assignment={artifact.get('assignment')} variant={artifact.get('variant')} "
          f"handout_version={artifact.get('handout_version')}")
    print("Library SHA-256=" + artifact["files"]["lib/libhuffman_dut.so"])
    print("Validation=" + json.dumps(record, ensure_ascii=False))
    actual_env = environment()
    print("Current environment=" + json.dumps(actual_env, ensure_ascii=False))
    if actual_env["system"] != "Linux" or actual_env["architecture"] != artifact["architecture"]:
        raise ValueError("Use the supplied Linux environment of the recorded architecture")
    if args.image_id and args.image_id != artifact.get("runtime_image"):
        raise ValueError("Image ID does not match the assignment")
    if record["status"] == "pending":
        print("PENDING: instructor must verify the runtime before distribution")
        return 2
    if record["status"] == "verified-local" and record["environment"] != actual_env:
        raise ValueError("This local environment differs from the verified userspace; ask for the matching server/image")
    print("PASS: original DUT files match; see docs/huffman/runtime.md for execution commands")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, KeyError) as exc:
        print("ENVIRONMENT_ERROR: " + str(exc), file=sys.stderr)
        sys.exit(2)
