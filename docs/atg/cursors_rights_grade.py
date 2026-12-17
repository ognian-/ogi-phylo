"""Reconcile publication costs and carry independent proof and tree owners."""

import argparse
from functools import cache
from pathlib import Path

import numpy as np

from alternatives_rights_grade import last, publications
from cursors_rights import SEED, read_rows, require, seal, table, verify_pins
from cursors_rights_plan import ARMS, CAPS, SPLIT, race_policy
from cursors_rights_run import sources
from preserve_panel_owners import credential


def route(method, arms):
    """Use a separate decision only after each cursor has paid for two jobs."""
    if method in SPLIT:
        if method == "independent":
            return ["solo_a", "solo_b"] * 2
        keep = race_policy(int(arms["solo_a"]["job2"]), int(arms["solo_b"]["job2"]))
        return ["solo_a", "solo_b"] + ["solo_" + keep] * 2
    require(method in ARMS, "unknown policy")
    return [method] * 4


def intervals(values):
    z = np.asarray(values, dtype=np.int64)
    require(len(z) > 0, "no pairs")
    samples = (
        np.random.default_rng(SEED)
        .choice(z, size=(5000, len(z)), replace=True)
        .sum(axis=1)
    )
    lo, hi = np.percentile(samples, [2.5, 97.5])
    return {
        "difference": int(z.sum()),
        "wins": int((z < 0).sum()),
        "ties": int((z == 0).sum()),
        "losses": int((z > 0).sum()),
        "lo": float(lo),
        "hi": float(hi),
    }


@cache
def points(folder, receipt, work):
    return publications(Path(folder), receipt, int(work))


class History:
    def __init__(self):
        self.events = []
        self.paid = self.floor = 0
        self.score = None
        self.proof = self.best = ""
        self.cursors = {}

    def append(self, call, events, through, prefix_jobs):
        old_jobs, old_cost = self.cursors.get(call, (-1, 0))
        start = max(old_jobs, 0)
        reached = -1
        for e in events:
            if old_jobs < e["jobs"] <= through:
                require(e["paid"] >= old_cost, "counter reset")
                self.paid += e["paid"] - old_cost
                old_cost = e["paid"]
                if self.score is None or e["score"] < self.score:
                    require(not e["point"].startswith("proof-"), "missing chart")
                    self.score = e["score"]
                    self.best = str(Path(call) / "run" / e["point"] / "witness.pb")
                if e["floor"] > self.floor:
                    require(e["point"].startswith("proof-"), "uncertified bound")
                    self.floor = e["floor"]
                    self.proof = str(Path(call) / "run" / e["point"] / "proof.txt")
                require(self.floor <= self.score, "inconsistent endpoints")
                reached = e["jobs"]
                self.events.append(
                    {
                        "paid": self.paid,
                        "jobs": prefix_jobs + reached - start,
                        "floor": self.floor,
                        "score": self.score,
                        "proof": self.proof,
                        "best": self.best,
                    }
                )
        require(reached == through, "incomplete slice")
        self.cursors[call] = through, old_cost

    def add(self, r, through, prefix_jobs):
        self.append(
            r["folder"],
            points(r["folder"], r["receipt"], r["work"]),
            through,
            prefix_jobs,
        )


def account(prefix, arms, method):
    h = History()
    for r in prefix:
        h.add(r, 0, 0)
    h.paid += int(arms["merged"]["quote_work"])
    order = route(method, arms)
    stamps = {}
    for i, branch in enumerate(order):
        h.add(arms[branch], 2 * order[: i + 1].count(branch), 2 * i)
        stamps[f"job{2 * i + 2}"] = h.events[-1]
    require(h.events[-1]["jobs"] == 8, "job mismatch")
    for cap in CAPS:
        event = last(h.events, cap * 1_000_000)
        require(event, "missing publication")
        stamps[f"cap{cap}"] = event
    return stamps


def compare(rows):
    by = {(r["case"], r["method"]): r for r in rows}
    cases = sorted({c for c, _ in by})
    label = {k: rows[0][k] for k in ("group", "checkpoint")}
    sums = []
    compare = []
    for m in (*ARMS, *SPLIT):
        matched = [by[c, m] for c in cases]
        sums.append(
            {
                **label,
                "method": m,
                "n": len(matched),
                **{
                    k: sum(r[k] for r in matched)
                    for k in ("score", "paid", "jobs", "floor")
                },
                "verified": sum(bool(r["proof"]) for r in matched),
            }
        )
        for ref in ("merged", "alternate", "independent"):
            if ref == m:
                continue
            base = [by[c, ref] for c in cases]
            pairs = list(zip(matched, base, strict=True))
            owned = [(a, b) for a, b in pairs if a["proof"] and b["proof"]]
            compare.append(
                {
                    **label,
                    "method": m,
                    "reference": ref,
                    **intervals([a["score"] - b["score"] for a, b in pairs]),
                    "work_difference": sum(a["paid"] - b["paid"] for a, b in pairs),
                    "paired": len(owned),
                    "stronger": sum(a["floor"] > b["floor"] for a, b in owned),
                    "weaker": sum(a["floor"] < b["floor"] for a, b in owned),
                    "proof_gain": sum(a["floor"] - b["floor"] for a, b in owned),
                }
            )
    return sums, compare


def get_arms(root):
    data = {}
    for row in read_rows(root / "native.tsv"):
        key = row["group"], row["case"]
        data.setdefault(key, {})[row["method"]] = row
    require(all(set(v) == set(ARMS) for v in data.values()), "missing controls")
    return data


def run(archive, check):
    root = archive / "rights"
    locks = [
        root / file
        for file in (
            "finished.json",
            "dispatch.json",
            "cursor-lock.json",
            "candidates.json",
            "produce.json",
        )
    ]
    for lock in locks:
        verify_pins(lock)
    prefix = sources(archive)
    out = root / "grade"
    out.mkdir(exist_ok=True)
    rows = []
    for k, arms in get_arms(root).items():
        z = prefix[k][0]
        for m in (*ARMS, *SPLIT):
            for stamp, e in account(prefix[k], arms, m).items():
                if e["proof"]:
                    lower, pin = credential(
                        Path(e["proof"]), z["alignment"], z["reference"]
                    )
                    require(e["floor"] == lower, "invalid retained owner")
                else:
                    require(e["floor"] == 0, "missing verification")
                    pin = ""
                rows.append(
                    {
                        "group": k[0],
                        "case": k[1],
                        "method": m,
                        "checkpoint": stamp,
                        **e,
                        "proof_sha256": pin,
                    }
                )
    summary = []
    paired = []
    for panel, cut in dict.fromkeys((r["group"], r["checkpoint"]) for r in rows):
        a, b = compare(
            [r for r in rows if r["group"] == panel and r["checkpoint"] == cut]
        )
        summary.extend(a)
        paired.extend(b)
    files = []
    for name, records in [("trials", rows), ("summary", summary), ("paired", paired)]:
        path = out / f"{name}.tsv"
        table(path, records, check=check or path.exists())
        files.append(path)
    seal(out / "prices.json", [Path(__file__).resolve(), *locks, *files], check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
