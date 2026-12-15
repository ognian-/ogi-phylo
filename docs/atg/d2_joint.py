"""Fresh founders for a matched native contact search and proof comparison."""

import argparse
import csv
import hashlib
import json
import random
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "tests" / "topology_certify"))
from repl import binary_shapes, load_fixture, require, score_tree

ARMS = ("signed", "random", "pilot", "contraction", "spectral", "signed64")
NAMES = tuple(f"x{i:02}" for i in range(18))
SEED = 0xD20371


def draw(case):
    """Two incidence models, two starting-tree distributions, no answer filter."""
    randomizer = random.Random(SEED + case)
    n = 7
    cols = []
    for _ in range(randomizer.choice((12, 16, 20))):
        if case % 2:
            # Competing two-state clades with occasional multistate sites.
            pattern = bytearray(b"A" * n)
            for i in randomizer.sample(range(n), randomizer.randint(2, 5)):
                pattern[i] = 67
            if randomizer.random() < 0.25:
                pattern[randomizer.randrange(n)] = 71
        else:
            pattern = bytearray(randomizer.choices(b"ACGT", weights=(4, 4, 1, 1), k=n))
        cols.append(pattern)
    ref = b"A" * len(cols)
    leaves = dict.fromkeys(NAMES, ref)
    for i, name in enumerate(NAMES[:n]):
        leaves[name] = bytes(c[i] for c in cols)
    forest = list(NAMES[:n])
    if case % 4 < 2:
        while len(forest) > 1:
            a = forest.pop(randomizer.randrange(len(forest)))
            b = forest.pop(randomizer.randrange(len(forest)))
            forest.append((a, b))
        tree = forest[0]
    else:
        tree = forest[0]
        for name in forest[1:]:
            tree = tree, name
    for name in NAMES[n:]:
        tree = tree, name
    return ref, leaves, tree


def optimum(ref, leaves):
    # Removing reference copies cannot increase a minimum. Reattach at
    # the fixed reference at zero extra cost. Enumerate the 10,395 rooted
    # trees on the other seven names with bit-parallel binary Fitch.
    active = (1 << len(ref)) - 1
    masks = {
        name: tuple(sum(1 << i for i, c in enumerate(word) if c == b) for b in b"ACGT")
        for name, word in leaves.items()
    }

    def inside(tree):
        if isinstance(tree, str):
            return masks[tree], 0
        a, x = inside(tree[0])
        b, y = inside(tree[1])
        common = tuple(s & t for s, t in zip(a, b))
        different = active ^ (common[0] | common[1] | common[2] | common[3])
        return tuple(
            z | (different & (s | t)) for z, s, t in zip(common, a, b)
        ), x + y + different.bit_count()

    def total(tree):
        row, baseline = inside(tree)
        return baseline + (active ^ row[0]).bit_count()

    tree = min(binary_shapes(NAMES[:7]), key=total)
    score = total(tree)
    require(score_tree(tree, leaves, ref)[0] == score, tree)
    return score


