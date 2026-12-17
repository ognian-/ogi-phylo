"""One fixed-reference Sankoff pass gives all adjacent rooted exchanges and their response vectors."""

import json
from pathlib import Path
from unittest.mock import patch

import numpy as np
import repairs_rights as old
from frontier_actions import digest, require
from phase_tie_repair import snapshot
from repairs_rights_chart import DNA, lifted
from survive_predict import read_rows


def owner(r):
    return r["group"], r["case"]


def tip_tree(dna, t):
    if isinstance(t, int):
        return t
    if isinstance(t, str):
        return dna.tips[t]
    return tuple(tip_tree(dna, u) for u in t)


def profile(dna, t, expected):
    inside = {}
    groups = {}

    def inward(u):
        if isinstance(u, int):
            groups[u] = u
            inside[u] = dna.leaves[u]
        else:
            require(len(u) == 2, "binary witness expected")
            inside[u] = lifted(sum(inward(k) for k in u))
            groups[u] = sum(groups[k] for k in u)
        return inside[u]

    obs = inward(t)
    require(groups[t] == sum(dna.tips.values()), "missing tips")
    sites = (obs + dna.root).min(1)
    price = int(sites @ dna.weights)
    require(price == int(expected), "mismatched aligned price")
    splits = set()
    replies = []

    def outward(u, outside):
        if isinstance(u, int):
            return
        splits.add(groups[u])
        for child, v in (u, u[::-1]):
            if isinstance(child, int):
                continue
            # A rooted exchange replaces the child clade by one joining
            # the sibling to one grandchild. The other lies above the new edge.
            for x, y in (child, child[::-1]):
                replies.append(
                    (groups[x] + groups[v], inside[x] + inside[v], outside + inside[y])
                )
            outward(child, lifted(outside + inside[v]))

    outward(t, lifted(dna.root))
    clades, a, b = zip(*replies, strict=True)
    costs = (lifted(np.asarray(a)) + np.asarray(b)).min(2)
    delta = sites - costs
    gains = delta @ dna.weights
    good = gains > 0
    reachable = {k for k, g in zip(clades, gains, strict=True) if g > 0}
    require(not reachable & splits, "existing reply")
    dm = np.maximum(0, delta[good]).max(axis=0, initial=0)
    top = gains.max(initial=0)
    geometric = delta[good] * np.sqrt(dna.weights)
    gram = geometric @ geometric.T
    rank = np.trace(gram) ** 2 / max(1, np.sum(gram**2))
    potential = dm @ dna.weights
    return {
        "price": price,
        "sites": sites,
        "splits": splits,
        "rights": reachable,
        "future": dm,
        "top": int(top),
        "data": [
            len(reachable),
            int(gains[good].sum()),
            int(top),
            int(potential),
            int(potential - top),
            int(sum(gains == 0)),
            float(rank),
        ],
    }


def differences(x, y, dna):
    d = x["sites"] - y["sites"]
    surplus = (d > 0) @ dna.weights
    compensation = np.maximum(0, -d) @ dna.weights
    return [
        int(surplus),
        int(compensation),
        len(x["splits"] - y["splits"]),
        len(x["rights"] & y["rights"]),
        len(y["rights"] - x["rights"]),
        len(x["rights"] & y["splits"]),
        len(y["rights"] & x["splits"]),
        int(np.minimum(x["future"], y["future"]) @ dna.weights),
        int(y["future"] @ ((d < 0) * dna.weights)),
        int(np.maximum(0, d) @ (x["future"] * dna.weights)),
        x["price"] - x["top"] - y["price"] + y["top"],
    ]


def packet(root, seed, files):
    def records(key):
        path = root / (key + ".tsv")
        files.append(path)
        return read_rows(path)

    roster = records("opening")
    scans = {owner(r): r for r in records("scans") if r["mode"] == "original"}
    menu = {owner(r): r for r in records("entry/roster")}
    require(len(scans) == len(menu) == len(roster) == 80, "missing menu")
    for row in roster:
        group, c = key = owner(row)
        with patch.object(old, "SEED", seed):
            dna = DNA(old.inputs(c, group == "multi"))
        q = scans[key]
        basis = Path(row["checkpoint"])
        a = basis / "witness.pb"
        b = Path(q["path"])
        files.extend([basis / "COMMIT.txt", a, b])
        require(
            digest(b) == q["pin"] and digest(files[-3]) == row["pin"], "hash change"
        )
        t, o, v = snapshot(a)
        u, p, y = snapshot(b)
        require(
            o == p and v == int(row["price"]) and y == int(q["best"]), "physical price"
        )
        x = profile(dna, tip_tree(dna, t), v)
        z = profile(dna, tip_tree(dna, u), y)
        basic = [
            v,
            int(row["lower"] or 0),
            v - y,
            int(q["cuts"]),
            int(q["expanded"]),
            int(q["evaluated"]),
            int(q["both"]),
            int(q["work"]),
            int(group == "multi"),
        ]
        shift = [*x["data"], *z["data"], *differences(x, z, dna)]
        yield {
            "stage": "early",
            "group": group,
            "case": c,
            "direct": basic,
            "temporal": basic + shift,
        }
        m = menu[key]
        price = int(m["price"])
        label = profile(dna, tip_tree(dna, json.loads(m["shape"])), price)
        d = basic + [
            v - price,
            y - price,
            int(m["missing"]),
            int(m["debt"]),
            int(m["count"]),
            int(m["proposals"]),
            price - int(m["sitewise"]),
        ]
        label_gain = x["sites"] - label["sites"]
        tbr_gain = x["sites"] - z["sites"]
        overlap = min(v - y, v - price) - int(
            (np.minimum(tbr_gain, label_gain)) @ dna.weights
        )
        combined = [
            len(label["rights"] - z["rights"] - x["rights"]),
            len(label["splits"] - z["splits"] - x["splits"]),
            int((label_gain * tbr_gain) @ dna.weights),
            overlap,
            int((np.sign(label_gain) * np.sign(tbr_gain) < 0) @ dna.weights),
            int(np.maximum(0, label_gain - tbr_gain) @ dna.weights),
            int(
                np.minimum(label["future"], np.maximum(0, tbr_gain - label_gain))
                @ dna.weights
            ),
        ]
        rich = d + shift + label["data"] + differences(z, label, dna) + combined
        yield {
            "stage": "menu",
            "group": group,
            "case": c,
            "direct": d,
            "temporal": rich,
        }
