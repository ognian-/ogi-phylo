"""Audit radius-two nominations on explicit neighbors with independent Fitch messages."""

import argparse
import subprocess
from concurrent.futures import ProcessPoolExecutor
from functools import cache
from pathlib import Path

import numpy as np
from directed_geometry import check
from shift_temporal import audit, neighborhood, ref, rooted, roster, sha, table

MODES = {"wide": 2, "band": 3, "propagate": 7}


def fitch(x):
    leaves = {
        k: np.array([ref.ALPHABET.index(c) for c in seq], dtype=np.uint8)
        for k, seq in {**x["leaves"], "$": x["reference"]}.items()
    }

    @cache
    def mask(t):
        if isinstance(t, str):
            return leaves[t]
        a, b = map(mask, t)
        return np.where(a & b, a & b, a | b)

    return mask


def contexts(t):
    """For each clade, explicitly reconstruct the tree on its complement."""
    parents = {}
    outside = {t: "$"}

    def visit(p):
        if isinstance(p, str):
            return
        for a, b in (p, p[::-1]):
            parents[a] = p
            outside[a] = (b, outside[p])
            visit(a)

    visit(t)
    return parents, outside


def second(t, old, arms, mask, initial):
    parents, outer = contexts(t)
    previous, before = initial
    kept = set()
    stable = 0
    for a in arms[:3]:
        if isinstance(a, str) or all(isinstance(z, str) for z in a):
            continue
        if np.array_equal(mask(outer[a]), mask(before[a])):
            stable += 1
        else:
            kept.update(z for z in a if not isinstance(z, str))
    new = arms[3]
    if new in parents:
        parent = parents[new]
        targets = {z for z in parent if z != new and not isinstance(z, str)}
        if parent in parents:
            targets.add(parent)
        if targets:
            if np.array_equal(mask(new), mask(previous[old])):
                stable += 1
            else:
                kept.update(targets)
    return kept, stable


def oracle(start, score, mask):
    choices = [(u, a, e) for u, a, e in neighborhood(start) if score(u) < score(start)]
    best = min((score(u) for u, _, _ in choices), default=score(start))
    exclude = sum(score(u) > best + 3 for u, _, _ in choices) > 2
    initial = contexts(start)
    near, far = [], []
    stable = checks = 0
    for t, old, arms in choices:
        replies = list(neighborhood(t))
        strict = [u for u, _, _ in replies if score(u) < score(t)]
        last = min(strict, key=score, default=t)
        local = [u for u, removed, _ in replies if removed in arms]
        near.append(
            (t, last, len(strict), min(map(score, [t, *local])), len(local) // 2)
        )
        if exclude and score(t) > best + 3:
            chosen, skips = second(t, old, arms, mask, initial)
            remote = [u for u, removed, _ in replies if removed in chosen]
            check(len(remote) == 2 * len(chosen), "lost incident exchange")
            stable += skips
            checks += len(chosen)
            local += remote
        far.append(
            (t, last, len(strict), min(map(score, [t, *local])), len(local) // 2)
        )
    return near, far, checks, stable


def evaluate(job):
    driver, key, raw = job
    lines = raw.decode().splitlines()
    _, n, _, total = lines[0].split()
    n, total = int(n), int(total)
    x = {
        "reference": lines[1],
        "leaves": {str(i): row for i, row in enumerate(lines[2 : n + 2])},
    }
    score = cache(ref.score_function(x))
    mask = fitch(x)
    trees = [rooted(list(map(int, v.split())), n) for v in lines[n + 2 :]]
    check(len(trees) == total, "shape count")
    truth = [oracle(t[-1], score, mask) for t in trees]
    calls, rows = [], []
    for name, i in MODES.items():
        out = subprocess.check_output([driver, str(i)], input=raw)
        lines = out.decode().splitlines()
        work, peak = map(int, lines.pop().split())
        for j, (tree0, text, opt) in enumerate(zip(trees, lines, truth, strict=True)):
            fields, f, s = text.rstrip().rsplit(" ", 2)
            remote = name == "propagate"
            check(
                (int(f), int(s)) == (opt[2:] if remote else (0, 0)),
                "wrong message accounting",
            )
            data = audit(tree0, fields, opt[remote], "band" if remote else name, score)
            rows.append(
                {
                    "case": key,
                    "index": j,
                    "policy": name,
                    "far_checks": int(f),
                    "stable": int(s),
                    **data,
                }
            )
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
    old = q.parent / "atg-shift.vh99z6DD"
    jobs = [(driver, key, raw) for key, raw in roster(old)]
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
