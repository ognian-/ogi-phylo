"""Recompute active position choices and charge all publications and proofs."""

import argparse
from collections import defaultdict
from pathlib import Path

from alternatives_rights import digest, read
from alternatives_rights_pay import ledger
from cursors_rights_grade import CAPS, History, credential, intervals, last
from cursors_rights_run import sources
from turns_rights import (
    EXTRA,
    METHODS,
    choose,
    previous,
    read_rows,
    require,
    seal,
    table,
    verify_pins,
)


def audit(row):
    directory = Path(row["folder"]) / "run"
    require(digest(directory / "LEDGER.jsonl") == row["ledger"], "outer ledger")
    order = row["cursors"]
    target = row["policy"]
    settings = read(directory / "RESULT.json")["settings"]
    require(settings.get("cursors", 0) == len(order), "count")
    if target:
        require(
            settings["cursor_policy"] == ("plan" if target.isdigit() else target),
            "policy",
        )
        if target.isdigit():
            require(settings["cursor_plan"] == target, "plan")
    price = [int(row["all4" if k == "a" else "incumbent"]) for k in order]
    gains = [0, 0]
    searches = [e for e in ledger(directory) if e["event"] == "search"]
    sequence = ""
    last_total = int(row["delivery"])
    observations = []
    require(len(searches) == 4, "schedule")
    for i, phase in enumerate(searches):
        folder = directory / phase["dir"]
        events = ledger(folder)
        jobs = [q for q in events if q["event"] == "enrichment-job"]
        positions = [q for q in events if q["event"] == "cursor"]
        require(
            len(jobs) == 2
            and phase["start_total"] == last_total
            and phase["total"] == int(row[f"job{2 * (i + 1)}"]) <= last_total,
            "slice",
        )
        prev = last_total
        last_total = phase["total"]
        if not target:
            require(not positions and "cursor" not in phase, "merged")
            continue
        selected = choose(target, i, price, gains)
        require(
            phase["cursor"] == selected
            and len(positions) == 2
            and phase["cursor_before"] == price[selected],
            "choice",
        )
        lane = order[selected]
        sequence += lane
        before = price[selected]
        for j, (step, job) in enumerate(zip(positions, jobs, strict=True)):
            require(
                step["index"] == selected
                and step["job"] == 2 * i + j + 1
                and step["before"] == price[selected] == job["input_TOTAL"]
                and step["after"] <= step["before"]
                and step["advanced"] == (step["after"] < step["before"]),
                "progress",
            )
            price[selected] = step["after"]
        gains[selected] = before - price[selected]
        require(
            phase["cursor_after"] == price[selected]
            and phase["cursor_gain"] == gains[selected],
            "gain",
        )
        observations.append(
            {
                "group": row["group"],
                "case": row["case"],
                "method": row["method"],
                "slice": i + 1,
                "lane": lane,
                "a": price[order.index("a")],
                "b": price[order.index("b")],
                "gain_a": gains[order.index("a")],
                "gain_b": gains[order.index("b")],
                "local_gain": gains[selected],
                "chart_gain": prev - last_total,
                "chart": last_total,
                "work": sum(k["work"] for k in jobs),
                "pin": digest(folder / "source.pb"),
            }
        )
    return sequence, observations


def charges(prefix, r):
    h = History()
    for part in prefix:
        h.add(part, 0, 0)
    h.paid += int(r["quote_work"])
    observations = {}
    for i in range(4):
        h.add(r, 2 * (i + 1), 2 * i)
        observations[f"job{2 * i + 2}"] = h.events[-1]
    require(
        h.paid
        == sum(int(k["work"]) for k in prefix) + int(r["quote_work"]) + int(r["work"]),
        "meter",
    )
    for cap in CAPS:
        p = last(h.events, cap * 1_000_000)
        require(p, "unavailable")
        observations[f"cap{cap}"] = p
    for p in observations.values():
        if p["proof"]:
            lo, _ = credential(
                Path(p["proof"]), prefix[0]["alignment"], prefix[0]["reference"]
            )
            require(lo == p["floor"], "proof owner")
    return observations


