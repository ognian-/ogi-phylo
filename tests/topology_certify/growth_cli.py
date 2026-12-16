"""Public all-terminal growth, seed, metering and full-source debit checks."""

import subprocess
import sys
import tempfile
from pathlib import Path

from counter_cli import POINTS, VALID, run
from repl import bound, load_fixture, require
from shape_cli import conflict_triangles
from shell_replay import invoke, verify


def options(passes, width, starts, seed):
    return ("--growth", *map(str, (passes, width, starts, seed)), *POINTS)


def check_records(raw, words):
    lines = raw.splitlines()
    n = sum(map(int, lines[0].split()[-2:]))
    seen = set()
    for i, rec in enumerate(lines[n + 1 :]):
        if not rec.startswith("P 5 "):
            continue
        _, _, debit, count, *labels = rec.split()
        columns = tuple(int(j) - 1 for j in labels[::2])
        require(
            len(columns) == int(count) and sorted(set(columns)) == list(columns), rec
        )
        require(set(labels[1::2]) == {"1"} and columns not in seen, rec)
        seen.add(columns)
        cells = {tuple(word[j] for j in columns) for word in words}
        floor = sum(len({word[j] for word in words}) - 1 for j in columns)
        require(len(cells) - 1 - floor == int(debit) > 0, rec)
        require(
            lines[i + 1].split()
            == [
                "R",
                debit,
                "1",
                count,
                *(part for j in columns for part in (str(j), "1")),
            ],
            rec,
        )
    return seen


def small(binary, owner):
    conflict_triangles(binary, owner)
    (owner / "points.txt").write_bytes(VALID)
    for args in (
        (0, 3, 12, 0),
        (129, 3, 12, 0),
        (1, 1, 1, 0),
        (1, 33, 1, 0),
        (1, 2, 0, 0),
        (1, 2, 65537, 0),
        (1, 2, 1, -1),
        (1, 2, 1, 2**64),
    ):
        run(
            binary,
            owner,
            "bad.txt",
            bank_out="bad.bank",
            rounds=0,
            invalid=True,
            points=options(*args),
        )
    require(not (owner / "bad.bank").exists(), "invalid bank")
    opts = options(3, 6, 12, 0)

    def trial(tag):
        return run(
            binary, owner, tag + ".txt", bank_out=tag + ".bank", rounds=0, points=opts
        )

    result = trial("tree")
    repeat = trial("repeat")
    require(result == repeat and result["growth_scans"] > 0, result)
    require(0 < result["growth_work"] <= result["discovery_work"], result)
    require(
        result["growth_starts"]
        == result["growth_patterns"]
        == 12 * result["growth_scans"],
        result,
    )
    require(
        result["growth_starts"]
        >= result["growth_offered"]
        >= result["growth_kept"]
        > 0,
        result,
    )
    bank = (owner / "tree.bank").read_text()
    require(bank == (owner / "repeat.bank").read_text(), "unstable proposals")
    words = [b"A" * 12] + [
        b"A" * (3 * i) + block + b"A" * (9 - 3 * i)
        for i in range(4)
        for block in (b"CCA", b"CAC", b"ACC")
    ]
    seen = check_records(bank, words)
    require(len(seen) == result["growth_kept"], seen)
    for passes, cap in ((0, 1), (17, 1), (1, 0), (1, 65537)):
        run(
            binary,
            owner,
            "bad.txt",
            bank_out="bad.bank",
            rounds=0,
            invalid=True,
            points=("--exchange-growth", str(passes), str(cap), *POINTS),
        )

    # A one-pass prefix leaves useful substitutions for the second fit.
    prefix = run(
        binary,
        owner,
        "prefix.txt",
        bank_out="prefix.bank",
        rounds=0,
        points=options(1, 4, 8, 0),
    )
    initial = check_records((owner / "prefix.bank").read_text(), words)

    def exchange(tag, limit):
        return run(
            binary,
            owner,
            tag + ".txt",
            bank_in="prefix.bank",
            bank_out=tag + ".bank",
            rounds=0,
            points=("--exchange-growth", "1", str(limit), *POINTS),
        )

    for label, limit in (("cap", 1), ("all", 65536)):
        s = exchange(label, limit)
        require(
            s["exchange_scans"] == 1
            and s["exchange_starts"] > 0
            and s["exchange_patterns"] > 0,
            s,
        )
        require(0 < s["exchange_work"] <= s["discovery_work"], s)
        require(0 < s["exchange_kept"] == s["exchange_offered"] <= limit, s)
        extra = check_records((owner / (label + ".bank")).read_text(), words)
        require(initial <= extra and len(extra - initial) == s["exchange_kept"], s)
        if limit == 1:
            capped = extra
        else:
            require(capped < extra and s["lower"] > prefix["lower"], s)
    limited = run(
        binary,
        owner,
        "bounded.txt",
        bank_out="bounded.bank",
        rounds=0,
        points=options(1, 2, 2, 2**64 - 1),
    )
    require(limited["growth_starts"] == 2, limited)
    require(
        all(
            len(row) == 2
            for row in check_records((owner / "bounded.bank").read_text(), words)
        ),
        limited,
    )
    run(
        binary,
        owner,
        "stop.txt",
        bank_out="stop.bank",
        rounds=0,
        points=opts,
        work=1,
        stop="work_limit",
    )
    run(
        binary,
        owner,
        "stop.txt",
        bank_out="stop.bank",
        rounds=0,
        points=opts,
        memory=1,
        stop="memory_limit",
    )
    run(
        binary,
        owner,
        "resume.txt",
        bank_in="tree.bank",
        bank_out="continued.bank",
        rounds=0,
        points=options(2, 3, 12, 19),
    )

    # An expensive but valid integer assignment receives a separate growth
    # scan. With all entries zero it becomes stale and only the LP is used.
    for tag, price in (("live", 100), ("stale", 0)):
        (owner / "points.txt").write_text(
            "POINTS2 1 30\n" + f"{price} " * 12 + "0 " * 18 + "\n"
        )
        v = run(
            binary,
            owner,
            tag + ".txt",
            bank_out=tag + ".bank",
            rounds=0,
            points=options(1, 6, 12, 0),
        )
        require(v["point_initial"] == int(price != 0), v)
        require(v["growth_starts"] == v["growth_patterns"] == (24 if price else 12), v)
        require(0 < v["growth_work"] <= v["discovery_work"], v)
        check_records((owner / (tag + ".bank")).read_text(), words)


