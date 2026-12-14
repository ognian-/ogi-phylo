#!/usr/bin/env python3
"""Exercise the shell CLI on generated fixtures, including negative replay controls."""

import argparse
import json
import resource
import subprocess
import tempfile
from collections import defaultdict
from hashlib import sha256
from itertools import product
from pathlib import Path
from time import monotonic

from repl import (
    binary_shapes,
    bound,
    check_bracket,
    load_fixture,
    receipt,
    require,
    score_tree,
)

LIMITS = 100_000_000, 64 << 20, 10_000


def shell_plan(sites, groups, radius=12):
    lines = ["topology_certify_plan 2", f"shells {radius}"]
    for i in range(0, len(sites), 32):
        lines.append("complement " + " ".join(map(str, sites[i : i + 32])))
    lines.extend(f"shell_group {a} {b} {c}" for a, b, c in groups)
    return "\n".join(lines) + "\n"


def invoke(
    binary, directory, name, statement, *, witness=False, failure=False, timeout=30
):
    """Run each command with fresh loaded inputs, retaining its raw output and counters."""
    script = 'load(S,"source.pb");\n'
    if witness:
        script += 'load(W,"witness.pb");\n'
    script += statement + ";\n"
    (directory / f"{name}.l3").write_text(script)
    argv = [
        str(binary),
        "--script-mode",
        "submission",
        "--script",
        f"{name}.l3",
    ]
    cpu = resource.getrusage(resource.RUSAGE_CHILDREN)
    start = monotonic()
    with (
        (directory / f"{name}.stdout").open("wb") as out,
        (directory / f"{name}.stderr").open("wb") as err,
    ):
        result = subprocess.run(
            argv, cwd=directory, stdout=out, stderr=err, timeout=timeout, check=False
        )
    wall = monotonic() - start
    after = resource.getrusage(resource.RUSAGE_CHILDREN)
    work = {
        "command": argv,
        "wall_seconds": wall,
        "user_seconds": after.ru_utime - cpu.ru_utime,
        "system_seconds": after.ru_stime - cpu.ru_stime,
        "returncode": result.returncode,
    }
    (directory / f"{name}.json").write_text(json.dumps(work, indent=2) + "\n")
    output = (directory / f"{name}.stdout").read_text()
    require(
        result.returncode > 0 if failure else result.returncode == 0,
        f"unexpected {result.returncode} in {directory}/{name}.l3\n{output[:300]}\n"
        + (directory / f"{name}.stderr").read_text()[:1000],
    )
    return output, work


def verify(
    binary,
    directory,
    *,
    witness=False,
    proof="certify.stdout",
    name="verify",
    limits=LIMITS,
    status="verified",
):
    w, b, t = limits
    args = "S,W" if witness else "S"
    output, run = invoke(
        binary,
        directory,
        name,
        f'topology_verify({args},"{proof}",{w},{b},{t})',
        witness=witness,
        failure=status == "invalid",
        timeout=30 + t / 1000,
    )
    rows = [
        bound["fields"](line.split()[2:])
        for line in output.splitlines()
        if line.startswith("topology_verify S ")
    ]
    require(
        len(rows) == 1 and rows[0]["status"] == status,
        f"{directory}/{name}.stdout: {output[:500]}",
    )
    v = rows[0]
    require(v["work"] <= w and v["peak_bytes"] <= b, v)
    if status == "invalid":
        require(
            not any(
                v[k]
                for k in (
                    "accepted",
                    "lower_available",
                    "upper_available",
                    "ua_available",
                    "globally_optimal",
                )
            ),
            v,
        )
    if status == "verified":
        require(v["accepted"] and v["stop"] == "none", v)
    return v, run


def certify(binary, directory, *, witness=False, limits=LIMITS, plan=None):
    """A separate replay must validate the receipt without reopening the plan."""
    w, b, t = limits
    args = "S,W" if witness else "S"
    if plan is not None:
        (directory / "input.plan").write_text(plan)
        path = ',"input.plan"'
    else:
        path = ""
    output, run = invoke(
        binary,
        directory,
        "certify",
        f"topology_certify({args},{w},{b},{t}{path})",
        witness=witness,
        timeout=60 + t / 1000,
    )
    h, rows = receipt(output)
    check_bracket(h, w, b)
    require(
        h["accepted"]
        and (h["work_limit"], h["bytes_limit"], h["millis_limit"]) == limits,
        h,
    )
    if plan is not None:
        require(
            h["plan_available"]
            and h["plan_sha256"] == sha256(plan.encode()).hexdigest(),
            h,
        )
        (directory / "input.plan").rename(directory / "saved.plan")
    try:
        v, check = verify(binary, directory, witness=witness, limits=limits)
    finally:
        if plan is not None:
            (directory / "saved.plan").rename(directory / "input.plan")
    for k in (
        "lower_available",
        "upper_available",
        "ua_available",
        "globally_optimal",
        "proof_version",
    ):
        require(h[k] == v[k], (k, h[k], v))
    for label in ("lower", "upper"):
        if h[label + "_available"]:
            key = label + "_bound"
            require(h[key] == v[key], (key, h[key], v))
    if h["ua_available"]:
        require(h["actual_ua"] == v["actual_ua"], v)
    metrics = {
        "producer": run,
        "verifier": check,
        "header": h,
        "verified": v,
        "receipt_bytes": len(output.encode()),
        "receipt_sha256": sha256(output.encode()).hexdigest(),
    }
    (directory / "result.json").write_text(json.dumps(metrics, indent=2) + "\n")
    return h, rows


