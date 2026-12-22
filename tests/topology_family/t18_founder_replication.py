"""Prospective replication after discovery of the timeline sweep on 341xx."""

from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path

from a15_founder import Experiment, check, parse, proper, table
from a15_founder_native import digest, read, tbr
from t16_founder_starts import DONOR
from t17_founder_starts import assignments
from t18_founder_acquire import trial
from t18_founder_addresses import Shape, apply, describe, trajectories
from t18_founder_predict import Bank, attest
from t18_founder_walk import walk

PIN = "0f2d43704743ed779d428b4206617e865813c30eaac4e99ec11632ed5d17c166"
WALK = "858ea1c957e583251f72b69c6e5a5c0c24d9b3db691102998a7b9c16cfb1958e"
METHODS = ("timeline", "shuffle")


def run(root, out, publish):
    attest(out)
    target = out / "validation"
    target.mkdir(exist_ok=True)
    spec = target / "protocol.txt"
    if not spec.exists():
        spec.write_bytes(Path(__file__).with_name("t18_founder_replication.txt").read_bytes())
    check(digest(spec) == PIN and digest(Path(__file__).with_name("t18_founder_walk.py")) == WALK,
          "replication specification")
    e = Experiment(root)
    bank = Bank(out, e)
    first = min(bank.known, key=lambda a: (-sum(r[2] for r in bank.events[a]), a))
    verify = defaultdict(set)
    traces, starts, histories, stats, rows = [], [], [], [], []
    seen = {r["key"] for r in read(out / "direct.tsv")}
    for seed in range(34301, 34313):
        path, meter = trial((root, target, seed, "de-novo"))
        histories.extend(path)
        stats.append(meter)
        origin, = (r for r in path if r[1] == "direct")
        n, key, clades = origin[0], origin[7], parse(origin[8])
        direct = Shape(e, clades)
        initial = direct.render(e)
        check(key == initial.key.hex() and key not in seen and direct.legal(first), "new direct input")
        seen.add(key)
        price = e.score(initial)
        chosen = apply(e, initial, first)
        prediction = e.score(chosen)
        starts.append([n, key, price, prediction, int(direct.legal(bank.xy))])
        verify[prediction].add(proper(chosen))
        for mode in METHODS:
            result, ledger = walk(e, bank, initial, n, mode, traces)
            value = e.score(result)
            verify[value].add(proper(result))
            pb = target / f"{n}-{mode}.pb"
            e.export(result, pb)
            rows.append([n, mode, price, value, *ledger, result.key.hex(), digest(pb)])
        print("validated inputs", n, flush=True)
    table(target / "starts.tsv", "lineage key price prediction XY", starts)
    table(target / "walks.tsv", "lineage mode origin endpoint rounds moves gain active hidden "
          "legality probes joins reference key pin", rows)
    table(target / "walk-paths.tsv", "lineage mode round step id dormant before after key", traces)
    files = ("protocol.txt", "starts.tsv", "walks.tsv", "walk-paths.tsv")
    (target / "lock.sha256").write_text(assignments(target, files))
    table(target / "parent-history.tsv", "lineage phase step path work sha256 score key clades", histories)
    table(target / "acquisition.tsv", "lineage entry direct terminal work audit scans tbr_work two_ended", stats)
    paths = trajectories(target)
    draws = {r["lineage"]: r for r in read(target / "starts.tsv")}
    baseline = {r["lineage"]: r for r in read(target / "acquisition.tsv")}
    native = root / "atg-reversals.kWiz1OWq/release/final/bin/larch3"
    check(digest(native) == DONOR, "TBR binary changed")
    result, audit = [], []
    e.memo = {}
    actual = {}
    for n, seq in paths.items():
        prev = Shape(e, parse(seq[0]["clades"]))
        uses = []
        for i, t in enumerate(seq[1:6]):
            after = Shape(e, parse(t["clades"]))
            action = describe(e, prev, after, t["key"])
            check(action, "unrecoverable action")
            uses.append(action)
            prev = after
        actual[n] = int(bank.xy in uses)
    for r in read(target / "walks.tsv"):
        n, mode = r["lineage"], r["mode"]
        sample = f"{n}-{mode}"
        witness = target / f"{sample}.pb"
        check(digest(witness) == r["pin"], "changed proposal")
        scans = list(tbr(e, native, witness, target / sample, n))
        check(int(r["endpoint"]) == scans[0][4], "rescore mismatch")
        for step in scans:
            audit.append([sample, step[1], step[4], step[5], step[10], step[2], step[3]])
        done = scans[-1][5]
        base = baseline[n]
        result.append([n, mode, draws[n]["prediction"], paths[n][1]["score"], draws[n]["XY"],
                       actual[n], base["direct"], base["scans"], base["tbr_work"], base["terminal"],
                       r["endpoint"], r["legality"], r["probes"], r["joins"], len(scans), scans[-1][11],
                       done, done - int(base["terminal"])])
    e.verify(verify)
    check(assignments(target, files) == (target / "lock.sha256").read_text(), "altered forecast")
    table(target / "resume-paths.tsv", "sample step start end work source target", audit)
    table(publish / "t18-founder-replication.tsv", "lineage mode prediction native XY observed origin scans "
          "work baseline prefix legality probes joins remaining remaining_work final regret", result)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("publish", type=Path)
    args = p.parse_args()
    run(args.root, args.out, args.publish)
