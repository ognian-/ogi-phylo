"""When can a pointwise dominated action be safely removed?"""

import argparse
from pathlib import Path

from adapt_value import Portfolio
from adapt_value_grade import table
from adapt_value_lock import ACTIONS, inputs, publish, require


def retained(menu, preserve_information=True):
    """Dominance with a strict score improvement somewhere avoids cycles."""

    def dominates(a, b):
        if menu.terminal[a] == menu.terminal[b] or any(
            x > y for x, y in zip(menu.terminal[a], menu.terminal[b], strict=True)
        ):
            return False
        # The observation under b must be a function of that under a.
        return not preserve_information or len(
            set(zip(menu.columns[a], menu.columns[b], strict=True))
        ) == len(set(menu.columns[a]))

    return [b for b in menu.actions if not any(dominates(a, b) for a in menu.actions)]


def contrast(menu, names, plan, case, cap):
    j = plan.action
    reduced = Portfolio(
        menu.w, [[x for k, x in enumerate(row) if k != j] for row in menu.rows]
    )
    lost = reduced.adaptive(cap)[0].loss - plan.loss
    for a in menu.actions:
        if menu.terminal[j] == menu.terminal[a] or any(
            x > y for x, y in zip(menu.terminal[a], menu.terminal[j], strict=True)
        ):
            continue
        for trace, weight, best in zip(menu.rows, menu.w, menu.winners, strict=True):
            branch = dict(plan.children)[trace[j]].action
            yield {
                "case": case,
                "cap": cap,
                "first": names[j],
                "dominator": names[a],
                "removed_loss_n": lost,
                "weight": weight,
                "first_path": ",".join(map(str, trace[j])),
                "dominator_path": ",".join(map(str, trace[a])),
                "next": names[branch] if branch is not None else "",
                "best": best,
                "winners": ",".join(
                    names[k] for k in menu.actions if trace[k][-1] == best
                ),
            }


def study(root, cohort, check):
    records, weights, values, _ = inputs(root, cohort)
    rows = []
    details = []
    for i, f in enumerate(records):
        names = f["queue"]["full"]
        data = values[i][:, [ACTIONS.index(x) for x in names], :]
        all_actions = Portfolio(weights[i], data)
        full = {k: all_actions.adaptive(k)[0] for k in (2, 3)}
        for rule in ("scores", "refinement"):
            keep = retained(all_actions, rule == "refinement")
            menu = Portfolio(weights[i], data[:, keep, :])
            for cap, base in full.items():
                policy = menu.adaptive(cap)[0]
                delta = (policy.loss - base.loss, policy.calls - base.calls)
                require(
                    delta >= (0, 0) and (rule == "scores" or delta == (0, 0)),
                    "invalid dominance",
                )
                if delta[0] > 0 and base.action not in keep:
                    details.extend(contrast(all_actions, names, base, f["case"], cap))
                rows.append(
                    {
                        "case": f["case"],
                        "rule": rule,
                        "cap": cap,
                        "original": len(all_actions.actions),
                        "kept": len(keep),
                        "loss_n": delta[0],
                        "extra_calls_n": delta[1],
                        "first": names[base.action],
                        "new_first": names[keep[policy.action]],
                        "actions": ",".join(names[k] for k in keep),
                    }
                )
    publish(root / "value" / cohort / "dominance.tsv", table(rows), check)
    if details:
        publish(root / "value" / cohort / "counterexample.tsv", table(details), check)
    for rule in ("scores", "refinement"):
        selected = [r for r in rows if r["cap"] == 2 and r["rule"] == rule]
        print(
            cohort,
            rule,
            "total",
            sum(r["original"] for r in selected),
            "kept",
            sum(r["kept"] for r in selected),
            "lost",
            sum(r["loss_n"] for r in selected) / 120,
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("cohort", choices=("history", "fresh"))
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    study(args.archive.resolve(), args.cohort, args.check)
