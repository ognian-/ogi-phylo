"""Cross-check all restricted counts, literal overlaps and locked menus."""
from pathlib import Path
import json
import sys

from a18_accept_lock import PANELS, check, digest, read, write


def main():
    d = Path(sys.argv[1])
    counts = {(r["panel"], r["mode"]): int(r["named"]) for r in read(d / "d10-accept-graphs.tsv")}
    analyses, totals, splits, overlap, costs, summary, identities = [], [], [], [], [], [], []
    masks = set()
    for tag in PANELS:
        base, full = counts[tag,"before"], counts[tag,"after"]
        features = read(d / f"{tag}.features.tsv")
        steps = read(d / f"{tag}.steps.tsv")
        crossing = read(d / f"{tag}.overlaps.tsv")
        actions = read(d / f"{tag}.selected.tsv")
        frozen = read(d / f"{tag}.ranks.tsv")
        actual = [int(r["actual"]) for r in read(d / f"{tag}.solo.tsv")]
        for r in features:
            check(r["m"] not in masks,"leaked middle clade")
            masks.add(r["m"])
        check(len(actual) == len(features) == len(frozen) and min(actual)>0,"offer support")
        check(len(steps) == len(crossing) == 28 and len(actions) == 7168,"incomplete paired comparison")
        pair = list(map(int,(d / f"{tag}-intersection.tsv").read_text().split()))
        check(pair[15] == base and pair[16] == 0 and pair[17] == full-base, "lost protected language")
        check(pair[22] == 2*len(features) and pair[23] == pair[25] == pair[26] == 0 and pair[27] == sum(actual),
              "wrong unpaired or standalone mass")
        splits.append((tag, *pair))
        stats = list(map(int,(d/f"{tag}.meter").read_text().strip().split()))
        check(stats[:2] == [85,29], "unequal trial count")
        metered = []
        for action in ("produce","verify"):
            trial = json.loads((d/f"{tag}-full-{action}.json").read_text())
            check(trial["complete"] is True, "failed native check")
            metered.extend([trial["work"],trial["peak_bytes"]])
        costs.append((tag,*metered,*stats))
        total = sum(actual)
        scores = {(r["policy"], int(r["k"])):int(r["named"]) for r in steps}
        for r, cross in zip(steps,crossing,strict=True):
            policy,k = r["policy"],int(r["k"])
            key = policy,k
            check(key == (cross["policy"],int(cross["k"])), "row mismatch")
            n = scores[key]
            orders = [int(a["offer"]) for a in actions if a["policy"] == policy and int(a["k"])<=k]
            check(len(set(orders)) == len(orders) == k, "repeat purchase")
            if policy in frozen[0]:
                check(orders == [int(a[policy]) for a in frozen[:k]], "selection violates lock")
            affected = int(r["exterior"])+int(r["local"])
            check(affected == 295*int(r["step"]), "marked accounting")
            check(sum(actual[j] for j in orders) == int(r["standalone"]), "wrong standalone count")
            check(0 < n-base <= full-base and int(r["added"]) == n-base,"invalid gain")
            check(int(cross["only_policy"])+int(cross["common"]) == n and
                  int(cross["only_direct"])+int(cross["common"]) == scores["direct",k],"bad overlap")
            check(int(cross["literal"])+int(cross["mixed"]) == int(cross["repriced"]) <= full, "bad mixture")
            totals.append((tag,policy,k,f"{100*(n-base)/(full-base):.8f}",f"{100*int(r['standalone'])/total:.8f}",
                           f"{100*int(r['exterior'])/affected:.8f}",f"{100*int(r['batch_marginal'])/int(r['best_marginal']):.8f}"))
            analyses.append((tag,*r.values()))
            overlap.append((tag,*cross.values()))
        check(all(scores["joint",k] == scores["updated",k] for k in [16]), "initial update leak")
        first = steps[0]
        summary.append((tag, len(features), first["exact"], first["single_class"], first["single_exact"], base,
                        full, full-base, total, full-base-total))
        for suffix in ("features.tsv","ranks.tsv","steps.tsv","overlaps.tsv","selected.tsv","solo.tsv","splits.tsv"):
            name=f"{tag}.{suffix}"
            identities.append((digest(d/name),name))
    write(d / "d10-accept-steps.tsv","panel "+" ".join(steps[0]),analyses)
    write(d / "d10-accept-overlap.tsv","panel "+" ".join(crossing[0]),overlap)
    write(d / "d10-accept-ranking.tsv","panel policy k added_pct standalone_pct step_exterior_pct step_marginal_pct",totals)
    write(d / "d10-accept-summary.tsv","panel offers exact single_class single_exact old full added standalone mixtures",summary)
    write(d / "d10-accept-meter.tsv",
          "panel native_work peak_bytes verify_work verify_peak_bytes inside_passes reverse_passes inside_products outside_products",costs)
    write(d / "d10-accept-evolution.tsv",
          "panel old_classes new_classes pairs old_gone old_split spans_split max_images new_unseen new_merged spans_merged "
          "max_preimages equal_contexts gained_contexts lost_contexts crossed_contexts overlap dropped added dropped_local "
          "dropped_exterior added_local added_exterior novel_splits positive_alone best_alone add_zero add_one add_two add_three_plus",splits)
    (d / "d10-accept-results.sha256").write_text("".join(f"{h}  {name}\n" for h,name in identities))


if __name__ == "__main__":
    main()
