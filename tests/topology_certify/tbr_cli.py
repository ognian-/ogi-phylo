"""Cross-check TBR by rooting both detached components on every edge."""

import json
import random
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

from construct_cli import independent
from joint_cli import invoke, replay
from repl import load_fixture, require, score_tree
from replay import native, parse_tree


def detach(tree, rest):
    yield tree, rest
    if isinstance(tree, tuple):
        a, b = tree
        yield from detach(a, (b, rest))
        yield from detach(b, (a, rest))


def positions(tree):
    yield tree
    if isinstance(tree, tuple):
        for a, b in (tree, tree[::-1]):
            if isinstance(a, tuple):
                for child, sibling in (a, a[::-1]):
                    yield from detach(child, (sibling, b))


def root_at_reference(x, y):
    for a, b in ((x, y), (y, x)):
        for part, rest in detach(a, b):
            if part == "@":
                return rest
    raise AssertionError("detached reference")


def menu(t):
    for a, b in detach(t, "@"):
        for i, x in enumerate(positions(a)):
            for j, y in enumerate(positions(b)):
                if i or j:
                    yield root_at_reference(x, y), bool(i and j)


def resolve(tree):
    if isinstance(tree, str):
        return tree
    items = [resolve(c) for c in tree]
    while len(items) > 1:
        items = list(zip(items[::2], items[1::2])) + (
            items[-1:] if len(items) % 2 else []
        )
    return items[0]


