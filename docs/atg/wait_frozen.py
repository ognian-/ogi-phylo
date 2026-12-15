"""Historical fixed-panel neutral-discovery experiment, independent of live routing."""

import argparse
import csv
import os
import sys
from concurrent.futures import ThreadPoolExecutor
from itertools import combinations
from pathlib import Path

from d1_contacts import ARCHIVE
from expand_frozen import SEED, history, sources
from qualify_joint import digest, read, require, write
from retention_frozen import price
from route_frozen import WORK, cells, report
from temporal_frozen import ORDER, invoke

PRE = ARCHIVE / "atg-rank.Q7xS7tXe/frozen"
PLAN = PRE / "historical/PLAN.json"
RANK = PRE / "historical.tsv"
WIDE = ARCHIVE / "atg-route.tAtovJ2i/frozen/controls.tsv"
PINS = {
    PLAN: "9b279cf3789a8815cd26e9583dd31a155320abb6497af5c1220c8d8d62066ade",
    RANK: "f535e1ba273caf7ea6e88729dc657f6c7943f1dd0d54137ce1a3844e13179020",
    WIDE: "80838545e539e9520da87cfde7168e124bfdd365c08e49f64f6adddbe6861f5b",
}
ARMS = ("slots", "positive", "random", "slots4")


def commands(binary, out):
    original = read(PLAN)
    result = {}
    files = {binary, *PINS}
    for case in ORDER:
        paths = sources(case)
        files.update(paths)
        old = original["commands"][case + "/interaction"]
        require(
            [old[i + 1] for i, t in enumerate(old) if t in ("--source", "--donor")]
            == list(map(str, paths)),
            case,
        )
        for arm in ARMS:
            key = f"{case}/{arm}"
            cmd = old[: old.index("--rank-work")]
            cmd[0] = str(binary)
            cmd[cmd.index("--out") + 1] = str(out / key / "run")
            cmd += [
                "--root-work",
                str(WORK),
                "--seed",
                str(SEED),
                "--neutral-panel",
                "8",
                "--neutral-mode",
                arm.rstrip("4"),
                "--neutral-triples",
                "4" if arm == "slots4" else "0",
            ]
            result[key] = cmd
    pins = {str(p): digest(p) for p in sorted(files)}
    for p in files - {binary, *PINS}:
        require(pins[str(p)] == original["pins"][str(p)], str(p))
    return result, pins


def capture(out, binary, cpus):
    require(
        len(cpus) == len(set(cpus)) == 2 and set(cpus) <= os.sched_getaffinity(0),
        "two CPUs",
    )
    plan, pins = commands(binary, out)
    out.mkdir(parents=True)
    (out / "runner.py").write_bytes(Path(__file__).read_bytes())
    write(
        out / "PLAN.json",
        {
            "commands": plan,
            "pins": pins,
            "argv": sys.argv,
            "driver": digest(out / "runner.py"),
        },
    )

    def lane(i):
        for j, case in enumerate(ORDER):
            if j % 2 != i:
                continue
            shift = j % len(ARMS)
            for arm in ARMS[shift:] + ARMS[:shift]:
                key = f"{case}/{arm}"
                dest = out / key
                dest.mkdir(parents=True)
                t = invoke(dest, plan[key], cpus[i], "solve", (0, 3))
                print(cpus[i], key, t["returncode"], round(t["cpu_s"], 3), flush=True)

    with ThreadPoolExecutor(2) as pool:
        list(pool.map(lane, (0, 1)))


def prior(path, tag, value):
    with path.open(newline="") as stream:
        return {
            r["case"]: r
            for r in csv.DictReader(stream, delimiter="\t")
            if r[tag] == value
        }


def available(scores, h, ids):
    return min(
        price(scores, (h, *group)) for n in range(4) for group in combinations(ids, n)
    )


def opportunity(case, scores, h):
    # Minimal improving subsets under the same conditional degree budget.
    def cost(s):
        return price(scores, s if h is None else (*s, h))

    rows = {tuple(i for i in s if i != h) for s in scores}
    rows = {
        s
        for s in rows
        if 1 <= len(s) <= 3
        and all(cost(s) < cost(t) for t in combinations(s, len(s) - 1))
    }
    hidden = [s for s in rows if any(cost([i]) == cost(()) for i in s)]
    best = min([cost(()), *map(cost, rows)])
    ordered = sorted((s[0] for s in rows if len(s) == 1), key=lambda i: (cost([i]), i))
    prefix_size = next(
        (
            k
            for k in range(len(ordered) + 1)
            if h is not None and available(scores, h, ordered[:k]) == best
        ),
        None,
    )
    return {
        "case": case,
        "hub": h,
        "scope": "all through three" if h is None else "optional hub plus three",
        "active": len(rows),
        "with_zero": len(hidden),
        "best": best,
        "voters": cells(ordered),
        "min_positive_prefix": prefix_size,
        "best_with_zero": min(map(cost, hidden), default=None),
        "pair_flat_triples": sum(
            len(s) == 3
            and scores[s] < scores[()]
            and all(price(scores, p) == scores[()] for p in combinations(s, 2))
            for s in scores
        ),
    }


