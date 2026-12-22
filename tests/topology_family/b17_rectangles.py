"""Reproduce B17 and independently check the complete emitted language.

python3 -B tests/topology_family/b17_rectangles.py LARCH3 NEW_WORK_DIR A16_RESULT_ROOT
"""

import csv
import json
import subprocess
import sys
from array import array
from collections import Counter
from hashlib import sha256
from itertools import product
from pathlib import Path
from b17_rank import bounds

OPTIONS = {"single": ("--singleton-boxes",), "grouped": (), "shared": ("--shared-sides",)}


def digest(path):
    h = sha256()
    with path.open("rb") as stream:
        while part := stream.read(1024 * 1024):
            h.update(part)
    return h.hexdigest()


def read(path):
    return json.loads(path.read_bytes())


def rows(path):
    with path.open("rb") as stream:
        header = next(stream)
        assert header in (b"state\tmask\tnamed_count\tchildren\n", b"state\tmask\tnamed_count\trectangles\n",
                          b"state\tmask\tnamed_count\tfactor_pairs\n")
        for line in stream:
            fields, body = line.rstrip(b"\n").rsplit(b"\t", 1)
            yield fields, body


def audit(grammar, work):
    """Check all rectangle preimages, then price support using raw pairs only."""
    saved = read(work / "grouped/RESULT.json")
    assert digest(grammar) == saved["grammar_sha256"]
    offsets, pairs = array("Q", [0]), array("Q")
    masks, inside = [], []
    source = rows(grammar)
    grouped = rows(work / "grouped/rectangles.tsv")
    singles = rows(work / "single/rectangles.tsv")
    rectangles = entries = 0
    for (fields, raw), (f, body), (g, control) in zip(source, grouped, singles, strict=True):
        assert fields == f == g and raw.replace(b",", b";") == control
        serial, label, expected = fields.split(b"\t")
        assert int(serial) == len(masks)
        m = int(label, 16)
        masks.append(m)
        if raw == b"-":
            assert body == raw and m.bit_count() == 1
            total = 1
        else:
            original = [tuple(map(int, token.split(b"/"))) for token in raw.split(b",")]
            remaining = set(original)
            assert len(remaining) == len(original)
            total = 0
            for x, y in original:
                assert 0 <= x < y < len(inside) and not masks[x] & masks[y] and masks[x] | masks[y] == m
                total += inside[x] * inside[y]
                pairs.append((x << 32) | y)
            for block in body.split(b";"):
                left, right = (list(map(int, ids.split(b","))) for ids in block.split(b"/"))
                entries += len(left) + len(right)
                rectangles += 1
                for a in left:
                    for b in right:
                        # Failure here detects a duplicate or forbidden cross.
                        remaining.remove((a, b))
            assert not remaining
        assert total == int(expected)
        inside.append(total)
        offsets.append(len(pairs))
    assert (len(inside), len(pairs), rectangles, entries) == tuple(
        saved[k] for k in ("states", "rules", "rectangles", "child_entries"))
    print("verified all", len(pairs), "pairs", flush=True)
    full = (1 << saved["leaves"]) - 1
    outside = [int(m == full) for m in masks]
    roots = sum(outside)
    total = sum(inside[-roots:])
    assert roots == saved["roots"] and str(total) == saved["named_count"]
    support = Counter()
    for i in reversed(range(len(inside))):
        context = outside[i]
        assert context > 0
        if offsets[i] != offsets[i + 1] and masks[i] != full:
            support[masks[i]] += context * inside[i]
        # Independent propagation uses the original uncompressed grammar.
        for j in range(offsets[i], offsets[i + 1]):
            x, y = pairs[j] >> 32, pairs[j] & 0xFFFFFFFF
            outside[x] += context * inside[y]
            outside[y] += context * inside[x]
    assert len(support) == saved["support_rows"]
    result = work / "grouped/rectangles-support.tsv"
    with result.open("rb") as stream:
        for m, n in sorted(support.items()):
            assert 0 < n <= total and next(stream) == f"{m:x}\t{n}\n".encode()
        assert stream.read() == b""
    pin = digest(result)
    assert pin == digest(work / "single/rectangles-support.tsv")
    with (work / "audit.tsv").open("w") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(["grammar_sha256", "states", "rules", "roots", "named_count", "support_rows",
                         "support_sha256"])
        writer.writerow([saved["grammar_sha256"], len(inside), len(pairs), roots, total, len(support), pin])
    print("verified", len(support), "proper-clade numerators", flush=True)


