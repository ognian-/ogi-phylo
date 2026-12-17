"""Find inclusion-minimal path premises on a verified d10 unit projection bank."""

import argparse
import ctypes
import json
import time
from collections import Counter
from pathlib import Path

import numpy as np
from active_parity_project import incidence
from frontier_actions import digest
from reach_records import columns, data
from reversals_dual_verify import extract, require

HERE = Path(__file__).resolve().parent


def read(f):
    return json.loads(f.read_bytes())


def records(folder):
    costs = extract([folder])
    lookup = {}
    current = -1
    primitive = None
    for line in (folder / "proof.txt").read_text().splitlines():
        if line.startswith("topology_certify_weight_row S "):
            d = dict(i.split("=") for i in line.split()[2:])
            current = -1
            if d["kind"] == "0" and d["denominator"] == "1":
                current = int(d["ordinal"])
                size = int(d["count"])
                cost = int(d["numerator"])
                sites = []
        elif line.startswith("topology_certify_weight_site S ") and current >= 0:
            d = dict(i.split("=") for i in line.split()[2:])
            require(int(d["row"]) == current, "support index")
            if int(d["numerator"]) != int(d["denominator"]):
                current = -1
                continue
            sites.append(int(d["site"]) - 1)
            k = tuple(sites)
            if len(sites) == size and costs.get(k) == cost:
                lookup.setdefault(k, current)
        elif line.startswith("topology_certify_hybrid S ") and (
            " kind=g " in line or " kind=split " in line
        ):
            primitive = int(line.split("ordinal=")[1].split()[0])
            break
    require(primitive and len(lookup) == len(costs), "primitive index")
    return [(0, lookup[k], k, costs[k]) for k in costs], primitive


def claim(keys, raw, basis, layer, index, site, paths):
    floor = int(raw[site].max())
    price = len(paths) - floor
    require(
        price > 0 and all(raw[site, a] != raw[site, b] for a, b in paths),
        "heterogeneous endpoints",
    )
    charge = Counter([site])
    rhs = price
    selected = [keys[j] for j in basis]
    for _, _, sites, b in selected:
        for j in sites:
            charge[j] += price
        rhs += price * b
    return {
        "layer": layer,
        "id": index,
        "site": site,
        "paths": paths,
        "terms": sorted(charge.items()),
        "rhs": rhs,
        "supports": sorted(i for t, i, _, _ in selected if t == 0),
        "single": sorted(i for t, i, _, _ in selected if t == 1),
    }


def native(q, ordinal):
    terms = [(0, j) for j in q["supports"]] + [(1, j + 1) for j in q["single"]]
    terms.extend((2 + a, b) for a, b in q["paths"])
    txt = ",".join(f"{a}:{b}" for a, b in terms)
    return f"topology_certify_hybrid S ordinal={ordinal} kind=p index={q['site'] + 1} n=0 d=1 terms={txt}\n"


def export(root, prefix, rows, start):
    (root / (prefix + ".txt")).write_text(
        "".join(native(q, start + j) for j, q in enumerate(rows))
    )
    (root / (prefix + ".json")).write_text(
        json.dumps(rows, sort_keys=True, indent=1) + "\n"
    )


def jobs(j):
    items = {
        (3, i): (542, w)
        for i, w in enumerate(read(HERE / "reversals_dual_witness.json"))
    }
    for path in ["cords", "multi", "expand"]:
        for k, r in read(j / "growth" / (path + ".json")).items():
            items[4, int(k)] = r if type(r[0]) is int else (542, r)
    require(len(items) == 47, "path jobs")
    return [(e, i, s, p) for (e, i), (s, p) in sorted(items.items())]


def layer_points(j, anchor):
    plan = read(j / "branch/certified.json")
    require(
        digest(j / "branch/issued/proof.txt") == plan["proof"]
        and digest(anchor) == plan["anchor"],
        "archived receipt",
    )
    t = np.loadtxt(anchor, dtype=np.int64)
    x = {}
    for e in [3, 4]:
        for i, move in enumerate(plan["E" + str(e)]["moves"]):
            v = t.copy()
            for h, s in enumerate(move):
                v[s] += 1 if h < e else -1
            require(v.min() >= 0 and v.sum() == 253, "excess")
            x[e, i] = v
    return x


