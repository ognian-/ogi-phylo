"""Price whole unrooted prune-regraft neighborhoods on the saved comb completions."""

import argparse
import subprocess
from pathlib import Path

import numpy as np
from construct_windows import encode, join
from directed_oracle import native, parse_tree
from frontier_actions import digest, require, table
from survive_predict import read_rows

HISTORY = "atg-construct.Ds7nvgQZ"


def prepare(path):
    g = native(path)
    price, base, edges, _ = encode(g)
    obs, _, root, original, _ = parse_tree(g, literal=True)
    require(price == original, "inconsistent literal")
    order = [root, *sorted(set(base) - {root}), *sorted(set(edges) - set(base))]
    n = len(base)
    tags = {v: i for i, v in enumerate(order)}
    adjacency = [[tags[v] for v in sorted(edges[u])] for u in order]
    data = np.tile(np.frombuffer(g.reference, np.uint8), (n, 1))
    names = [None, *[g.names[u] for u in order[1:n]]]
    for j in range(1, n):
        for pos, state in obs[names[j]]:
            data[j, pos - 1] = b"ACGT"[state.bit_length() - 1]
    require(np.isin(data, list(b"ACGT")).all(), "wrong basis")
    counts = np.array([(data == c).sum(axis=0) for c in b"ACGT"])
    active = np.flatnonzero((counts > 1).sum(axis=0) >= 2)
    constants = (counts > 0).sum(axis=0) - 1
    offset = int(constants.sum() - constants[active].sum())
    # Highest minor-state frequencies first for early rejection.
    active = active[np.argsort(counts.max(axis=0)[active], kind="stable")]
    wire = [f"{n} {len(active)} {original} {offset}"]
    wire.extend(x.tobytes().decode() for x in data[:, active])
    wire.extend(" ".join(map(str, row + [-1] * (3 - len(row)))) for row in adjacency)
    return ("\n".join(wire) + "\n").encode(), adjacency, names


# These deterministic caps were chosen from a direct timing pilot.
LIMITS = (196, 1092, 15, 15, 15, 383, 27, 12, 2, 450)
MOVE_FIELDS = ("pivot", "carry", "u", "v", "depth", "score", "flips", "changed")
SCAN_FIELDS = (
    "start",
    "cases",
    "distant",
    "improved",
    "far_improved",
    "neutral",
    "far_neutral",
    "work",
    "joins",
    "directed",
    "propagated",
    "attachment",
    "comparisons",
    "neutral_comparisons",
)
MODES = ("price", "distance", "hash", "rest")


def compile_driver(executable):
    subprocess.run(
        [
            "g++",
            "-std=c++20",
            "-O3",
            "-march=native",
            "-Wall",
            "-Wextra",
            "-Werror",
            Path(__file__).with_suffix(".cpp"),
            "-o",
            executable,
        ],
        check=True,
    )


def apply_move(graph, move):
    p, c, u, v = (move[k] for k in MOVE_FIELDS[:4])
    result = [row.copy() for row in graph]
    a, b = (j for j in graph[p] if j != c)
    for i, old, new in ((a, p, b), (b, p, a), (u, v, p), (v, u, p)):
        result[i][result[i].index(old)] = new
    result[p] = [c, u, v]
    return result


def uncompressed(graph, base, full):
    # Score the whole tree from reference 0 with Python integer masks.
    # Per-site parity changes identify sites whose SPR price changed by one.
    def visit(i, parent):
        if i < len(base):
            return base[i], 0, 0
        (a, x, px), (b, y, py) = (visit(j, i) for j in graph[i] if j != parent)
        v, d = join(a, b, full)
        return (
            v,
            x + y + d,
            px
            ^ py
            ^ (full ^ ((a[0] & b[0]) | (a[1] & b[1]) | (a[2] & b[2]) | (a[3] & b[3]))),
        )

    root, subtotal, parity = visit(graph[0][0], 0)
    extra = full ^ (
        (root[0] & base[0][0])
        | (root[1] & base[0][1])
        | (root[2] & base[0][2])
        | (root[3] & base[0][3])
    )
    return subtotal + extra.bit_count(), parity ^ extra


def physical(path, source, graph, names, expected, check):
    """Emit the full unfiltered reference, named rows and reassigned internal sequences."""
    import runpy
    from tempfile import TemporaryDirectory

    encode_source = runpy.run_path(
        str(Path(__file__).resolve().parents[2] / "tests/topology_bound/repl.py")
    )["encode_source"]
    obs, *_ = parse_tree(source, literal=True)
    ref = np.fromiter((1 << b"ACGT".index(c) for c in source.reference), np.uint8)
    masks = {}

    def visit(i, parent):
        if i < len(names):
            key = names[i].decode()
            row = ref.copy()
            for s, m in obs[names[i]]:
                row[s - 1] = m
        else:
            left, right = (visit(j, i) for j in graph[i] if j != parent)
            key = left, right
            a, b = masks[left], masks[right]
            row = np.where(a & b, a & b, a | b)
        masks[key] = row
        return key

    shape = visit(graph[0][0], 0)
    states = {}
    code = np.array([0, *[(i & -i).bit_length() - 1 for i in range(1, 16)]], np.uint8)

    def trace(key, parent):
        row = masks[key]
        seq = code[np.where(parent & row, parent, row)]
        states[key] = seq.tobytes()
        if isinstance(key, tuple):
            for child in key:
                trace(child, 1 << seq)

    trace(shape, ref)
    with TemporaryDirectory() as tmp:
        target = Path(tmp) / "candidate.pb"
        encode_source(
            target,
            source.reference,
            [(shape, states)],
            reference_name=source.reference_id.decode(),
        )
        if check or path.exists():
            require(digest(target) == digest(path), "changed physical tree")
        else:
            path.write_bytes(target.read_bytes())
    actual = native(path)
    leaves, _, _, score, _ = parse_tree(actual, literal=True)
    require(
        leaves == obs
        and actual.reference == source.reference
        and actual.reference_id == source.reference_id
        and score == expected,
        "incorrect physical readback",
    )
    return digest(path)


