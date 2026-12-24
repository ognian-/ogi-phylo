"""Reissue all T29 native observations or replay Strassen's independent XLVII reader."""

from argparse import ArgumentParser
import json
import os
from pathlib import Path
import sys

from a15_founder import check
from a15_founder_native import digest, read
from t28_founder_replay import run as native
from t28_founder_xlvii import PINS
from t29_founders import GROUPS, SEEDS


def compare(folder, result):
    release = folder/"founder-release"
    control = read(release/"t29-founder-offers.tsv")
    charged = read(release/"t29-founder-fallback.tsv")
    check(result["scripts"] == PINS, "wrong XLVII replay version")
    for group in range(GROUPS):
        key = f"prefix-{group}/native"
        check(result["pins"]["temporal/"+key] == digest(folder/(key+".tsv")), "foreign XLVII group")
    for seed, row, item, path in zip(SEEDS, result["rows"], control, charged, strict=True):
        trial, = row[-1]
        check(item["seed"] == path["seed"] == str(seed) and item["lineage"] == row[0] and
              trial[1] == int(item["immediate"]) and trial[3] == int(item["joins"]) and
              trial[4] == [int(item["action"])] and trial[5] == int(item["quote"]) and
              trial[6] == [int(item["gain"])] and trial[7] == [int(item["moved"]),int(item["destination"])],
              "XLVII offer mismatch")
        admitted = int(trial[5] and trial[7][1] <= 14)
        check([int(path[k]) for k in ("admitted", "joins", "gain", "reads")] ==
              [admitted, admitted*trial[3], admitted*trial[1], trial[5]], "XLVII fee mismatch")


def xlvii(strassen, folder, root, dest):
    check(__debug__, "use Python with assertions enabled")
    for edition, sha in PINS.items():
        check(digest(strassen/"composition"/edition/"founders.py") == sha, "wrong Strassen reader")
    os.environ["PHYLO_RESULTS"] = str(root)
    os.environ["OGI_PHYLO"] = str(Path(__file__).resolve().parents[2])
    sys.path.insert(0, str(strassen))
    from composition.fortyseven.founders import bound, replay
    raw = replay({}, None, folder, bound)
    result = dict(rows=raw["result"]["history"]["rows"], pins=raw["pins"], scripts=PINS)
    compare(folder, result)
    dest.write_text(json.dumps(result, indent=2, sort_keys=True)+"\n")
    print("verified Strassen XLVII offers and T29 admission", len(result["rows"]), digest(dest))


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("method", choices=("native", "xlvii"))
    for name in ("engine", "folder", "root", "dest"):
        cli.add_argument(name, type=Path)
    a = cli.parse_args()
    args = (a.engine.resolve(), a.folder.resolve(), a.root.resolve(), a.dest.resolve())
    if a.method == "native":
        native(*args, workers=1)
    else:
        xlvii(*args)