def shared(work):
    """Decode every factor. Recheck full pair equality if orientation differs."""
    saved = read(work / "shared/RESULT.json")
    first = saved["states"]
    groups = []
    with (work / "shared/rectangle-factors.tsv").open("rb") as stream:
        assert next(stream) == b"factor\tstates\n"
        for line in stream:
            factor, ids = line.strip().split(b"\t")
            assert int(factor) == first + len(groups)
            group = tuple(sorted(map(int, ids.split(b","))))
            assert len(group) > 1 and len(group) == len(set(group)) and 0 <= group[0] <= group[-1] < first
            groups.append(group)
    assert len(groups) == len(set(groups)) == saved["factors"]
    assert sum(map(len, groups)) == saved["factor_members"]
    original = rows(work / "grouped/rectangles.tsv")
    encoded = rows(work / "shared/rectangles.tsv")
    used = set()
    products = 0
    changes = []
    for (fields, body), (f, codes) in zip(original, encoded, strict=True):
        assert fields == f
        if body == b"-":
            assert codes == b"-"
            continue
        explicit = []
        decoded = []
        for token in codes.split(b";"):
            block = []
            for k in map(int, token.split(b"/")):
                if k >= first:
                    used.add(k)
                block.append((k,) if k < first else groups[k - first])
            assert len(block) == 2
            decoded.append(block)
        products += len(decoded)
        for rect in body.split(b";"):
            explicit.append([tuple(sorted(map(int, side.split(b",")))) for side in rect.split(b"/")])
        if explicit != decoded:
            remaining = {pair for block in explicit for pair in product(*block)}
            for block in decoded:
                for pair in product(*block):
                    remaining.remove(pair)
            assert not remaining
            differences = [(block, 1) for block in explicit if block not in decoded]
            differences.extend((block, -1) for block in decoded if block not in explicit)
            changes.append((fields.split(b"\t")[0].decode(),
                            sum(d == 1 for _, d in differences), sum(d == -1 for _, d in differences),
                            sum(len(a) + len(b) for (a, b), d in differences if d == 1),
                            sum(len(a) + len(b) for (a, b), d in differences if d == -1)))
    assert len(used) == len(groups)
    assert products == saved["rectangles"]
    assert digest(work / "shared/rectangles-support.tsv") == digest(work / "grouped/rectangles-support.tsv")
    with (work / "orientation.tsv").open("w") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(["state", "explicit_products", "shared_products", "explicit_ids", "shared_ids"])
        writer.writerows(changes)
    print("verified", len(groups), "unique factors and all their references", flush=True)


def execute(binary, source, grammar, out, mode, *extra, verify=False, code=0):
    command, dest = ("verify-symbolic", "--result") if verify else ("symbolic-topologies", "--out")
    args = [binary, command, "--source", source, "--rectangles", grammar, dest, out, *OPTIONS[mode], *extra]
    run = subprocess.run(args, capture_output=True, stdin=subprocess.DEVNULL, timeout=3700)
    assert run.returncode == code, (args, run.returncode, run.stderr[-512:])
    if code:
        assert verify or not out.exists()
        return
    result = json.loads(run.stdout)
    assert result["complete"] is True
    return run.stdout


