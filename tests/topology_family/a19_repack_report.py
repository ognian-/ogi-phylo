"""Audit all d10 prices, licensed integer cuts and disjoint refinements using Python integers."""
import argparse
from pathlib import Path

from a19_repack import ARCHIVES, check, masks, records, table
from a19_repack_branch import Queue, CHILD
from a19_repack_rows import Bank, Conditions, domains
from a19_repack_check import advance, verify
from a19_repack_cuts import driver as cut_audit, derive
from a19_repack_pairtest import driver as pair_audit


def tests(bank, panel, root):
    def reject(f):
        try:
            f()
        except AssertionError:
            return
        raise AssertionError("altered receipt accepted")

    q = (624, 656)
    check(q in bank.common and bank.common[q], "inapplicable control")
    reject(lambda: bank.check_core(q, set(), set()))
    need, ban, _, _ = panel[196, 193]
    cond = Conditions(bank, need, ban)
    cond.strengthen()
    row = next(records(root / "prices.tsv"))
    check((row["box"], row["piece"]) == ("196", "193"), "initial ranking")
    limit = bank.limit[row["level"]]
    verify(bank, cond, row, limit)
    reject(lambda: verify(bank, cond, dict(row, numerator=str(1 + int(row["numerator"]))), limit))
    reject(lambda: verify(bank, cond, dict(row, denominator="1"), limit))
    reject(lambda: verify(bank, cond, dict(row, packing=f"{limit}=1"), limit))
    reject(lambda: derive(cond, "round", 4, {0: 1}))
    reject(lambda: derive(cond, "cyclic", 5, {len(bank.rows): 1}))
    reject(lambda: derive(cond, "conflict", 2, {0: 1, 1: 1}))
    print("rejected 7 fabricated premises, prices and cuts", flush=True)


def report(bank, root, waves):
    bank.export(root)
    data = domains(bank, root)
    tests(bank, data, root)
    remaining = advance(bank, root)
    saved = cut_audit(bank, root, None)
    all_mass = sum(x[2] for x in bank.proof.domains.values())
    stats = []

    def measure(name, source):
        total = sum(v[2] for v in source.values())
        stats.append((name, len(source), f"{total/all_mass:.12g}",
                      max((v[3] for v in source.values()), default=0), total))
        print(*stats[-1][:-1], flush=True)

    measure("A18", bank.proof.domains)
    measure("fixed47", data)
    measure("repacked", remaining)
    measure("cuts", {k: v for k, v in remaining.items() if k not in saved})
    panel = {(*k, "0"): v for k, v in remaining.items()}
    audits = []
    for wave, limit in enumerate(waves, 1):
        panel, row = Queue(bank, root, None, wave).process(panel, limit)
        measure(f"wave{wave}", panel)
        audits.append(row)
    if waves == [0, 64, 24]:
        pair_audit(root, bank, None)
    table(root / "d10-repack-branches.tsv", "wave incoming visits marginals full prefix trim first strict "
          "pivots outgoing fraction_prev max_cells mass", audits)
    result = {k: v for k, v in panel.items() if k[:2] not in saved}
    measure("combined", result)
    table(root / "d10-repack.tsv", "arm pieces fraction_A18 max_cells mass", stats)
    table(root / "survivors.tsv", CHILD, ((*k, m, c, masks(need), masks(ban))
                                          for k, (need, ban, m, c) in sorted(result.items())))
    boxes = []
    for row in bank.proof.boxes:
        i = int(row["box"])
        members = [v for k, v in result.items() if k[0] == i]
        total = sum(v[2] for v in members)
        check(total <= int(row["mass"]), "weaker box")
        boxes.append((i, len(members), max((v[3] for v in members), default=0), total))
    check(sum(v[-1] for v in boxes) == stats[-1][-1], "incomplete exterior")
    table(root / "d10-repack-frontier.tsv", "box pieces max_cells mass",
          sorted(boxes, key=lambda row: (-row[3], row[0])))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("--data", type=Path, default=ARCHIVES)
    parser.add_argument("--waves", nargs="+", type=int, default=[0, 64, 24])
    args = parser.parse_args()
    report(Bank(args.data), args.run, args.waves)
