"""Enumerate physical donor sets independently of the native assignment search."""

import json
import random
import subprocess
import sys
import tempfile
from itertools import combinations, product
from math import prod
from pathlib import Path


def check(ok, *info):
    if not ok:
        raise AssertionError(info)


def encode(installed, requests, targets, masks=False):
    lines = [
        [
            "c2" if masks else "c1",
            len(installed[0]),
            len(installed),
            len(targets),
            len(requests),
        ]
    ]
    for label in installed:
        for rights in label:
            lines.append([len(rights), *sorted(rights)])
    for values, allowed in [*requests, *targets]:
        check(masks or not allowed)
        lines.append([*values, *([len(allowed), *sorted(allowed)] if masks else [])])
    return "".join(" ".join(map(str, row)) + "\n" for row in lines)


def alphabet(installed, requests):
    choices = [set().union(*col) for col in zip(*installed)]
    for (slot, value), _ in requests:
        choices[slot].add(value)
    return choices


def expanded(installed, donors):
    after = [[set(slot) for slot in label] for label in installed]
    for label, *row in donors:
        for slot, x in zip(after[label], row):
            slot.add(x)
    return after


def realized(after, requests, targets):
    """For given physical products find the first witnessing label per demand."""
    assignments = []
    for target, allowed in targets:
        labels = sorted(allowed) if allowed else range(len(after))
        ok = [l for l in labels if all(v in slot for v, slot in zip(target, after[l]))]
        if not ok:
            return
        assignments.append(ok[0])
    for (s, x), allowed in requests:
        labels = sorted(allowed) if allowed else range(len(after))
        ok = [l for l in labels if x in after[l][s]]
        if not ok:
            return
        if allowed:
            assignments.append(ok[0])
    return assignments


def brute(installed, requests, targets):
    # Enumerate sets of complete donors. Repeating an identical labelled
    # donor cannot add another choice. One donor per obligation suffices.
    donors = tuple(product(range(len(installed)), *alphabet(installed, requests)))
    for n in range(1 + len(requests) + len(targets)):
        best = None
        for group in combinations(donors, n):
            answer = realized(expanded(installed, group), requests, targets)
            if answer is not None and (best is None or answer < best):
                best = answer
        if best is not None:
            return n, best
    raise AssertionError("no donor set")


def invoke(binary, path, text, *flags, code=0):
    path.write_text(text)
    cmd = [binary, "companions", "--input", path, *map(str, flags)]
    run = subprocess.run(cmd, check=False, capture_output=True, timeout=15)
    check(run.returncode == code, run, text[:400])
    if code == 2:
        check(not run.stdout, run)
        return
    row = json.loads(run.stdout)
    check(row["status"] == ("exact" if code == 0 else "capped"), row)
    if code == 3:
        check(
            row["minimum"] is None
            and not {"donors", "assignments", "counts"} & row.keys(),
            row,
        )
    return row


def verify(binary, path, installed, requests, targets, masks=False, expected=None):
    text = encode(installed, requests, targets, masks)
    got = invoke(binary, path, text)
    donors = got["donors"]
    n, labels = brute(installed, requests, targets) if expected is None else expected
    check(n == got["minimum"] == len(donors) == sum(got["counts"]), text, got, n)
    check(
        got["counts"]
        == [sum(row[0] == k for row in donors) for k in range(len(installed))],
        got,
    )
    valid = alphabet(installed, requests)
    for k, *row in donors:
        check(0 <= k < len(installed) and len(row) == len(valid), got)
        check(all(value in domain for value, domain in zip(row, valid)), got)
    after = expanded(installed, donors)
    rights = sum(
        len(a - b) for old, new in zip(installed, after) for b, a in zip(old, new)
    )
    check(rights == got["new_rights"], text, got)
    check(
        len(got["assignments"]) == len(targets)
        and len(got["request_labels"]) == len(requests),
        got,
    )
    assigned = list(got["assignments"])
    for ((slot, value), mask), label in zip(requests, got["request_labels"]):
        check((not mask or label in mask) and value in after[label][slot], got)
        if mask:
            assigned.append(label)
    check(assigned == realized(after, requests, targets) == labels, text, got, labels)
    return got


