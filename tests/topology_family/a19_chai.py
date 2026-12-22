"""A19.1 challenge. Use founder observations, reserve the recovered Newicks for grading."""
import argparse
import csv
import json
from hashlib import sha256
from pathlib import Path
import subprocess

from campaign import table
from optimal import check

PUB = Path(__file__).resolve().parents[2] / "publication"
PILOT = PUB / "A19-plan/chai-partitions.tsv"
SEEDS = (3771, 3772, 3773)
METRICS = "arm sample operation work peak_bytes elapsed_ns"
FIELDS = ("arm sample tips sites partitions moves evaluations best_single bridge_clades bridge_arity "
          "bridge_resolutions spanning_options rejected_options forced_clades final_arity final_resolutions "
          "profiles joins score count")


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def read(path):
    with path.open() as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def result(path):
    return json.loads((path / "RESULT.json").read_bytes())


def execute(tool, source, directory, args=(), counts=False):
    commands = ("count-topologies", "verify-count") if counts else ("optimal-topologies", "verify-topologies")
    metrics = []
    for op, flag in zip(commands, ("--out", "--result"), strict=True):
        cmd = [tool, op, "--source", source, flag, directory, *args,
               "--memory-mib", "1024", "--work", "12000000000", "--seconds", "120"]
        proc = subprocess.run(cmd, capture_output=True, timeout=160)
        check(proc.returncode == 0, f"{directory} {op} failed {proc.stderr!r}")
        v = json.loads(proc.stdout)
        check(v["complete"] and v["operation"] == op, "incomplete invocation")
        metrics.append((op, v["work"], v["peak_bytes"], v["elapsed_ns"]))
    return metrics


def inputs(archive, p, pilot):
    folder = archive / f"p{p}"
    for seed in SEEDS:
        row = pilot[f"p{p}", seed]
        check(digest(folder / "clean.fasta") == row["fasta_sha256"] and
              digest(folder / "ua.txt") == row["ua_sha256"], "changed observations")
    masks = read(folder / "partitions.tsv")
    base = [int(masks[i*(p-1)]["left_hex"], 16) for i in range(4)]
    yield "base", 1, base
    for seed in SEEDS:
        row = pilot[f"p{p}", seed]
        selected = [int(v, 16) for v in row["left_masks"].split(",")]
        check(len(selected) == int(row["selected"]), "incomplete selected masks")
        yield f"pilot-{seed}", seed, selected
    for seed in SEEDS:
        yield f"search-{seed}", seed, []


def panel(tool, scope, out):
    out.mkdir(parents=True, exist_ok=False)
    (out / "requests").mkdir()
    pilot = {(r["sample"], int(r["seed"])): r for r in read(PILOT)}
    check(len(pilot) == 30, "changed pilot panel")
    archive = scope / "chai"
    metrics, observations, reduced = [], [], []
    for p in (2, 3):
        sample = f"p{p}"
        folder = out / "ordinary" / sample
        folder.parent.mkdir(exist_ok=True)
        for t in execute(tool, archive / sample / "founder.pb", folder, ["--bounded-chart", "--grammar"]):
            metrics.append(("ordinary", sample, *t))
    for p in range(2, 12):
        sample = f"p{p}"
        source = archive / sample / "founder.pb"
        width = len((source.parent / "ua.txt").read_text().strip())
        whole = (1 << width) - 1
        for arm, seed, selected in inputs(archive, p, pilot):
            args = ["--equal-partitions", "--seed", str(seed)]
            if selected:
                request = out / "requests" / f"{sample}.{arm}.tsv"
                table(request, "left_hex right_hex", [(hex(m), hex(m ^ whole)) for m in selected])
                args.extend(["--partitions", request])
            folder = out / arm / sample
            folder.parent.mkdir(exist_ok=True)
            for t in execute(tool, source, folder, args):
                metrics.append((arm, sample, *t))
            v = result(folder)
            check(v["physical_witness"] and v["complete"] and v["global_coverage"], "missing physical witness")
            for t in execute(tool, folder/"sample.pb", folder/"count", counts=True):
                metrics.append((arm, sample, *t))
            check(int(result(folder/"count")["distinct_topologies"]) == 1, "sample topology count")
            best = max(int(r["clades"]) for r in read(folder/"partitions.tsv"))
            fields = FIELDS.split()[8:-2]
            observations.append((arm, sample, v["leaves"], v["sites"], v["partitions"], v["moves"],
                                 v["evaluations"], best, *(v[x] for x in fields),
                                 v["minimum_changes"], v["represented_trees"]))
            core = out / "core" / arm / sample
            core.parent.mkdir(exist_ok=True, parents=True)
            flags = ["--equal-partitions", "--partitions", folder/"partition-core.tsv"]
            for t in execute(tool, source, core, flags):
                metrics.append(("core-" + arm, sample, *t))
            short = result(core)
            for k in ("bridge_clades", "bridge_resolutions", "minimum_changes", "represented_trees"):
                check(v[k] == short[k], "core disagreement")
            check(short["partitions"] == v["core_partitions"] and short["physical_witness"], "incomplete core")
            for t in execute(tool, core/"sample.pb", core/"count", counts=True):
                metrics.append(("core-" + arm, sample, *t))
            check(int(result(core/"count")["distinct_topologies"]) == 1, "core sample topology count")
            reduced.append((arm, sample, v["partitions"], v["core_partitions"], v["core_search_nodes"],
                            int(v["minimum_bridge_cover"]), short["bridge_clades"], short["forced_clades"],
                            short["minimum_changes"], short["represented_trees"]))
            print(*observations[-1], "core", v["core_partitions"], flush=True)
            table(out / "chai-core.tsv", "arm sample proposals kept visits minimum bridges forced score count", reduced)
            table(out / "chai-results.tsv", FIELDS, observations)
            table(out / "chai-metrics.tsv", METRICS, metrics)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("tool", type=Path)
    cli.add_argument("scope", type=Path)
    cli.add_argument("out", type=Path)
    args = cli.parse_args()
    panel(args.tool, args.scope, args.out)
