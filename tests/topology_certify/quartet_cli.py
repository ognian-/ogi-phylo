"""Generate a G4 proof and check native quartet certificates over 945 trees."""

import json
import sys
import tempfile
from functools import cache
from hashlib import sha256
from itertools import combinations
from pathlib import Path

from joint_cli import invoke
from joint_cli import replay as replay_joint
from joint_g4 import fixture, run
from repl import binary_shapes, bound, load_fixture, require

# Six named foreground leaves and twelve copies of the reference. These are
# the columns of the G4 construction control in joint_g4.py.
COLUMNS = (
    b"ACCTTC",
    b"CACCAA",
    b"ACCCGT",
    b"CACGTG",
    b"CACGCA",
    b"ACCTAG",
    b"CCACGG",
    b"CCAATT",
    b"ACCCTC",
    b"ACCCAT",
    b"CACGTC",
    b"CACGAC",
    b"CACGGC",
    b"CCACTT",
    b"ACCAGC",
)
PANELS = list(combinations(range(6), 4))
WORK = 3_000_000_000
MEMORY = 256 << 20


def projection(tree):
    clades = []

    def visit(t):
        if isinstance(t, int):
            return 1 << t
        cover = visit(t[0]) | visit(t[1])
        clades.append(cover)
        return cover

    visit(tree)
    for panel in PANELS:
        mask = sum(1 << n for n in panel)
        yield frozenset(a & mask for a in clades if (a & mask).bit_count() > 1)


def total(tree, column):
    def fitch(t):
        if isinstance(t, int):
            return 1 << b"ACGT".index(column[t]), 0
        a, i = fitch(t[0])
        b, j = fitch(t[1])
        return (a & b or a | b), i + j + int(not a & b)

    root, n = fitch(tree)
    return n + int(not root & 1)


