"""Reconcile completed native runs, then export feedback for CLI replay."""

from pathlib import Path

import numpy as np

from adapt_grade_branch import inspect
from frontier_actions import digest, read, require, table
from frontier_trials import data
from next_fresh import CASES, SEED
from next_policy import ALL, TAGS, fingerprints
from next_policy_prefix import key
from realize_geometry import literal
from survive_predict import read_rows


def verified(q):
    root = q / "policy"
    plan = read(q / "fresh/actions/held/PLAN.json")
    launch = read(q / "schedule/producer/start.json")
    seal = root / "freeze.json"
    frozen = read(seal)
    require(str(seal) in launch, "missing policy seal")
    for group in (launch, plan["pins"], frozen["inputs"]):
        for k, v in group.items():
            require(digest(Path(k)) == v, "changed input " + k)
    for k, v in frozen["source"].items():
        require(digest(Path(__file__).with_name(k + ".py")) == v, "changed model code")
    for k, v in frozen["models"].items():
        require(digest(root / k) == v, "changed model " + k)
    return plan


def lookup(path):
    rows = read_rows(path)
    by = {(r["case"], r["candidate_id"]): r for r in rows}
    keys = {(c, a) for c in CASES for a in ALL}
    require(len(rows) == len(by) and set(by) == keys, "action roster")
    return by


def payload(proofs, slots, actual):
    return "".join(
        " ".join(map(str, (int(p), int(s), *a))) + "\n"
        for p, s, a in zip(proofs, slots, actual, strict=True)
    )


def feedback(q, check):
    root = q / "policy"
    base = q / "schedule/producer/actions"
    plan = verified(q)
    by = lookup(base / "held.tsv")
    raw = lookup(q / "slots/native.tsv")
    items = read(root / "prefix.json")["rows"]
    matched = []
    reports = []
    seen = set()
    with np.load(q / "paid/prices.npz", allow_pickle=False) as prices:
        pure = prices["pure"][..., [0, 2, 4]]
    for i, case in enumerate(CASES):
        item = items[i]
        rows = [by[case, a] for a in ALL]
        scores = np.array(
            [
                [
                    int(r[k])
                    for k in ("arrival", "search1", "search2", "search3", "search4")
                ]
                for r in rows
            ],
            dtype=np.int64,
        )
        require(
            all(int(r["literal"]) == scores[j, -1] for j, r in enumerate(rows)),
            "wrong terminal",
        )
        proofs = np.array([bool(r["floor"]) for r in rows])
        pins = set()
        arrivals = set()
        for a, row, paths in zip(ALL, rows, item["paths"], strict=True):
            job = plan["jobs"][case + "/" + a]
            require(job["actions"] == paths, "different planned action")
            pins.add(inspect(base / "held/runs" / case / a, row, plan, 2)[0])
            arrivals.add(job["next"])
        require(
            len(pins) == len(arrivals) == 1 and seen.isdisjoint(pins),
            "different common inputs",
        )
        seen.update(pins)
        donor = literal(
            Path(arrivals.pop()).read_bytes(), data(f"literal-{SEED}/{case}")
        )
        signature = key(donor.r, donor.bits, donor.genome)
        ids = [j for j, r in enumerate(item["rows"]) if r["key"] == signature]
        require(ids, "arrival outside donor law")
        slots = np.array(
            [int(raw[case, a]["slot_signal"]) for a in ALL], dtype=np.uint64
        )
        full = fingerprints(item)
        require((full[ids] == slots).all(), "native slot mismatch")
        require((pure[i, ids] == pure[i, ids[0]]).all(), "alias forecast mismatch")
        for j, a in enumerate(ALL):
            predicted = pure[i, ids[0], j]
            reports.append(
                {
                    "case": case,
                    "candidate_id": a,
                    "donor": ids[0],
                    "duplicates": len(ids) - 1,
                    "slot": int(slots[j]),
                    "match": int(np.array_equal(scores[j, :3], predicted)),
                }
            )
        work = np.array([int(raw[case, a]["work"]) for a in ALL], dtype=np.int64)
        for tag in TAGS:
            n = 3 if tag == "pure" else 5
            for name, signal in (("slot", slots), ("plain", np.zeros_like(slots))):
                file = root / (tag + "-" + name) / (case + ".feedback")
                raw_data = payload(proofs, signal, scores[:, :n])
                if not check and not file.exists():
                    with file.open("x") as f:
                        f.write(raw_data)
                require(file.read_text() == raw_data, "changed observation")
        matched.append((case, item, rows, scores, proofs, slots, work, ids[0]))
    dest = root / "observations.tsv"
    table(dest, reports, check=check or dest.exists())
    print(
        "verified",
        len(reports),
        "full prefix matches",
        sum(r["match"] for r in reports),
        flush=True,
    )
    return matched