def volume(after):
    return sum(prod(map(len, label)) for label in after)


def check_volume(binary, path, installed, requests, targets, masks, base):
    text = encode(installed, requests, targets, masks)
    alphabet_rows = tuple(
        product(range(len(installed)), *alphabet(installed, requests))
    )
    start = volume(expanded(installed, base["donors"]))
    best = (start, base["minimum"])
    for extra in (0, 1):
        count = base["minimum"] + extra
        for plan in combinations(alphabet_rows, count):
            active = expanded(installed, plan)
            if realized(active, requests, targets) is not None:
                best = min(best, (volume(active), count))
        row = invoke(binary, path, text, "--volume-extra", extra)
        active = expanded(installed, row["donors"])
        check(row["minimum"] == base["minimum"] and row["before_volume"] == start, row)
        check(
            best
            == (row["volume"], row["placed"])
            == (volume(active), len(row["donors"])),
            row,
            best,
        )
        check(row["work"] == base["work"] + row["refine_work"], row)
        check(row["refine_nodes"] and row["volume_extra"] == extra, row)
        check(sum(row["counts"]) == row["placed"], row)
        check(len(row["assignments"]) == len(targets), row)
        check(len(row["request_labels"]) == len(requests), row)
        for label, (target, allowed) in zip(row["assignments"], targets, strict=True):
            check(not allowed or label in allowed, row)
            check(
                all(v in col for v, col in zip(target, active[label], strict=True)), row
            )
        for label, ((slot, value), allowed) in zip(
            row["request_labels"], requests, strict=True
        ):
            check(not allowed or label in allowed, row)
            check(value in active[label][slot], row)
        if best[0] == start:
            check(
                row["donors"] == base["donors"]
                and row["assignments"] == base["assignments"],
                row,
            )


def volume_limits(binary, path):
    # Four independent new choices concentrate a 16-product block at
    # one label. A second donor permits two balanced blocks of size four.
    history = [[{0}] * 4, [{0}] * 4]
    requests = [((j, 1), set()) for j in range(4)]
    text = encode(history, requests, [])
    base = invoke(binary, path, text)
    check_volume(binary, path, history, requests, [], False, base)
    both = invoke(binary, path, text, "--volume-extra", 1)
    check(
        (both["minimum"], both["placed"], both["before_volume"], both["volume"])
        == (1, 2, 17, 8),
        both,
    )
    for work in (base["work"], both["work"] - 1):
        cap = invoke(binary, path, text, "--volume-extra", 1, "--work", work, code=3)
        check(cap["work"] <= work and "volume" not in cap, cap)
    invoke(binary, path, text, "--volume-extra", 2, code=2)
    invoke(binary, path, text, "--volume-extra", 0, "--volume-extra", 1, code=2)
    limit = encode([[{0, 1}] * 63], [], [])
    check(invoke(binary, path, limit, "--volume-extra", 0)["volume"] == 2**63)
    for labels, slots in ((1, 64), (2, 63)):
        large = encode([[{0, 1}] * slots for _ in range(labels)], [], [])
        check(invoke(binary, path, large)["minimum"] == 0)
        cap = invoke(binary, path, large, "--volume-extra", 0, code=3)
        check(cap["reason"] == "volume_overflow", cap)


