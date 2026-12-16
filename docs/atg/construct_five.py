"""Audit native five-arm continuations on two real and 1,664 induced ternaries."""

import argparse
import json
import shlex
import subprocess
from collections import Counter
from functools import cache
from pathlib import Path
from tempfile import TemporaryDirectory

import geo_panel as ep
import phase_carrier as carrier
import phase_refine as study
from directed_geometry import check

ROOT = Path(__file__).resolve().parents[2]
POLICIES = ("ordinary", "resolve", "direct")
FIELDS = (
    "start",
    "intermediate",
    "total",
    "debit",
    "candidates",
    "ties",
    "work",
    "peak",
)


def compile_driver(build, executable):
    source = next(
        item
        for item in json.loads((build / "compile_commands.json").read_bytes())
        if item["file"].endswith("larch3_joint_temporal.cpp")
    )
    command = shlex.split(source["command"])
    subprocess.run(
        [
            *command[: command.index("-o")],
            "-Werror",
            Path(__file__).with_suffix(".cpp"),
            ROOT / "src/larch3_joint_five.cpp",
            ROOT / "src/larch3_joint_temporal.cpp",
            "-o",
            executable,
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


def native(executable, x, trees):
    names = sorted(x["leaves"])
    n = len(names)
    ref = x["reference"]
    lines = [f"{n} {len(ref)} {len(trees)}", ref, *(x["leaves"][k] for k in names)]

    def encode(tree):
        ids = {k: i for i, k in enumerate(names)}

        def add(t):
            if isinstance(t, str):
                return ids[t]
            children = list(map(add, t))
            check(len(children) in (2, 3), "degree")
            if len(children) == 2:
                children.append(2**32 - 1)
            lines.append(" ".join(map(str, children)))
            ids[t] = len(ids)
            return ids[t]

        check(add(tree) == 2 * n - 3, "missing ternary")

    for tree in trees:
        encode(tree)
    wire = ("\n".join(lines) + "\n").encode()
    records = subprocess.check_output([executable], input=wire).splitlines()
    check(len(records) == len(trees) * len(POLICIES), "missing policy")
    for record in records:
        numbers = list(map(int, record.split()))
        fields = dict(zip(FIELDS, numbers[: len(FIELDS)], strict=True))
        items = numbers[len(FIELDS) :]
        used = set()
        nodes = names.copy()
        for a, b in zip(items[::2], items[1::2], strict=True):
            check(0 <= a < len(nodes) and 0 <= b < len(nodes), "node id")
            check(a != b and a not in used and b not in used, "repeated child")
            used.update((a, b))
            nodes.append((nodes[a], nodes[b]))
        check(len(nodes) == 2 * n - 1, "wrong tree size")
        yield fields, nodes[-1]


def panel(executable, idx, code, natural):
    case = f"test-{idx:03d}"
    x = study.ft.data(f"literal-7719312/{case}")
    original = study.reconstruct(x, code)
    if natural:
        inputs = [original]
    else:
        inputs = [
            carrier.replace(original, path, arms)
            for path, _, arms in carrier.edges(original)
        ]
        check(len(inputs) == 26, "expected binary initial carrier")
    score = study.score_function(x)
    results = native(executable, x, inputs)

    @cache
    def key(t):
        return t if isinstance(t, str) else frozenset(map(key, t))

    for edge, tree in enumerate(inputs):
        row = {
            "case": case,
            "code": code,
            "edge": edge,
            "original": score(original),
            "star": score(tree),
        }
        resolved = list(study.expand(tree))
        check(len(resolved) == 3, "expected three resolutions")
        row["pure"] = min(map(score, resolved))
        # Unrestricted resolve-first. Charge one NNI after any resolution,
        # regardless of debit, nomination, or which resolution looked best.
        union = {}
        for t in resolved:
            union[key(t)] = score(t)
            for neighbor in study.neighbors(t):
                union[key(neighbor)] = score(neighbor)
        row["nni"] = min(union.values())
        row["nni_count"] = len(union)
        # Releasing an edge touching the ternary creates four children
        # and a fixed exterior. Every other edge is covered by the NNIs.
        for path, _, arms in carrier.edges(tree):
            if len(arms) == 4:
                for t in study.binary_resolutions(arms):
                    other = carrier.replace(tree, path, t)
                    union[key(other)] = score(other)
        best = min(union.values())
        multiplicity = sum(v == best for v in union.values())
        for policy in POLICIES:
            fields, output = next(results)
            check(fields["start"] == row["star"], "wrong input price")
            check(fields["total"] == score(output), "wrong emitted price")
            check(key(output) in union, "outside one-edge menu")
            for name, value in fields.items():
                row[f"{policy}_{name}"] = value
        check(row["direct_total"] == best, "missed optimum")
        check(row["direct_candidates"] == len(union), "wrong offer count")
        check(row["direct_ties"] == multiplicity, "wrong tie count")
        check(
            best <= row["nni"] <= row["resolve_total"] <= row["ordinary_total"],
            "inconsistent menu ordering",
        )
        yield row


def verify(executable, folder, replay):
    natural = [
        row
        for idx, code in ((16, 36), (39, 313))
        for row in panel(executable, idx, code, True)
    ]
    rows = [row for idx in range(64) for row in panel(executable, idx, 0, False)]
    keys = (
        "original",
        "star",
        "pure",
        "ordinary_total",
        "resolve_total",
        "nni",
        "direct_total",
    )
    summary = {
        "count": len(rows),
        "prices": {k: sum(r[k] for r in rows) for k in keys},
        "strict_direct": {k: sum(r["direct_total"] < r[k] for r in rows) for k in keys},
        "work": {p: sum(r[f"{p}_work"] for r in rows) for p in POLICIES},
        "peak": {p: max(r[f"{p}_peak"] for r in rows) for p in POLICIES},
        "extra_gains": Counter(r["nni"] - r["direct_total"] for r in rows),
        "affected_founders": len(
            {r["case"] for r in rows if r["direct_total"] < r["nni"]}
        ),
    }
    ep.publish(
        folder,
        {
            "natural.tsv": ep.tsv(natural),
            "induced.tsv": ep.tsv(rows),
            "summary.json": ep.encode(summary),
        },
        replay,
    )
    print(json.dumps(summary, sort_keys=True))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("folder", type=Path)
    cli.add_argument("--build", type=Path, default=Path("/tmp/larch-ab/public"))
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    with TemporaryDirectory() as tmp:
        run = Path(tmp) / "five"
        compile_driver(args.build.resolve(), run)
        verify(run, args.folder, args.check)