def rows(case, wire):
    active = {}
    index = last = peak = 0
    for line in wire.decode().splitlines():
        tag, *values = line.split()
        nums = list(map(int, values))
        if tag == "seed":
            require(not active, "mixed scans")
            active = {
                "mode": MODES[nums[0]],
                **dict(zip(MOVE_FIELDS, nums[1:], strict=True)),
            }
        elif tag == "scan":
            if not active:
                active = {"mode": "source", **dict.fromkeys(MOVE_FIELDS, 0)}
            active.update(
                zip(
                    SCAN_FIELDS + tuple("best_" + k for k in MOVE_FIELDS),
                    nums,
                    strict=True,
                )
            )
        else:
            require(tag == "cost" and "start" in active, "missing CPU")
            cpu, rss = nums
            peak = max(peak, rss)
            require(cpu >= last and peak, "invalid resource measurements")
            yield {
                "case": case,
                "scan": index,
                **active,
                "cpu_us": cpu - last,
                "cumulative_us": cpu,
                "peak_kib": peak,
            }
            index += 1
            last = cpu
            active = {}


def experiment(q, control, exe, limit, check, rerun):
    case = control["case"]
    path = q.parent / HISTORY / "natural" / case / "run/witness.pb"
    require(digest(path) == control["witness"], "wrong source")
    folder = q / "spr" / case
    folder.mkdir(exist_ok=True, parents=True)
    raw, graph, names = prepare(path)
    wire = folder / "input.txt"
    if check or wire.exists():
        require(raw == wire.read_bytes(), "input changed")
    else:
        wire.write_bytes(raw)
    output = folder / "scans.txt"
    if rerun or not output.exists():
        require(not check or output.exists(), "missing scan")
        calls = subprocess.check_output([exe, str(limit)], input=raw)
        if output.exists():

            def objective(b):
                return [
                    line for line in b.splitlines() if not line.startswith(b"cost ")
                ]

            require(objective(calls) == objective(output.read_bytes()), "changed scan")
        else:
            output.write_bytes(calls)
    records = list(rows(case, output.read_bytes()))
    first = records[0]
    n = len(names)
    source = native(path)
    score, base, _, full = encode(source)
    base = [base[i] for i in sorted(base)]
    start, parity = uncompressed(graph, base, full)
    require(start == score == int(control["after"]), "wrong historical price")
    count = 2 * (n - 3) * (2 * n - 7)
    require(len(records) == 1 + min(limit, first["neutral"]), "incomplete follow-ups")
    seen = set()
    wins = []
    for r in records:
        require(r["cases"] == count and r["start"] == start, "incomplete scan")
        require(r["work"] == sum(r[k] for k in SCAN_FIELDS[8:]), "missing work")
        if r["scan"]:
            i = tuple(r[k] for k in MOVE_FIELDS[:4])
            require(i not in seen, "repeated seed")
            seen.add(i)
            changed = apply_move(graph, r)
            current, bits = uncompressed(changed, base, full)
            require(
                current == r["score"] == start
                and (parity ^ bits).bit_count() == r["flips"],
                "wrong neutral price",
            )
            if r["scan"] == 1:
                r["neutral_pb"] = physical(
                    folder / "neutral.pb", source, changed, names, current, check
                )
        else:
            changed = graph
        if r["improved"]:
            winner = apply_move(changed, {k: r["best_" + k] for k in MOVE_FIELDS})
            target = r["best_score"]
            require(
                uncompressed(winner, base, full)[0] == target < start,
                "false improvement",
            )
            r["winner_pb"] = physical(
                folder / f"lower-{r['scan']}.pb", source, winner, names, target, check
            )
            wins.append(target)
    result = {
        "case": case,
        "tips": n - 1,
        "active": int(raw.split(b" ", 2)[1]),
        "start": start,
        "neighbors": count,
        "distant": first["distant"],
        "neutral": first["neutral"],
        "far_neutral": first["far_neutral"],
        "checked_neutral": len(seen),
        "direct_wins": first["improved"],
        "best": min([start, *wins]),
        "quoted": count * len(records),
        "direct_work": first["work"],
        "work": sum(r["work"] for r in records),
        "direct_cpu_us": first["cpu_us"],
        "cpu_us": records[-1]["cumulative_us"],
        "peak_kib": records[-1]["peak_kib"],
        "input_sha": digest(wire),
        "trace_sha": digest(output),
    }
    return result, records


def run(q, check, rerun):
    dest = q / "spr"
    dest.mkdir(exist_ok=True)
    exe = dest / "scan"
    compile_driver(exe)
    cases = read_rows(q.parent / HISTORY / "natural/results.tsv")
    results = []
    all_rows = []
    for control, limit in zip(cases, LIMITS, strict=True):
        result, records = experiment(q, control, exe, limit, check, rerun)
        results.append(result)
        all_rows.extend(records)
        print(
            result["case"],
            result["neighbors"],
            result["checked_neutral"],
            result["best"],
            flush=True,
        )
    for name, items in (("results.tsv", results), ("paths.tsv", all_rows)):
        path = dest / name
        table(path, items, check=check or path.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--rerun", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check, args.rerun)