class Bank:
    def __init__(self, src, lib):
        self.raw = np.ascontiguousarray(
            columns(*data(src / "source.pb")), dtype=np.uint8
        )
        require(self.raw.shape == (667, 298) and self.raw.max() < 4, "d10")
        self.rows, self.index = records(src)
        self.rows.extend(
            (1, int(j), (int(j),), 0) for j in np.flatnonzero(self.raw.max(axis=1))
        )
        self.lookup = {(t, j): k for k, (t, j, _, _) in enumerate(self.rows)}
        self.A = incidence([k for _, _, k, _ in self.rows], 667)
        self.B = np.array([b for _, _, _, b in self.rows])
        self.width = np.diff(self.A.indptr)
        self.lib = ctypes.CDLL(str(lib.resolve()))
        I, P = ctypes.c_int, ctypes.c_void_p
        self.lib.prepare.argtypes = [P, I, P, P]
        self.lib.prepare.restype = P
        self.lib.release.argtypes = [P]
        self.lib.release.restype = None
        self.lib.minimize.argtypes = [P, I, P, I, P, P, P, P]
        require(self.A.indices.dtype == self.A.indptr.dtype == np.int32, "native index")
        self.handle = self.lib.prepare(
            self.raw.ctypes.data,
            len(self.B),
            self.A.indptr.ctypes.data,
            self.A.indices.ctypes.data,
        )
        require(self.handle, "build")

    def close(self):
        if self.handle:
            self.lib.release(self.handle)
            self.handle = None

    def support(self, q):
        return [self.lookup[0, r] for r in q["supports"]] + [
            self.lookup[1, s] for s in q["single"]
        ]

    def minimal(self, pairs, idx, verify=True):
        p = np.ascontiguousarray(pairs, dtype=np.int32)
        ids = np.ascontiguousarray(idx, dtype=np.int32)
        require(self.handle and p.shape == (len(p), 2) and len(ids) > 0, "input")
        out = np.empty_like(ids)
        stats = np.zeros(3, np.int64)
        lost = np.empty((len(ids), len(p)), np.uint32)
        n = self.lib.minimize(
            self.handle,
            len(p),
            p.ctypes.data,
            len(ids),
            ids.ctypes.data,
            out.ctypes.data,
            stats.ctypes.data,
            lost.ctypes.data if verify else None,
        )
        require(n >= 0, f"minimizer {n}")
        return out[:n].tolist(), stats.tolist(), lost[:n].tolist() if verify else []

    def gap(self, x):
        return self.A @ x - self.B


def initial(j, z, anchor):
    t = time.process_time()
    b = Bank(j / "branch/issued", z / "core.so")
    x = layer_points(j, anchor)
    tasks = jobs(j)
    rows = []
    log = []
    active = np.stack([b.gap(x[e, i]) for e, i, *_ in tasks]) == 0
    score = active.sum(axis=0)
    for h, (e, i, s, p) in enumerate(tasks):
        ids = np.flatnonzero(active[h])
        order = np.lexsort((ids, b.width[ids], -score[ids]))
        base, stats, lost = b.minimal(p, ids[order])
        require(base and all(b.gap(x[e, i])[base] == 0), "applicable")
        q = claim(b.rows, b.raw, base, e, i, s, p)
        require(
            sum(x[e, i][k] * a for k, a in q["terms"]) < q["rhs"], "target violated"
        )
        rows.append(q)
        log.append(
            {
                "layer": e,
                "id": i,
                "detected": len(ids),
                "chosen": base,
                "stats": stats,
                "loss": lost,
                "cpu": time.process_time() - t,
            }
        )
        print(
            h,
            e,
            i,
            len(ids),
            len(base),
            len(q["supports"]),
            *stats,
            round(time.process_time() - t, 2),
            flush=True,
        )
        if h == 0:
            export(z, "one", rows, b.index)
    export(z, "rows", rows, b.index)
    (z / "main.json").write_bytes((z / "rows.json").read_bytes())
    (z / "loss.json").write_text(json.dumps(log))
    b.close()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ["prior", "out", "anchor"]:
        parser.add_argument(name, type=Path)
    a = parser.parse_args()
    initial(a.prior, a.out, a.anchor)
