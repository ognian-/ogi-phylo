"""Exploratory T18 policy replay with exact, independent endpoint scoring.

Use exactly the pinned 101 T17 addresses, with or without reopening
initially invisible choices. Continue selected walks by the original
native TBR oracle, always paying for the final flat scan.
"""

from argparse import ArgumentParser
from collections import defaultdict
from itertools import islice
from pathlib import Path
from random import Random
from statistics import median

from a15_founder import Experiment, check, parse, proper, table, tags
from a15_founder_native import digest, read, tbr
from t16_founder_starts import DONOR
from t18_founder_addresses import Shape, apply, trajectories
from t18_founder_predict import Bank, attest

METHODS = ("frozen", "history", "timeline", "best")
COMPLETE = ("timeline", "best")
SENSITIVITY = ("shuffle", "reverse", "encoded")


def walk(e, bank, initial, name, mode, trace):
    home = Shape(e, proper(initial))
    priority = sorted(bank.known, key=lambda a: (-sum(r[2] for r in bank.events[a]), a))
    if mode in ("timeline", "reverse"):
        priority.sort(key=lambda a: median(row[1] for row in bank.events[a]), reverse=mode == "reverse")
    elif mode == "shuffle":
        Random(int(initial.key.hex()[:16], 16) + 18212).shuffle(priority)
    elif mode == "encoded":
        priority = []
    frozen = [a for a in priority if home.legal(a)]
    choices = frozen if mode == "frozen" else priority
    e.work.clear()
    board = initial
    cost = e.score(board)
    dormant, gain, rounds, accepted, gained = 0, 0, 0, 0, 0
    while True:
        t = Shape(e, proper(board))
        rounds += 1
        check(rounds <= 80, "invalid descent")
        best = cost
        proposed = []
        for act in choices:
            e.work["legality"] += 1
            if not t.legal(act):
                continue
            trial = apply(e, board, act)
            check(trial is not None, "invalid active address")
            number = e.score(trial)
            if number >= best:
                continue
            if mode == "best":
                best = number
                proposed = [(act, trial, number)]
            else:
                proposed.append((act, trial, number))
                board, best = trial, number
                t = Shape(e, proper(board))
        if not proposed:
            break
        for act, tree, value in proposed:
            accepted += 1
            hidden = int(not home.legal(act))
            dormant += hidden
            gain += hidden * (cost - value)
            gained += cost - value
            trace.append([name, mode, rounds, accepted, bank.known.index(act), hidden, cost, value, tree.key.hex()])
            cost, board = value, tree
    check(gained == initial.cost + e.fitch.join(initial.profile, e.fitch.leaves[0])[1] - best,
          "incorrect walk total")
    return board, [rounds, accepted, gained, dormant, gain, *(e.work[c] for c in
                   ("legality", "probe", "join", "reference"))]


def run(root, out, publish, controls):
    stem = 'control-' if controls else ''
    attest(out)
    e = Experiment(root)
    bank = Bank(out, e)
    verify = defaultdict(set)
    rows, trace, panel = [], [], []
    target = out / "advance"
    target.mkdir(exist_ok=True)
    for name, seq in trajectories(out).items():
        initial = Shape(e, parse(seq[0]["clades"])).render(e)
        source = e.score(initial)
        for mode in (SENSITIVITY if controls else METHODS):
            result, stats = walk(e, bank, initial, name, mode, trace)
            p, topo = e.score(result), proper(result)
            verify[p].add(topo)
            rows.append([name, mode, source, seq[-1]["score"], p, *stats, result.key.hex()])
            panel.append([name, mode, p, tags(topo)])
            if controls or mode in COMPLETE:
                e.export(result, target / f"{name}-{mode}.pb")
    e.verify(verify)
    table(out / f"{stem}walks.tsv", "lineage method score clades", panel)
    table(out / f"{stem}walk-paths.tsv", "lineage method round step id dormant before after key", trace)
    table(publish / f"t18-founder-{stem}walks.tsv",
          "lineage method source baseline score rounds steps saved reactivated hidden_gain legality probes joins "
          "prices key", rows)


def finish(root, out, publish, controls):
    stem = 'control-' if controls else ''
    attest(out)
    e = Experiment(root)
    e.memo = {}
    exe = root / "atg-reversals.kWiz1OWq/release/final/bin/larch3"
    check(digest(exe) == DONOR, "foreign native TBR")
    base = {r["lineage"]: r for r in read(out / "acquisition.tsv")}
    cases, timeline = [], []
    done = {}
    for r in read(publish / f"t18-founder-{stem}walks.tsv"):
        name, mode, key = r["lineage"], r["method"], r["key"]
        if (mode not in COMPLETE and not controls) or name.endswith("natural"):
            continue
        if key not in done:
            sample = f"{name}-{mode}"
            start = out / "advance" / f"{sample}.pb"
            scans = []
            stage = 0
            while True:
                folder = out / "resume" / sample / f"{stage}"
                for record in islice(tbr(e, exe, start, folder, name), 24):
                    start = folder / f"{record[1]}.pb"
                    timeline.append([sample, len(scans), record[4], record[5], record[10], record[13],
                                     record[2], record[3], start.relative_to(out)])
                    scans.append(record)
                if scans[-1][4] == scans[-1][5]:
                    break
                stage += 1
            check(scans[0][4] == int(r["score"]), "continuation start")
            done[key] = (sample, len(scans), sum(row[10] for row in scans), scans[-1][5],
                         scans[-1][3], str(start.relative_to(out)))
        sample, count, work, final, witness, path = done[key]
        cases.append([name, mode, base[name]["scans"], base[name]["tbr_work"], base[name]["terminal"],
                      r["score"], sample, count, work, final, final - int(base[name]["terminal"]), witness, path])
        print(name, mode, r["score"], final, count, flush=True)
    table(out / f"{stem}resume-paths.tsv", "sample step start end work both source target path", timeline)
    table(publish / f"t18-founder-{stem}resume.tsv", "lineage method scans work baseline advanced replay remaining "
          "remaining_work terminal regret sha256 file", cases)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("publish", type=Path)
    p.add_argument("--finish", action="store_true")
    p.add_argument("--controls", action="store_true")
    args = p.parse_args()
    (finish if args.finish else run)(args.root, args.out, args.publish, args.controls)
