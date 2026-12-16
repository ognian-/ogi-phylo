"""Reprice emitted paths by Sankoff and compare full strict NNI neighborhoods."""

import argparse
import csv
import hashlib
import json
import random
import shlex
import subprocess
from concurrent.futures import ProcessPoolExecutor
from functools import cache
from pathlib import Path
from tempfile import NamedTemporaryFile

import phase_refine as ref
import phase_temporal_batch as batch
from directed_geometry import check

ROOT = Path(__file__).resolve().parents[2]
POLICIES = ("ordered", "lookahead", "wide")
FIELDS = [
    "start",
    "sixth",
    "terminal",
    "low",
    "high",
    "sum",
    "ties",
    "offers",
    "second_offers",
    "selected",
    "count",
    "escalated",
    "hits",
    "misses",
    "work",
]


def compile_driver(build, run):
    source = next(
        item
        for item in json.loads((build / "compile_commands.json").read_bytes())
        if item["file"].endswith("larch3_joint_temporal.cpp")
    )
    cmd = shlex.split(source["command"])
    subprocess.run(
        [
            *cmd[: cmd.index("-o")],
            "-Werror",
            str(Path(__file__).with_suffix(".cpp")),
            str(ROOT / "src/larch3_joint_temporal.cpp"),
            "-o",
            run,
            "-Wl,--gc-sections",
            "-nodefaultlibs",
            build / "libogi/common/libogi_io.a",
            build / "libogi/common/libogi_memory.a",
            "-lgcc",
            "-lc",
        ],
        check=True,
        cwd=ROOT,
    )


def rooted(row, n):
    check(len(row) == 2 * (n - 1), "bad tree length")
    trees = [str(i) for i in range(n)]
    seen = set()
    for a, b in zip(row[::2], row[1::2], strict=True):
        check(
            0 <= a < len(trees)
            and 0 <= b < len(trees)
            and a != b
            and a not in seen
            and b not in seen,
            "bad subtree",
        )
        trees.append((trees[a], trees[b]))
        seen.update((a, b))
    return trees


def replace(t, parent, change):
    if t == parent:
        return change
    if isinstance(t, str):
        return t
    return tuple(replace(u, parent, change) for u in t)


def applied(before, after, move, score):
    parent, stay, swap, sibling, debit, gain = move
    carrier = before[parent]
    a, b, c = before[stay], before[swap], before[sibling]
    check(
        carrier in (((a, b), c), ((b, a), c), (c, (a, b)), (c, (b, a))), "wrong group"
    )
    t = before[-1]
    check(replace(t, carrier, (a, (b, c))) == after[-1], "wrong rotation")
    star = replace(t, carrier, (a, b, c))
    check(
        score(star) - score(t) == debit
        and score(t) - score(after[-1]) == gain
        and gain > 0,
        "incorrect debit or gain",
    )


def neighbors(tree):
    """Preorder with the left grandchild joining the sibling first."""
    if isinstance(tree, str):
        return
    l, r = tree
    for group, c in ((l, r), (r, l)):
        if not isinstance(group, str):
            a, b = group
            yield b, (a, c)
            yield a, (b, c)
    for t in neighbors(l):
        yield t, r
    for t in neighbors(r):
        yield l, t


def strict(start, after, final, price, score):
    immediate = [t for t in neighbors(start) if score(t) < score(start)]
    check(len(immediate) == price["offers"], "strict menu")
    if not immediate:
        check(start == after == final and not price["ties"], "strict stop")
        return
    check(
        sum(score(u) == min(map(score, immediate)) for u in immediate) == price["ties"],
        "strict ties",
    )
    ends = []
    for t in immediate:
        options = [u for u in neighbors(t) if score(u) < score(t)]
        last = min(options, key=score, default=t)
        ends.append((score(last), last, len(options)))
    best = min(range(len(ends)), key=lambda i: ends[i][0])
    check(
        after == immediate[best] and final == ends[best][1],
        "strict optimum or ordered tie",
    )
    check(
        price["selected"] == best and ends[best][2] == price["second_offers"],
        "strict reply",
    )
    costs = [r[0] for r in ends]
    check(
        (min(costs), max(costs), sum(costs))
        == (price["low"], price["high"], price["sum"]),
        "wrong strict range",
    )


def check_path(line, before, score, policy, q):
    tokens = list(map(int, line.split()))
    r = dict(zip(FIELDS, tokens[:15], strict=True))
    moves = tokens[15:21], tokens[21:27]
    n = (len(before) + 1) // 2
    split = 27 + 2 * (n - 1)
    first, final = rooted(tokens[27:split], n), rooted(tokens[split:], n)
    check(
        [score(t[-1]) for t in (before, first, final)]
        == [r["start"], r["sixth"], r["terminal"]],
        "independent score",
    )
    changed = iter(moves)
    count = 0
    for a, b in ((before, first), (first, final)):
        if a[-1] != b[-1]:
            applied(a, b, next(changed), score)
            count += 1
    check(count == r["count"] and all(not any(x) for x in changed), "unused move")
    check(r["escalated"] == int(before[-1] == first[-1] != final[-1]), "fallback")
    if policy == "wide":
        strict(before[-1], first[-1], final[-1], r, score)
    else:
        for field in ("start", "sixth", "low", "high", "sum", "ties", "offers"):
            check(r[field] == q[field], "forecast inconsistency " + field)
        expected = q["terminal"] if policy == "ordered" else q["low"]
        check(r["terminal"] == expected, "incorrect price for selected policy")
    return r