def check_shell(header, rows, sites, groups, distinct, charges, complement, radius=12):
    expected = {
        "proof_version": 4,
        "shell_radius": radius,
        "shell_distinct": distinct,
        "shell_charges": charges,
        "shell_retained": distinct - 1 + charges,
        "shell_complement": complement,
        "shell_singleton": complement - sum(1 + bool(g[2]) for g in groups),
        "shell_lower": distinct - 1 + charges + complement,
        "shell_site_rows": len(sites),
        "shell_group_rows": len(groups),
    }
    for key, value in expected.items():
        require(header.get(key) == value, (key, header.get(key), value))
    require(
        header["lower_available"] and header["lower_bound"] >= header["shell_lower"],
        header,
    )
    for tag, keys, items in (
        ("site", ("site",), [(s,) for s in sites]),
        ("group", ("left", "right", "third"), groups),
    ):
        records = rows["topology_certify_shell_" + tag]
        require(len(records) == len(items), tag)
        for i, (entry, values) in enumerate(zip(records, items, strict=True)):
            require(
                entry["ordinal"] == i and tuple(entry[k] for k in keys) == values,
                (tag, i, entry, values),
            )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--out", type=Path)
    parser.add_argument(
        "--public", action="store_true", help="use only the public plan-free grammar"
    )
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)

    def run(out):
        if not args.public:
            tiny(binary, out)
        automatic(binary, out)

    if args.out:
        args.out.mkdir()
        run(args.out)
    else:
        with tempfile.TemporaryDirectory() as work:
            run(Path(work))


def automatic(binary, root):
    """Trigger the large-panel automatic path with 4,100 named leaves."""
    # Each of two redundant binary columns coarsens one of the first
    # two four-state columns. They show all four pairs on the full cube.
    cube = [
        bytes(ord("A") if z in b"AG" else ord("C") for z in x[:2]) + bytes(x) + b"AAAA"
        for x in product(b"ACGT", repeat=6)
    ]
    # On the retained side, this star and the 4**6 cube are connected
    # within each piece by unit edges. Between pieces the distance is 3,
    # requiring two distinct intervening points. UA supplies the origin.
    star = [b"AAAAAAAA" + s for s in (b"CCCA", b"CCCC", b"ACCC", b"CACC", b"CCAC")]
    leaves = {f"L{i}": v for i, v in enumerate(cube[1:] + star)}

    def balanced(names):
        if len(names) == 1:
            return names[0]
        cut = len(names) // 2
        return balanced(names[:cut]), balanced(names[cut:])

    shape = balanced(tuple(leaves))
    # Store every internal genome as the reference. The independent score
    # frees these states and applies the Source tie rule on the UA edge.
    states = defaultdict(lambda: [0] * len(cube[0]))
    for name, row in leaves.items():
        states[name] = [b"ACGT".index(v) for v in row]
    total, ua = score_tree(shape, leaves, cube[0])
    owner = root / "automatic"
    owner.mkdir()
    bound["encode_source"](owner / "source.pb", cube[0], [(shape, states)])
    limits = 1_000_000_000, 256 << 20, 30_000
    h, rows = certify(binary, owner, limits=limits)
    check_shell(h, rows, [1, 2], [(1, 2, 0)], 4101, 2, 3)
    require(not h["plan_available"] and h["lower_bound"] == 4105, h)
    require(h["upper_bound"] == total and h["actual_ua"] == ua, h)
    original = (owner / "certify.stdout").read_text()
    for label, item, replacement in (
        ("bad-count", " shell_charges=2 ", " shell_charges=3 "),
        ("bad-group", " left=1 right=2 third=0", " left=1 right=3 third=0"),
    ):
        changed = original.replace(item, replacement, 1)
        require(changed != original, label)
        path = owner / (label + ".receipt")
        path.write_text(changed)
        verify(
            binary, owner, proof=path.name, name=label, limits=limits, status="invalid"
        )
    print("automatic verified", h["lower_bound"], total)