def large(binary, owner):
    # All variable observations are beyond the first 128 sorted tips.
    # Columns 1 and 13 are equivalent under a rename of C to G.
    ref = b"A" * 13
    leaves = {f"t{i:03d}": ref for i in range(128)}
    for k in range(12):
        i = k // 3
        word = b"A" * (3 * i) + (b"CCA", b"CAC", b"ACC")[k % 3] + b"A" * (9 - 3 * i)
        leaves[f"t{k + 128:03d}"] = word + (b"A" if word[:1] == b"A" else b"G")
    load_fixture(owner / "source.pb", ref, leaves, [tuple(leaves)])
    invoke(binary, owner, "certify", "topology_certify(S,200000,67108864,10000)")
    (owner / "points.txt").write_text("POINTS1 1 13\n" + "0 " * 13 + "\n")
    args = [
        str(binary),
        "joint",
        "--widen-counter",
        "source.pb",
        "certify.stdout",
        "result.txt",
        "6",
        "20000",
        "0",
        "100000000",
        "67108864",
        "10000",
        "--bank-out",
        "raw.bank",
        *options(1, 6, 64, 17),
    ]
    raw = subprocess.run(
        args, cwd=owner, capture_output=True, text=True, timeout=60, check=True
    )
    stats = bound["fields"](raw.stdout.split()[1:])
    require(
        stats["growth_scans"] == 1
        and stats["growth_starts"] == stats["growth_patterns"] == 12,
        stats,
    )
    seen = check_records((owner / "raw.bank").read_text(), [ref, *leaves.values()])
    require(
        len(seen) == stats["growth_kept"] and not any(0 in s and 12 in s for s in seen),
        stats,
    )
    if stats["published"]:
        verify(binary, owner, proof="result.txt")


if __name__ == "__main__":
    exe = Path(sys.argv[1]).resolve(strict=True)
    for check in (small, large):
        with tempfile.TemporaryDirectory() as work:
            check(exe, Path(work))
