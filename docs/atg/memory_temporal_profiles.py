"""Physical-production profiles available on both sides of the forecast split."""

import argparse
import time
from collections import Counter, defaultdict
from functools import cache
from pathlib import Path

import frontier_trials as ft
import numpy as np
from construct_spectral_graph import Landscape
from directed_oracle import native
from frontier_actions import digest, require, table
from phase_tie_repair import snapshot
from reach_temporal_symmetry import orbit, relabelings
from survive_predict import read_rows


class Blocks:
    """Clade grammar closure. Every block assignment takes one whole production."""

    def __init__(self, x, path):
        self.tips = {name: 1 << i for i, name in enumerate(sorted(x["leaves"]))}
        ref = x["reference"]
        patterns = Counter(
            tuple(seq[j] != ref[j] for seq in x["leaves"].values())
            for j in range(len(ref))
        )
        selected = [a for a, _ in patterns.most_common(18)]
        while len(selected) % 3:
            selected.append(selected[0])
        bits = np.array([[int(v) for v in z] for z in selected]).reshape(
            -1, 3, len(self.tips)
        )
        # One coupled triple and its three separate columns in the same recurrence.
        targets = np.concatenate(
            [
                bits.transpose(0, 2, 1) @ np.array([1, 2, 4]),
                bits.reshape(-1, len(self.tips)),
            ]
        )
        self.width = len(selected) // 3
        states = range(8)
        self.dist = np.array([[(i ^ j).bit_count() for j in states] for i in states])
        self.leaves = {
            self.tips[label]: self.dist[targets[:, i]]
            for i, label in enumerate(x["leaves"])
        }
        self.base = defaultdict(set)
        dag = native(path)
        slots = defaultdict(lambda: defaultdict(set))
        incoming = set()
        for u, k, v, _ in dag.edges:
            slots[u][k].add(v)
            incoming.add(v)

        @cache
        def visit(u):
            if not slots[u]:
                return self.tips[dag.names[u].decode()]
            rhs = []
            for choices in slots[u].values():
                values = {visit(v) for v in choices}
                (clade,) = values
                rhs.append(clade)
            total = sum(rhs)
            require(sum(v.bit_count() for v in rhs) == total.bit_count(), "overlap")
            if len(rhs) > 1:
                self.base[total].add(tuple(sorted(rhs)))
            return total

        (root,) = set(dag.names) - incoming
        self.root = visit(root)
        require(self.root == sum(self.tips.values()), "alignment")

    def extend(self, bank, t):
        out = {k: set(v) for k, v in bank.items()}

        def visit(u):
            if isinstance(u, str):
                return self.tips[u]
            rhs = tuple(sorted(map(visit, u)))
            out.setdefault(sum(rhs), set()).add(rhs)
            return sum(rhs)

        require(visit(t) == self.root, "source tips")
        return out

    def profile(self, bank):
        @cache
        def visit(k):
            if k in self.leaves:
                return self.leaves[k]
            choices = [sum(map(visit, rhs)) for rhs in sorted(bank[k])]
            best = np.minimum.reduce(choices)
            return (best[:, :, None] + self.dist).min(axis=1)

        vals = visit(self.root)[:, 0]
        joint = vals[: self.width]
        separate = vals[self.width :].reshape(self.width, 3).sum(1)
        require((joint >= separate).all(), "coherence")
        return joint, separate

    def stats(self, t, u, previous):
        neutral = self.extend(self.base, t)
        full = self.extend(neutral, u)
        b0, s0 = previous
        b1, s1 = self.profile(neutral)
        b2, s2 = self.profile(full)
        count = lambda d: sum(map(len, d.values()))
        return {
            "rights_neutral": count(neutral) - count(self.base),
            "rights_child": count(full) - count(neutral),
            "joint_neutral": (b0 - b1).sum(),
            "joint_child": (b1 - b2).sum(),
            "single_neutral": (s0 - s1).sum(),
            "single_child": (s1 - s2).sum(),
            "changed_blocks": (b2 < b0).sum(),
            "largest_change": (b0 - b2).max(),
            "gap0": (b0 - s0).sum(),
            "gap1": (b1 - s1).sum(),
            "gap2": (b2 - s2).sum(),
            "gap_change": np.abs((b2 - s2) - (b0 - s0)).sum(),
        }


