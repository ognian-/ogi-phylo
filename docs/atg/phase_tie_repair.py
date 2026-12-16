"""Exploratory one-donor admission after a tie on the first paid move."""

import argparse
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np

import frontier_trials as ft
import next_paid_quartet as quartet
import response_intervene_bits as packed
from directed_oracle import native, parse_tree
from frontier_actions import digest, invoke, read, require, table
from geo_actions import affinity
from geo_actions_grade import checked_tree
from phase_fresh import SEED
from phase_temporal import HISTORY
from survive_predict import ALL, read_rows


def rooted(tree):
    if isinstance(tree, str):
        return tree
    return tuple(sorted(map(rooted, tree), key=repr))


def snapshot(path):
    graph = native(path)
    obs, children, root, total, _ = parse_tree(graph, literal=True)

    def visit(i):
        if not children[i]:
            return graph.names[i].decode()
        return tuple(visit(j) for j in children[i])

    return rooted(visit(children[root][0])), (graph.reference, obs), total


def trees(x, code):
    calc = packed.packed(x)
    start = quartet.binary(ft.tree(x, *divmod(code, 256)), calc)
    require(start is not None, "binary study")
    full = (1 << len(x["reference"])) - 1
    high = quartet.high_refs(x)

    def best(t):
        options = quartet.offers(t, calc, full, high)
        if not options:
            return [t]
        gain = max(a for a, _, _ in options)
        return [
            quartet.replace(t, node, child) for a, node, child in options if a == gain
        ]

    def cost(t):
        return calc(t)[2] + calc(t)[1].bit_count()

    first = best(start)
    choices = [best(option)[0] for option in first]
    costs = [cost(t) for t in choices]
    return start, choices, costs, cost(first[0])


def materialize(x, shape, path):
    from repl import load_fixture, score_tree

    leaves = {k: v.encode() for k, v in x["leaves"].items()}
    reference = x["reference"].encode()
    score, _ = score_tree(shape, leaves, reference)
    with tempfile.TemporaryDirectory() as tmp:
        literal = load_fixture(Path(tmp) / "tree.pb", reference, leaves, [shape])
        if not path.exists():
            with path.open("xb") as stream:
                stream.write(literal.read_bytes())
        require(digest(literal) == digest(path), "changed preimage")
    return score


def admit(q, arm, base, shape, x, basis, price, cpu, check):
    install = q / "final/install"
    exe = install / "bin/larch3"
    replay = install / "share/larch3/larch3_joint_replay.py"
    if not check:
        arm.mkdir(parents=True)
    literal = arm / "proposal.pb"
    require(literal.exists() or not check, "missing proposal")
    require(materialize(x, shape, literal) == price, "Sankoff mismatch")
    require(snapshot(literal) == (rooted(shape), basis, price), "proposal mismatch")
    run = arm / "run"
    commands = [
        (
            "solve",
            [
                exe,
                "joint",
                "--shared-grammar",
                "--source",
                base / "source.pb",
                "--grammar-snapshot",
                base / "search-000001",
                "--donor",
                literal,
                "--out",
                run,
                "--unguided",
                "--rounds",
                "0",
                "--proof-candidates",
                "0",
                "--seconds",
                "60",
                "--proof-work",
                "12000000",
                "--verify-work",
                "120000000",
            ],
            (0, 3),
        ),
        ("check", [sys.executable, "-B", replay, run, "--larch3", exe], (0,)),
    ]
    for name, args, accepted in commands:
        file = arm / (name + ".json")
        if not check and not file.exists():
            invoke(arm, args, cpu, name, accepted)
        call = read(file)
        want = list(map(str, args if name == "solve" else args[1:]))
        require(
            call["returncode"] in accepted and call["argv"][-len(want) :] == want,
            "wrong call",
        )
    result, receipt = read(run / "RESULT.json"), read(arm / "check.stdout")
    best = receipt["best_checked"]
    total = best["TOTAL"]
    require(
        total <= price
        and not result["pending"]
        and result["grammar"]["total"] == total
        and result["searches"] == 0
        and digest(literal) == digest(run / "donor-000000.pb")
        and digest(run / "import/COMMIT.txt")
        == digest(base / "search-000001/COMMIT.txt")
        and digest(run / "witness.pb") == best["file_sha256"],
        "wrong restart",
    )
    checked_tree(run / "witness.pb", basis, total, best["actual_UA"])
    return total, digest(arm / "check.stdout")


