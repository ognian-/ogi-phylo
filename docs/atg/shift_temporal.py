"""Reprice every band decision by direct Sankoff on actual ordered neighbors."""

import argparse
import csv
import hashlib
import json
import subprocess
from concurrent.futures import ProcessPoolExecutor
from functools import cache
from pathlib import Path

import phase_refine as ref
from construct_panel_snapshots import tree
from construct_temporal import FIELDS, applied, rooted, table
from directed_geometry import check
from phase_temporal_batch import encode

MODES = {"wide": 2, "band-only": 6, "band-direct": 4, "band-uniform": 5, "band": 3}
EXTRA = ["scans", "reserved", "local_checks", "reserve0", "reserve1"]


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def roster(q):
    folder = q.parent / "atg-directed.LnrCh2No/temporal/batches"
    for file, pin in sorted(
        json.loads((folder / "manifest.json").read_bytes())["files"].items()
    ):
        if file.endswith(".txt"):
            raw = (folder / file).read_bytes()
            check(sha(raw) == pin, "historical drift")
            yield file[:-4], raw
    for name, pin in json.loads((q / "panel/start.json").read_bytes()).items():
        check(sha(Path(name).read_bytes()) == pin, "changed lock")
    panel = q / "panel/snapshots.tsv"
    check(
        sha(panel.read_bytes())
        == "18dcc3c71c763ca80f50b728b2c897695b236d7db7b5dc5f2261d88d9b2dd06b",
        "changed roster",
    )
    for row in csv.DictReader(panel.read_text().splitlines(), delimiter="\t"):
        path = Path(row["snapshot"]) / "witness.pb"
        check(
            row["candidate_id"] == "hold" and sha(path.read_bytes()) == row["sha256"],
            "changed snapshot",
        )
        t, (refseq, obs), total, _, kind = tree(path)
        check(kind == "binary" and total == int(row["job4"]), "shape or price drift")
        x = {"leaves": {}, "reference": refseq.decode()}
        for name, entries in obs.items():
            seq = list(x["reference"])
            for i, mask in entries:
                seq[i - 1] = ref.ALPHABET[mask]
            x["leaves"][name.decode()] = "".join(seq)
        yield "fresh/" + row["case"], encode(x, [t])


def neighborhood(t):
    """Report each deleted group and the four arms at its new edge."""
    if isinstance(t, str):
        return
    l, r = t
    for old, c in ((l, r), (r, l)):
        if not isinstance(old, str):
            for x, a in (old, old[::-1]):
                new = a, (x, c)
                yield new, old, (a, x, c, new)
    for u, old, arms in neighborhood(l):
        yield (u, r), old, arms
    for u, old, arms in neighborhood(r):
        yield (l, u), old, arms