def profiles(base, data, seed):
    panels = {r["case"]: r for r in read_rows(base / "policy/roster.tsv")}
    parents = defaultdict(list)
    arcs = defaultdict(list)
    replies = defaultdict(dict)
    for r in read_rows(data / "parents.tsv"):
        parents[r["case"]].append(r)
    for r in read_rows(data / "arcs.tsv"):
        arcs[r["case"], r["parent"]].append(r)
    for r in read_rows(data / "replies.tsv"):
        replies[r["case"], r["parent"], r["split"]][int(r["reply_split"])] = int(
            r["reply_gain"]
        )
    for case, rows in parents.items():
        spec = panels[case]
        src = Path(spec["snapshot"])
        old = snapshot(src / "witness.pb")[0]
        x = ft.data(f"literal-{seed}/{case}")
        g = Landscape(x)
        h = Blocks(x, src / "source.pb")
        initial = h.profile(h.base)
        actions = list(relabelings(x["leaves"], old))
        freq = Counter(
            s
            for z in rows
            for a in arcs[case, z["parent"]]
            for s in replies[case, z["parent"], a["split"]]
        )
        for z in rows:
            p = z["parent"]
            key = (case, p)
            for tag in ("neutral", "child"):
                require(digest(Path(z[tag])) == z[tag + "_sha"], "donor")
            t = snapshot(Path(z["neutral"]))[0]
            u = snapshot(Path(z["child"]))[0]
            _, sym = orbit(actions, [t, u])
            follow = {k: v for k, (v, _) in g.moves(u).items()}
            offered = arcs[key]
            immediate = {int(a["split"]) for a in offered}
            legal = [replies[case, p, a["split"]] for a in offered]
            pooled = set().union(*legal)
            shared = pooled & follow.keys()
            incidence = [set(b) for b in legal]
            overlap = [
                len(v & w) / max(1, len(v | w))
                for i, v in enumerate(incidence)
                for w in incidence[:i]
            ]
            mask = lambda a: (int(a["mask_ref"]) & int(a["mask_alt"])).bit_count()
            features = {
                "before": int(z["before"]),
                "prefix": int(spec["acquisition_work"]),
                "wide": int(spec["work"]),
                "price": int(z["price"]),
                "lift": int(z["before"]) - int(z["price"]),
                "root_change": z["mask_changed"],
                "ambiguity": z["mask_ambiguous"],
                "firsts": len(offered),
                "novel": sum(int(a["novel"]) for a in offered),
                "first_gain": sum(int(a["gain"]) for a in offered),
                "ambiguity_sum": sum(map(mask, offered)),
                "flips": sum(int(a["parent_flip"]) for a in offered),
                "paths": z["paths"],
                "distinct": z["distinct"],
                "replies": z["replies"],
                "reply_keys": len(pooled),
                "reuse": len(shared),
                "reuse_mass": sum(follow[k] for k in shared),
                "rare": sum(1 / freq[k] for k in sorted(pooled)),
                "overlap": sum(overlap) / max(len(overlap), 1),
                "new": len(pooled - immediate),
                "reply_sum": sum(sum(r.values()) for r in legal),
                "follow_count": len(follow),
                "follow_gain": sum(follow.values()),
                "follow_best": max(follow.values(), default=0),
                "new_potential": len(set(follow) - pooled - immediate),
                "displacement": sum(k.bit_count() for k in follow),
                "named": sum(k for k in follow) / (1 << len(x["leaves"])),
                **h.stats(t, u, initial),
            }
            yield {"case": case, "parent": p, "symmetry": sym, **features}


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("m", type=Path)
    p.add_argument("--fresh", action="store_true")
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    base = a.m if a.fresh else a.m.parent / "atg-reach.AOhb4FEy"
    start = time.process_time()
    records = list(profiles(base, base / "temporal/fresh", 7719317 + a.fresh))
    table(
        a.m / "temporal" / ("features.tsv" if a.fresh else "prior.tsv"),
        records,
        a.check,
    )
    print(len(records), time.process_time() - start)
