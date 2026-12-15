#!/usr/bin/env python3
"""Write the update metadata beside the APK staged for GitHub Pages."""

import argparse
import hashlib
import json
import re
import subprocess
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--aapt", required=True, help="aapt from Android SDK Build Tools")
    parser.add_argument("apk", type=Path)
    args = parser.parse_args()
    apk = args.apk
    header = subprocess.check_output([args.aapt, "dump", "badging", str(apk)], text=True, encoding="utf-8").splitlines()[0]
    match = re.match(r"package: name='pl\.kosonowski\.sq3a\.radio' versionCode='([0-9]+)' versionName='([0-9]+\.[0-9]+\.[0-9]+)'", header)
    if not match or apk.name != f"Baofeng-UV5R-{match[2]}-debug.apk":
        parser.error("Use a Baofeng UV5R APK named Baofeng-UV5R-<version>-debug.apk")
    with apk.open("rb") as binary:
        sha = hashlib.file_digest(binary, "sha256").hexdigest()
    result = dict(versionCode=int(match[1]), versionName=match[2], file=apk.name, sha256=sha, bytes=apk.stat().st_size)
    (apk.parent / "android-update.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
