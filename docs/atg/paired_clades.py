"""Recombine complete named clade partitions from verified Larch3 inputs."""

import argparse
import hashlib
import math
import sys
from collections import Counter, defaultdict
from fractions import Fraction
from graphlib import TopologicalSorter
from itertools import product
from pathlib import Path
from random import Random

from sparse_replay import ROOT, join, pattern_weights

sys.path.insert(0, str(ROOT))
from tools.generate_workloads import integer, message, varint
from tools.larch3_shared.geometry import _ALLELE, _fields, _mutation

if not __debug__:
    raise RuntimeError("Run this trusted-input research probe with assertions enabled")


def decode(path):
    data = path.read_bytes()
    names, children, edges = {}, {}, {}
    sequence = ref_id = b""
    order = TopologicalSorter()
    print(path, hashlib.sha256(data).hexdigest(), flush=True)
    for tag, wire, raw in _fields(data):
        if wire != 2:
            continue
        if tag == 3:
            ref_id = raw
        if tag == 4:
            sequence = raw
        if tag == 2:
            node = {k: v for k, w, v in _fields(raw)}
            key = node.get(1, 0)
            if 2 in node:
                names[key] = node[2]
        if tag == 1:
            edge = list(_fields(raw))
            ids = {k: v for k, w, v in edge if not w}
            u, g, v = (ids.get(k, 0) for k in (2, 3, 4))
            children.setdefault(u, {}).setdefault(g, []).append(v)
            edges[u, v] = dict(_mutation(w) for k, t, w in edge if k == 5)
            order.add(u, v)
    ref = bytes(_ALLELE[c] for c in sequence)
    nodes = tuple(order.static_order())
    root = nodes[-1]
    assert len(children[root]) == 1 and set(nodes) - children.keys() == set(names)
    assert len(set(names.values())) == len(names)
    states = {root: {}}
    for u in reversed(nodes):
        for g in children.get(u, {}).values():
            for v in g:
                state = states[u].copy()
                for s, b in edges[u, v].items():
                    assert b.bit_count() == 1
                    if b == ref[s]:
                        state.pop(s, None)
                    else:
                        state[s] = b
                assert states.setdefault(v, state) == state
    return ref_id, sequence, ref, nodes, root, names, children, states


def reduce_pool(candidates, ref, weights):
    """Keep enough replies to minimize price at every possible parent state."""
    if len(candidates) < 2:
        return candidates
    survivors = {}
    for row in sorted(candidates, key=lambda x: candidates[x][0]):
        incoming = dict(row)
        for earlier, (cost, _) in survivors.items():
            won = dict(earlier)
            loss = sum(
                weights[i]
                for i in won.keys() | incoming.keys()
                if incoming.get(i, ref[i]) & ~won.get(i, ref[i])
            )
            if cost + loss <= candidates[row][0]:
                break
        else:
            survivors[row] = candidates[row]
    return survivors


def stabilize(pools, ref, weights):
    """Minimize each slot over sites where every sibling combination votes the same way."""
    flex = {s for pool in pools if len(pool) > 1 for row, _, _ in pool for s, _ in row}
    maps = [[dict(row) for row, _, _ in pool] for pool in pools]
    possible_change = Counter(s for pool in maps for s in {s for d in pool for s in d})
    forced = {s: ref[s] for s in flex if possible_change[s] * 2 < len(pools)}
    bases = (1, 2, 4, 8)
    for s in flex - forced.keys():
        # A beats every other state for every simultaneous choice of children.
        masks = [{d.get(s, ref[s]) for d in pool} for pool in maps]
        for b in bases:
            if all(
                sum(
                    min(int(bool(m & b)) - int(bool(m & a)) for m in choices)
                    for choices in masks
                )
                > 0
                for a in bases
                if a != b
            ):
                forced[s] = b
                break
    if not forced:
        return pools
    out = []
    for pool, ds in zip(pools, maps):
        if len(pool) == 1:
            out.append(pool)
            continue
        best = {}
        for candidate, d in zip(pool, ds):
            row, cost, _ = candidate
            key = tuple((s, b) for s, b in row if s not in forced)
            reduced = cost + sum(
                weights[s] for s, b in forced.items() if not d.get(s, ref[s]) & b
            )
            if key not in best or reduced < best[key][0]:
                best[key] = reduced, candidate
        out.append([q for _, q in best.values()])
    return out