def grade(out):
    manifest = read(out / "PLAN.json")
    binary = Path(manifest["commands"]["FHB/slots"][0])
    plan, pins = commands(binary, out)
    require(
        manifest["driver"] == digest(out / "runner.py")
        and manifest["commands"] == plan
        and manifest["pins"] == pins,
        "plan changed",
    )
    old, rank, wide = (
        history()[0],
        prior(RANK, "tag", "interaction"),
        prior(WIDE, "arm", "wide"),
    )
    rows, opportunities = [], []
    for case in ORDER:
        a, b = rank[case], wide[case]
        h = int(a["hub"]) if a["hub"] else None
        scores = old[case][0] if case != "cross" else None
        if scores:
            opportunities.append(opportunity(case, scores, h))
            voters = [int(x) for x in opportunities[-1]["voters"].split(",") if x]
        prefix = None
        for arm in ARMS:
            key = f"{case}/{arm}"
            d = out / key
            t = read(d / "solve.json")
            r, trace = read(d / "run/RESULT.json"), read(d / "run/trace.json")
            n = r["neutral"]
            require(
                t["returncode"] == 0 and t["argv"][-len(plan[key]) :] == plan[key], key
            )
            require(
                r["verified"]
                and r["scope"] == "witness_only"
                and r["stop"] == "verified"
                and r["total"] == n["total"]
                and r["work"] <= WORK
                and trace["neutral"] == n
                and trace["scope"] == "advisory"
                and trace["degree"] == 2
                and not r["truncated"]
                and n["complete"]
                and not n["truncated"]
                and n["work"]
                == r["discovery_work"]
                == sum(n[k + "_work"] for k in ("selection", "panel", "triple")),
                f"incomplete {key}",
            )
            require(
                n["mode"] == arm.rstrip("4")
                and trace["baseline"] == r["baseline"] == int(a["baseline"])
                and r["marks"] == int(a["marks"])
                and n["base_total"] == int(a["cheapest"])
                and n["hub"] == h
                and n["votes"] == int(a["votes"])
                and n["lift"] == int(a["lift"])
                and n["hub_cost"] == (None if h is None else int(a["hub_cost"]))
                and int(a["wide"]) == int(b["total"])
                and int(b["work"]) == int(a["wide_work"]),
                f"historical alignment {key}",
            )
            positive, panel = n["positive"], n["panel"]
            require(
                len(panel) == len(set(panel)) == positive + n["zero"] <= 8
                and len(n["trials"]) <= (4 if arm == "slots4" else 0),
                key,
            )
            if arm == "slots":
                prefix = panel
            if arm == "slots4":
                require(panel == prefix, key)
            require((h is None) == (not panel) == (n["panel_total"] is None), key)
            if scores:
                require(price(scores, n["marks"]) == n["total"], key)
                if h is not None:
                    require(panel[:positive] == voters[: 8 - n["zero"]], key)
                    require(available(scores, h, panel) == n["panel_total"], key)
                    for i, v in enumerate(panel):
                        require(
                            (price(scores, [h, v]) < n["hub_cost"]) == (i < positive),
                            key,
                        )
                for *ids, c in n["trials"]:
                    require(
                        price(scores, ids) == c
                        and all(
                            price(scores, g) == scores[()] for g in combinations(ids, 2)
                        ),
                        key,
                    )
            wins = [(n["base_total"], "base")]
            if panel:
                wins.append((n["panel_total"], "panel"))
            wins.extend((trial[-1], "triple") for trial in n["trials"])
            require(min(wins, key=lambda x: x[0]) == (r["total"], n["winner"]), key)
            sha = digest(d / "run/witness.pb")
            if sha == b["sha256"]:
                require(
                    cells(n["marks"]) == b["support"]
                    and int(b["ua"]) == r["ua"]
                    and int(b["total"]) == r["total"],
                    key,
                )
            rows.append(
                {
                    "case": case,
                    "arm": arm,
                    "marks": r["marks"],
                    "baseline": r["baseline"],
                    "base": n["base_total"],
                    "hub": h,
                    "positive": positive,
                    "zero": n["zero"],
                    "panel": cells(panel),
                    "panel_total": n["panel_total"],
                    "trials": len(n["trials"]),
                    "triple_best": min((v[-1] for v in n["trials"]), default=None),
                    "winner": n["winner"],
                    "total": n["total"],
                    "ua": r["ua"],
                    "support": cells(n["marks"]),
                    "wide": b["total"],
                    "delta": n["total"] - int(b["total"]),
                    "prices_checked": int(bool(scores)),
                    "same_sha": int(sha == b["sha256"]),
                    "grammar": r["grammar_work"],
                    "chart": r["chart_work"],
                    "select": n["selection_work"],
                    "expand": n["panel_work"],
                    "triples": n["triple_work"],
                    "discovery": n["work"],
                    "repair": r["repair_work"],
                    "products": n["products"],
                    "rows": n["rows"],
                    "width": n["width"],
                    "work": r["work"],
                    "wide_work": b["work"],
                    "peak": r["peak_bytes"],
                    "cpu_s": round(t["cpu_s"], 6),
                    "wall_s": t["wall_ns"] / 1e9,
                    "rss_kib": t["rss_kib"],
                    "sha256": sha,
                }
            )
    report(out, "runs", rows)
    report(out, "opportunities", opportunities)


def audit(out):
    """Reconstruct the physical FHB slots witness outside native search."""
    from retention_frozen import menu_for
    from root_qualify import verify_witness

    path = out / "FHB/slots/run/witness.pb"
    root, used = verify_witness(menu_for(sources("FHB")), path, 59412, 1)
    require(root == 13 and used == (3371, 8117, 10572, 12271), "FHB traceback")
    print(digest(path), root, used)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["capture", "grade", "audit"])
    parser.add_argument("out", type=Path)
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--cpus", default="10,12")
    args = parser.parse_args()
    for path, pin in PINS.items():
        require(digest(path) == pin, str(path))
    if args.action == "capture":
        if args.binary is None:
            parser.error("capture needs --binary")
        capture(
            args.out.resolve(),
            args.binary.resolve(),
            list(map(int, args.cpus.split(","))),
        )
    elif args.action == "audit":
        audit(args.out.resolve())
    else:
        grade(args.out.resolve())


if __name__ == "__main__":
    main()