def trials(binary, path):
    rng = random.Random(799403361)
    for i in range(50):
        slots, labels = rng.randint(1, 2), rng.randint(1, 3)
        masks = bool(i % 2)

        def allowed(labels=labels, masks=masks):
            return (
                set(rng.sample(range(labels), rng.randint(0, labels)))
                if masks
                else set()
            )

        installed = [[{rng.randrange(2)} for _ in range(slots)] for _ in range(labels)]
        for label in installed:
            for slot in label:
                if rng.randrange(3) == 0:
                    slot.add(rng.randrange(2))
        options = [
            (s, v)
            for s in range(slots)
            for v in range(3)
            if all(v not in row[s] for row in installed)
        ]
        requests = [
            (x, allowed())
            for x in rng.sample(options, rng.randint(0, min(len(options), 2)))
        ]
        valid = alphabet(installed, requests)
        targets = [
            (tuple(rng.choice(sorted(domain)) for domain in valid), allowed())
            for _ in range(rng.randint(0, 2))
        ]
        base = verify(binary, path, installed, requests, targets, masks)
        check_volume(binary, path, installed, requests, targets, masks, base)


def boundaries(binary, path):
    # A different winning alias can be needed to avoid a slot collision.
    standard = ([[{0}, {1}], [{1}, {0}]], [((0, 2), set())], [((1, 1), set())])
    first = verify(binary, path, *standard)
    check(first["donors"] == [[1, 2, 1]], first)
    text = encode(*standard)
    check(invoke(binary, path, text, "--work", first["work"]) == first)
    for budget in (1, first["work"] // 2, first["work"] - 1):
        cap = invoke(binary, path, text, "--work", budget, code=3)
        check(cap["work"] <= budget, cap)
    # The same request can be needed in two different physical products.
    verify(
        binary,
        path,
        standard[0],
        [((0, 2), {0}), ((1, 2), {1})],
        [((2, 2), set()), ((2, 2), {1})],
        True,
    )
    # Each label needs a distinct historical transfer at slot zero.
    # An additional global request in that same slot needs a third row.
    pressure = verify(
        binary,
        path,
        [[{0}, {0}], [{1}, {1}]],
        [((0, 2), set())],
        [((1, 0), {0}), ((0, 1), {1})],
        True,
    )
    check(pressure["donors"] == [[0, 1, 0], [0, 2, 0], [1, 0, 1]], pressure)
    # No label or value bit mask. Empty, large and highly repeated demand sets.
    verify(binary, path, [[{3}]], [], [], False)
    verify(
        binary,
        path,
        [[{0}] for _ in range(71)],
        [((0, 2**32 - 1), {70})],
        [((2**32 - 1,), {70})],
        True,
    )
    verify(
        binary,
        path,
        [[{0}]],
        [((0, i), set()) for i in range(1, 81)],
        [((78,), set())] * 100,
        expected=(80, [0] * 100),
    )
    sparse = [[{0}] * 400]
    big = encode(sparse, [((0, v), set()) for v in range(1, 401)], [])
    cap = invoke(binary, path, big, "--memory-mib", 1, code=3)
    check(cap["peak_bytes"] <= 1 << 20)
    for malformed in (
        "",
        "c0 1 1 0 0",
        "c1 0 1 0 0",
        "c1 1 0 0 0",
        "c1 1 1 0 0 0",
        "c1 1 1 0 0 2 0 0",
        "c1 1 1 1 0 1 0 1",
        "c1 1 1 0 1 1 1 0 1",
        "c1 1 1 0 2 1 0 0 2 0 2",
        "c1 1 1 0 1 1 0 1 2",
        "c1 1 1 0 0 1 4294967296",
        "c2 1 1 1 0 1 0 0 1 1",
        "c2 1 2 1 0 1 0 1 0 0 2 1 0",
        text + "junk",
        text + "\0",
    ):
        invoke(binary, path, malformed, code=2)
    for args in (
        ("--work", 0),
        ("--memory-mib", 0),
        ("--input", path),
        ("--work", 1, "--work", 1),
    ):
        invoke(binary, path, text, *args, code=2)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as folder:
        source = Path(folder) / "companion.txt"
        boundaries(sys.argv[1], source)
        volume_limits(sys.argv[1], source)
        trials(sys.argv[1], source)
