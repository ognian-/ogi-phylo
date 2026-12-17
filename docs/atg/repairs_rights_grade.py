"""Reconcile publication deadlines, prior proof owners and charged action routes."""

from collections import defaultdict
from functools import cache
from pathlib import Path

import numpy as np

from alternatives_rights import read, read_rows, verify_pins
from alternatives_rights_grade import last
from cursors_rights_grade import History, points
from preserve_panel_owners import credential
from repairs_rights import SEED, configuration, digest, require, seal, table
from repairs_rights_predict import MODES, SEQUENCES, features, phases


def index(root, name):
    return {(r["group"], r["case"]): r for r in read_rows(root / (name + ".tsv"))}


def pairs(rows, *keys):
    parts = defaultdict(list)
    for r in rows:
        parts[tuple(r[k] for k in keys)].append(r)
    return sorted(parts.items())


def describe(sample):
    x = np.asarray(sample, dtype=int)
    require(len(x) > 0, "no pairs")
    estimates = np.random.default_rng(SEED).choice(x, (5000, len(x))).sum(axis=1)
    lo, hi = np.percentile(estimates, [2.5, 97.5])
    return {
        "difference": int(x.sum()),
        "wins": int(sum(x < 0)),
        "ties": int(sum(x == 0)),
        "losses": int(sum(x > 0)),
        "lo": float(lo),
        "hi": float(hi),
    }


def verify_call(row):
    """Check all independent receipts and each witness up to the last commit."""
    folder = Path(row["folder"])
    timeline = points(row["folder"], row["receipt"], row["work"])
    require(timeline[-1]["score"] == int(row["price"]), "terminal mismatch")
    require(digest(Path(row["checkpoint"]) / "COMMIT.txt") == row["pin"], "commit")
    for e in timeline:
        if e["point"].startswith("proof-"):
            continue
        f = folder / "run" / e["point"] / "witness.pb"
        require(f.is_file(), "missing witness")
    return timeline


def verify_turns(probe, runs):
    """Reconstruct the native local race, and verify equal AB observations."""

    def signature(r):
        _, charts, slices, _ = phases(r["folder"])
        return [
            (
                s["cursor"],
                s["cursor_before"],
                s["cursor_after"],
                s["total"],
                *(
                    charts[s["dir"]][k]
                    for k in ("producer_work", "source_sha256", "witness_sha256")
                ),
            )
            for s in slices
        ]

    ab = signature(probe)
    data = list(features(probe["folder"]))
    for mode in [*SEQUENCES, "race"]:
        require(
            signature(runs[mode])[:2] == ab, ("changed prefix", probe["case"], mode)
        )
        trial = list(features(runs[mode]["folder"]))
        for (c, x, t), (d, y, u) in zip(data, trial, strict=True):
            require(c == d and np.array_equal(x, y) and t == u, "changed predictors")
    race = signature(runs["race"])
    lastprice = {}
    for i, record in enumerate(race):
        policy = i if i < 2 else min((0, 1), key=lastprice.get)
        require(record[0] == policy, "unexpected native choice")
        if i >= 2:
            require(lastprice[policy] == record[1], "cursor mismatch")
        lastprice[policy] = record[2]
    selected = runs["race"]["order"]
    require(signature(runs[selected]) == race, "different fixed policy")


def account(parts, *, repeat=False):
    """Charge the whole opening and any selected repair or repeated probe."""
    h = History()
    owner = parts[0][0]
    offset = 0
    early = {}
    for row, jobs in parts:
        require(
            all(
                row[k] == owner[k] for k in ("group", "case", "alignment", "reference")
            ),
            "different founder",
        )
        if not jobs:
            h.add(row, 0, offset)
        else:
            for n in range(2, jobs + 1, 2):
                h.add(row, n, offset + n - 2)
                if jobs == 8:
                    early[f"job{n}"] = h.events[-1]
        offset += jobs
    require(
        offset == (12 if repeat else 8)
        and h.paid == sum(int(k["work"]) for k, _ in parts),
        "repeated work",
    )
    early["job8"] = h.events[-1]
    result = {
        **early,
        "cap128": last(h.events, 128_000_000),
        "cap256": last(h.events, 256_000_000),
    }
    for e in result.values():
        require(e is not None, "no feasible opening")
        if e["proof"]:
            lower, _sha = credential(
                Path(e["proof"]), owner["alignment"], owner["reference"]
            )
            require(lower == e["floor"], "wrong proof value")
    return result


@cache
def competitor(method):
    if method.startswith("repeat_"):
        return "race"
    if method in MODES or method in SEQUENCES or method == "oracle":
        return "race"
    return "publication"


def totals(trials):
    for (g, k, m), rs in pairs(trials, "group", "point", "method"):
        yield {
            "group": g,
            "point": k,
            "method": m,
            "n": len(rs),
            **{f: sum(r[f] for r in rs) for f in ("score", "paid", "jobs", "floor")},
            "verified": sum(bool(r["proof"]) for r in rs),
        }


