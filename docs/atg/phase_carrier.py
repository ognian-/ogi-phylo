"""Retrospective test of direct exchanges touching unresolved ternaries."""

import argparse
import json
import subprocess
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path

import geo_panel as ep
import phase_refine as study
import survive_predict as sp
from directed_geometry import check
from frontier_trials import TESTS, data
from realize_geometry import _decode


@dataclass(frozen=True)
class Exchange:
    path: tuple
    edge: int
    arms: int
    debit: int
    prices: tuple
    alternatives: tuple


def edges(tree, path=()):
    if isinstance(tree, str):
        return
    for i, child in enumerate(tree):
        if not isinstance(child, str):
            yield path, i, tree[:i] + child + tree[i + 1 :]
    for i, child in enumerate(tree):
        yield from edges(child, path + (i,))


def replace(tree, path, arm):
    if not path:
        return arm
    i = path[0]
    return tree[:i] + (replace(tree[i], path[1:], arm),) + tree[i + 1 :]


def exchanges(tree, score):
    before = score(tree)
    for path, i, children in edges(tree):
        debit = score(replace(tree, path, children)) - before
        options = tuple(
            replace(tree, path, t) for t in study.binary_resolutions(children)
        )
        yield Exchange(
            path, i, len(children) + 1, debit, tuple(map(score, options)), options
        )


def shape(path):
    names, children, ua, _, _ = _decode(path.read_bytes())

    def visit(i):
        if names[i]:
            return names[i][0].decode()
        return tuple(visit(child) for child, _ in children[i].values())

    (tree,) = visit(ua)
    return tree


def evaluate(install, before, x, tree, folder, verify):
    engine = install / "bin/larch3"
    replay = install / "share/larch3/larch3_joint_replay.py"
    source = before / "source.pb"
    snapshot = before / "search-000001"
    out = folder / "run"
    if not verify:
        folder.mkdir(parents=True)
    opts = []
    cost = study.score_function(x)
    donor = None
    if tree is not None:
        sys.path.insert(0, str(TESTS))
        from repl import load_fixture

        with tempfile.TemporaryDirectory() as tmp:
            tmpfile = load_fixture(
                Path(tmp) / "donor.pb",
                x["reference"].encode(),
                {k: v.encode() for k, v in x["leaves"].items()},
                [tree],
            )
            ep.publish(folder, {"donor.pb": tmpfile.read_bytes()}, verify)
        opts = ["--donor", folder / "donor.pb"]
        donor = cost(tree)
    argv = [
        engine,
        "joint",
        "--shared-grammar",
        "--source",
        source,
        "--grammar-snapshot",
        snapshot,
        *opts,
        "--out",
        out,
        "--unguided",
        "--rounds",
        "2",
        "--slice-jobs",
        "2",
        "--proof-candidates",
        "0",
        "--proof-work",
        "250000",
        "--seconds",
        "120",
        "--search-seconds",
        "16",
        "--seed",
        "788041",
        "--proof-total-work",
        "1250000",
        "--verify-total-work",
        "120000000",
    ]
    ep.publish(folder, {"argv.json": ep.encode(list(map(str, argv)))}, verify)
    if not verify:
        result = subprocess.run(argv, capture_output=True, check=False)
        check(result.returncode in (0, 3), result.stderr)
        ep.publish(folder, {"solve.stdout": result.stdout})
    else:
        check((folder / "solve.stdout").is_file(), "missing solve output")
    receipt = json.loads(
        subprocess.check_output([sys.executable, "-B", replay, out, "--larch3", engine])
    )
    events = [
        json.loads(line) for line in (out / "LEDGER.jsonl").read_bytes().splitlines()
    ]
    commits = [ev for ev in events if ev["event"] == "commit"]
    check(
        [c["reason"] for c in commits]
        == ["bootstrap"] + ["donor"] * bool(opts) + ["search", "search"],
        "wrong stages",
    )
    check([c["jobs"] for c in commits[-3:]] == [0, 2, 4], "wrong jobs")
    first = commits[0]
    check(
        first["source_sha256"] == ep.sha((snapshot / "source.pb").read_bytes()),
        "restore drift",
    )
    for c in commits:
        check(
            cost(shape(out / c["snapshot"] / "witness.pb")) == c["total"],
            "Sankoff mismatch",
        )
    best = receipt["best_checked"]["TOTAL"]
    check(best == cost(shape(out / "witness.pb")), "winning price")
    summary = json.loads((out / "RESULT.json").read_bytes())
    original = json.loads((before / "RESULT.json").read_bytes())
    check(
        all(
            original[k] == summary[k]
            for k in ("observations_sha256", "reference_sha256")
        ),
        "wrong basis",
    )
    original_input = [
        json.loads(line) for line in (before / "LEDGER.jsonl").read_bytes().splitlines()
    ]
    expected = next(
        ev
        for ev in original_input
        if ev.get("snapshot") == "search-000001" and ev["event"] == "commit"
    )
    check(expected["total"] == first["total"], "wrong initial price")
    ep.publish(folder, {"replay.json": ep.encode(receipt)}, verify)
    return {
        "start": first["total"],
        "donor": donor,
        "installed": commits[-3]["total"],
        "two": commits[-2]["total"],
        "four": commits[-1]["total"],
        "best": best,
        "lower": receipt["lower_bound"],
        "upper": receipt["upper_bound"],
        "chart_work": commits[-1]["chart_work"],
        "producer_work": commits[-1]["producer_work"],
        "source": first["source_sha256"],
        "witness": receipt["best_checked"]["file_sha256"],
        "replay": ep.sha(ep.encode(receipt)),
    }


