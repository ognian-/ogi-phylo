"""B18 production, replay and independent language and witness checks.

python3 -B tests/topology_family/b18_rectangles.py LARCH3 NEW_WORK A18_ROOT
The A16 and A17 archives are siblings of A18_ROOT by default. A14_DATA
can point to their parent when A18_ROOT lives in scratch space. Use
--audit after A18_ROOT to recheck existing native outputs.
"""
import csv
import os
from pathlib import Path
import subprocess
import sys
from collections import defaultdict

from b17_rectangles import digest, read, rows
from independent import dataset
from signals import measurements


def table(path):
    with path.open() as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def factors(folder):
    return {int(row["factor"]): tuple(map(int, row["states"].split(",")))
            for row in table(folder / "rectangle-factors.tsv")}


def compare(cold, delta, edited):
    """Check every product as two unordered sums, including multiplicity."""
    assert digest(cold / "rectangles-support.tsv") == digest(delta / "rectangles-support.tsv")
    left = {key: tuple(sorted(xs)) for key, xs in factors(cold).items()}
    right = {key: tuple(sorted(xs)) for key, xs in edited.items()}
    same = left == right

    def canonical(body, dictionary):
        if body == b"-":
            return []
        return sorted(tuple(dictionary.get(int(part), (int(part),)) for part in link.split(b"/"))
                      for link in body.split(b";"))

    for (fields, raw), (g, body) in zip(rows(cold / "rectangles.tsv"),
                                       rows(delta / "rectangles.tsv"), strict=True):
        assert fields == g
        if not same or raw != body:
            assert canonical(raw, left) == canonical(body, right)


def membership(path, selected, root):
    """Independently recognize literal trees in each raw input by clade DP."""
    accepted = []
    found = 0
    relevant = {m for clades in selected.values() for m in clades}
    for fields, body in rows(path):
        m = int(fields.split(b"\t")[1], 16)
        ok = 0
        if m in relevant:
            allowed = sum(bit for bit, clades in selected.items() if m in clades)
            if body == b"-":
                ok = allowed
            else:
                for link in body.split(b","):
                    a, b = map(int, link.split(b"/"))
                    ok |= allowed & accepted[a] & accepted[b]
                    if ok == allowed:
                        break
        accepted.append(ok)
        if m == root:
            found |= ok
    return found


def check_trace(folder, sums, addresses, selected):
    if not addresses:
        return
    chosen = defaultdict(set)
    for i, (fields, body) in enumerate(rows(folder / "rectangles.tsv")):
        if i not in addresses:
            continue
        m = int(fields.split(b"\t")[1], 16)
        for tag, k, u, v, a, b in addresses.pop(i):
            x, y = map(int, body.split(b";")[k].split(b"/"))
            assert sums.get(x, (x,))[u] == a and sums.get(y, (y,))[v] == b
            chosen[tag].add(m)
    assert not addresses
    for bit, clades in chosen.items():
        assert clades == {m for m in selected[bit] if m.bit_count() > 1}


def audit(name, after, before, cold, base_cold, folder, basis):
    info = read(folder / "RESULT.json")
    assert info["grammar_sha256"] == digest(after) and info["base_sha256"] == digest(before)
    assert int(info["retained"]) + int(info["lost"]) == int(info["base_count"])
    assert int(info["retained"]) + int(info["gained"]) == int(info["named_count"])
    assert info["score"] == info["base_score"] == 629
    assert info["rules"] == info["verified_pairs"]
    target_sums = factors(folder)
    compare(cold, folder, target_sums)
    ranks, pin, cols = basis
    assert list(ranks) == [s.encode() for s in info["mask_order"]]
    selected = {}
    kinds = {"retained": 1, "gained": 2, "lost": 4}
    for tag, bit in kinds.items():
        stem = "witness" if bit == 1 else tag
        path = folder / (stem + ".pb")
        assert path.exists() == bool(int(info[tag]))
        if path.exists():
            assert digest(path) == info[stem + "_sha256"]
            score, _, clades, _ = measurements(path, ranks, pin, cols)
            assert score == 629 and len(clades) == 2 * len(ranks) - 1
            selected[bit] = clades
    new_addr, old_addr = defaultdict(list), defaultdict(list)
    for row in table(folder / "rectangle-update.tsv"):
        tag = kinds[row["kind"]]
        address = (old_addr if tag == 4 else new_addr)
        i, *rest = map(int, list(row.values())[1:])
        address[i].append((tag, *rest))
    check_trace(folder, target_sums, new_addr, selected)
    if old_addr:
        check_trace(base_cold, factors(base_cold), old_addr, selected)
    full = (1 << len(ranks)) - 1
    assert membership(before, selected, full) == sum(selected) & 5
    assert membership(after, selected, full) == sum(selected) & 3
    print(name, "verified", info["rules"], "pairs against full compilation and",
          info["support_rows"], "supports;", len(selected), "witnesses", flush=True)
    return info


