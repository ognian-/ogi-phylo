"""Reissue all T31 native observations or replay Strassen's independent XLVII reader."""

from argparse import ArgumentParser
import json
import os
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

from a15_founder import check
from a15_founder_native import digest, read
from campaign import table
from t22_replay import receipts
from t25_replay import donor
from t26_acquire import TOOL, BINARY
from t26_replay import normalize
from t28_founder_replay import worker
from t28_founder_xlvii import PINS
from t31_founders import GROUPS, SEEDS, branch


def verify_exports(folder, dest):
    """Reconcile the second-step cost on every path with the same first tree."""
    data = read(dest)
    records = {(r["seed"], int(r["origin"])):r for r in data}
    check(len(data) == len(records) == 2*len(SEEDS), "incomplete export controls")
    for g in range(GROUPS):
        source = folder/f"prefix-{g}"
        native = read(source/"native.tsv")
        offers = {d["source"]:d for d in read(source/"donors.tsv")}
        for i, a in enumerate(read(source/"actions.tsv")):
            seed = a["seed"]
            steps = native[i*3+1:i*3+3]
            for j, state in enumerate(steps):
                ctrl = records[seed, j]
                check(state["score"] == ctrl["native"] and
                      (int(ctrl["same"]) == int(ctrl["key"] == state["key"])), "wrong export")
            if a["key"] == steps[0]["key"]:
                ctrl = records[seed, 1]
                b = offers[a["key"]]
                check(ctrl["literal"] == b["after"] and ctrl["key"] == b["key"] and
                      int(ctrl["profile_delta"]) == int(b["profile"])-int(steps[1]["work"]) and
                      int(ctrl["tbr_delta"]) == int(b["tbr"])-int(steps[1]["tbr"]), "export work")


def native(tool, folder, root, dest, exports_only=False):
    check(digest(tool) == digest(root/BINARY) == TOOL, "tool drift")
    normalized = []
    batches = jobs = calls = 0
    for g in range(GROUPS):
        if exports_only:
            normalized += normalize((root, folder, g))
            print("acquired export controls", g, flush=True)
            continue
        # The T28 worker covers UPGMA, native prefixes, both stalling
        # controls, lane zero and the no-action export diagnostics.
        (b, j, c), rows = worker((tool, folder, root, g))
        normalized += rows
        other = branch(folder, g, 1)
        with TemporaryDirectory() as work:
            tmp = Path(work)
            extra, charts = receipts(tool, other, tmp)
            for i, r in enumerate(read(other/"donors.tsv")):
                donor(tool, other/"donor"/r["source"]/"start.pb", tmp/str(i), r)
                calls += 1
        batches += b + extra
        jobs += j + charts
        calls += c
    table(dest, "seed origin native literal same profile_delta tbr_delta key", normalized)
    verify_exports(folder, dest)
    if not exports_only:
        print("verified", len(SEEDS), "founders and batches, charts, donors", batches, jobs, calls)
    print("identical normalized keys", sum(r[4] for r in normalized), "of", len(normalized))


def compare(folder, result):
    release = folder/"founder-release"
    control = read(release/"t31-founder-offers.tsv")
    charged = read(release/"t31-founder-fallback.tsv")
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
    print("verified Strassen XLVII offers and T31 admission", len(result["rows"]), digest(dest))


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("method", choices=("native", "exports", "xlvii"))
    for name in ("engine", "folder", "root", "dest"):
        cli.add_argument(name, type=Path)
    a = cli.parse_args()
    args = (a.engine.resolve(), a.folder.resolve(), a.root.resolve(), a.dest.resolve())
    if a.method != "xlvii":
        native(*args, exports_only=a.method=="exports")
    else:
        xlvii(*args)
