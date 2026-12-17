"""Reissue native bounded and complete quotes, then pay the selected admissions."""

import argparse
import gc
from pathlib import Path

from construct_panel_donors import call, seal
from cursors_signal import native, parse_tree, require
from cursors_signal_native import encode
from frontier_actions import digest, read, table
from preserve_rights_open import invoke
from repairs_signal import CASES, SPECIAL, D, W, forest, host
from survive_predict import read_rows


def hit(root, case, where, k, exe, input_path, g, check):
    path = root / "signal" / "quotes" / case / where / str(k)
    output = path / "donor.pb"
    cmd = [
        exe,
        "joint",
        "--tbr-donor",
        input_path,
        output,
        k,
        3000000000,
        536870912,
        180000,
    ]
    report = call(path, cmd, 15, "price", (0,), check)
    tag, *values = (path / "price.stdout").read_text().split()
    q = dict(t.split("=", 1) for t in values)
    require(q.pop("status") == "complete" and tag == "tbr", "quote")
    quote = {name: int(v) for name, v in q.items()}
    obs, _, _, cost, ua = parse_tree(native(output), literal=True)
    require(
        g.obs == obs
        and quote["start"] == quote["literal"] == g.start
        and quote["best"] == cost,
        "donor",
    )
    oracle = root / "signal/audit" / case
    r = read_rows(oracle / "passes.tsv")[0]
    best = int(read_rows(oracle / "summary.tsv")[0]["best"])
    require(int(r["pairs"]) == quote["pairs"] and best <= cost <= g.start, "coverage")
    if k == 0 or not quote["skipped"]:
        require(cost == best, "wrong best")
    print(
        case,
        where,
        k,
        g.start,
        cost,
        quote["evaluated"],
        quote["work"],
        quote["both"],
        flush=True,
    )
    return dict(
        case=case,
        solver=where,
        k=k,
        oracle=best,
        ua=ua,
        **quote,
        cpu_s=report["cpu_s"],
        sha256=digest(output),
        donor=str(output),
    )


def screen(root, check):
    folder = root / "signal"
    cases = SPECIAL + CASES
    bins = {kind: root / "release" / kind / "bin/larch3" for kind in ("prune", "tbr")}
    dest = folder / "quote.json"
    seal(
        dest,
        [
            *bins.values(),
            Path(__file__).resolve(),
            *(folder / "inputs" / case / "witness.pb" for case in cases),
        ],
        check or dest.exists(),
    )
    rows = []
    for case in cases:
        g = forest(root, case, check)
        path = folder / "inputs" / case / "binary.pb"
        encode(g, g.witness, path, check)
        base = {}
        widths = [0, 32] + ([1, 2, 4, 8, 16, 64] if case in SPECIAL else [])
        for k in widths:
            q = hit(root, case, "prune", k, bins["prune"], path, g, check)
            base[k] = q
            rows.append(q)
        for k in [0, 32]:
            q = hit(root, case, "tbr", k, bins["tbr"], path, g, check)
            require(
                all(
                    q[key] == base[k][key]
                    for key in ["best", "evaluated", "skipped", "sha256"]
                ),
                "envelope changed search",
            )
            rows.append(q)
        del g
        gc.collect()
    path = folder / "quotes.tsv"
    table(path, rows, check=check or path.exists())


def opening(root, case):
    w = root.parent / W / "signal"
    if case in ("direct", "prefix", "size"):
        base = w / "paid/d10" / case / "run"
        return base, base / "search-000003"
    if case in ("d4", "second"):
        branch = "walk" if case == "d4" else "tbr-trials"
        base = root.parent / D / "signal" / branch / "d4/admission/run"
        return base, base / "grammar-000001"
    base = w / "late" / host(case) / "run"
    return base, base / "grammar-000000"


def pay(root, r, check):
    case = r["case"]
    pre = root / "release/prune"
    path = root / "signal/admissions" / case / r["k"]
    orig, snapshot = opening(root, case)
    meta = read(orig / "RESULT.json")
    owner = {
        "reference": meta["reference_sha256"],
        "alignment": meta["observations_sha256"],
    }
    src = orig / "source.pb"
    require(digest(Path(r["donor"])) == r["sha256"], "changed proposal")
    cmd = [
        pre / "bin/larch3",
        "joint",
        "--source",
        src,
        "--shared-grammar",
        "--grammar-snapshot",
        snapshot,
        "--out",
        path / "run",
        "--donor",
        r["donor"],
        "--unguided",
        "--rounds",
        0,
        "--proof-candidates",
        0,
        "--proof-work",
        128000,
        "--proof-total-work",
        128000,
        "--proof-preflight",
        "--verify-work",
        1000000,
        "--seed",
        788039,
    ]
    audit, steps = invoke(pre, path, cmd, owner, 15, check)
    a, b = steps
    require(
        b["offered_total"] == int(r["best"])
        and a["total"] == int(r["start"])
        and b["total"] <= b["offered_total"],
        "offer",
    )
    print(
        case,
        r["k"],
        a["total"],
        b["offered_total"],
        b["total"],
        b["accepted"],
        audit["work"],
        flush=True,
    )
    return dict(
        case=case,
        k=r["k"],
        start=a["total"],
        offer=b["offered_total"],
        total=b["total"],
        ua=b["ua"],
        accepted=int(b["accepted"]),
        added_nodes=b["nodes"] - a["nodes"],
        added_edges=b["edges"] - a["edges"],
        **audit,
    )


def live(root, check):
    folder = root / "signal"
    seen = set()
    results = []
    for row in read_rows(folder / "quotes.tsv"):
        key = row["case"], row["sha256"]
        if row["solver"] != "prune" or key in seen or int(row["k"]) not in (0, 32):
            continue
        seen.add(key)
        results.append(pay(root, row, check))
    path = folder / "admissions.tsv"
    table(path, results, check=check or path.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("action", choices=("screen", "live"))
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    (screen if args.action == "screen" else live)(args.archive.resolve(), args.check)
