"""Measure proposed inequalities, even when no stronger proof is published."""

import argparse
import json
import shlex
import subprocess
import tempfile
from pathlib import Path

from adapt_separate_trial import audit
from flow_records import require, sha
from phase_records import arguments, encode, inputs, point_file, read, table
from phase_records_effects import decode, evaluate

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "src/topology_certify_counter.cpp"
TRACE = r"""
    fprintf(stderr, "%c %lu %lu %lu", mode, uint64_t(p.tips), p.debit, p.mask);
    for (size_t j = 0; j < p.tips + p.width; ++j) {
      auto a = labels[p.first+j];
      fprintf(stderr, " %lu %lu", a.block, a.tip);
    }
    fprintf(stderr, "\n");
"""


def build(build_root, folder):
    cmd = json.loads((build_root / "compile_commands.json").read_text())
    target = next(item for item in cmd if Path(item["file"]).resolve() == SRC)
    compiler = shlex.split(target["command"].split(" -o ")[0])
    obj = folder / "trace.o"
    exe = folder / "trace"
    copy = folder / "trace.cpp"
    src = SRC.read_text()
    # Read-only trace points. The compiled production object is unmodified.
    tag = "      if (!price(p)) return false;"
    publish = "    if (p.mask) {\n      ++job.point_kept;"
    require(src.count(tag) == src.count(publish) == 1, "trace locations changed")
    src = src.replace(tag, tag + TRACE.replace("mode,", "'o',"))
    src = src.replace(publish, TRACE.replace("mode,", "'k',") + publish)
    copy.write_text("#include <stdio.h>\n" + src)
    subprocess.run(
        [*compiler, "-I", ROOT / "src", "-c", copy, "-o", obj],
        cwd=build_root,
        check=True,
    )
    link = subprocess.check_output(
        ["ninja", "-C", build_root, "-t", "commands", "larch3"], text=True
    ).splitlines()[-1]
    command = [
        field
        for field in shlex.split(link.split("&&")[1])
        if not field.startswith("-Wl,--dependency-file=")
    ]
    command[command.index("-o") + 1] = exe
    command.insert(command.index("liblarch3_runtime.a"), obj)
    subprocess.run(command, cwd=build_root, check=True)
    return exe


def launch(q, spec, mode, binary, temp, folder):
    name = spec["case"]
    argv = arguments(spec, "record")
    argv[2] = q.parent / spec["lower_owner"] / "source.pb"
    argv[3] = q.parent / argv[3]
    argv[7] = "1"
    read(argv[2], spec["lower_source_file_sha256"])
    read(argv[3], spec["lower_proof_sha256"])
    (temp / "points.txt").write_bytes(point_file(q / "records", name, mode))
    (temp / "proof.txt").unlink(missing_ok=True)
    row = subprocess.run(
        [binary, *argv], cwd=temp, capture_output=True, check=True, timeout=520
    )
    require(b"status=verified" in row.stdout, "incomplete run")
    (folder / "trace.txt").write_bytes(row.stderr)
    (folder / "stdout").write_bytes(row.stdout)


def extract(folder, points):
    report = dict(s.split("=") for s in (folder / "stdout").read_text().split()[1:])
    slates = {"o": {}, "k": {}}
    keep = []
    hits = {"o": 0, "k": 0}
    covered = 0
    for line in (folder / "trace.txt").read_text().splitlines():
        stage, *fields = line.split()
        tips, debit, mask, *v = map(int, fields)
        ranks = v[1 : 2 * tips : 2]
        require(stage in slates and tips in (0, 4, 5, 6, 7), "type")
        require(ranks == sorted(set(ranks)) and not any(v[: 2 * tips : 2]), "tip order")
        factors = list(zip(v[2 * tips :: 2], v[2 * tips + 1 :: 2], strict=True))
        key = (bool(tips), tuple(factors), debit)
        require(key not in slates[stage], "alias")
        require(len(factors) == len(dict(factors)), "repeated site")
        hit = sum(
            (sum(w * x[i - 1] for i, w in factors) < debit) << j
            for j, x in enumerate(points)
        )
        require(hit == mask, "exact point mask disagreement")
        hits[stage] += int(mask != 0)
        if stage == "k":
            covered |= mask
        if tips:
            if stage == "o":
                keep.append({"ranks": ranks, "factors": factors, "rhs": debit})
        else:
            require(
                debit == 2 and len(factors) == 3 and all(w == 1 for _, w in factors),
                "unexpected triangle",
            )
        slates[stage][key] = dict(factors), debit
    require(len(slates["o"]) == int(report["point_offers"]), "lost nominees")
    require(set(slates["k"]) <= set(slates["o"]), "lost support")
    require(
        hits["o"] == int(report["point_hits"])
        and hits["k"] == int(report["point_kept"]),
        "hit count mismatch",
    )
    require(
        covered.bit_count() == int(report["point_covered"]), "coverage disagreement"
    )
    require(
        sum(k[0] for k in slates["k"]) == int(report["shape_added"]),
        "admitted shape count",
    )
    return slates, keep, report


def run(q, build_root, out, check):
    if not check:
        out.mkdir(parents=True)
    results = []
    with tempfile.TemporaryDirectory() as work:
        temp = Path(work)
        binary = None if check else build(build_root, temp)
        for spec in inputs(q.parent):
            name = spec["case"]
            if name not in ("d1", "d3", "d4"):
                continue
            train = decode(point_file(q / "records", name, "counter"))
            held = decode(point_file(q / "records", name, "held"))
            restored = decode(point_file(q / "records", name, "restored"))
            source = q.parent / spec["lower_owner"] / "source.pb"
            for mode in ("counter", "shuffled"):
                folder = out / (name + "-" + mode)
                if not check:
                    folder.mkdir()
                    launch(q, spec, mode, binary, temp, folder)
                hints = decode(point_file(q / "records", name, mode))
                slates, support, report = extract(folder, hints)
                checks = audit(source, [support])
                require(sum(s[1] for s in checks) == len(support), "unchecked shape")
                detail = {
                    "sankoff": checks,
                    "trace": sha((folder / "trace.txt").read_bytes()),
                }
                for stage, slate in slates.items():
                    stats, game = evaluate(slate, train, held, restored)
                    detail[stage] = game
                    stats = {
                        "case": name,
                        "mode": mode,
                        "stage": stage,
                        "work": int(report["work"]),
                        **stats,
                    }
                    results.append(stats)
                    print(stats, flush=True)
                path = folder / "audit.json"
                if not check:
                    path.write_bytes(encode(detail))
                require(path.read_bytes() == encode(detail), "game changed")
    if check:
        with tempfile.TemporaryDirectory() as work:
            temp = Path(work) / "summary-restored.tsv"
            table(temp, results)
            require(
                temp.read_bytes() == (out / "summary-restored.tsv").read_bytes(),
                "changed results",
            )
    else:
        table(out / "summary-restored.tsv", results)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("build", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.build.resolve(), args.out.resolve(), args.check)
