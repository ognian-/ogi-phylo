"""Optional cross-project T28 check using the exact Strassen XLVII replay."""

from argparse import ArgumentParser
import json
import os
from pathlib import Path
import sys

from a15_founder import check
from a15_founder_native import digest, read

PINS = {
    "fortyseven": "800be2ac3a1e5af1e49cd9ec30e43d9db3436243f91cd8b3f0cbc8c8b6135c63",
    "fortyfive": "5a84b9ce070b4b06163ce3ce8ba68591a689444fea56d914bc4a11fd4b16befd",
    "thirtyeight": "925e92c57d896fb92511ab5cf398d74bb6ef1007457c151ec4625f96e91790d7",
}


def compare(folder, result):
    native = read(folder/"founder-release"/"t28-founder-offers.tsv")
    check(result["scripts"] == PINS, "wrong XLVII replay version")
    for group in range(10):
        key = f"prefix-{group}/native"
        check(result["pins"]["temporal/"+key] == digest(folder/(key+".tsv")), "foreign XLVII group")
    rows = result["rows"]
    check(len(rows) == 40, "missing XLVII lineages")
    for row, item in zip(rows, native, strict=True):
        trial, = row[-1]
        check(item["lineage"] == row[0] and trial[1] == int(item["immediate"]) and
              trial[3] == int(item["joins"]) and trial[4] == [int(item["action"])] and
              trial[5] == int(item["quote"]) and trial[6] == [int(item["gain"])] and
              trial[7] == [int(item["moved"]),int(item["destination"])], "XLVII mismatch")


def run(strassen, folder, root, dest):
    check(__debug__, "use Python with assertions enabled")
    for edition, sha in PINS.items():
        check(digest(strassen/"composition"/edition/"founders.py") == sha, "wrong Strassen reader")
    os.environ["PHYLO_RESULTS"] = str(root)
    os.environ["OGI_PHYLO"] = str(Path(__file__).resolve().parents[2])
    sys.path.insert(0, str(strassen))
    from composition.fortyseven.founders import bound, replay
    raw = replay({}, None, folder, bound)
    rows = raw["result"]["history"]["rows"]
    result = dict(rows=rows, pins=raw["pins"], scripts=PINS)
    compare(folder, result)
    dest.write_text(json.dumps(result, indent=2, sort_keys=True)+"\n")
    print("verified Strassen XLVII first offers", len(rows), digest(dest))


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ("strassen", "folder", "root", "dest"):
        cli.add_argument(name, type=Path)
    a = cli.parse_args()
    run(a.strassen.resolve(), a.folder.resolve(), a.root.resolve(), a.dest.resolve())
