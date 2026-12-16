"""Public forecast CLI. Cross-check move costs by independent Sankoff scoring."""

import argparse
import random
import subprocess
import tempfile
from functools import cache
from pathlib import Path

from repl import require

ALPHABET = "-ACMGRSVTWYHKDBN"


def encode(tree, n):
    ids = []

    def node(t):
        if isinstance(t, int):
            return t
        left, right = map(node, t)
        ids.append(f"{left} {right}")
        return n - 1 + len(ids)

    node(tree)
    require(len(ids) == n - 1, tree)
    return " ".join(ids)


def batch(rows, trees):
    n = len(rows) - 1
    return "\n".join(
        [
            f"forecast1 {n} {len(rows[0])} {len(trees)}",
            *rows,
            *(encode(t, n) for t in trees),
        ]
    )


def run(binary, file, text, *flags, bad=False):
    file.write_text(text, encoding="ascii")
    proc = subprocess.run(
        [binary, "joint", "--forecast", file, *flags],
        check=False,
        stdin=subprocess.DEVNULL,
        capture_output=True,
        text=True,
        timeout=30,
    )
    if bad:
        require(proc.returncode == 2 and not proc.stdout and proc.stderr, proc)
        return
    require(proc.returncode == 0, proc)

    def decode(line, kind):
        tag, *parts = line.split()
        record = {k: int(v) for k, v in (part.split("=") for part in parts)}
        require(tag == kind and len(record) == len(parts), line)
        return record

    *results, stop = proc.stdout.splitlines()
    report = decode(stop, "forecast_stop")
    quotes = [decode(s, "forecast_tree") for s in results]
    require(len(quotes) == report["trees"], report)
    require(report["bytes_in"] == len(file.read_bytes()), report)
    require(
        report["work"] == report["setup_work"] + sum(q["work"] for q in quotes),
        report,
    )
    require(report["unique"] == sum(1 - q["cached"] for q in quotes), report)
    require([q["index"] for q in quotes] == list(range(len(quotes))), quotes)
    return quotes, report


def cases(binary, path):
    def invoke(text, *flags, bad=False):
        return run(binary, path, text, *flags, bad=bad)

    # Among the three possible resolutions, one site supports the current
    # edge and two support exchanging tips 1 and 2.
    t = ((0, 1), 2)
    raw = batch(["AAA", "CCC", "CAA", "ACC"], [t, t])
    quotes, report = invoke(raw)
    require(report["unique"] == 1, report)
    for i, q in enumerate(quotes):
        require((q["start"], q["sixth"], q["terminal"]) == (5, 4, 4), q)
        require(q["ties"] == 1 and q["sum"] == 4 and q["cached"] == i, q)
    require(quotes[1]["work"] < quotes[0]["work"], quotes)
    limits = ["--work", str(report["work"]), "--bytes", str(report["peak_bytes"])]
    require(invoke(raw, *limits) == (quotes, report), report)
    invoke(raw, "--work", str(report["work"] - 1), bad=True)
    invoke(raw, "--bytes", str(report["peak_bytes"] - 1), bad=True)
    late = batch(["A" * 9, "C" * 9, "CCCCAAAAA", "AAAACCCCC"], [t, t])
    for flags, cost in (([], 14), (["--deeper"], 13)):
        values, _ = invoke(late, *flags)
        for q in values:
            require(q["start"] == q["sixth"] == 14 and q["terminal"] == cost, q)
            require(q["low"] == q["high"] == q["sum"] == cost, q)
            require(q["ties"] == 0 and q["deep_gain"] == 1, q)
    # The internal numbering is irrelevant but child ordering is physical.
    text = "forecast1 4 1 3 A A C G T 0 1 2 3 4 5 2 3 0 1 5 4 0 1 2 3 5 4\r\n"
    q, report = invoke(text)
    require([r["cached"] for r in q] == [0, 1, 0], q)
    for invalid in (
        "",
        raw.replace("forecast1", "forecast2"),
        raw.replace("3 3 2", "3 0 2"),
        raw.replace("3 3 2", "1 3 2"),
        raw.replace("3 3 2", "3 3 0"),
        raw.replace("3 3 2", "1000000 100000000 1000000"),
        raw.replace("3 3 2", "3 3 18446744073709551616"),
        raw.replace("AAA", "AA"),
        raw.replace("ACC", "ANCX"),
        raw.replace("CCC", "-CC"),
        raw.replace("CCC", "C\0C"),
        raw + " 0",
        raw[:-1],
        raw[:-1] + "0",  # repeated child only in final tree
        raw[:-1] + "4",  # self-cycle
        raw[:-1] + "-1",
        raw[:-1] + "4294967298",
        raw[:-1] + "18446744073709551618",
    ):
        invoke(invalid, bad=True)
    for flags in (
        ("--deeper", "--deeper"),
        ("--depth",),
        ("--work", "0"),
        ("--bytes", "234", "--bytes", "256"),
        ("--bytes",),
        ("--work", "1", "--work", "99999999"),
    ):
        invoke(raw, *flags, bad=True)


