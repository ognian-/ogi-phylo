"""Exploratory dissection of a new finite triple on an alternate T26 history."""
from itertools import product

from a15_founder import check, proper, table, tags
from b26_block import census
from b26_block_freeze import opening
from t18_policy import price
from t19_replan import literal_tree
from t20_menu import encode
from t24_predict import distribution
from t25_response_acquire import Physical
from t26_live import timeline

ROOT = int("19120000000000000000000000000000", 16)


def witness(data, temporal, out):
    e = Physical(data, "d10")
    base, offers = opening(e, temporal, 4)
    path = timeline(e, temporal, 4)
    packet = offers[2]
    donor = literal_tree(path[1]["donor"])-base-packet
    full = base | packet | donor
    t, = [f for f in census(e, full)[2] if f.root == ROOT]
    parts = [frozenset(labels) for code, labels in t.classes.values()]
    check(len(parts) == t.mass == 3 and all(len(p) == 4 for p in parts), "changed local factor")
    old, = [p for p in parts if p <= base]
    new, = [p for p in parts if p <= donor]
    check(packet in parts and len(donor) == 20, "wrong origin")
    outside = donor-new
    bans = frozenset().union(*parts)
    table(out/"origins.tsv", "group packet root source rules",
          [[4, 2, hex(ROOT), label, encode(x)] for label, x in
           (("old", old), ("packet", packet), ("incoming", new), ("remainder", outside))])
    inside = sorted(packet | new)
    panels = []
    for grant in (False, True):
        for k in range(256):
            subset = {r for j, r in enumerate(inside) if k >> j & 1}
            menu = base | subset | (outside if grant else set())
            p, n, pairs = price(e, menu)
            scalar = 65536 if grant else 262144
            check(p == 651-grant and n == scalar*(1+(packet <= subset)+(new <= subset)),
                  "partial completion changed price or population")
            panels.append([int(grant), k, len(subset & packet), len(subset & new), p, n, pairs])
    table(out/"panels.tsv", "remainder mask packet donor price winners pairs", panels)

    records, checks = [], []
    menu = base | packet
    for i, row in enumerate(path):
        if i:
            menu |= literal_tree(row["donor"])
        if i not in (1, 2, len(path)-1):
            continue
        p, n, _ = price(e, menu)
        root = {r for r in menu if r[0] == ROOT}
        # Check equality by containment at the same price and count.
        p0, n0, build, _ = distribution(e, menu-(bans | root))
        tree = build(0)
        check(literal_tree(tree) <= menu-(bans | root) and e.score(tree) == p0 and
              p0 == p+1 and 3*n0 == n, "wrong fallback language")
        tested = 0
        for ban in [bans, root, *map(set, product(*parts))]:
            q, count, pairs = price(e, menu-ban)
            check((q, count) == (p0, n0), "unequal avoidance language")
            checks.append([i, encode(ban), q, count, pairs])
            tested += 1
        check(tested == 66, "wrong number of bans")
        records.append([4, 2, i, hex(ROOT), p, n, len(root), 64, p0, n0, n+n0, tree.key.hex(),
                        tags(proper(tree))])
    table(out/"dissection.tsv", "group packet delay root price winners root_rules triples "
          "avoid_price avoid_count toll_count key clades", records)
    table(out/"intersection.tsv", "delay ban price count pairs", checks)
