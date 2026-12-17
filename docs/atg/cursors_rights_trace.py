"""Independently reconstruct each cursor, physical proposal and settled chart."""

import argparse
from pathlib import Path

from alternatives_rights import digest, read
from alternatives_rights_pay import ledger
from cursors_rights import read_rows, require, seal, table, verify_pins
from cursors_rights_grade import get_arms, route
from cursors_rights_physical import Panel
from cursors_rights_plan import ARMS, HORIZONS, SPLIT
from phase_tie_repair import snapshot


def trajectory(panel, r):
    group, case, method = (r[k] for k in ("group", "case", "method"))
    root = Path(r["folder"]) / "run"
    require(digest(root / "LEDGER.jsonl") == r["ledger"], "outer ledger changed")
    outer = ledger(root)
    settings = read(root / "RESULT.json")["settings"]
    cursors = r["cursors"]
    require(settings.get("cursors", 0) == len(cursors), "wrong cursor count")
    search = [e for e in outer if e["event"] == "search"]
    current = panel.structural(Path(r["opening"]) / "source.pb")
    optimum = panel.minimum(current)
    require(optimum == int(r["delivery"]), "initial")
    positions = {
        k: (int(r["all4" if k == "a" else "incumbent"]), panel.structural(r[k]))
        for k in cursors
    }
    require(all(v <= current for _, v in positions.values()), "missing lane")
    offers = []
    jobs = []
    states = {}
    ties = 0
    before = 0
    for i, phase in enumerate(search):
        directory = root / f"search-{i:06d}"
        origin = cursors[i % len(cursors)] if cursors else ""
        if origin:
            require(phase["cursor"] == i % len(cursors), "wrong active input")
        events = ledger(directory)
        pending = []
        joblist = [e for e in events if e["event"] == "cursor"]
        require(len(joblist) == (2 if origin else 0), "cursor ledger count")
        for event in events:
            if event["event"] == "enrichment-offer-screened":
                ties += 1
                continue
            if event["event"] == "enrichment-offer":
                pending.append(event)
            if event["event"] != "enrichment-job":
                continue
            index = len(jobs) + 1
            prev = optimum
            before = positions[origin][0] if origin else optimum
            require(before == event["input_TOTAL"], "wrong producer input")
            for offer in pending:
                require(
                    offer["settled"] and offer["start_TOTAL"] == optimum,
                    "unfinished admission",
                )
                path = Path(offer["path"])
                right = panel.structural(path)
                price = offer["TOTAL"]
                (name,) = panel.names(right)
                require(
                    path.parent == directory
                    and snapshot(path)[2] == price
                    and panel.price(name) <= price,
                    "invalid offer",
                )
                if offer["admitted"] or offer["unchanged"]:
                    if offer["unchanged"]:
                        require(right <= current, "false duplicate")
                    prior = current
                    current = current | right
                    extra = panel.names(current) - panel.names(prior) - {name}
                    newscore = panel.minimum(current)
                    offers.append(
                        (
                            name,
                            right,
                            path,
                            index,
                            origin,
                            price,
                            prev,
                            newscore,
                            len(extra),
                            min(optimum, price) - newscore,
                        )
                    )
                    optimum = newscore
                    if origin and price < positions[origin][0]:
                        positions[origin] = (price, right)
                require(
                    optimum == offer["settled_TOTAL"], "physical chart disagreement"
                )
            after = positions[origin][0] if origin else optimum
            if origin:
                state = joblist[(index - 1) % 2]
                require(
                    state["before"] == before
                    and state["after"] == after
                    and state["index"] == i % len(cursors)
                    and state["job"] == index
                    and state["advanced"] == (after < before),
                    "advance",
                )
                lane = panel.structural(state["path"])
                require(
                    lane <= current and lane == positions[origin][1], "lane identity"
                )
            jobs.append(
                {
                    "group": group,
                    "case": case,
                    "method": method,
                    "job": index,
                    "origin": origin,
                    "kind": event["kind"],
                    "work": event["work"],
                    "before": before,
                    "after": after,
                    "chart_before": prev,
                    "chart_after": optimum,
                    "local_gain": before - after,
                    "joint_gain": prev - optimum,
                    "silent_advance": int(after < before and optimum == prev),
                    "outside4": int(after < before and after > prev + 4),
                    "offers": len(pending),
                    "screened": ties,
                }
            )
            pending = []
            ties = 0
        marker = (i + 1) * 2
        require(
            not pending and len(jobs) == marker and optimum == int(r[f"job{marker}"]),
            "slice",
        )
        require(
            current == panel.structural(directory / "source.pb"),
            "changed physical grammar",
        )
        states[marker] = (current, tuple(offers), optimum)
    require(
        len(jobs) == 8 and sum(j["work"] for j in jobs) == int(r["producer"]),
        "producer meter",
    )
    return jobs, states


