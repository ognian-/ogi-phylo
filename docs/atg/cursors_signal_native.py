"""Write exact four-state traceback donors. Independently reprice with the archived CLI."""

import argparse
from hashlib import sha256
from pathlib import Path
from time import process_time_ns

from alternatives_signal import encode_source
from construct_panel_donors import call, lanes, seal
from cursors_signal import BASE, Forest, native, parse_tree, require
from cursors_signal_grid import eligible, proposals
from frontier_actions import digest, table
from survive_predict import read_rows


def encode(g, t, path, check):
    """Match native inheritance on optimal states. Preserve named sibling order."""
    states = {}
    locus = list(g.active)
    initial = bytes(b"ACGT".index(v) for v in g.reference)

    def walk(v, parent, bases):
        profile = g.msg(v)
        assigned = [a & b for a, b in zip(parent, profile, strict=True)]
        changed = g.full ^ sum(assigned)
        for i, col in enumerate(profile):
            chosen = changed & col
            assigned[i] |= chosen
            changed ^= chosen
        require(not changed, "partial state")
        inherited = bytearray(bases)
        for i, p in enumerate(assigned):
            diff = p & ~parent[i]
            while diff:
                k = diff & -diff
                inherited[locus[k.bit_length() - 1]] = i
                diff ^= k
        tree = (
            g.names[v].decode()
            if v < g.n
            else tuple(walk(c, assigned, inherited) for c in g.children[v])
        )
        states[tree] = inherited
        return tree

    tree = walk(t, g.ref, initial)
    if not check and not path.exists():
        path.parent.mkdir(parents=True, exist_ok=True)
        encode_source(
            path,
            g.reference,
            [(tree, states)],
            reference_name=g.raw.reference_id.decode(),
        )
    raw = native(path)
    obs, _, _, value, ua = parse_tree(raw, literal=True)
    require(
        obs == g.obs and raw.reference == g.reference and value == g.score(t),
        "label replay",
    )
    return value, ua


def rebuild(g, row):
    data = proposals(g, row["rule"], bool(int(row["fan"])))
    trees = eligible(g, data, int(row["slack"]))
    parent = trees[int(row["rank"])]
    j = int(row["position"])
    t = parent if j < 0 else g.swap(list(g.positions(parent))[j // 2], j % 2)
    for k, node in [("winner", t), ("source", parent)]:
        require(
            sha256(repr(g.display(node)).encode()).hexdigest() == row[k],
            "changed nomination",
        )
    require(
        g.score(parent) == int(row["parent"]) and g.score(t) == int(row["best"]),
        "wrong offer",
    )
    return t


def deliver(root, job, cpu, check):
    case, items = job
    base = root / "signal" / "native" / case
    origin = root.parent / BASE
    archive = origin / "integrated" / case / "run"
    exe = origin / "release/final/bin/larch3"
    reports = []
    for arm, row in items:
        process_time_ns()
        g = Forest(archive / "grammar-000002", bool(int(row["fan"])))
        t = rebuild(g, row)
        folder = base / arm
        donor = folder / "donor.pb"
        price, ua = encode(g, t, donor, check)
        output = folder / "second.pb"
        cmd = [
            exe,
            "joint",
            "--alternative-nni",
            g.path / "source.pb",
            donor,
            output,
            "incumbent",
            0,
            4,
            128,
            788039,
            500000000,
            536870912,
            120000,
        ]
        result = call(folder, cmd, cpu, "price", (0,), check)
        quote = dict(
            k.split("=", 1) for k in (folder / "price.stdout").read_text().split()[1:]
        )
        require(
            quote["status"] == "complete"
            and price == int(quote["start"]) == int(quote["literal"]),
            "native price",
        )
        obs, _, _, cost, ua2 = parse_tree(native(output), literal=True)
        require(cost == int(quote["best"]) and obs == g.obs, "native output")
        reports.append(
            {
                "case": case,
                "arm": arm,
                "fan": row["fan"],
                "rule": row["rule"],
                "method": row["method"],
                "parent": row["parent"],
                "position": row["position"],
                "price": price,
                "ua": ua,
                "second": cost,
                "second_ua": ua2,
                "donor": str(donor),
                "sha256": digest(donor),
                "next_sha": digest(output),
                "work": quote["work"],
                "cpu": result["cpu_s"],
            }
        )
        print(case, arm, price, cost, flush=True)
    return reports


def run(root, check):
    base = root / "signal"
    data = read_rows(base / "grid.tsv")
    items = []
    for i in [2, 10, 3, 4, 6, 1, 7, 5, 8, 9]:
        case = f"d{i}"
        tasks = []
        seen = set()
        for arm, fan, rule, how in [
            ("prefix", 0, "prefix", "fixed4"),
            ("direct", 0, "distinct-near", "direct2"),
            ("size", 1, "distinct-near", "direct2"),
        ]:
            (row,) = [
                r
                for r in data
                if r["case"] == case
                and int(r["fan"]) == fan
                and r["rule"] == rule
                and r["method"] == how
                and r["slack"] == "4"
            ]
            if row["winner"] not in seen:
                tasks.append((arm, row))
                seen.add(row["winner"])
        items.append((case, tasks))
    records = lanes(items, [7, 8], lambda job, cpu: deliver(root, job, cpu, check))
    rows = [r for x in records for r in x]
    dst = base / "native.tsv"
    table(dst, rows, check=check or dst.exists())
    seal(
        base / "native.json",
        [
            Path(__file__).resolve(),
            base / "grid.tsv",
            dst,
            root.parent / BASE / "release/final/bin/larch3",
            *[Path(r["donor"]) for r in rows],
        ],
        check,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