def controls(binary, base, source, work):
    work.mkdir()
    original = base / "acceptance/donors/pair/wave-1.tsv"
    baseline = base / "acceptance/donors/pair/RESULT.json"
    lines = original.read_bytes().splitlines(keepends=True)
    for mode in OPTIONS:
        dest = work / mode
        execute(binary, source, original, dest, mode)
        execute(binary, source, original, dest, mode, verify=True)
        assert read(dest / "RESULT.json")["mask_order"] == read(baseline)["mask_order"]
    audit(original, work)
    shared(work)

    dest = work / "shared"
    for filename in ("rectangles.tsv", "rectangle-factors.tsv", "rectangles-support.tsv", "RESULT.json"):
        path = dest / filename
        saved = path.read_bytes()
        path.write_bytes(saved.replace(b"1", b"2", 1))
        assert saved != path.read_bytes()
        execute(binary, source, original, dest, "shared", verify=True, code=2)
        path.write_bytes(saved)
    execute(binary, source, original, dest, "grouped", verify=True, code=2)
    other = Path((base / "pool/pool.list").read_text().splitlines()[1])
    execute(binary, other, original, dest, "shared", verify=True, code=2)

    # Reordering one row preserves the entire language. Stale artifacts
    # must still fail because their input binding and order have changed.
    k = next(i for i, line in enumerate(lines) if b"," in line)
    head, children = lines[k].rstrip().rsplit(b"\t", 1)
    pairs = children.split(b",")
    changed = work / "changed.tsv"
    changed.write_bytes(b"".join(lines[:k] + [head + b"\t" + b",".join(reversed(pairs)) + b"\n"] +
                                 lines[k + 1:]))
    execute(binary, source, changed, dest, "shared", verify=True, code=2)
    execute(binary, source, changed, work / "reordered", "shared")
    assert digest(work / "reordered/rectangles-support.tsv") == digest(dest / "rectangles-support.tsv")

    # The first four states on this frozen input include a two-leaf join.
    assert lines[4] == b"3\t5\t1\t0/2\n"
    for i, bad in enumerate((b"3\t5\t2\t0/2,0/2\n", b"3\t5\t1\t2/0\n", b"3\t5\t1\t0/3\n",
                             b"3\t5\t2\t0/2\n", b"3\t6\t1\t0/2\n", b"3\t05\t1\t0/2\n",
                             b"3\t5\t1\t0/2,\n", b"3\t5\t1\t-\n", b"3\t5\t1\t0/2",
                             b"3\t5\t1\t0/2\n4\t5\t1\t0/2\n")):
        path = work / f"malformed-{i}.tsv"
        path.write_bytes(b"".join(lines[:4] + [bad] + lines[5:]))
        execute(binary, source, path, work / "invalid", "shared", code=2)
    for flag in ("--singleton-boxes", "--shared-sides"):
        execute(binary, source, original, work / "invalid", "shared", flag, code=2)
    for flag, limit in (("--max-limbs", "1"), ("--work", "1000"), ("--memory-mib", "1")):
        execute(binary, source, original, work / "limited", "shared", flag, limit, code=3)
    print("verified controls", flush=True)


def metrics(work, base):
    ticket = read(base / "pool/both/RESULT.json")
    fields = ("rules", "state_splits", "rectangles", "child_entries", "factors", "factor_members",
              "gates", "tape_bytes", "inside_work", "outside_work", "emit_work", "collections")
    with (work / "metrics.tsv").open("w") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(["mode", *fields, "grammar_bytes", "support_bytes", "work", "peak_bytes",
                         "elapsed_ns", "verify_work", "verify_peak_bytes", "verify_elapsed_ns"])
        for mode, flags in OPTIONS.items():
            dest = work / mode
            result = read(dest / "RESULT.json")
            for key in ("score", "named_count", "source_sha256", "reference_sha256",
                        "observations_sha256", "mask_order"):
                assert result[key] == ticket[key], key
            assert result["rules"] == result["verified_pairs"] == 39_624_968
            assert result["score"] == 629 and result["support_rows"] == 257_855
            assert result["states"] == 473_555 and result["roots"] == 3
            assert result["grammar_sha256"] == "8774865855a3ce05b6d6e444b7045ccea7669783089005dc4c97e7bab097babb"
            assert result["singleton_boxes"] == ("--singleton-boxes" in flags)
            assert result.get("shared_sides", False) == ("--shared-sides" in flags)
            size = (dest / "rectangles.tsv").stat().st_size
            if mode == "shared":
                size += (dest / "rectangle-factors.tsv").stat().st_size
            jobs = [read(work / f"{mode}.{operation}.json") for operation in ("produce", "verify")]
            writer.writerow([mode, *(result.get(k, 0) for k in fields), size,
                             (dest / "rectangles-support.tsv").stat().st_size,
                             *(job[k] for job in jobs for k in ("work", "peak_bytes", "elapsed_ns"))])


def main(binary, work, base):
    work.mkdir()
    source = Path((base / "pool/pool.list").read_text().splitlines()[0])
    grammar = base / "pool/both/closure.tsv"
    controls(binary, base, source, work / "controls")
    budget = ("--memory-mib", "4096", "--work", "120000000000", "--seconds", "3600")
    for mode in OPTIONS:
        for replay, name in ((False, "produce"), (True, "verify")):
            print(mode, name, flush=True)
            data = execute(binary, source, grammar, work / mode, mode, *budget, verify=replay)
            (work / f"{mode}.{name}.json").write_bytes(data)
    metrics(work, base)
    audit(grammar, work)
    shared(work)
    bounds(work)


if __name__ == "__main__":
    if len(sys.argv) != 4 or not __debug__:
        sys.exit("usage: python3 -B tests/topology_family/b17_rectangles.py LARCH3 NEW_WORK_DIR A16_RESULT_ROOT")
    main(Path(sys.argv[1]).resolve(strict=True), Path(sys.argv[2]), Path(sys.argv[3]).resolve(strict=True))