def evaluate(job):
    run, engine, label, raw, deeper = job
    lines = raw.decode().splitlines()
    _, n, _, total = lines[0].split()
    n, total = int(n), int(total)
    x = {
        "reference": lines[1],
        "leaves": {str(i): row for i, row in enumerate(lines[2 : n + 2])},
    }
    score = cache(ref.score_function(x))
    inputs = [rooted(list(map(int, v.split())), n) for v in lines[n + 2 :]]
    check(len(inputs) == total, "bad batch")
    with NamedTemporaryFile() as reg:
        reg.write(raw)
        reg.flush()
        q = (
            subprocess.check_output(
                [
                    engine,
                    "joint",
                    "--forecast",
                    reg.name,
                    *(["--deeper"] if deeper else []),
                ]
            )
            .decode()
            .splitlines()
        )
    q = [
        {a: int(b) for a, b in (field.split("=") for field in row.split()[1:])}
        for row in q[:-1]
    ]
    rows = [
        {"case": label, "index": i, "start": score(t[-1])} for i, t in enumerate(inputs)
    ]
    charges = []
    for i, policy in enumerate(POLICIES):
        output = subprocess.check_output([run, str(i), str(int(deeper))], input=raw)
        lines = output.decode().splitlines()
        work, peak = map(int, lines.pop().split())
        for line, tree, row, price in zip(lines, inputs, rows, q, strict=True):
            result = check_path(line, tree, score, policy, price)
            row.update({policy + "_" + k: v for k, v in result.items() if k != "start"})
        charges.append(
            {
                "case": label,
                "policy": policy,
                "trees": total,
                "work": work,
                "peak": peak,
                "input": hashlib.sha256(raw).hexdigest(),
                "output": hashlib.sha256(output).hexdigest(),
            }
        )
    return rows, charges


def cases(archive):
    star, trees, _ = ref.universe()
    both = trees + [ref.mirror(t) for t in trees]
    rng = random.Random(ref.SEED)
    for basis in ("AC", "ACGT", ref.ALPHABET[1:]):
        for n in (13, 31, 65, 129):

            def seq(basis=basis, n=n):
                return "".join(rng.choices(basis, k=n))

            x = {"reference": seq(), "leaves": {k: seq() for k in star}}
            yield f"stars/{basis}/{n}", batch.encode(x, both), True
    folder = archive / "temporal/batches"
    files = json.loads((folder / "manifest.json").read_bytes())["files"]
    for file, sha in sorted(files.items()):
        if file.endswith(".txt"):
            raw = (folder / file).read_bytes()
            check(hashlib.sha256(raw).hexdigest() == sha, "changed historical batch")
            yield file[:-4], raw, False


def table(path, rows, verify):
    import io

    buf = io.StringIO()
    w = csv.DictWriter(buf, fieldnames=rows[0], delimiter="\t", lineterminator="\n")
    w.writeheader()
    w.writerows(rows)
    text = buf.getvalue()
    if verify:
        check(path.read_text() == text, "changed " + str(path))
    else:
        with path.open("x") as f:
            f.write(text)


def run(args):
    q = args.archive.resolve()
    folder = q / "temporal"
    folder.mkdir(exist_ok=True)
    executable = folder / "run"
    if not args.check:
        compile_driver(args.build.resolve(), executable)
    jobs = [
        (executable, args.executable.resolve(), *case)
        for case in cases(q.parent / "atg-directed.LnrCh2No")
    ]
    rows, charges = [], []
    with ProcessPoolExecutor(max_workers=args.workers) as pool:
        for i, (new, work) in enumerate(pool.map(evaluate, jobs)):
            rows.extend(new)
            charges.extend(work)
            if i < 12 or i % 16 == 0:
                print(i, len(rows), flush=True)
    check(
        len(rows) == 22680 + 2539 and len(charges) == 3 * (12 + 272), "changed roster"
    )
    table(folder / "words.tsv", rows, args.check)
    table(folder / "calls.tsv", charges, args.check)
    print("verified", len(rows), len(charges))


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    cli.add_argument("archive", type=Path)
    cli.add_argument("executable", type=Path)
    cli.add_argument("--build", type=Path, default=Path("/tmp/larch-ab/public"))
    cli.add_argument("--workers", type=int, default=2)
    cli.add_argument("--check", action="store_true")
    run(cli.parse_args())