def check_reductions():
    """Compare every incoming state against unpruned local charts on small examples."""
    random = Random(107)
    bits = (1, 2, 4, 8)
    for _ in range(128):
        size = random.randint(1, 3)
        ref = tuple(random.choice(bits) for _ in range(size))
        weights = tuple(random.randint(1, 4) for _ in range(size))
        pools, reduced = [], []
        for _ in range(random.randint(2, 5)):
            candidates = {}
            for idx in range(random.randint(1, 3)):
                masks = [random.randint(1, 15) for _ in range(size)]
                row = tuple((i, m) for i, m in enumerate(masks) if m != ref[i])
                candidates[row] = (random.randint(0, 3), idx)
            pools.append([(row, *value) for row, value in candidates.items()])
            reduced.append(
                [
                    (row, *value)
                    for row, value in reduce_pool(candidates, ref, weights).items()
                ]
            )

        def replies(slots, ref=ref, weights=weights, size=size):
            messages = [
                join([(r, q) for r, q, _ in choice], ref, weights)
                for choice in product(*slots)
            ]
            for state in product(bits, repeat=size):
                yield min(
                    q
                    + sum(
                        weights[s]
                        for s, base in enumerate(state)
                        if not dict(row).get(s, ref[s]) & base
                    )
                    for row, q, _, _ in messages
                )

        got = list(replies(stabilize(reduced, ref, weights)))
        assert got == list(replies(pools))