def run(binary, folder):
    rng = random.Random(6750)

    def quote(path, name, k, units=100_000_000, mem=1 << 26, code=0):
        dest = folder / (name + ".pb")
        log = invoke(
            [
                binary,
                "joint",
                "--tbr-donor",
                path,
                dest,
                str(k),
                str(units),
                str(mem),
                "30000",
            ],
            folder,
            code,
        )
        if code:
            require(not dest.exists(), "publication on failed scan")
            return log
        kind, status, *fields = log.split()
        record = {k: int(v) for k, v in (f.split("=", 1) for f in fields)}
        require(
            kind == "tbr"
            and status == "status=complete"
            and record["work"] <= units
            and record["peak_bytes"] <= mem,
            log,
        )
        require(
            record["pruned"] + record["skipped"] + record["evaluated"]
            == record["pairs"],
            log,
        )
        require(record["messages"] == 2 * record["cuts"], log)
        return dest, record

    found = None
    for i, size in enumerate([2, 4, 5, 6, 7, 8, 7, 6, 7, 6, 7, 7, 6, 7]):
        width = [1, 64, 65, 129][i % 4] if i < 6 else 9

        def seq(width=width):
            return bytes(rng.choice(b"ACGT") for _ in range(width)) + b"TTTT"

        names = list("abcdefgh"[:size])
        ref = seq()
        data = {j: seq() if i else ref for j in names}
        tree = tuple(names)
        if i % 3:
            pending = names.copy()
            while len(pending) > 1:
                rng.shuffle(pending)
                pending.append((pending.pop(), pending.pop()))
            tree = pending[0]
        src = load_fixture(folder / f"input-{i}.pb", ref, data, [tree])
        t = resolve(tree)
        start = score_tree(t, data, ref)[0]
        prices = [(score_tree(z, data, ref)[0], both) for z, both in menu(t)]
        goal = min([start] + [p for p, _ in prices])
        out, row = quote(src, f"all-{i}", 0)
        require(
            row["best"] == goal == independent(out, data, ref)
            and row["start"] == start <= row["literal"],
            row,
        )
        require(
            row["pairs"] == len(prices)
            and row["skipped"] == 0
            and row["cuts"] == 2 * size - 1,
            row,
        )
        require(row["refinements"] == (size - 2 if len(tree) > 2 else 0), row)
        if (
            found is None
            and goal < start
            and all(both for p, both in prices if p == goal)
        ):
            require(row["both"] == 1, row)
            found = src, goal, row
        out, limited = quote(src, f"bounded-{i}", 1)
        require(
            goal <= limited["best"] == independent(out, data, ref) <= start, limited
        )
        if limited["best"] > goal:
            require(limited["skipped"] > 0, limited)

    require(found is not None, "lost strict two-sided fixture")
    src, goal, row = found
    for tag, work, mem in [
        ("early", 1, 1 << 26),
        ("late", row["work"] - 1, 1 << 26),
        ("low", 10**8, 100),
    ]:
        require("status=limit" in quote(src, tag, 0, work, mem, 2), tag)
    quote(src, "bad", "-1", code=2)
    for k in ("0", "32"):
        out = folder / ("run" + k)
        cmd = [
            binary,
            "joint",
            "--source",
            src,
            "--out",
            out,
            "--shared-grammar",
            "--unguided",
            "--rounds",
            "0",
            "--proof-candidates",
            "0",
            "--proof-work",
            "1000000",
            "--tbr-positions",
            k,
        ]
        invoke(cmd, folder, 2)
        require(not out.exists(), "TBR option without TBR")
        result = subprocess.run(
            [*cmd, "--construct", "tbr", "--construct-passes", "2"],
            capture_output=True,
            timeout=60,
            check=False,
        )
        require(result.returncode in (0, 3), result)
        summary = json.loads((out / "RESULT.json").read_bytes())
        replay(binary, out, summary)
        events = [
            json.loads(line) for line in (out / "LEDGER.jsonl").read_text().splitlines()
        ]
        steps = [e for e in events if e["event"] == "construct"]
        require(
            steps[0]["both"]
            and steps[0]["terminal"] == goal
            and summary["best_checked"]["TOTAL"] <= goal,
            steps,
        )
        require(
            any(e.get("reason") == "construct" and e.get("accepted") for e in events),
            "missing admission",
        )

        steps[0]["evaluated"] += 1
        (out / "LEDGER.jsonl").write_text("".join(json.dumps(e) + "\n" for e in events))
        replay(binary, out, None)

    # Recycle the bank over repeated admissions and compare each move to a cold scan.
    names = list("abcdefghijklmnop")
    data = {n: seq(130) for n in names}
    tree = names[0]
    for n in names[1:]:
        tree = tree, n
    src = load_fixture(folder / "deep.pb", seq(130), data, [tree])

    def buy(tag, *extra):
        root = folder / tag
        cmd = [
            binary,
            "joint",
            "--source",
            src,
            "--out",
            root,
            "--shared-grammar",
            "--unguided",
            "--rounds",
            "1",
            "--online-work",
            "120000000",
            "--online-release",
            "--final-proofs",
            "1000000/3000000",
            "--construct",
            "tbr",
            "--construct-passes",
            "10",
            *extra,
        ]
        if tag == "cold":
            invoke([*cmd, "--construct-retain"], folder, 2)
            require(not root.exists(), "proof before a final-only schedule")
        result = subprocess.run(cmd, capture_output=True, timeout=60, check=False)
        require(result.returncode in (0, 3), result)
        summary = json.loads((root / "RESULT.json").read_bytes())
        replay(binary, root, summary)
        log = root / "LEDGER.jsonl"
        events = [json.loads(e) for e in log.read_text().splitlines()]
        scans = [e for e in events if e["event"] == "construct"]
        require(
            0
            < sum(e["work"] for e in scans)
            == summary["construction_paid"]
            <= summary["online_used"]
            <= 120000000,
            summary,
        )
        return root, scans, events

    _, cold, _ = buy("cold")
    root, warm, events = buy("warm", "--tbr-reuse")
    keys = (
        "literal",
        "terminal",
        "both",
        "cut",
        "first",
        "second",
        "pairs",
        "evaluated",
        "skipped",
        "pruned",
    )
    require(len(warm) >= 4 and warm[0]["reused"] == 0, warm)

    def components(snapshot):
        graph = native(root / snapshot / "witness.pb")
        _, children, ua, _, _ = parse_tree(graph, literal=True)

        def subtree(v):
            if not children[v]:
                return graph.names[v].decode()
            return tuple(subtree(j) for j in children[v])

        def key(t):
            return frozenset(map(key, t)) if isinstance(t, tuple) else t

        shape = resolve(subtree(children[ua][0]))
        return {key(t) for pair in detach(shape, "@") for t in pair}

    retained = set()
    previous = set()
    for i, (a, b) in enumerate(zip(cold, warm, strict=True)):
        require(all(a[k] == b[k] for k in keys), (a, b))
        current = components(b["snapshot"])
        if len(retained) + len(current) - len(names) - 1 > 2 * len(current):
            retained = previous
        require(b["reused"] == len(current & retained), b)
        retained = retained | current
        previous = current
    require(any(b["bank_hits"] for b in warm), "no internal components reused")
    for row, field in (
        (next(e for e in events if e["event"] == "tbr-reserve"), "grant"),
        (warm[1], "reused"),
        (warm[0], "bank_hits"),
    ):
        row[field] += 1
        (root / "LEDGER.jsonl").write_text(
            "".join(json.dumps(e) + "\n" for e in events)
        )
        replay(binary, root, None)
        row[field] -= 1
    _, limited, _ = buy("budget", "--tbr-reuse", "--construct-work", "50000")
    require(len(limited) == 1 and limited[0]["status"] == "limit", limited)
    _, asymmetric, _ = buy("smaller", "--tbr-positions", "1", "--tbr-smaller")
    require(any(r["skipped"] for r in asymmetric), asymmetric)


if __name__ == "__main__":
    with TemporaryDirectory() as tmp:
        run(Path(sys.argv[1]).resolve(), Path(tmp))
