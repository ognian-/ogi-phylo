"""Exploratory replay on the single T26 receiver that formed finite triples."""
from pathlib import Path

from a15_founder import check, table
from b26_block_freeze import opening
from b26_block_native import verify
from b26_block_run import subsets
from b27_block_delta import Stream
from b27_block_freeze import proposals
from t19_replan import literal_tree
from t25_install import dictionary
import t26_live

T26 = Path("larch3-A26-B26.aSa3Lwr5/temporal")
STRESS = ("step model price count new blockers triples finite called hits "
          "gap_exact both_exact actual_rights proposed_rights overlap")


def stress(tool, root, e, obs, out):
    folder, g, j = root/T26, 4, 2
    t26_live.START = 46101
    base, choices = opening(e, folder, g)
    path = t26_live.timeline(e, folder, g)
    menu = base | choices[j]
    opening_tree = path[0]["tree"]
    proposed = {(h, m): x for i, m, h, x in
                proposals(e, g, opening_tree, choices, base, dictionary(root), []) if i == j}
    memo = {}

    def inspect(p):
        if p not in memo:
            summary = Stream(e).advance(p)
            price, count, _, names = summary
            questions = sorted({q for b in names for q in subsets(b)})
            answers, _ = verify(tool, e, p, summary, questions, obs)
            finite = {b: answers[b] for b in names if len(b) == 3 and answers[b][0] != "inf"}
            memo[p] = price, count, set(names), finite
        return memo[p]

    prior = inspect(menu)
    actual = menu
    rows = []
    for h in (1, 2):
        actual |= literal_tree(path[h]["donor"])
        target = inspect(actual)[3]
        check(not prior[3] and len(target) == 64, "T26 triple control drift")
        for (k, m), p in [((h, "observed"), actual), *proposed.items()]:
            if k != h:
                continue
            price, count, bans, guess = inspect(p)
            hits = target.keys() & guess.keys()
            rows.append([h, m, price, count, len(bans-prior[2]), len(bans),
                         sum(len(b) == 3 for b in bans), len(target), len(guess), len(hits),
                         sum(guess[b][0] == target[b][0] for b in hits),
                         sum(guess[b] == target[b] for b in hits),
                         len(actual-menu), len(p-menu), len((actual & p)-menu)])
    table(out/"stress.tsv", STRESS, rows)