def bad_receipts(binary, owner, h):
    """Distinguish malformed frames from well-formed claims stopped by limits."""
    original = (owner / "certify.stdout").read_text()

    def change(field, new):
        return original.replace(f" {field}={h[field]} ", f" {field}={new} ", 1)

    def omit(tag):
        return "".join(
            line
            for line in original.splitlines(keepends=True)
            if not line.startswith(f"topology_certify_{tag} S ")
        )

    variants = {
        "torn": omit("end"),
        "missing-sites": omit("shell_site"),
        "missing-groups": omit("shell_group"),
        "downgrade": change("proof_version", 3),
        "future": change("proof_version", 5),
        "shell-count": change("shell_charges", h["shell_charges"] + 1),
        "collision": change("shell_distinct", h["shell_distinct"] + 1),
        "stale-radius": change("shell_radius", 1),
        "excess": change("shell_lower", h["shell_lower"] + 1),
        "overflow": change("shell_lower", 1 << 64),
        "wrong-base": change("shell_singleton", h["shell_singleton"] - 1),
        "count": change("shell_group_rows", 1),
        "wrong-UA": change("actual_ua", h["actual_ua"] + 1),
        "repeated-site": original.replace(
            "topology_certify_shell_site S ordinal=1 site=2",
            "topology_certify_shell_site S ordinal=1 site=1",
        ),
        "overlap": original.replace(
            "topology_certify_shell_group S ordinal=1 left=4",
            "topology_certify_shell_group S ordinal=1 left=3",
        ),
        "outside": original.replace(
            "topology_certify_shell_group S ordinal=1 left=4 right=5",
            "topology_certify_shell_group S ordinal=1 left=4 right=6",
        ),
    }
    for label, proof in variants.items():
        require(proof != original, f"mutation {label} did not match")
        path = owner / (label + ".receipt")
        path.write_text(proof)
        verify(binary, owner, name=label, proof=path.name, status="invalid")
    for stop, limits in (
        ("work_limit", (1, LIMITS[1], LIMITS[2])),
        ("memory_limit", (LIMITS[0], 1, LIMITS[2])),
    ):
        v, _ = verify(binary, owner, name=stop, limits=limits, status="unresolved")
        require(v["stop"] == stop and not v["globally_optimal"], v)


def bad_plans(binary, owner, plan):
    for name, value in {
        "zero-radius": plan.replace("shells 12", "shells 0"),
        "bad-radius": plan.replace("shells 12", "shells 513"),
        "repeated-radius": plan + "shells 1\n",
        "double-charge": plan + "shell_group 1 4 0\n",
        "unowned": plan.replace("4 5 0", "4 6 0"),
        "bad-order": plan.replace("4 5 0", "5 4 0"),
        "duplicate": plan + "complement 2\n",
        "incompatible-options": plan + "discover\n",
        # Sites 2 and 4 have equal patterns. Their incidence graph is acyclic.
        "no-cycle": shell_plan([1, 2, 3, 4, 5], [(2, 4, 0)]),
        "partial-triangle": shell_plan([1, 2, 3, 4, 5], [(1, 2, 4)]),
    }.items():
        require(value != plan, name)
        (owner / (name + ".plan")).write_text(value)
        output, _ = invoke(
            binary,
            owner,
            name,
            f'topology_certify(S,{LIMITS[0]},{LIMITS[1]},"{name}.plan")',
            failure=True,
        )
        require(
            "topology_certify_end S " not in output
            and "lower_available=1" not in output,
            name,
        )


def cube(binary, root):
    """Every bit is repeated twice. UA supplies the eighth corner."""
    owner = root / "cube"
    owner.mkdir()
    leaves = {
        str(x): b"".join(b"CC" if x >> i & 1 else b"AA" for i in range(3))
        for x in range(1, 8)
    }

    def inside(tree):
        # Fitch masks across the three bits, with costs counted twice.
        if isinstance(tree, str):
            return 7 ^ int(tree), int(tree), 0
        a, c, left = inside(tree[0])
        b, d, right = inside(tree[1])
        change = 7 ^ ((a & b) | (c & d))
        return (a & b) | change, (c & d) | change, left + right + 2 * change.bit_count()

    def total(tree):
        a, _, changes = inside(tree)
        return changes + 2 * (7 ^ a).bit_count()

    shapes = list(binary_shapes(tuple(leaves)))
    require(len(shapes) == 10395 and min(map(total, shapes)) == 14, "cube optimum")
    tree = shapes[0]
    reference = b"AAAAAA"
    load_fixture(owner / "source.pb", reference, leaves, [tree])
    h, rows = certify(binary, owner, plan=shell_plan([], []))
    check_shell(h, rows, [], [], 8, 4, 0)
    require(h["lower_bound"] == 11 and h["upper_bound"] == total(tree), h)
    print("cube verified", h["lower_bound"], 14, h["upper_bound"])

    # Stop while computing the shell. Only previously sealed floors may
    # appear, and the residual receipt must still verify under generous caps.
    output, _ = invoke(
        binary, owner, "partial", f'topology_certify(S,2600,{LIMITS[1]},"input.plan")'
    )
    partial, records = receipt(output)
    check_bracket(partial, 2600, LIMITS[1])
    require(
        partial["phase"] == "partition"
        and partial["stop"] == "work_limit"
        and partial["proof_version"] < 4
        and partial["lower_available"]
        and partial["lower_bound"] < h["lower_bound"]
        and not any("shell_" in key for key in partial)
        and not any("shell_" in key for key in records),
        partial,
    )
    v, _ = verify(binary, owner, name="partial-verify", proof="partial.stdout")
    require(v["lower_available"] and v["lower_bound"] == partial["lower_bound"], v)