def panel(q, seed):
    if seed == SEED:
        return (
            q,
            q / "ties",
            read_rows(q / "temporal/grade/audit.tsv"),
            q / "policy/allocations.tsv",
            "spectral-bellman2",
        )
    past = q.parent / HISTORY
    if seed == 7719311:
        past /= "confirm"
    alloc = past / "policy"
    if seed == 7719310:
        alloc /= "quartet"
    rows = read_rows(past / "paid/grade/audit.tsv")
    with np.load(past / "paid/quartet/prices.npz") as data:
        codes = data["codes"]
    for r in rows:
        founder = int(r["case"].split("-")[-1])
        action = ALL.index(r["candidate_id"])
        donors = list(map(int, r["scenarios"].split(",")))
        choices = set(codes[founder, donors, action])
        require(len(choices) == 1, "ambiguous past arrival")
        r.update(code=str(choices.pop()), nonbinary="0")
    return (
        past,
        q / f"ties-{seed}",
        rows,
        alloc / "allocations.tsv",
        "quartet-slot-bellman2",
    )


def run(q, cpus, check, seed):
    sys.path.insert(0, str(ft.TESTS))
    import repl  # noqa: F401

    past, root, rows, allocations, policy = panel(q, seed)
    controls = past / "schedule/producer/actions/held/runs"
    native_dir = q / "temporal/native"
    manifest = read(native_dir / "manifest.json")
    require(
        manifest["engine"] == digest(q / "final/install/bin/larch3")
        and manifest["files"]["words.tsv"] == digest(native_dir / "words.tsv"),
        "changed native study",
    )
    quotes = {(r["uid"], r["code"]): r for r in read_rows(native_dir / "words.tsv")}
    decisions = [r for r in read_rows(allocations) if r["policy"] == policy]
    bought = {r["case"]: r["actions"].split(",") for r in decisions}
    require(len(bought) == 64 and len(rows) == 768, "incomplete menus")
    best = {
        case: min(int(r["search4"]) for r in rows if r["case"] == case)
        for case in bought
    }
    paid = {
        case: min(
            int(r["search4"])
            for r in rows
            if r["case"] == case and r["candidate_id"] in bought[case]
        )
        for case in bought
    }
    for r in decisions:
        require(
            paid[r["case"]] == int(r["score"]) and best[r["case"]] == int(r["oracle"]),
            "wrong score baseline",
        )

    def lane(i):
        result = []
        for r in rows[i :: len(cpus)]:
            if int(r["nonbinary"]):
                continue
            case, name, code = r["case"], r["candidate_id"], r["code"]
            uid = f"{seed}/{case}"
            quote = quotes[uid, code]
            low, high = int(quote["low"]), int(quote["high"])
            if low == high:
                continue
            origin = controls / case / name / "run"
            initial, basis, score = snapshot(origin / "search-000001/witness.pb")
            x = ft.data("literal-" + uid)
            start, offers, prices, first = trees(x, int(code))
            require(
                rooted(start) == initial
                and score == int(r["search2"]) == int(quote["start"]),
                ("wrong origin", case, name),
            )
            require(
                min(prices) == low
                and max(prices) == high
                and sum(prices) == int(quote["sum"])
                and len(prices) == int(quote["ties"])
                and prices[0] == int(r["search4"])
                and first == int(r["search3"]),
                "different trajectory",
            )
            dest = root / case / name
            row = {
                "case": case,
                "action": name,
                "code": code,
                "paid": int(name in bought[case]),
                "origin": score,
                "job6": first,
                "actual": prices[0],
                "best": best[case],
                "low": low,
                "high": high,
            }
            for tag, index in (("ordered", 0), ("lookahead", prices.index(low))):
                total, pin = admit(
                    q,
                    dest / tag,
                    origin,
                    offers[index],
                    x,
                    basis,
                    prices[index],
                    cpus[i],
                    check,
                )
                row[tag] = total
                row[tag + "_sha256"] = pin
            result.append(row)
        return result

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        out = sorted(
            [r for batch in pool.map(lane, range(len(cpus))) for r in batch],
            key=lambda r: (r["case"], r["action"]),
        )
    table(
        root / "admissions.tsv", out, check=check or (root / "admissions.tsv").exists()
    )
    require(
        all(r["ordered"] == r["actual"] and r["low"] == r["lookahead"] for r in out),
        "admitted totals differ from quotes",
    )
    for selected in (False, True):
        group = [r for r in out if not selected or r["paid"]]
        before = paid if selected else best
        for tag in ("ordered", "lookahead"):
            improved = {
                case: before[case]
                - min([before[case], *(r[tag] for r in group if r["case"] == case)])
                for case in bought
            }
            print(
                seed,
                "selected" if selected else "all",
                tag,
                len(group),
                len({(r["case"], r["code"]) for r in group}),
                len({r["case"] for r in group}),
                sum(r[tag] < r["actual"] for r in group),
                sum(before.values()),
                sum(before.values()) - sum(improved.values()),
                {k: v for k, v in improved.items() if v},
            )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", default="0,2,6")
    cli.add_argument("--seed", type=int, choices=(7719310, 7719311, SEED), default=SEED)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), affinity(args.cpus), args.check, args.seed)