def pin(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def generate(root, count):
    root.mkdir()
    with (root / "founders.tsv").open("x") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(["case", "sites", "founder", "optimum", "sha256"])
        for case in range(count):
            ref, leaves, tree = draw(case)
            folder = root / f"{case:03}"
            folder.mkdir()
            path = load_fixture(folder / "founder.pb", ref, leaves, [tree])
            writer.writerow(
                (
                    case,
                    len(ref),
                    score_tree(tree, leaves, ref)[0],
                    optimum(ref, leaves),
                    pin(path),
                )
            )
            stream.flush()


def compare(args):
    with (args.root / "founders.tsv").open() as stream:
        cases = list(csv.DictReader(stream, delimiter="\t"))
    checker = REPO / "tools/larch3_joint_replay.py"
    protocol = {
        "seed": SEED,
        "arms": ARMS,
        "script": pin(Path(__file__)),
        "binary": pin(args.exe),
        "checker": pin(checker),
        "inputs": pin(args.root / "founders.tsv"),
    }
    (args.root / "protocol.json").open("x").write(json.dumps(protocol, indent=2) + "\n")

    def search(pair):
        case, tag = pair
        folder = args.root / f"{int(case['case']):03}"
        run = folder / tag
        source = folder / "founder.pb"
        require(pin(source) == case["sha256"], source)
        order, prices = ("signed", 64) if tag == "signed64" else (tag, 9)
        command = [
            args.exe,
            "joint",
            "--shared-grammar",
            "--source",
            source,
            "--out",
            run,
            "--proof-candidates",
            "0",
            "--rounds",
            "2",
            "--slice-jobs",
            "1",
            "--seconds",
            "80",
            "--search-seconds",
            "20",
            "--memory-mib",
            "2048",
            "--contacts",
            "4",
            "--shape-work",
            "100000000",
            "--bundle-pricing",
            "check",
            "--persistent-mib",
            "8",
            "--bundle-trials",
            str(prices),
            "--bundle-order",
            order,
        ]
        proc = subprocess.run(command, check=False, capture_output=True, timeout=100)
        require(proc.returncode in (0, 3), (command, proc.stderr))
        proof = subprocess.check_output(
            [sys.executable, "-B", checker, run, "--larch3", args.exe], timeout=100
        )
        (run / "replay.json").write_bytes(proof)
        verified = json.loads(proof)
        events = [
            json.loads(row) for row in (run / "LEDGER.jsonl").read_text().splitlines()
        ]
        requests = [r for r in events if r["event"] == "request"]
        require(all(not r["bank_fallbacks"] for r in requests), run)
        lo, hi = verified["lower_bound"], verified["upper_bound"]
        tree = verified["best_checked"]["TOTAL"]
        truth = int(case["optimum"])
        require(lo <= truth <= tree, run)
        if hi is not None:
            require(truth <= hi <= tree, run)
        first = requests[0] if requests else {}
        first_price = first["total"] if first.get("verified") else None
        first_detail = run / "request-000000.json"
        if first_detail.exists():
            detail = json.loads(first_detail.read_bytes())
            require(detail["input_total"] == int(case["founder"]), run)
        return {
            "case": int(case["case"]),
            "arm": tag,
            "lo": lo,
            "hi": hi,
            "tree": tree,
            "gap": (tree if hi is None else hi) - lo,
            "closed": int(verified["globally_optimal"]),
            "first": first_price,
            "gain": max(0, int(case["founder"]) - first_price)
            if first_price is not None
            else 0,
            "first_work": first.get("work", 0),
            "first_trials": first.get("trials", 0),
            "terms": first.get("positive_triples", 0),
            "pilot_work": first.get("pilot_work", 0),
            "requests": len(requests),
            "hits": sum(r["persistent_hits"] for r in requests),
            "proofs": verified["proofs"],
        }

    jobs = [
        (case, ARMS[(i + j) % len(ARMS)])
        for i, case in enumerate(cases)
        for j in range(len(ARMS))
    ]
    with (
        (args.root / "scores.tsv").open("x") as stream,
        ThreadPoolExecutor(args.jobs) as pool,
    ):
        for i, record in enumerate(pool.map(search, jobs)):
            if not i:
                writer = csv.DictWriter(
                    stream, fieldnames=list(record), delimiter="\t", lineterminator="\n"
                )
                writer.writeheader()
            writer.writerow(record)
            if i % 30 == 29:
                stream.flush()
                print(i + 1, flush=True)


def summarize(root):
    with (root / "scores.tsv").open() as stream:
        data = {
            (int(row["case"]), row["arm"]): row
            for row in csv.DictReader(stream, delimiter="\t")
        }
    require(len(data) % len(ARMS) == 0, "partial panel")
    count = len(data) // len(ARMS)
    menus = {}
    for i in range(count):
        union = {}
        context = set()
        for arm in ARMS:
            path = root / f"{i:03}" / arm / "request-000000.json"
            if not path.exists():
                continue
            trace = json.loads(path.read_bytes())
            context.add(
                tuple(
                    trace[x]
                    for x in ("literal_sha256", "source_structure_sha256", "cutoff")
                )
            )
            q = trace["bundles"]
            menu = {}
            for entry in q["prices"]:
                key = tuple(entry["ids"])
                price = entry["total"], entry["ua"]
                require(union.setdefault(key, price) == price, (path, key, price))
                menu[key] = price
            if q["winner"] is not None:
                key = tuple(q["prices"][q["winner"]]["ids"])
                menus[i, arm] = (key, menu)
        require(len(context) <= 1, i)
    print(
        "arm closed gap strict_first first_gain first_trials first_work reuses receipts"
    )
    for a in ARMS:
        rows = [data[i, a] for i in range(count)]

        def col(key, rows=rows):
            return sum(int(r[key]) for r in rows)

        print(
            a,
            col("closed"),
            col("gap"),
            sum(int(r["gain"]) > 0 for r in rows),
            col("gain"),
            col("first_trials"),
            col("first_work"),
            sum(int(r["hits"]) > 0 for r in rows),
            col("proofs"),
        )
    for ref in ARMS:
        if ref == "spectral":
            continue

        def delta(i, k, ref=ref):
            return int(data[i, "spectral"][k]) - int(data[i, ref][k])

        def wins(sign, k):
            return sum(sign * delta(i, k) > 0 for i in range(count))

        def exclusive(i, a, b):
            return (
                int(data[i, a]["gain"]) > int(data[i, b]["gain"])
                and (i, a) in menus
                and menus[i, a][0] not in menus.get((i, b), (None, {}))[1]
            )

        print(
            "spectral vs",
            ref,
            "better/worse gain",
            wins(1, "gain"),
            wins(-1, "gain"),
            "gap",
            wins(-1, "gap"),
            wins(1, "gap"),
            "exclusive",
            [i for i in range(count) if exclusive(i, "spectral", ref)],
            [i for i in range(count) if exclusive(i, ref, "spectral")],
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--cases", type=int, default=160)
    cli.add_argument("--jobs", type=int, default=4)
    cli.add_argument("--exe", type=Path)
    cli.add_argument("--stage", choices=("generate", "run", "summarize"), required=True)
    opt = cli.parse_args()
    if opt.stage == "generate":
        generate(opt.root, opt.cases)
    elif opt.stage == "run":
        compare(opt)
    else:
        summarize(opt.root)
