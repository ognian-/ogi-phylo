"""Compare native expansion with A15 controls and collect the work ledger.

Use a16_accept_grammar.py and a16_accept_repeat.py for independent audits.
"""

import csv
import json
from hashlib import sha256
from pathlib import Path
from sys import argv

from a15_founder_native import read
from optimal import check


def report(out):
    prior = Path(__file__).resolve().parents[2] / "publication/A15-B15"
    old = {r["panel"]: r for r in read(prior / "d10-founder-expansion.tsv")}
    splice, = read(prior / "d10-founder-splice.tsv")
    ledger = []
    panels = []
    for arm, name, size in (("seven", "seven", 7), ("all", "all", 105), ("iterated", "all", 105)):
        panel = out / arm
        source = (out / f"{name}.list").read_text().splitlines()
        result = json.loads((panel / "RESULT.json").read_text())
        check(len(source) == result["founders"] == size and result["global_coverage"] is False,
              "wrong founder panel or scope")
        for path, r in zip(source, read(panel / "founder-inputs.tsv"), strict=True):
            check(sha256(Path(path).read_bytes()).hexdigest() == r["sha256"] and r["nni"] == "590",
                  "founder input or NNI count changed")
        rows = read(panel / "expansion.tsv")
        for r in rows:
            panels.append([arm, *r.values()])
        stages = {r["panel"]: r for r in rows}
        for stage, label in (("nni", "seven-all" if arm == "seven" else "all-starts-NNI"),
                             ("wave-1", "wave-1")):
            if stage == "wave-1" and arm == "seven":
                continue
            keys = "parents splits joins peak dominated best optimum live_states live_rules contacts roots"
            for k in keys.split():
                check(stages[stage][k] == old[label][k], f"changed A15 {label} {k}")
        if arm != "seven":
            for k in ("tested", "accepted", "live_states", "live_rules", "novel"):
                check(stages["splice"][k] == splice[k], f"changed splice {k}")
            check(stages["splice"]["optimum"] == splice["after"], "changed splice count")
        for suffix, key in (("witness.pb", "splice_witness_sha256"),
                            ("reprice.pb", "reprice_witness_sha256"),
                            (result["witness"], "witness_sha256")):
            check(sha256((panel / suffix).read_bytes()).hexdigest() == result[key], suffix)
        last = stages["reprice"]
        if arm == "iterated":
            last, = read(panel / "iterations.tsv")
            for file in ("founder-inputs.tsv", "wave-1.tsv", "splice.tsv", "reprice.tsv",
                         "expansion.tsv", "witness.pb", "reprice.pb"):
                check((panel / file).read_bytes() == (out / "all" / file).read_bytes(), file)
        check(result["score"] == int(last["best"]) and result["named_count"] == last["optimum"],
              "wrong reported result")
        for operation in ("produce", "verify"):
            data = json.loads((out / f"{arm}-{operation}.json").read_text())
            check(data["complete"], "incomplete trial")
            ledger.append([arm, operation, size, result["second"], result["iterations"],
                           result["score"], result["named_count"], data["work"], data["peak_bytes"],
                           data["elapsed_ns"]])
    for name, headings, data in (
        ("work", "panel operation founders second iterations score count work peak_bytes elapsed_ns".split(),
         ledger),
        ("panels", ["arm", *rows[0]], panels),
    ):
        with (out / f"{name}.tsv").open("w") as stream:
            csv.writer(stream, delimiter="\t", lineterminator="\n").writerows([headings, *data])
    print("A16 expansion verified seven founders, 105 starts, A15 splice and repeated repricing")


if __name__ == "__main__":
    report(Path(argv[1]))