def tiny(binary, root):
    # Each first-five-column complement contains a triangle and a disjoint
    # pair. Every pair in a group exhibits all four binary patterns with UA.
    # The retained projection collapses named duplicates to two genotypes at
    # distance d. It needs one unseen genotype per intermediate step, so the
    # full shell packing is d-1, including the even-distance touching case.
    sites = [1, 2, 3, 4, 5]
    groups = [(1, 2, 3), (4, 5, 0)]
    plan = shell_plan(sites, groups)
    for d in (1, 2, 3, 4, 5, 6, 9):
        reference = b"A" * (5 + d)
        leaves = {
            "a": b"CCACA" + b"C" * d,
            "b": b"CACAC" + b"C" * d,
            "c": b"ACCCC" + b"A" * d,
            "d": b"ACCCC" + b"A" * d,
        }
        scores = [
            (score_tree(shape, leaves, reference)[0], shape)
            for shape in binary_shapes(tuple(leaves))
        ]
        require(len(scores) == 15, len(scores))
        optimum = min(s for s, _ in scores)
        worst, shape = max(scores, key=lambda x: x[0])
        owner = root / f"distance-{d}"
        owner.mkdir()
        load_fixture(owner / "source.pb", reference, leaves, [shape])
        h, rows = certify(binary, owner, plan=plan)
        check_shell(h, rows, sites, groups, 2, d - 1, 8)
        require(
            h["lower_bound"] <= optimum <= h["upper_bound"] == worst,
            (h, optimum, worst),
        )
        print(owner.name, "verified", h["lower_bound"], optimum, worst)
        if d != 4:
            continue
        bad_receipts(binary, owner, h)
        bad_plans(binary, owner, plan)
        # A supplied literal must remain bound to its own edge and mutation
        # table, even when another tree has the same named observations.
        literal = root / "literal"
        literal.mkdir()
        score, witness = next((s, t) for s, t in scores if optimum < s < worst)
        load_fixture(literal / "source.pb", reference, leaves, [shape])
        load_fixture(literal / "witness.pb", reference, leaves, [witness])
        h, rows = certify(binary, literal, witness=True, plan=plan)
        check_shell(h, rows, sites, groups, 2, d - 1, 8)
        require(h["witness_pin_available"] and h["upper_bound"] == score, h)
        other = root / "other-witness"
        other.mkdir()
        load_fixture(other / "source.pb", reference, leaves, [shape])
        load_fixture(other / "witness.pb", reference, leaves, [shape])
        verify(
            binary,
            other,
            witness=True,
            proof="../literal/certify.stdout",
            status="invalid",
        )
        for label, leaves2, ref in (
            ("other-reference", leaves, b"G" + reference[1:]),
            (
                "other-name",
                {**{k: v for k, v in leaves.items() if k != "a"}, "z": leaves["a"]},
                reference,
            ),
        ):
            new_shape = next(binary_shapes(tuple(leaves2)))
            other = root / label
            other.mkdir()
            load_fixture(other / "source.pb", ref, leaves2, [new_shape])
            verify(
                binary, other, proof="../distance-4/certify.stdout", status="invalid"
            )
        for label, proposal in (
            ("v1", "topology_certify_plan 1\n"),
            ("auto", None),
            ("weaker", shell_plan(sites, groups[:1])),
            ("clipped", shell_plan(sites, groups, radius=1)),
        ):
            other = root / label
            other.mkdir()
            load_fixture(other / "source.pb", reference, leaves, [shape])
            header, entries = certify(binary, other, plan=proposal)
            require(header["lower_bound"] <= optimum <= header["upper_bound"], header)
            if label == "v1":
                require(header["proof_version"] == 1, header)
            if label == "weaker":
                check_shell(header, entries, sites, groups[:1], 2, d - 1, 7)
            if label == "clipped":
                check_shell(header, entries, sites, groups, 2, 2, 8, radius=1)
    cube(binary, root)
    print("verified shell replay controls")


if __name__ == "__main__":
    main()