def movement(test, info, base, target):
    """Exact variation before and after projection to a random proper clade."""
    old, new, common = (int(info[k]) for k in ("base_count", "named_count", "retained"))
    width = info["leaves"] - 2

    def support(directory, size):
        with (directory / "rectangles-support.tsv").open() as stream:
            counts = {m: int(n) for m, n in map(str.split, stream)}
        assert sum(counts.values()) == size * width
        return counts

    a, b = support(base, old), support(target, new)
    changes = [b.get(m, 0) * old - a.get(m, 0) * new for m in a.keys() | b.keys()]
    fresh = b.keys() - a.keys()
    gone = a.keys() - b.keys()
    tv_clade = sum(max(0, d) for d in changes)
    tv_tree = max(old, new) - common
    assert sum(changes) == 0 and tv_clade <= tv_tree * min(old, new) * width
    return [test, len(fresh), len(gone), sum(d > 0 for d in changes), sum(d < 0 for d in changes),
            sum(d == 0 for d in changes), tv_tree, max(old, new), tv_clade, old * new * width,
            sum(b[m] for m in fresh), (new - common) * width]


def main():
    exe, work, a18 = map(Path, sys.argv[1:4])
    root = Path(os.environ.get("A14_DATA", a18.parent))
    a16 = root / "larch3-A16-B16.MlbTX4vQ"
    a17 = root / "larch3-A17-B17.qrfvZtIE"
    donor = a16 / "acceptance/donors/pair"
    source = (a16 / "pool/pool.list").read_text().splitlines()[0]
    common = ["--source", source, "--shared-sides", "--memory-mib", "3072",
              "--work", "80000000000", "--seconds", "3600"]
    paths = dict(W=donor / "wave-1.tsv", S=donor / "splice.tsv", R=donor / "reprice.tsv",
                 P=a16 / "pool/both/closure.tsv", J=a17 / "acceptance/joint-result/repriced.tsv",
                 T=a17 / "expansion/target/closure.tsv", A=a18 / "acceptance/J-full/repriced.tsv")
    labels = dict(W="wave-1", S="splice", R="reprice")
    full = {k: labels.get(k, k) + "-full" for k in paths}
    which = sys.argv[5:] or "WS SR RW RR PJ PT JA".split()
    if sys.argv[4:5] != ["--audit"]:
        work.mkdir(parents=True)
        for k in sorted({s[1] for s in which}):
            output = subprocess.check_output([exe, "symbolic-topologies", *common, "--rectangles",
                                              paths[k], "--out", work / full[k]])
            (work / (full[k] + ".json")).write_bytes(output)
        for test in which:
            args = [*common, "--rectangle-base", paths[test[0]], "--rectangles", paths[test[1]]]
            for cmd, dest, log in [("symbolic-topologies", "--out", ".json"),
                                   ("verify-symbolic", "--result", ".verify.json")]:
                output = subprocess.check_output([exe, cmd, *args, dest, work / test])
                (work / (test + log)).write_bytes(output)

    if "WS" in which:
        # Force the work stop near the end. Nothing prepared may escape.
        for flag, limit in [("--max-limbs", 1), ("--memory-mib", 1),
                            ("--work", read(work / "WS.json")["work"] - 50)]:
            out = work / "stopped"
            trial = subprocess.run([exe, "symbolic-topologies", "--source", source,
                                    "--shared-sides", "--rectangle-base", paths["W"],
                                    "--rectangles", paths["S"], flag, str(limit), "--out", out],
                                   capture_output=True)
            assert trial.returncode == 3 and not out.exists(), trial.stderr

    plan = root / "larch3-A13-B13.Qmik1IPg/run/broad/target-d10"
    founder = root / "larch3-A4-B4.VoyOAP9S/run/search/warm/original/search/source.pb"
    names, cols, _, _, pin = dataset(founder, plan)
    basis = {s.encode(): i for i, s in enumerate(names)}, pin, cols
    independent = table(Path(__file__).resolve().parents[2] /
                        "publication/A17-B17/d10-accept-transitions.tsv")
    ref = {r["before"] + r["after"]: r for r in independent}
    ledger, prices, hashes, shifts = [], [], [], []
    metrics = ("base_count named_count retained gained lost states rules support_rows mapped_states "
               "reused_rows reused_counts state_splits reused_splits matched_pairs reused_pairs "
               "rectangles reused_products mixed_rows").split()
    for test in which:
        a, b = test
        cold = work / full[b]
        base_cold = a17 / "rectangles/shared" if a == "P" else work / full[a]
        info = audit(test, paths[b], paths[a], cold, base_cold, work / test, basis)
        shifts.append(movement(test, info, base_cold, cold))
        panel = labels.get(b, b)
        if b in "WSR":
            panel = "D-" + panel
        saved = a17 / "acceptance" / (panel + ".support.tsv")
        if b == "A":
            saved = a18 / "acceptance/J-after.support.tsv"
        assert digest(saved) == digest(cold / "rectangles-support.tsv")
        other = ref.get("D-" + labels[a] + "D-" + labels[b]) if test in ("WS", "SR") else ref.get(test)
        if other:
            assert [info[k] for k in ("retained", "lost", "gained")] == [
                other[k] for k in ("overlap", "dropped", "added")]
        if test == "JA":
            row = (a18 / "acceptance/J-intersection.tsv").read_text().strip().split("\t")
            assert [info[k] for k in ("retained", "lost", "gained")] == row[15:18]
        if test in ("PJ", "JA", "RR"):
            assert info["lost"] == "0"
        ledger.append([test, *(info[k] for k in metrics)])
        compare_to = read(work / (full[b] + ".json"))
        edited = read(work / (test + ".json"))
        verified = read(work / (test + ".verify.json"))
        assert edited["complete"] and verified["complete"]
        prices.append([test, compare_to["work"], info["base_compile_work"], info["target_compile_work"],
                       edited["work"] - info["base_compile_work"], edited["work"], verified["work"],
                       compare_to["peak_bytes"], edited["peak_bytes"], verified["peak_bytes"]])
        hashes.append([test, info["base_sha256"], info["grammar_sha256"], *[
            digest(work / test / f) if (work / test / f).exists() else "-" for f in (
                "RESULT.json", "rectangles.tsv", "rectangle-factors.tsv", "rectangles-support.tsv",
                "rectangle-update.tsv", "witness.pb", "gained.pb", "lost.pb")]])
    for stem, fields, data in [
            ("updates", ["case", *metrics], ledger),
            ("movement", ("case born gone higher lower equal tree_tv_num tree_tv_den clade_tv_num "
                          "clade_tv_den born_votes exclusive_votes").split(), shifts),
            ("costs", ("case fresh_work base_compile target_compile marginal_work producer_work "
                       "verifier_work fresh_peak producer_peak verifier_peak").split(), prices),
            ("hashes", "case base target result tape factors supports trace witness gained lost".split(), hashes)]:
        with (work / f"b18-{stem}.tsv").open("w") as f:
            writer = csv.writer(f, delimiter="\t", lineterminator="\n")
            writer.writerow(fields)
            writer.writerows(data)


if __name__ == "__main__":
    main()
