"""Branch over matched probe descendants with and without a learned conflict library."""
import argparse
from pathlib import Path

from a19_binary import independent
from a19_repack import ARCHIVES, check, masks, pin, records, table
from a19_repack_branch import CHILD, Queue, ledger
from a19_repack_rows import Bank
from a20_crossprice import Atlas, wave8

VISITS = 16
STAT = "arm incoming visits marginals full prefix trim first strict pivots outgoing fraction_prev max_cells mass"


class Branch(Queue):
    def __init__(self, bank, run, fit, wave, atlas):
        super().__init__(bank, run, fit, wave)
        self.atlas = atlas
        self.children = {}

    def strengthen(self, cond, weights=None):
        super().strengthen(cond, weights)
        if self.atlas:
            self.atlas.transfer(cond)
            if weights is not None:
                for k in weights.keys() & self.atlas.indices.keys():
                    check((k in cond.raised) == self.atlas.prove(cond, k), "invalid branch lift")

    def refine(self, key, source):
        result = super().refine(key, source)
        self.children[key] = result
        if not self.fit:
            for child, (need, ban, mass, _) in result.items():
                check(source[0] <= need and source[1] <= ban and
                      independent(self.bank.proof.n, need, ban) == mass, "bad branch descendant")
        return result


def excluded(file):
    rows = list(records(file, ["box", "piece", "path"]))
    out = {(int(r["box"]), int(r["piece"]), r["path"]) for r in rows}
    check(len(out) == len(rows), "duplicate exclusion")
    return out


def describe(arm, population):
    return (arm, len(population), len({k[0] for k in population}),
            max((v[3] for v in population.values()), default=0), sum(v[2] for v in population.values()))


def combine(root, probe, panel, replacements):
    original = wave8(root)
    coupled = {(int(r["box"]), int(r["piece"]), r["path"]) for r in records(root / "survivors.tsv")}
    locks = excluded(root / "lock-excluded.tsv")
    check(coupled <= original.keys() and locks <= original.keys(), "foreign elimination")
    retained = coupled-locks
    def inherited(key):
        parent = (*key[:2], key[2].split("@")[0])
        check(parent in original and all(original[parent][i] <= probe[key][i] for i in (0, 1)),
              "unsigned descent")
        return parent in retained
    keep = {k for k in probe if inherited(k)}
    final = {k: panel[k] for k in panel.keys() & keep}
    stats = [describe("wave8", original), describe("probes", probe),
             describe("coupled_locks", {k: probe[k] for k in keep}), describe("separate", final)]
    coherent = excluded(root / "coherent-excluded.tsv")
    check(coherent <= panel.keys(), "unknown shared-index domain")
    keep.difference_update(coherent)
    for k in coherent:
        final.pop(k, None)
    stats.append(describe("coherence", final))
    left, right = replacements
    rows = []
    check(left.keys() == right.keys(), "unequal origins")
    for k in left:
        eligible = k in keep
        a, b = [sum(x[2] for x in z[k].values()) for z in replacements]
        choice = "control" if a <= b else "coupled"
        selected = left[k] if a <= b else right[k]
        rows.append((*k, int(eligible), choice, panel[k][2], a, b))
        if eligible:
            final.pop(k)
            check(not final.keys() & selected.keys(), "overlap")
            final.update(selected)
    stats.append(describe("branches", final))
    table(root / "d10-frontier.tsv", "stage domains boxes max_cells mass", stats)
    table(root / "d10-selection.tsv", "box piece path eligible selected prior direct coupled", rows)
    table(root / "leaves-9.tsv", CHILD, ((*k, m, c, masks(need), masks(ban))
          for k, (need, ban, m, c) in sorted(final.items())))
    print("relative to wave 8", stats[-1][-1]/stats[0][-1])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    parser.add_argument("--data", type=Path, default=ARCHIVES)
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    root = args.work
    source = root.parent / "forecast"
    pin(source / "leaves-probe.tsv", "1b21d369491d018b325e4a0f9325ea695c9f53bf5decdb512fd0d286de24d679")
    probe = ledger(source, "probe")
    dropped = excluded(root / "excluded.tsv")
    check(dropped <= probe.keys(), "unknown adaptive case")
    panel = {k: v for k, v in probe.items() if k not in dropped}
    bank = Bank(args.data)
    results, rows = [], []
    for arm in ("control", "coupled"):
        atlas = None
        if arm == "coupled":
            atlas = Atlas(bank)
            atlas.install(root)
        solver = None
        if not args.verify:
            from a19_repack_fit import Fit
            solver = Fit(bank, "trees", rows=list(bank.rows))
        branch = Branch(bank, root, solver, arm, atlas)
        _, row = branch.process(panel, VISITS)
        rows.append(row)
        results.append(branch.children)
    if args.verify:
        table(root / "d10-branches.tsv", STAT, rows)
        combine(root, probe, panel, results)


if __name__ == "__main__":
    main()