def grade(archive, check, extra):
    root = archive / "rights"
    source = previous(archive)
    prefix = sources(source)
    controls = {
        (r["group"], r["case"], r["method"]): r
        for r in read_rows(source / "rights/native.tsv")
    }
    dest = root / ("schedules" if extra else "grade")
    dest.mkdir(exist_ok=True)
    metadata = []
    traces = []
    trials = []
    paths = []
    arms = {**METHODS, **(EXTRA if extra else {})}
    compare = defaultdict(dict)
    for base in [root, *([root / "extra"] if extra else [])]:
        locks = [base / s for s in ("dispatch.json", "finished.json")]
        for f in locks:
            verify_pins(f)
        paths += locks
        for row in read_rows(base / "native.tsv"):
            group, c, m = row["group"], row["case"], row["method"]
            seq, points = audit(row)
            traces.extend(points)
            terminal = Path(row["folder"]) / "run/search-000003"
            alias = {"alternate_reverse": "reverse"}.get(m, m)
            if alias in ("alternate", "reverse", "merged"):
                older = controls[group, c, alias]
                require(
                    all(older[f"job{k}"] == row[f"job{k}"] for k in [2, 4, 6, 8]),
                    "changed prior control",
                )
            metadata.append(
                {
                    "group": group,
                    "case": c,
                    "method": m,
                    "sequence": seq,
                    "score": row["job8"],
                    "grammar": digest(terminal / "source.pb"),
                    "witness": digest(terminal / "witness.pb"),
                }
            )
            for label, p in charges(prefix[group, c], row).items():
                trials.append(
                    {"group": group, "case": c, "method": m, "checkpoint": label, **p}
                )
                compare[group, label][c, m] = p
    totals = []
    pairs = []
    for (group, label), values in sorted(compare.items()):
        cases = sorted({c for c, _ in values})
        for method in arms:
            xs = [values[c, method] for c in cases]
            totals.append(
                {
                    "group": group,
                    "checkpoint": label,
                    "method": method,
                    "count": len(xs),
                    **{
                        k: sum(r[k] for r in xs)
                        for k in ("score", "paid", "jobs", "floor")
                    },
                    "verified": sum(bool(r["proof"]) for r in xs),
                }
            )
            for ref in ("merged", "alternate", "race"):
                if method == ref:
                    continue
                matched = [(values[c, method], values[c, ref]) for c in cases]
                shared = [(a, b) for a, b in matched if a["proof"] and b["proof"]]
                pairs.append(
                    {
                        "group": group,
                        "checkpoint": label,
                        "method": method,
                        "reference": ref,
                        **intervals([a["score"] - b["score"] for a, b in matched]),
                        "work_diff": sum(a["paid"] - b["paid"] for a, b in matched),
                        "paired_proofs": len(shared),
                        "lower_change": sum(a["floor"] - b["floor"] for a, b in shared),
                    }
                )
    datasets = [
        ("trials", trials),
        ("orders", metadata),
        ("traces", traces),
        ("totals", totals),
        ("paired", pairs),
    ]
    if extra:
        datasets.append(("regret", regrets(metadata)))
    for name, rows in datasets:
        path = dest / f"{name}.tsv"
        table(path, rows, check=check or path.exists())
        paths.append(path)
    seal(dest / "audit.json", [Path(__file__).resolve(), *paths], check)


def regrets(records):
    output = []
    for g, c in sorted({(r["group"], r["case"]) for r in records}):
        rows = {r["method"]: r for r in records if r["group"] == g and r["case"] == c}
        control = {
            r["sequence"]: r
            for m, r in rows.items()
            if m in EXTRA or m in ("alternate", "alternate_reverse")
        }
        require(len(control) == 8, "continuation menu")
        for m, r in rows.items():
            seq = r["sequence"]
            if not seq:
                continue
            same = control[seq]
            require(
                all(r[k] == same[k] for k in ("grammar", "witness", "score")),
                "plan mismatch",
            )
            options = [
                (s, int(v["score"])) for s, v in control.items() if s[:2] == seq[:2]
            ]
            quoted = int(r["score"])
            opt = min(n for _, n in options)
            forced = min(n for s, n in options if s[2] == seq[2])
            output.append(
                {
                    "group": g,
                    "case": c,
                    "method": m,
                    "order": seq,
                    "score": quoted,
                    "optimum": opt,
                    "regret": quoted - opt,
                    "third": forced - opt,
                    "fourth": quoted - forced,
                }
            )
    return output


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--extra", action="store_true")
    args = cli.parse_args()
    grade(args.archive.resolve(), args.check, args.extra)