def combine(panel, states, order):
    final = [states[m][2 * order.count(m)] for m in set(order)]
    return (
        set.union(*(set(panel.names(edges)) for edges, _, _ in final)),
        {tree for _, offers, _ in final for tree, *_ in offers},
        min(q[2] for q in final),
    )


def effects(panel, group, case, arms, states):
    for n in HORIZONS:
        outcomes = {
            m: combine(panel, states, route(m, arms)[: n // 2]) for m in (*ARMS, *SPLIT)
        }
        baseline = outcomes["merged"][0]
        independent = outcomes["independent"][0]
        for m, (names, proposed, score) in outcomes.items():
            exclusive = proposed - baseline
            require(proposed <= names, "lost publication")
            yield {
                "group": group,
                "case": case,
                "method": m,
                "jobs": n,
                "score": score,
                "named": len(names),
                "accepted_named": len(proposed),
                "exclusive": len(exclusive),
                "exclusive_improving": sum(
                    panel.price(t) < outcomes["merged"][2] for t in exclusive
                ),
                "has_exclusive": int(bool(exclusive)),
                "added": len(names - baseline),
                "missing": len(baseline - names),
                "beyond_separate": len(names - independent),
                "missed_separate": len(independent - names),
            }


def run(archive, check):
    root = archive / "rights"
    verify_pins(root / "grade/prices.json")
    jobs = []
    proposals = []
    results = []
    joins = []
    for (group, case), arms in get_arms(root).items():
        panel = Panel(group, case)
        records = {}
        for m, row in arms.items():
            events, states = trajectory(panel, row)
            jobs.extend(events)
            records[m] = states
            for (
                name,
                _,
                path,
                index,
                origin,
                price,
                prev,
                newscore,
                extra,
                gain,
            ) in states[8][1]:
                proposals.append(
                    {
                        "group": group,
                        "case": case,
                        "method": m,
                        "job": index,
                        "lane": origin,
                        "path": str(path),
                        "sha256": digest(path),
                        "literal": price,
                        "new_price": panel.price(name),
                        "chart_before": prev,
                        "settled": newscore,
                        "extra_named": extra,
                        "surplus": gain,
                    }
                )
        results.extend(effects(panel, group, case, arms, records))
        for n in (2, 4, 8):
            left = records["solo_a"][n][0]
            right = records["solo_b"][n][0]
            merged = left | right
            joins.append(
                {
                    "group": group,
                    "case": case,
                    "jobs_per_branch": n,
                    **panel.union(left, right),
                    "same_physical": int(records["alternate"][2 * n][0] == merged)
                    if n <= 4
                    else "",
                    "same_named": int(
                        panel.names(records["alternate"][2 * n][0])
                        == panel.names(merged)
                    )
                    if n <= 4
                    else "",
                }
            )
        print(group, case, flush=True)
    out = root / "grade"
    trials = {
        (r["group"], r["case"], r["method"], r["checkpoint"]): int(r["score"])
        for r in read_rows(out / "trials.tsv")
    }
    for r in results:
        require(
            trials[r["group"], r["case"], r["method"], f"job{r['jobs']}"] == r["score"],
            "charge boundary",
        )
    paths = []
    for label, rows in [
        ("jobs", jobs),
        ("offers", proposals),
        ("effects", results),
        ("joins", joins),
    ]:
        path = out / f"{label}.tsv"
        table(path, rows, check=check or path.exists())
        paths.append(path)
    seal(
        out / "audit.json",
        [
            Path(__file__).resolve(),
            Path(__file__).with_name("cursors_rights_physical.py"),
            out / "prices.json",
            *paths,
        ],
        check,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
