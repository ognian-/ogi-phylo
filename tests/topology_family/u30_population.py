"""Join the returned cuts to the A30 ledger. Only whole covers enter the total."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path

from a29_report import LIMITS, DOMAINS, STAGE, PRIORITY, percent
from campaign import table
from optimal import check
from u29_exchange import rows
from u30_frontier import PANEL, NEXT

BY_RANK = ("rank box piece path waves extra invalid reused carry_nodes cold_nodes carry_pivots "
           "cold_pivots carry_open cold_open closed incoming plain returned best")


def pieces(src):
    bids = defaultdict(list)
    for r in rows(src/"bids.tsv"):
        bids[int(r["group"]), int(r["leaf"])].append(r)
    rescan = {(int(r["group"]), int(r["leaf"]), r["bank"]): r for r in rows(src/"relaxed.tsv")}
    coarse, result = rows(src/"u30-groups.tsv"), rows(src/"u30-relaxed.tsv")
    check(len(coarse) == len(result) == 2, "wrong rank 502 cover")
    for group, (c, a) in enumerate(zip(coarse, result, strict=True), 1):
        m = int(a["incoming"])
        check(c["incoming"] == a["incoming"] and int(a["group"]) == int(c["group"]) == group and
              int(a["leaves"]) == int(c["leaves"]) == 73, "missing positive covers")
        old, fresh = Counter(), Counter()
        for i in range(1, 74):
            pair = bids.pop((group, i))
            check(len(pair) == 2 and int(pair[1]["rows"])-int(pair[0]["rows"]) == 49, "missing price")
            x, y = [], []
            for name, row in zip(("plain", "returned"), pair, strict=True):
                check(name == row["bank"] and int(row["bound"]) >= 0, "negative piece")
                v = w = int(row["bound"])
                if row["status"] != "ok":
                    extra = rescan.pop((group, i, name))
                    check(int(extra["bound"]) >= 0, "negative fallback")
                    w = min(v, int(extra["bound"]))
                    fresh["refused"] += extra["status"] != "ok"
                    old["refused"] += 1
                old[name] += v
                fresh[name] += w
                x.append(v)
                y.append(w)
            old["best"] += min(x)
            fresh["best"] += min(y)
        for obj, record in ((old, c), (fresh, a)):
            obj["best"] = min(obj["best"], m)
            check(all(obj[k] == int(record[k]) for k in ("plain", "returned", "refused", "best")),
                  "unreconciled group")
    check(not bids and not rescan, "unused group price")
    return result


def partition(row, prior=None):
    """Reconcile the initial cover, a cold restart or an extended partition."""
    start = int(prior["open"]) if prior else 1
    kept = int(prior["total_closed"]) if prior else 0
    recheck = int(prior["point"]) if prior else 0
    branches, closed, opened, pending, point, invalid, spent = (
        int(row[k]) for k in ("splits", "closed", "open", "pending", "point", "invalid", "spent"))
    check(int(row["carried"]) == kept and int(row["total_closed"]) == kept+closed
          and int(row["recheck"]) == recheck and 0 <= invalid <= recheck
          and min(branches, closed, pending) >= 0 and recheck-invalid <= point <= 1
          and spent == branches+closed+point-(recheck-invalid)
          and opened == start+branches-closed == point+pending
          and int(row["complete"]) == int(opened == 0), "lost branch")


def summarize(src, proof, dest):
    incoming = rows(proof/"limits.tsv")
    old = {int(r["rank"]): int(r["effective"]) for r in incoming}
    key = {int(r["rank"]): (int(r["box"]), int(r["piece"]), r["path"]) for r in incoming}
    check(len(incoming) == len(old) == 2092, "changed population")
    current = old.copy()
    groups = pieces(src/"groups")
    series, output = defaultdict(list), []
    for r in rows(src/"frontier/u30-frontier.tsv")+rows(src/"leaders/u30-leaders.tsv"):
        n = int(r["rank"])
        check(key[n] == (int(r["box"]), int(r["piece"]), r["path"]), "changed branch address")
        series[n].append(r)
    for n, cap in PANEL + NEXT:
        traces = series.pop(n)
        seed, carry, cold = traces[0], traces[1::2], traces[2::2]
        check(seed["arm"] == "seed" and seed["wave"] == "0"
              and len(carry) == len(cold) <= cap, "unpaired wave")
        partition(seed)
        previous = seed
        for i, (a, b) in enumerate(zip(carry, cold, strict=True), 1):
            check(a["arm"] == "carry" and b["arm"] == "cold" and int(a["wave"]) == int(b["wave"]) == i
                  and int(a["rows"]) == int(b["rows"]) > int(previous["rows"])
                  and previous["complete"] == "0",
                  "unmatched return")
            partition(a, previous)
            partition(b)
            if a["complete"] == "1" or b["complete"] == "1":
                check(i == len(carry) and a["point"] == b["point"] == "0", "contradictory closure")
            previous = a
        values = {k: old[n] for k in ("plain", "returned", "best")}
        if n == 502:
            check(sum(int(g["incoming"]) for g in groups) == old[n] and
                  all(key[n] == (int(g["box"]), int(g["piece"]), g["path"]) for g in groups),
                  "wrong group baseline")
            for k in values:
                values[k] = sum(min(int(g["incoming"]), int(g[k])) for g in groups)
        exhausted = max(int(r["complete"]) for r in traces)
        current[n] = 0 if exhausted else values["best"]
        check(0 <= current[n] <= min(values.values()) <= old[n], "unlicensed cap")
        output.append((n, *key[n], len(carry), int(previous["rows"])-int(seed["rows"]),
                       sum(int(a["invalid"]) for a in carry), sum(int(a["carried"]) for a in carry),
                       *(sum(int(a[k]) for a in arm) for k in ("spent", "pivots") for arm in (carry, cold)),
                       *(int((arm or [seed])[-1]["open"]) for arm in (carry, cold)), exhausted, old[n],
                       values["plain"], values["returned"], current[n]))
    check(not series, "extra rank")
    table(dest/"u30-d10.tsv", BY_RANK, output)
    table(dest/"limits.tsv", LIMITS, ((n, *key[n], old[n], v) for n, v in current.items()))
    live = sorted((n for n, v in current.items() if v), key=lambda n: (-current[n], key[n]))
    order = {n: i for i, n in enumerate(live, 1)}
    domains, counts = [], Counter()
    for r in rows(proof/"domains.tsv"):
        n = int(r["rank"])
        if n in order:
            counts[n] += 1
            domains.append((order[n], n, r["box"], r["piece"], r["parent"], r["path"], r["arithmetic"]))
    check(counts.keys() == order.keys(), "missing signed term")
    table(dest/"domains.tsv", DOMAINS, domains)
    marks = [n for n, _ in PANEL + NEXT]
    first = {**old, **{n: current[n] for n, _ in PANEL}}
    table(dest/"u30-stages.tsv", STAGE,
          ((name, sum(bank[n] < old[n] for n in marks), sum(bank[n] == 0 < old[n] for n in marks),
            sum(bank[n] for n in marks), sum(bank.values())) for name, bank in
           (("A30", old), ("primary", first), ("U30", current))))
    total = sum(current.values())
    table(dest/"u30-priorities.tsv", PRIORITY,
          ((order[n], n, *key[n], counts[n], percent(total-current[n], total),
            percent(total-sum(current[j] for j in live[:order[n]]), total), current[n]) for n in live[:32]))


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("unified", type=Path)
    p.add_argument("proof", type=Path)
    p.add_argument("dest", type=Path)
    a = p.parse_args()
    summarize(a.unified, a.proof, a.dest)
