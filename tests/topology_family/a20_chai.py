"""A20.1 one-site exchanges on conditional and certified supports."""
import argparse
from collections import Counter
import json
from pathlib import Path
import subprocess

from a19_chai import check, digest, read, result, table
from a19_chai_audit import decode
from a19_chai_controls import source as miniature
from independent import replay

A19 = "larch3-A19-B19.eMcgLgLA"
SCOPE = "larch3-A19-scope.heWTVg5s"
SIGNED = "larch3-A18-B18.gDtsiCTc/transfer/survivors.tsv"
COLD = "larch3-r21.e5SIe8JE/candidate/panels"


def observe(path):
    g = replay.native(path)
    obs, _, _, cost, _ = replay.parse_tree(g, literal=True)
    names = sorted(obs)
    columns = [bytearray([1 << b"ACGT".index(x)])*(len(names)+1) for x in g.reference.upper()]
    for i, name in enumerate(names):
        for s, m in obs[name]:
            columns[s-1][i] = m
    mut = Counter(k for _, _, _, mutations in g.edges for k, _ in mutations)
    check(sum(mut.values()) == cost, "redundant witness changes")
    pins = replay.bound["reference_and_observations_pin"](obs, g.reference, g.reference_id)
    return [x.decode() for x in names], columns, mut, pins


def groups(path):
    return [tuple(sorted(map(int, row["sites"].split(",")))) for row in read(path)]


def floor(columns, block):
    return len(set(zip(*(columns[i-1] for i in block)))) - 1 if block else 0


def cases(data, out):
    tight = data/A19/"tight/full"
    pressure = data/A19/"pressure/corrected"
    src = lambda d: data/COLD/("public" if d == "d10" else "validation")/"cold"/d/"solution/witness.pb"
    for d in ["d7", "d8", "d9"]:
        f = tight/d
        cert = result(f)
        check(cert["source_sha256"] == digest(src(d)) and cert["complete"], "wrong hierarchy")
        rows = read(f/"ranges.tsv")
        eligible = [b for b, r in zip(groups(f/"ranges.tsv"), rows, strict=True) if r["tight"] == "all"]
        full = (1 << cert["leaves"])-1
        hierarchy = {int(r["mask"], 16) for r in read(f/"hierarchy.tsv")} - {full}
        for mode, signs in [("free", set()), ("hierarchy", hierarchy)]:
            yield f"{d}-{mode}", src(d), eligible, signs, set()
    for d in ["d2", "d6", "d10"]:
        path = pressure/d
        v = result(path)
        check(v["source_sha256"] == digest(src(d)), "wrong price source")
        _, cols, changes, _ = observe(src(d))
        all_blocks = groups(path/"pressure-families.tsv")
        paid = [b for b in all_blocks if sum(changes[i] for i in b) == floor(cols, b)]
        yield f"{d}-witness", src(d), paid, set(), set()
        if d == "d6":
            pinned = [b for b, row in zip(all_blocks, read(path/"pressure-families.tsv"), strict=True)
                      if int(row["weight"]) > v["scaled_gap"]]
            check(len(pinned) == 2, "pinned d6")
            yield "d6-pinned", src(d), pinned, set(), set()
    f = pressure/"fixed"
    key = lambda r: (int(r["box"]), int(r["piece"]))
    check(digest(data/SIGNED) == result(f)["domains_sha256"], "wrong signed cover")
    original = {key(r): r for r in read(data/SIGNED)}
    last = {key(r): r for r in read(f/"pressure-steps.tsv")}
    blocks = groups(f/"pressure-families.tsv")
    seen = set()
    for r in sorted(read(f/"pressure.tsv"), key=lambda r: (-int(r["mass"]), key(r))):
        if r["outcome"] not in ("same", "narrow"):
            continue
        k = key(r)
        forced = last[k]["forced_blocks"]
        if "," not in forced:
            continue
        ids = list(map(int, forced.split(",")))
        if len(ids) in seen:
            continue
        seen.add(len(ids))
        required = decode(original[k]["required"]) | decode(r["additions"])
        yield f"d10-{k[0]}-{k[1]}", src("d10"), [blocks[i] for i in ids], required, decode(original[k]["forbidden"])
    chai = data/SCOPE/"chai/p4/founder.pb"
    m = int(read(data/A19/"chai/pivots/pivot-3771/p4/partition-core.tsv")[0]["left_hex"], 16)
    yield "p4", chai, [tuple(i+1 for i in range(13) if ((m >> i) & 1) == b) for b in (0,1)], set(), set()
    for label, obs in [("cube", ["AAA","ACA","CAA","CCA","CCC"]),
                       ("strict", ["AAA","CAA","ACA","AAC","CCA","CAC"]),
                       ("duplicate", ["ACA","ACA","AAC","CCA","AAA"])]:
        path = out/f"{label}.pb"
        if not path.exists():
            miniature(path, "AAA", obs)
        yield label, path, [(1,2), (3,), (1,3), (2,), (2,3), (1,)], set(), set()


def invoke(tool, operation, source, spec, output, *extra, expect=True):
    flag = "--out" if operation == "plan-topologies" else "--result"
    args = [tool, operation, "--source", source, "--pivot-blocks", spec, flag, output, *extra]
    proc = subprocess.run(args, capture_output=True, timeout=160)
    if expect:
        check(proc.returncode == 0, f"{args}: {proc.stderr!r}")
        v = json.loads(proc.stdout)
        check(v["operation"] == operation and v["complete"], "incomplete invocation")
        return [v[k] for k in ("work","peak_bytes","elapsed_ns")]
    check(proc.returncode != 0 and not json.loads(proc.stderr)["complete"], "accepted invalid result")
    if flag == "--out":
        check(not output.exists() and not list(output.parent.glob(output.name+".tmp.*")), "output after stop")
    return json.loads(proc.stderr)["error"]


def run(tool, data, out):
    out.mkdir(exist_ok=False)
    signed, metrics = [], []
    for name, source, supports, must, ban in cases(data, out):
        folder = out/name
        spec = out/f"{name}.tsv"
        rows = [("require", format(x,"x")) for x in sorted(must)] + [("forbid", format(x,"x")) for x in sorted(ban)]
        rows += [("tight", ",".join(map(str, b))) for b in supports]
        table(spec, "kind value", rows)
        for op in ("plan-topologies", "verify-plan"):
            metrics.append([name, op, *invoke(tool, op, source, spec, folder)])
        v = result(folder)
        signed.append((name, len(supports), len(must), len(ban), digest(source), digest(spec), digest(folder/"RESULT.json")))
        print(name, v["exchanges"], v["equal"], v["strict"], v["trials"], metrics[-2][2], flush=True)
        table(out/"chai-inputs.tsv", "case supports required forbidden source input result", signed)
        table(out/"chai-runtime.tsv", "case operation work peak_bytes elapsed_ns", metrics)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("tool", type=Path)
    cli.add_argument("data", type=Path)
    cli.add_argument("out", type=Path)
    args = cli.parse_args()
    run(args.tool, args.data, args.out)
