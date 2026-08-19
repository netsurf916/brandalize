#!/usr/bin/env python3
import csv
import io
import pathlib
import re
import urllib.request

URL = "https://standards-oui.ieee.org/oui/oui.csv"
OUT = pathlib.Path(__file__).resolve().parents[1] / "main" / "oui_database.inc"


def clean_brand(value: str) -> str:
    value = re.sub(r"[\\\"]", "", value).strip()
    value = re.sub(r"\s+", " ", value)
    for suffix in (", Inc.", " Inc.", " Incorporated", " Corporation", " Corp.", " LLC", " Ltd.", " Co.,Ltd."):
        if value.endswith(suffix):
            value = value[:-len(suffix)]
            break
    return value[:31] or "Unknown"


def main() -> None:
    with urllib.request.urlopen(URL, timeout=30) as response:
        text = response.read().decode("utf-8-sig")

    records = {}
    for row in csv.DictReader(io.StringIO(text)):
        assignment = row.get("Assignment", "").replace("-", "").strip()
        if len(assignment) != 6:
            continue
        records[int(assignment, 16)] = clean_brand(row.get("Organization Name", ""))

    lines = ["/* Generated from the IEEE public OUI registry. */", "static const oui_record_t oui_records[] = {"]
    for prefix, brand in sorted(records.items()):
        lines.append(f'    {{ 0x{prefix:06X}, "{brand}" }},')
    lines += ["};", "#define OUI_RECORD_COUNT ( sizeof( oui_records ) / sizeof( oui_records[0] ) )", ""]
    OUT.write_text("\n".join(lines), encoding="utf-8")
    print(f"wrote {len(records)} OUI records to {OUT}")


if __name__ == "__main__":
    main()