def oracle(proof, ranks=tuple(range(6))):
    # Bit positions index the ordered local panel, not the global names.
    # Retain the full singleton floor even when some states are omitted.
    columns = [bytes((c + b"A" * 12)[i] for i in ranks) for c in COLUMNS]
    floors = [len(set(c + b"A")) - 1 for c in COLUMNS]
    blocks = []
    for row in proof.decode().splitlines()[6:]:
        width, *items = map(int, row.split())
        blocks.append([i - 1 for i in items[:width]])
    require(sorted(i for b in blocks for i in b) == list(range(len(COLUMNS))), blocks)
    keys = []
    costs = []
    for tree in binary_shapes(tuple(range(6))):
        keys.append(tuple(projection(tree)))
        per_site = [total(tree, c) for c in columns]
        costs.append(
            [
                max(sum(x[i] for i in block) for x in (per_site, floors))
                for block in blocks
            ]
        )
    base = sum(map(min, zip(*costs)))
    optimum = min(map(sum, costs))
    # With all six variable tips selected, deleting the extra reference
    # leaves and reattaching them at the reference costs zero.
    if sorted(ranks) == list(range(6)):
        require((len(keys), base, optimum) == (945, 44, 48), (len(keys), base, optimum))

    @cache
    def prices(q, a, b):
        values = {}
        for key, row in zip(keys, costs, strict=True):
            s = key[q]
            v = row[a] + (row[b] if a != b else 0)
            values[s] = min(values.get(s, v), v)
        require(len(values) == 15, q)
        baseline = min(row[a] for row in costs)
        if a != b:
            baseline += min(row[b] for row in costs)
        return {s: v - baseline for s, v in values.items()}

    def replay(d, pay, messages):
        remaining = [d] * len(blocks)
        cells = [dict.fromkeys(prices(i, 0, 0), 0) for i in range(len(PANELS))]
        for i, a, b, units in pay:
            require(
                0 <= i < len(cells) and 0 <= a <= b < len(blocks) and units > 0,
                (i, a, b, units),
            )
            for block in {a, b}:
                remaining[block] -= units
                require(remaining[block] >= 0, remaining)
            for s, c in prices(i, a, b).items():
                cells[i][s] += units * c
        for i, j, shape, pos, neg in messages:
            require(0 <= i < j < len(cells) and 0 <= shape < 3, (i, j, shape))
            common = sorted(set(PANELS[i]) & set(PANELS[j]))
            require(len(common) == 3, common)
            pair = list(combinations(common, 2))[shape]
            cherry = sum(1 << t for t in pair)
            keep = sum(1 << t for t in common)
            for q, v in ((i, pos - neg), (j, neg - pos)):
                for s in cells[q]:
                    if any((clade & keep) == cherry for clade in s):
                        cells[q][s] += v
        numerator = sum(min(table.values()) for table in cells)
        return base - ((-numerator) // d)

    return replay


def call(
    binary,
    package,
    target,
    mode=None,
    *,
    tips=6,
    work=WORK,
    memory=MEMORY,
    invalid=False,
    stop="none",
):
    verify = mode is None
    cmd = [
        binary,
        "joint",
        "--verify-quartet" if verify else "--quartet",
        package,
        target,
    ]
    if not verify:
        cmd.extend((str(tips), mode))
    cmd.extend((str(work), str(memory), "60000"))
    old = target.read_bytes() if target.exists() else None
    out = invoke(cmd, package.parent, 2 if invalid else 0)
    require(not list(target.parent.glob(target.name + ".*")), "uncommitted candidate")
    if invalid or verify or stop != "none":
        require(
            target.read_bytes() == old if old is not None else not target.exists(), cmd
        )
    if invalid:
        require("published=1" not in out and "status=verified" not in out, out)
        return
    require(out.startswith("quartet "), out)
    s = bound["fields"](out.split()[1:])
    require(s["work"] <= work and s["peak_bytes"] <= memory and s["stop"] == stop, s)
    require(
        s["work"]
        == sum(s[k + "_work"] for k in ("intake", "discovery", "replay", "write")),
        s,
    )
    if stop != "none":
        require(
            s["status"] == "unresolved" and s["published"] == 0 and "lower" not in s, s
        )
        return s
    require(s["status"] == "verified" and s["published"] == int(not verify), s)
    require(s["prior"] == 46 and s["lower"] == max(s["prior"], s["quartet"]) <= 48, s)
    count = tips.count(",") + 1 if isinstance(tips, str) else tips
    require(s["tips"] == count and s["replay_work"] > 0, s)
    if verify:
        require(s["discovery_work"] == s["write_work"] == 0, s)
    else:
        require(
            s["discovery_work"]
            and s["candidate_bytes"] == s["write_work"] == target.stat().st_size,
            s,
        )
    return s


def import_prior(binary, root, package, valid, checked):
    # This optimum has a different topology from the comb that generated
    # the G4 record, with exactly the same named observations.
    ref = b"A" * len(COLUMNS)
    names = [f"x{i:02}" for i in range(18)]
    leaves = {
        n: bytes(col[i] for col in COLUMNS) if i < 6 else ref
        for i, n in enumerate(names)
    }
    a, b, c, d, e, f = names[:6]
    tree = (a, ((b, (c, d)), (e, f)))
    for leaf in names[6:]:
        tree = tree, leaf
    source = load_fixture(root / "optimum.pb", ref, leaves, [tree])
    extension = package / "quartet.txt"
    extension.write_bytes(valid)
    args = ["--prior-quartet", package]
    out, result, events = run(binary, root, source, "import", *args)
    (prior,) = [e for e in events if e.get("format") == "g4-quartet-v1"]
    require(
        prior["method"] == "shape"
        and prior["reason"] == "prior"
        and prior["quartet_lower"] == checked["quartet"]
        and prior["verify_work"] == checked["work"]
        and prior["dir"] == result["lower_proof"]
        and prior["lower_bound"]
        == result["upper_bound"]
        == result["lower_bound"]
        == 48,
        (prior, result),
    )
    saved = out / prior["dir"] / "quartet.txt"
    require(saved.read_bytes() == valid, saved)
    # Insufficient verification work after the G4 premise alone has
    # succeeded must not admit either part of this combined claim.
    _, capped, _ = run(
        binary,
        root,
        source,
        "capped",
        *args,
        "--proof-work",
        "1",
        "--verify-work",
        str(checked["work"] - 1),
        status="unresolved",
    )
    require(capped["lower_bound"] is None and not capped["proofs"], capped)
    ledger = out / "LEDGER.jsonl"
    records = ledger.read_bytes()
    for field, altered in (
        ("format", "g4-v1"),
        ("method", "coverage"),
        ("reason", "g4"),
        ("version", 2),
        ("lower_bound", 46),
        ("quartet_lower", 47),
    ):
        ledger.write_text(
            "".join(
                json.dumps({**e, field: altered} if e == prior else e) + "\n"
                for e in events
            )
        )
        replay_joint(binary, out, None)
    ledger.write_bytes(records)
    saved.unlink()
    replay_joint(binary, out, None)
    saved.symlink_to(extension)
    replay_joint(binary, out, None)
    saved.unlink()
    saved.write_bytes(valid[:-1])
    replay_joint(binary, out, None)
    saved.write_bytes(valid)
    other = fixture(root, "other.pb", [b"CCCTTC", *COLUMNS[1:]])
    invoke(
        [
            binary,
            "joint",
            "--shared-grammar",
            "--source",
            other,
            "--out",
            root / "mismatch",
            *args,
        ],
        root,
        2,
    )
    extension.write_bytes(valid[:-1])
    invoke(
        [
            binary,
            "joint",
            "--shared-grammar",
            "--source",
            source,
            "--out",
            root / "tampered",
            *args,
        ],
        root,
        2,
    )
    replay_joint(binary, out, result)


def check_table(lines, written, checked, replay):
    n, d, p, m, lower = map(int, lines[0].split())
    for field, value in zip(
        ("tips", "denominator", "payments", "messages", "quartet"),
        (n, d, p, m, lower),
        strict=True,
    ):
        require(written[field] == checked[field] == value, (written, checked))
    rows = [tuple(map(int, line.split())) for line in lines[1:]]
    require(len(rows) == p + m and lower == replay(d, rows[:p], rows[p:]), written)


def named_panels(binary, root, package, proof, canonical):
    # A reordered list changes the meaning of every shape and payment.
    # Exercise a non-prefix subset as well as both orders of the full six.
    pins = canonical.read_text().splitlines()[:3]
    original = canonical.read_bytes().split(b"\n", 3)[-1]
    for tag, ranks in (
        ("identity", (0, 1, 2, 3, 4, 5)),
        ("reversed", (5, 4, 3, 2, 1, 0)),
        ("subset", (17, 0, 1, 2, 3, 4)),
    ):
        dest = root / (tag + ".txt")
        selected = ",".join(map(str, ranks))
        written = call(binary, package, dest, "mixed", tips=selected)
        checked = call(binary, package, dest)
        lines = dest.read_text().splitlines()
        header = [pins[0] + " ranks", *pins[1:], selected.replace(",", " ")]
        require(lines[:4] == header, lines[:4])
        check_table(lines[4:], written, checked, oracle(proof, ranks))
        if tag != "subset":
            require(checked["quartet"] == 48, checked)
        if tag == "identity":
            identity = dest.read_bytes()
            require(identity.split(b"\n", 4)[-1] == original, identity)
        if tag == "reversed":
            (package / "quartet.txt").write_bytes(dest.read_bytes())
            _, imported, _ = run(
                binary,
                root,
                package / "source.pb",
                "rank-import",
                "--prior-quartet",
                package,
                "--proof-work",
                "1",
                status="unresolved",
            )
            require(imported["lower_bound"] == 48, imported)
            (package / "quartet.txt").unlink()
    # At both length boundaries all selected names here are reference
    # copies. Only the original 33-unit singleton floor survives.
    for n in (4, 7):
        selected = ",".join(str(17 - i) for i in range(n))
        dest = root / f"reference-{n}.txt"
        produced = call(binary, package, dest, "mixed", tips=selected)
        verified = call(binary, package, dest, tips=n)
        require(produced["quartet"] == verified["quartet"] == 33, produced)
        require(produced["payments"] == produced["messages"] == 0, produced)
    bad = root / "bad-ranks.txt"
    for arg in (
        "0,1,2",
        "0,1,2,3,4,5,6,7",
        "0,1,2,0",
        "0,1,2,18",
        "0,1,2,-1",
        "0,1,,2,3",
        "0,1,2,3,",
        "0,1,2,18446744073709551616",
    ):
        call(binary, package, bad, "mixed", tips=arg, invalid=True)
    for data in (
        identity.replace(b" ranks", b""),
        identity.replace(b" ranks", b" rank"),
        identity.replace(b"0 1 2 3 4 5\n", b""),
        *(
            identity.replace(b"0 1 2 3 4 5\n", ranks + b"\n", 1)
            for ranks in (
                b"0 1 2 3 4",
                b"0 1 2 3 4 5 6",
                b"0 1 2 3 4 0",
                b"0 1 2 3 4 18",
                b"00 1 2 3 4 5",
                b"0 1 2 3  4 5",
                b"0,1,2,3,4,5",
                # Retaining the old payments while reversing the six names
                # changes the recomputed value, even though the optimum is 48.
                b"5 4 3 2 1 0",
            )
        ),
    ):
        bad.write_bytes(data)
        call(binary, package, bad, invalid=True)


def exercise(binary, root):
    source = fixture(root, "quartet.pb", COLUMNS)
    out, summary, _ = run(
        binary,
        root,
        source,
        "g4",
        "--proof-work",
        "1",
        "--shape-work",
        "30000000",
        status="unresolved",
    )
    package = out / summary["lower_proof"]
    receipt = package / "proof.txt"
    original = receipt.read_bytes()
    pins = [
        "LARCH3-QUARTET-1",
        sha256((package / "source.pb").read_bytes()).hexdigest(),
        sha256(original).hexdigest(),
    ]
    replay = oracle(original)
    for mode in ("single", "plain", "pressure", "loose", "mixed"):
        path = root / (mode + ".txt")
        written = call(binary, package, path, mode)
        checked = call(binary, package, path)
        lines = path.read_text().splitlines()
        require(lines[:3] == pins and len(lines) >= 4, lines[:4])
        check_table(lines[3:], written, checked, replay)

    require(written["quartet"] == 48 and written["payments"] > 0, written)
    named_panels(binary, root, package, original, path)
    call(binary, package, path, "mixed", invalid=True)
    call(binary, package, root / "bad.txt", "invalid", invalid=True)
    for tips in (3, 8):
        call(binary, package, root / "bad.txt", "mixed", tips=tips, invalid=True)
    for mode, data in (("mixed", written), (None, checked)):
        dest = root / "limited.txt" if mode else path
        for work in (1, data["work"] - 1):
            call(binary, package, dest, mode, work=work, stop="work_limit")
        call(binary, package, dest, mode, memory=1, stop="memory_limit")

    def frame(*records):
        return ("\n".join([*pins, *records]) + "\n").encode()

    test = root / "attempt.txt"
    # Distinct pairs can each take half of block 1. Reducing the denominator
    # overdraws it without changing either panel's local minimum.
    half = frame("6 2 2 0 44", "0 0 1 1", "1 1 2 1")
    test.write_bytes(half)
    require(call(binary, package, test)["quartet"] == 44, half)
    # A positive transfer forces half a unit of excess. Reversing it
    # produces a negative minimum. Round once, after summing all panels.
    transfers = ("0 1 1 1", "1 3 3 1")
    for pos, neg, expected in ((1, 0, 45), (0, 1, 44), (0, 3, 43)):
        require(
            replay(2, [(0, 1, 1, 1), (1, 3, 3, 1)], [(0, 1, 2, pos, neg)]) == expected,
            expected,
        )
        test.write_bytes(frame(f"6 2 2 1 {expected}", *transfers, f"0 1 2 {pos} {neg}"))
        require(call(binary, package, test)["quartet"] == expected, expected)
    valid = path.read_bytes()
    for bad in (
        valid[:-1],
        valid + b"\n",
        valid.replace(b"QUARTET-1", b"QUARTET-2", 1),
        *(valid.replace(pin.encode(), b"0" * 64, 1) for pin in pins[1:]),
        half.replace(b"6 2 2", b"6 1 2"),
        half.replace(b"6 2 2", b"06 2 2"),
        frame("6 1 0 0 45"),
        frame("6 0 0 0 44"),
        frame("6 1 1 0 44", "0 8 8 1"),
        frame("6 1 1 0 44", "0 2 1 1"),
        frame("6 1 1 0 44", "0 0 0 0"),
        frame("6 1 1 0 44", "15 0 0 1"),
        frame("6 1 1 0 44", "0 0 0 18446744073709551616"),
        frame("6 2 2 1 45", *transfers, "0 1 2 0 1"),
        # Panels 0 and 14 share just two tips, insufficient to restrict a triple.
        *(
            frame("6 2 0 1 44", edge)
            for edge in (
                "0 14 0 1 0",
                "1 0 0 1 0",
                "0 0 0 1 0",
                "0 15 0 1 0",
                "0 1 3 1 0",
            )
        ),
    ):
        test.write_bytes(bad)
        call(binary, package, test, invalid=True)
    # Even a new matching checksum cannot legitimize an altered G4 premise.
    try:
        changed = original.replace(b"48 47 46", b"48 47 47", 1)
        require(original != changed, "missing shape cell")
        receipt.write_bytes(changed)
        test.write_bytes(
            valid.replace(pins[2].encode(), sha256(changed).hexdigest().encode())
        )
        call(binary, package, test, invalid=True)
        call(binary, package, root / "bad.txt", "mixed", invalid=True)
    finally:
        receipt.write_bytes(original)
    call(binary, package, path)
    import_prior(binary, root, package, valid, checked)
    replay_joint(binary, out, None)
    (package / "quartet.txt").unlink()
    replay_joint(binary, out, summary)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as folder:
        exercise(Path(sys.argv[1]).resolve(strict=True), Path(folder))