def neighbors(t):
    if isinstance(t, int):
        return
    a, b = t
    for group, sibling in (t, t[::-1]):
        if not isinstance(group, int):
            x, y = group
            yield y, (x, sibling)
            yield x, (y, sibling)
    for left in neighbors(a):
        yield left, b
    for right in neighbors(b):
        yield a, right


def sankoff(rows):
    # Score each state explicitly including the reference attachment.
    states = range(4)
    masks = [[ALPHABET.index(c) for c in row] for row in rows]
    sites = len(rows[0])

    @cache
    def costs(tree):
        if isinstance(tree, int):
            return [
                [0 if m & (1 << s) else sites * len(rows) for s in states]
                for m in masks[tree + 1]
            ]
        a, b = map(costs, tree)
        out = []
        for x, y in zip(a, b, strict=True):
            left = min(x) + 1
            right = min(y) + 1
            out.append([min(x[s], left) + min(y[s], right) for s in states])
        return out

    def score(tree):
        return sum(
            min(c[s] + (not m & (1 << s)) for s in states)
            for c, m in zip(costs(tree), masks[0], strict=True)
        )

    return score


def differential(binary, file):
    rng = random.Random(39173)
    observed = 0

    def choose(n):
        leaves = list(range(n))
        while len(leaves) > 1:
            rng.shuffle(leaves)
            leaves.append((leaves.pop(), leaves.pop()))
        return leaves[0]

    for n, length in ((2, 1), (6, 8), (5, 63), (5, 64), (5, 65), (6, 129)):
        for letters in ("ACGT", ALPHABET[1:]):
            rows = ["".join(rng.choices(letters, k=length)) for _ in range(n + 1)]
            trees = [choose(n) for _ in range(8)]
            first, _ = run(binary, file, batch(rows, trees), "--deeper")
            score = sankoff(rows)
            for t, q in zip(trees, first, strict=True):
                require(q["edges"] == n - 2 and q["start"] == score(t), (t, q))
                require(q["start"] >= q["sixth"] >= q["terminal"], q)
                if q["ties"]:
                    observed += 1
                    step = [u for u in neighbors(t) if score(u) == q["sixth"]]
                    require(1 <= q["ties"] <= len(step), q)
                    last = {score(v) for u in step for v in neighbors(u)} | {q["sixth"]}
                    require(q["low"] <= q["terminal"] <= q["high"], q)
                    require(
                        q["low"] * q["ties"] <= q["sum"] <= q["high"] * q["ties"], q
                    )
                else:
                    require(
                        q["sixth"] == q["start"] == q["terminal"] + q["deep_gain"], q
                    )
                    last = {score(v) for v in neighbors(t)} | {q["start"]}
                require({q["low"], q["terminal"], q["high"]} <= last, (q, last))
    require(observed > 0, "no multistate moves tested")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    binary = parser.parse_args().binary.resolve(strict=True)
    with tempfile.TemporaryDirectory(prefix="forecast-") as directory:
        path = Path(directory) / "batch"
        cases(binary, path)
        differential(binary, path)
    print(
        "Forecast validation, limits, ordered cache and multistate Sankoff checks passed"
    )


if __name__ == "__main__":
    main()
