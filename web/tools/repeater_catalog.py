"""Pack the same Polish FM repeater snapshot that the web programmer uses."""

import datetime as dt
import json
import re
import unicodedata
from pathlib import Path


def ascii_qth(text):
    text = unicodedata.normalize("NFKD", text.upper().replace("Ł", "L")).encode("ascii", "ignore").decode()
    return "".join(c if c.isprintable() else " " for c in text).strip()[:20]


def render_catalog(path, minimum):
    db = json.loads(Path(path).read_text(encoding="utf-8"))
    stamp = dt.date.fromisoformat(db["date"])
    major, minor = map(int, minimum.split("."))
    version = max((major << 8) | minor, 0x100 + (stamp - dt.date(2026, 12, 15)).days)
    if not 0x100 <= version <= 0xFFFF:
        raise ValueError("Invalid repeater module version")
    records = db["repeaters"]
    if not 1 <= len(records) <= 1000:
        raise ValueError("Invalid repeater catalogue size")

    def fm_band(freq):
        return 14400000 <= freq < 14600000 or 43000000 <= freq < 44000000

    lines = [f'#define REPEATER_DATE "{stamp.isoformat()}"', "static const Repeater_t repeaters[] = {"]
    for row in records:
        name, rx, tx, tone = row["name"], row["rx"], row["tx"], row["txTone"]
        if not re.fullmatch(r"[A-Z0-9][A-Z0-9/-]{1,11}", name) or not fm_band(rx) or (tx and not fm_band(tx)):
            raise ValueError(f"Invalid FM repeater: {name}")
        if not isinstance(tone, int) or not 0 <= tone <= 0xFFFF:
            raise ValueError(f"Invalid repeater tone: {name}")
        qth = json.dumps(ascii_qth(row["qth"]), ensure_ascii=True)
        status = int(row["testing"])
        lines.append(f'\t{{ {rx}u, {tx}u, {tone}u, {status}u, "{name}", {qth} }},')
    lines += ["};", ""]
    return f"{version >> 8}.{version & 255}", "\n".join(lines)