def oracle(start, score):
    paths = []
    for t, _, arms in neighborhood(start):
        if score(t) >= score(start):
            continue
        replies = list(neighborhood(t))
        local = [u for u, old, _ in replies if old in arms]
        strict = [u for u, _, _ in replies if score(u) < score(t)]
        last = min(strict, key=score, default=t)
        paths.append(
            (t, last, len(strict), min(map(score, [t, *local])), len(local) // 2)
        )
    return paths


def sample(items, initial, total):
    """Independent unsigned SplitMix64 and two-slot reservoir."""
    mask = (1 << 64) - 1
    state = 0x7142F5E126A93B81 ^ ((initial << 32) & mask) ^ total
    have = items[:2]
    for count, item in enumerate(items[2:], 3):
        while True:
            state = (state + 0x9E3779B97F4A7C15) & mask
            u = ((state ^ (state >> 30)) * 0xBF58476D1CE4E5B9) & mask
            u = ((u ^ (u >> 27)) * 0x94D049BB133111EB) & mask
            u = u ^ (u >> 31)
            if u >= 2**64 % count:
                break
        if u % count < len(have):
            have[u % count] = item
    return have


def audit(before, line, paths, policy, score):
    raw = list(map(int, line.split()))
    r = dict(zip(FIELDS + EXTRA, raw[:15] + raw[-5:], strict=True))
    n = (len(before) + 1) // 2
    cut = 27 + 2 * (n - 1)
    first, final = rooted(raw[27:cut], n), rooted(raw[cut:-5], n)
    start, t, last = before[-1], first[-1], final[-1]
    check(
        [score(u) for u in (start, t, last)] == [r["start"], r["sixth"], r["terminal"]],
        "Sankoff",
    )
    for i, (u, v) in enumerate(((before, first), (first, final))):
        move = raw[15 + 6 * i : 21 + 6 * i]
        check((i < r["count"]) == (u[-1] != v[-1]) == bool(any(move)), "move count")
        if any(move):
            applied(u, v, move, score)
    check(r["offers"] == len(paths), "menu size")
    price = [score(p[0]) for p in paths]
    check(r["ties"] == sum(p == min(price) for p in price), "immediate ties")
    allowed = [
        i for i, p in enumerate(price) if p <= min(price) + 3 or policy == "wide"
    ]
    outside = [i for i in range(len(paths)) if i not in allowed]
    reserved = []
    checks = 0
    if policy == "band":
        reserved = outside[:2]
        if len(outside) > 2:
            reserved = sorted(outside, key=lambda i: paths[i][3])[:2]
            checks = sum(paths[i][4] for i in outside)
    elif policy == "band-direct":
        reserved = (
            sorted(outside, key=price.__getitem__)[:2] if len(outside) > 2 else outside
        )
    elif policy == "band-uniform":
        reserved = sample(outside, score(start), len(paths))
    active = sorted(allowed + reserved)
    check(
        r["local_checks"] == checks
        and r["scans"] == len(active)
        and r["reserved"] == len(reserved),
        "budget disagreement",
    )
    check([r["reserve0"], r["reserve1"]][: r["reserved"]] == reserved, "wrong priority")
    costs = [score(paths[i][1]) for i in active] or [score(start)]
    check(
        (r["low"], r["high"], r["sum"]) == (min(costs), max(costs), sum(costs)), "range"
    )
    if paths:
        best = active[costs.index(min(costs))]
        check(
            best == r["selected"] and paths[best][:3] == (t, last, r["second_offers"]),
            "ordered winner",
        )
    else:
        check(start == t == last, "stall")
    r["reserve_win"] = int(
        bool(reserved) and min(costs) < min(score(paths[i][1]) for i in allowed)
    )
    return r


def evaluate(job):
    driver, key, raw = job
    lines = raw.decode().splitlines()
    _, n, _, total = lines[0].split()
    n, total = int(n), int(total)
    score = cache(
        ref.score_function(
            {
                "reference": lines[1],
                "leaves": {str(i): row for i, row in enumerate(lines[2 : n + 2])},
            }
        )
    )
    trees = [rooted(list(map(int, v.split())), n) for v in lines[n + 2 :]]
    check(len(trees) == total, "shape count")
    truth = [oracle(t[-1], score) for t in trees]
    calls, rows = [], []
    for name, i in MODES.items():
        out = subprocess.check_output([driver, str(i)], input=raw)
        lines = out.decode().splitlines()
        work, peak = map(int, lines.pop().split())
        for j, (tree0, text, opt) in enumerate(zip(trees, lines, truth, strict=True)):
            data = audit(tree0, text, opt, name, score)
            rows.append({"case": key, "index": j, "policy": name, **data})
        calls.append(
            {
                "case": key,
                "policy": name,
                "trees": total,
                "work": work,
                "peak": peak,
                "input": sha(raw),
                "output": sha(out),
            }
        )
    return rows, calls


def run(args):
    q = args.archive.resolve()
    target = q / "temporal"
    driver = args.driver or target / "run"
    jobs = [(driver, key, raw) for key, raw in roster(q)]
    rows, calls = [], []
    with ProcessPoolExecutor(max_workers=args.workers) as pool:
        for i, (data, meta) in enumerate(pool.map(evaluate, jobs)):
            rows.extend(data)
            calls.extend(meta)
            if i % 32 == 0:
                print(i, len(rows), flush=True)
    check(
        len(jobs) == 272 + 64 and len(rows) == len(MODES) * (2539 + 64), "wrong roster"
    )
    table(target / "words.tsv", rows, args.check)
    table(target / "calls.tsv", calls, args.check)
    print("verified", len(rows), len(calls))


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    cli.add_argument("archive", type=Path)
    cli.add_argument("--workers", type=int, default=2)
    cli.add_argument("--driver", type=Path)
    cli.add_argument("--check", action="store_true")
    run(cli.parse_args())