def unordered(tree):
    return tree if isinstance(tree, str) else frozenset(unordered(c) for c in tree)


def run(q, install, verify):
    case_rows, options = [], []
    grade = q / "temporal/grade"
    ep.require_pins(grade, json.loads((grade / "report.json").read_bytes())["files"])
    receipts = sp.read_rows(grade / "audit.tsv")
    unresolved = [r for r in receipts if int(r["nonbinary"])]
    check(len(unresolved) == 9, "expected nine unresolved branches")
    for case in sorted({r["case"] for r in unresolved}):
        rows = [r for r in unresolved if r["case"] == case]
        row = next(r for r in rows if r["candidate_id"] == "0-packed")
        before = q / "schedule/producer/actions/held/runs" / case / "0-packed/run"
        x = data("literal-7719312/" + case)
        original = study.reconstruct(x, int(row["code"]))
        check(
            original == shape(before / "search-000001/witness.pb"),
            "initial tree disagreement",
        )
        score = study.score_function(x)
        before_paid = shape(before / "search-000002/witness.pb")
        all_edges = list(exchanges(original, score))
        for index, edge in enumerate(all_edges):
            same = [
                i
                for i, t in enumerate(edge.alternatives)
                if unordered(t) == unordered(before_paid)
            ]
            options.append(
                {
                    "case": case,
                    "edge_index": index,
                    "path": str(edge.path),
                    "child": edge.edge,
                    "arms": edge.arms,
                    "debit": edge.debit,
                    "prices": ",".join(map(str, edge.prices)),
                    "observed": ",".join(map(str, same)),
                }
            )
        panel = min(int(r["search4"]) for r in receipts if r["case"] == case)
        scenarios = [("control", None, None)]
        for label, lo, hi in (("regular", 1, 3), ("neutral", 0, 3), ("wide", 0, 10)):
            candidates = [
                (value, i, j)
                for i, edge in enumerate(all_edges)
                if lo <= edge.debit <= hi
                for j, value in enumerate(edge.prices)
            ]
            _, i, j = min(candidates)
            scenarios.append((label, i, j))
        for tag, i, j in scenarios:
            chosen = None if i is None else all_edges[i].alternatives[j]
            row_result = evaluate(
                install, before, x, chosen, q / "carrier" / case / tag, verify
            )
            case_rows.append(
                {
                    "case": case,
                    "nonbinary_exposures": len(rows),
                    "mode": tag,
                    "old_menu": panel,
                    "old_price": int(row["search4"]),
                    "edge_index": i,
                    "orientation": j,
                    **row_result,
                }
            )
            print(
                case,
                tag,
                panel,
                row_result["donor"],
                row_result["installed"],
                row_result["two"],
                row_result["best"],
                row_result["upper"],
                flush=True,
            )
    tables = {"trials.tsv": ep.tsv(case_rows), "offers.tsv": ep.tsv(options)}
    tables["manifest.json"] = ep.encode(
        {
            "native": ep.sha((install / "bin/larch3").read_bytes()),
            "source": ep.pins(ep.SOURCE, ["phase_carrier.py", "phase_refine.py"]),
            "grade": ep.sha((grade / "report.json").read_bytes()),
            "tables": {name: ep.sha(v) for name, v in tables.items()},
        }
    )
    ep.publish(q / "carrier", tables, verify)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("install", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.install.resolve(), args.check)