def contrasts(trials):
    for (g, k), rs in pairs(trials, "group", "point"):
        found = {(r["case"], r["method"]): r for r in rs}
        for (m,), xs in pairs(rs, "method"):
            for ref in sorted(
                {"ordinary", "follow", "publication", competitor(m), "direct"} - {m}
            ):
                common = [(r, found[r["case"], ref]) for r in xs]
                verified = [(a, b) for a, b in common if a["proof"] and b["proof"]]
                yield {
                    "group": g,
                    "point": k,
                    "method": m,
                    "reference": ref,
                    **describe([a["score"] - b["score"] for a, b in common]),
                    "extra": sum(a["paid"] - b["paid"] for a, b in common),
                    "matched": len(verified),
                    "lower": sum(a["floor"] - b["floor"] for a, b in verified),
                }


@cache
def proof_work(folder):
    result = read(Path(folder) / "run/RESULT.json")
    return result["fresh_proof_work"]


def components(steps):
    paid = sum(int(r["work"]) for r, _ in steps)
    proof = sum(proof_work(r["folder"]) for r, _ in steps)
    producer = sum(int(r["producer"]) for r, _ in steps)
    verification = sum(int(r["verify"]) for r, _ in steps)
    other = paid - proof - producer - verification
    require(other >= 0, "meter underflow")
    return {
        "paid": paid,
        "producer": producer,
        "proof": proof,
        "verification": verification,
        "other": other,
        "cpu": sum(float(r["paid_cpu"]) for r, _ in steps),
        "replay": sum(float(r["replay_cpu"]) for r, _ in steps),
    }


def owners_summary(actions):
    for (g, m), items in pairs(actions, "group", "method"):
        yield {
            "group": g,
            "method": m,
            "owners": len(items),
            "terminal": sum(bool(r["terminal"]) for r in items),
            "retained": sum(bool(r["retained"]) for r in items),
            "recovered": sum(int(r["terminal"] or 0) < r["retained"] for r in items),
            "terminal_sum": sum(int(r["terminal"] or 0) for r in items),
            "retained_sum": sum(r["retained"] for r in items),
            **{
                k: sum(r[k] for r in items)
                for k in (
                    "paid",
                    "producer",
                    "proof",
                    "verification",
                    "other",
                    "cpu",
                    "replay",
                )
            },
        }


def run(archive, check):
    root = archive / "rights"
    base = root / "grade"
    base.mkdir(exist_ok=True)
    names = [
        "opening",
        "entry/paid",
        "probe",
        "ordinary",
        "remaining",
        "terminal/paid",
        "forecast",
        "entry/audit",
        "terminal/audit",
    ]
    files = [root / (f + ".json") for f in names]
    for path in files:
        verify_pins(path)
    owners, entry, probe, plain, late, forecast = [
        index(root, k)
        for k in (
            "opening",
            "entry/paid",
            "probe",
            "ordinary",
            "terminal/paid",
            "decisions",
        )
    ]
    arms = defaultdict(dict)
    for r in read_rows(root / "remaining.tsv"):
        arms[r["group"], r["case"]][r["mode"]] = r
    require(
        entry.keys() == probe.keys() == arms.keys() == forecast.keys(), "incomplete"
    )
    jobs = [r for f in names[:6] for r in read_rows(root / (f + ".tsv"))]
    for r in jobs:
        verify_call(r)
    records = []
    total = []
    actions = []
    for key, source in owners.items():
        g, c = key
        plans = {"ordinary": [(source, 0), (plain[key], 8)]}
        plans["publication"] = [
            *plans["ordinary"],
            *([(late[key], 0)] if key in late else []),
        ]
        for name, steps in plans.items():
            total.append(
                {"group": g, "case": c, "method": name, **account(steps)["job8"]}
            )
        if key not in entry:
            continue
        runs = arms[key]
        verify_turns(probe[key], runs)
        opening = [(source, 0), (entry[key], 0)]
        plans.update({m: [*opening, (r, 8)] for m, r in runs.items()})
        best = min(
            SEQUENCES, key=lambda q: (int(runs[q]["price"]), int(runs[q]["work"]), q)
        )
        plans["oracle"] = plans[best]
        for mode in MODES:
            chosen = forecast[key][mode]
            plans[mode] = plans[chosen]
            plans["repeat_" + mode] = [*opening, (probe[key], 4), (runs[chosen], 8)]
        for m, steps in plans.items():
            points_by_cost = account(steps, repeat=m.startswith("repeat_"))
            for k, e in points_by_cost.items():
                records.append({"group": g, "case": c, "method": m, "point": k, **e})
            actions.append(
                {
                    "group": g,
                    "case": c,
                    "method": m,
                    "choice": steps[-1][0].get("order", ""),
                    "terminal": steps[-1][0]["lower"],
                    "retained": points_by_cost["job8"]["floor"],
                    "oracle": runs[best]["price"],
                    **components(steps),
                }
            )
    summaries = [
        ("trials", records),
        ("all", total),
        ("actions", actions),
        ("meters", list(owners_summary(actions))),
        ("totals", list(totals(records))),
        ("paired", list(contrasts(records))),
    ]
    for name, rows in summaries:
        out = base / (name + ".tsv")
        table(out, rows, check=check or out.exists())
        files.append(out)
    seal(base / "audit.json", [Path(__file__).resolve(), *files], check)
    print("verified", len(jobs), "calls", len(records), "points", flush=True)


if __name__ == "__main__":
    cli = configuration()
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
