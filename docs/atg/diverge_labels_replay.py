"""After native grading, reveal the actual donor and index the sealed outcomes.

The realized bytes are checked against every branch. They are never supplied
to any prefix predictor. All scenarios matching the physical donor must
give the same selected topology.
"""

import argparse
from pathlib import Path

import geo_panel as ep
import geo_work as g
from diverge_donor import scenarios
from diverge_labels import FRESH, PRIOR
from diverge_labels_audit import forecast
from diverge_labels_lock import ACTIONS, fresh, prior
from geo_hull import Messages
from realize_geometry import literal


def replay(root, split, check):
    p = root / "labels"
    lock = g.read(p / "scenarios.json")
    g.require(
        all(
            g.digest(Path(__file__).with_name(k)) == v
            for k, v in lock["source"].items()
        ),
        "source drift",
    )
    _, predictions = forecast(p, split)
    fn = p / f"{split}.tsv"
    g.require(
        g.digest(fn) == g.read(fn.with_suffix(".json"))["sha256"], "unsealed grades"
    )
    rows = {(r["uid"], r["candidate_id"]): r for r in g.tsv(fn)}
    paths = {
        str(seed): root.parent / archive / "fresh" for seed, archive, _, _ in PRIOR
    }
    paths[str(FRESH)] = root / "fresh"
    out = []
    for rec in (prior if split == "train" else fresh)(root):
        uid = rec["uid"]
        epoch, case = uid.split("/")
        base = paths[epoch]
        _, x, prefix, _ = ep.decode(rec)
        actual = base / f"physical/inputs/{case}/4.pb"
        digest = g.digest(actual)
        word = literal(actual.read_bytes(), x)
        bank = Messages(x)
        cond = [
            s
            for s, (r, b, k, _, _) in enumerate(scenarios(prefix, bank))
            if (r, b, k) == (word.r, word.bits, word.genome)
        ]
        g.require(len(cond) in (1, 2), "missing realized order")
        choices = predictions[uid][0]
        for a in ACTIONS:
            row = rows[uid, a]
            ordinal = int(row["donors"]) + 3
            archive = base / f"actions/held/runs/{case}/{a}/run/donor-{ordinal:06}.pb"
            g.require(g.digest(archive) == digest, "unmatched external donor")
            selected = {choices[a][s] for s in cond}
            g.require(len(selected) == 1, "identical donors disagree")
            winner = selected.pop()
            out.append(
                {
                    "uid": uid,
                    "candidate_id": a,
                    "donor": digest,
                    "scenarios": ",".join(map(str, cond)),
                    "prediction": winner,
                    "observed": row["topology"],
                    "match": int(winner == row["topology"]),
                }
            )
    g.require(len(rows) == len(out), "partial comparison")
    g.store(p / f"{split}_replay.tsv", g.table(out), check)
    print(
        split,
        len(out),
        "matches",
        sum(r["match"] for r in out),
        "duplicate donors",
        sum("," in r["scenarios"] for r in out) // 12,
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("split", choices=["train", "test"])
    parser.add_argument("--check", action="store_true")
    a = parser.parse_args()
    replay(a.archive.resolve(), a.split, a.check)
