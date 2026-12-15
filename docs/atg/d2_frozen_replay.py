"""Reassemble sealed root-conditional repairs and price all uncompressed originals."""

import argparse
import json
from pathlib import Path
from time import process_time

from d1_contacts import DIGESTS, Menu, digest, dump, load
from d1_grade import check_witness, emit
from d2_frozen import contexts, local, route
from paired_clades import join


class Builder:
    def __init__(self, menu, roots):
        self.menu = menu
        self.roots = roots
        # Reachability bit sets let a changed attachment find the requested
        # parent at its new position. No mutable edge owner is reused.
        parents = {
            route(body, addr[:-1])[0]
            for body, positive in roots.values()
            for patches, _ in positive.values()
            for addr, _ in patches
        }
        self.bits = {p: 1 << i for i, p in enumerate(sorted(parents))}
        self.cache = {}
        self.weights = [1] * len(menu.ref)
        self.edges = {
            p: [dict(slot) for slot in slots] for p, slots in menu.slots.items()
        }
        self.raw = self.updates = 0

    def combine(self, p, rows):
        self.raw += 1
        touched = self.bits.get(p, 0)
        if p not in self.menu.slots:
            assert not rows
            return tuple(sorted(self.menu.u.states[p].items())), 0, (p, (), ()), 0
        kids = []
        marks = []
        costs = []
        for (m, c, t, r), slot in zip(rows, self.edges[p], strict=True):
            tag = slot[t[0]]
            if tag is not None:
                marks.append(tag)
            marks.extend(t[1])
            touched |= r
            kids.append(t)
            costs.append((m, c))
        assert len(set(marks)) == len(marks)
        mask, cost, *_ = join(costs, self.menu.ref, self.weights)
        return mask, cost, (p, tuple(sorted(marks)), tuple(kids)), touched

    def initial(self, tree):
        key = id(tree)
        if key not in self.cache:
            p, _, kids = tree
            self.cache[key] = self.combine(p, [self.initial(c) for c in kids])
        return self.cache[key]

    def assemble(self, root, tags):
        baseline, edits = self.roots[root]
        active = 0
        updates = {}
        for tag in tags:
            for loc, replacement in edits[tag][0]:
                parent = route(baseline, loc[:-1])[0]
                slot = loc[-1]
                assert (parent, slot) not in updates
                updates[parent, slot] = replacement
                active |= self.bits[parent]

        def walk(tree):
            original = self.initial(tree)
            if not original[3] & active:
                return original
            p, _, kids = tree
            self.updates += 1
            q = [walk(updates.pop((p, j), child)) for j, child in enumerate(kids)]
            return self.combine(p, q)

        masks, score, tree, _ = walk(baseline)
        assert not updates
        ua = sum(1 for s, m in masks if not self.menu.ref[s] & m)
        return score + ua, ua, tree


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--verify", type=Path)
    parser.add_argument("--cpu", type=int, default=10)
    args = parser.parse_args()
    root = args.out
    path = root / "sealed.json"
    obj = json.loads(path.read_text())
    assert tuple(obj["inputs"]) == DIGESTS
    assert obj["sources"]["context-2.json"] == digest(root / "context-2.json")
    start = process_time()
    menu = Menu(load())
    t = process_time()
    roots, stats = local(menu, range(len(menu.ref)), 2)
    rows, plans = contexts(menu, roots)
    expected = json.loads((root / "context-2.json").read_text())
    assert json.loads(json.dumps(rows)) == expected["contexts"]
    baseline = min(r["base"] for r in rows)
    b = process_time()
    material = Builder(menu, plans)
    chosen = {}
    prices = []
    direct = {tuple(row[0]) for row in obj["menus"]["disjoint"]["supports"]}
    for s, g, flat, p, tags in obj["menus"]["relocate"]["supports"]:
        total, ua, tree = material.assemble(p, tags)
        assert tuple(s) == tree[1]
        assert total == baseline - g, (s, total, g, p, tags)
        prices.append([s, total, ua])
        if len(s) == 3 and flat:
            chosen.setdefault("triple", (s, total, tree))
        if len(s) == 4 and flat and tuple(s) not in direct:
            chosen.setdefault("nested", (s, total, tree))
        if len(s) == 4 and g == 4:
            chosen.setdefault("optimum", (s, total, tree))
    stats.update(
        setup_cpu=t - start,
        dp_cpu=b - t,
        assembly_cpu=process_time() - b,
        initial=len(material.cache),
        all_nodes=material.raw,
        reentered=material.updates,
    )
    print("replay", len(prices), stats, flush=True)
    dump(root / "replay.json", {"seal": digest(path), "stats": stats, "prices": prices})
    if args.verify:
        from tools.larch3_shared.adaptive_pairs import verify_tree

        output = root / "verification"
        output.mkdir()
        for key, (s, total, tree) in chosen.items():
            literal = output / (key + ".pb")
            emit(menu, tree, literal)
            check = verify_tree(
                args.verify.resolve(strict=True),
                literal,
                output / key,
                cpus=[args.cpu],
                seconds=240,
                memory_bytes=6 << 30,
            )
            assert check["status"] == "complete" and check["score"]["TOTAL"] == total
            check_witness(menu, tree, output / key / "witness.pb")
            print(key, s, check["score"], flush=True)
        assert set(chosen) == {"triple", "nested", "optimum"}


if __name__ == "__main__":
    main()