class Union:
    def __init__(self):
        self.by_cover = defaultdict(set)
        self.index = {}
        self.groups = {}
        self.states = {}
        self.leaves = {}
        self.roots = set()
        self.partitions = {}
        self.cover = {}

    def add(self, path):
        rid, seq, ref, nodes, root, names, children, states = decode(path)
        keys = sorted(names.values())
        if not self.index:
            self.identity = rid, seq, ref, keys
            self.ranks = {name: i for i, name in enumerate(keys)}
        assert self.identity == (rid, seq, ref, keys)
        mapped = {}
        for node in nodes:
            if node == root:
                self.roots.update(
                    mapped[c] for c in next(iter(children[node].values()))
                )
                continue
            if node in names:
                name = names[node]
                cov = (self.ranks[name],)
                key = ("leaf", name)
                partition = ()
            else:
                gs = {}
                for opts in children[node].values():
                    kids = {mapped[c] for c in opts}
                    (part,) = {self.cover[v] for v in kids}
                    gs[part] = kids
                assert len(gs) == len(children[node]) and len(gs) > 1
                cov = tuple(sorted(i for part in gs for i in part))
                assert len(set(cov)) == len(cov)
                partition = tuple(sorted(gs))
                key = ("inner", partition, tuple(sorted(states[node].items())))
            uid = self.index.setdefault(key, len(self.index))
            mapped[node] = uid
            self.cover[uid] = cov
            self.by_cover[cov].add(uid)
            self.partitions[uid] = partition
            assert self.states.setdefault(uid, states[node]) == states[node]
            if node in names:
                self.leaves[uid] = name
            else:
                row = self.groups.setdefault(uid, [set() for _ in partition])
                for i, part in enumerate(partition):
                    row[i].update(gs[part])
        assert all(self.cover[v] == tuple(range(len(keys))) for v in self.roots)

    def chart(self, mode, contact_price=None):
        ref = self.identity[2]
        weights = pattern_weights({n: self.states[n] for n in self.leaves}, ref)
        if contact_price is not None:
            assert mode == "clade" and contact_price >= 0
            radix = len(self.leaves) + 1
            scale = radix * contact_price.denominator
            fee = radix * contact_price.numerator + 1
            weights = {s: w * scale for s, w in weights.items()}
        table = {}
        products = width = 0
        for cover in sorted(self.by_cover, key=len):
            aliases = self.by_cover[cover]
            if len(cover) == 1:
                (uid,) = aliases
                leaf = tuple(
                    sorted((s, b) for s, b in self.states[uid].items() if s in weights)
                )
                table[uid] = {leaf: (0, ())}
                continue
            parent_groups = defaultdict(list)
            for uid in sorted(aliases):
                key = uid if mode == "stored" else self.partitions[uid]
                parent_groups[key].append(uid)
            for parents in parent_groups.values():
                out = {}
                pools = []
                for idx, part in enumerate(self.partitions[parents[0]]):
                    kids = (
                        self.by_cover[part]
                        if mode == "clade"
                        else set().union(*(self.groups[u][idx] for u in parents))
                    )
                    if contact_price is not None:
                        supported = {
                            self.partitions[v]
                            for u in parents
                            for v in self.groups[u][idx]
                        }
                    cand = {}
                    for v in sorted(kids):
                        surcharge = (
                            fee
                            if contact_price is not None
                            and self.partitions[v] not in supported
                            else 0
                        )
                        for row, (cost, _) in table[v].items():
                            cost += surcharge
                            if row not in cand or cost < cand[row][0]:
                                cand[row] = (cost, v)
                    cand = reduce_pool(cand, ref, weights)
                    pools.append([(row, q, v) for row, (q, v) in cand.items()])
                nprod = math.prod(map(len, pools))
                if nprod > 128:
                    pools = stabilize(pools, ref, weights)
                    reduced = math.prod(map(len, pools))
                    print("branch", len(cover), len(pools), nprod, reduced, flush=True)
                    if reduced > 50000:
                        raise RuntimeError("unresolved product")
                for selection in product(*pools):
                    products += 1
                    if products > 1000000:
                        raise RuntimeError("chart cap")
                    row, cost, *_ = join(
                        [(r, q) for r, q, v in selection], ref, weights
                    )
                    if row not in out or cost < out[row][0]:
                        out[row] = cost, tuple((v, r) for r, q, v in selection)
                width = max(width, len(out))
                for u in parents:
                    table[u] = out
        total, top, masks = min(
            (cost + sum(weights[s] for s, b in row if not b & ref[s]), v, row)
            for v in self.roots
            for row, (cost, _) in table[v].items()
        )
        chosen = {}
        todo = [(top, masks)]
        while todo:
            u, r = todo.pop()
            assert u not in chosen
            ch = table[u][r][1]
            chosen[u] = [v for v, _ in ch]
            todo.extend(ch)
        assert set(chosen) & set(self.leaves) == set(self.leaves)
        if contact_price is not None:
            contacts = []
            for u, kids in chosen.items():
                for idx, v in enumerate(kids):
                    if len(self.by_cover[self.cover[v]]) == 1:
                        continue
                    if not any(
                        self.partitions[w] == self.partitions[v]
                        for p in self.by_cover[self.cover[u]]
                        if self.partitions[p] == self.partitions[u]
                        for w in self.groups[p][idx]
                    ):
                        contacts.append((len(self.cover[u]), len(self.cover[v])))
            assert total % radix == len(contacts)
            total, residual = divmod(total - fee * len(contacts), scale)
            assert residual == 0
            print("price", contact_price, "contacts", len(contacts), contacts)
        print(mode, total, "products", products, "width", width, flush=True)
        return total, top, chosen

    def write(self, path, top, chosen):
        rid, seq, ref, _ = self.identity
        ids = {u: i + 1 for i, u in enumerate(chosen)}
        with path.open("xb") as f:
            f.write(message(2, integer(1, 0)))
            if rid:
                f.write(message(3, rid))
            f.write(message(4, seq))
            for u in chosen:
                f.write(
                    message(
                        2,
                        integer(1, ids[u])
                        + (message(2, self.leaves[u]) if u in self.leaves else b""),
                    )
                )
            idx = 0
            for u, kids in [(None, [top]), *chosen.items()]:
                before = self.states.get(u, {})
                for group, v in enumerate(kids):
                    after = self.states[v]
                    edge = (
                        integer(1, idx)
                        + integer(2, ids.get(u, 0))
                        + integer(3, group)
                        + integer(4, ids[v])
                    )
                    for s in sorted(before.keys() | after.keys()):
                        a, b = before.get(s, ref[s]), after.get(s, ref[s])
                        if a != b:
                            edge += message(
                                5,
                                integer(1, s + 1)
                                + integer(2, a.bit_length() - 1)
                                + message(3, varint(b.bit_length() - 1)),
                            )
                    f.write(message(1, edge))
                    idx += 1


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sources", nargs="*", type=Path)
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("--out", type=Path)
    parser.add_argument("--verify", type=Path)
    parser.add_argument("--cpu", type=int, default=0)
    parser.add_argument("--clade-only", action="store_true")
    parser.add_argument(
        "--contact-price",
        type=Fraction,
        help="Price unsupported adjacent partitions, breaking ties by fewer such contacts",
    )
    args = parser.parse_args()
    if args.verify and not args.out:
        parser.error("--verify needs --out")
    if args.contact_price is not None and args.contact_price < 0:
        parser.error("Use a nonnegative price")
    if args.self_test:
        check_reductions()
        print("128 local comparison tests passed")
        if not args.sources:
            sys.exit(0)
    if not args.sources:
        parser.error("Provide at least one source or --self-test")
    u = Union()
    for path in args.sources:
        u.add(path)
    scores = []
    for mode in ("clade",) if args.clade_only else ("stored", "partition", "clade"):
        value, top, chosen = u.chart(
            mode, args.contact_price if mode == "clade" else None
        )
        scores.append(value)
    assert scores == sorted(scores, reverse=True)
    if args.out:
        args.out.mkdir(parents=True, exist_ok=False)
        literal = args.out / "candidate.pb"
        u.write(literal, top, chosen)
        if args.verify:
            from tools.larch3_shared.adaptive_pairs import verify_tree

            result = verify_tree(
                args.verify.resolve(strict=True),
                literal,
                args.out / "verify",
                cpus=[args.cpu],
                seconds=240,
                memory_bytes=6 << 30,
            )
            print(result["status"], result["score"])
            assert result["score"]["TOTAL"] == value
            u.add(args.out / "verify" / "witness.pb")
