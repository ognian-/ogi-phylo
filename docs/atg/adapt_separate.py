"""Generate shared-shape proposals at an externally chosen LP point.

Site coordinates are one-based. Fractional capacities and prices only steer
the native separator. A fresh mixed replay must check the final paid rows.
"""

import csv
import math
import subprocess
from pathlib import Path

import flow_shape_check as oracle
import hybrid
from flow_records import read, require, sha
from response_records import HISTORY, prior

PANELS = (256, 192, 96, 48)
SCALE = 10**9
FIELDS = (
    "tips",
    "panels",
    "candidates",
    "emitted",
    "widest",
    "discovery",
    "rebuild",
    "peak",
)


def nonnegative(x):
    v = float(x)
    require(math.isfinite(v) and v >= -1e-6, "invalid LP value")
    return max(0.0, v)


class Native:
    def __init__(self, case, binary):
        self.binary = Path(binary).resolve()
        self.pin = sha(self.binary.read_bytes())
        raw = read(Path(__file__).with_name("diverge_intervals.tsv"), HISTORY)
        (spec,) = (
            r
            for r in csv.DictReader(raw.decode().splitlines(), delimiter="\t")
            if r["case"] == case
        )
        folder = hybrid.ARCHIVE / prior.COLD[case][0]
        self.source = folder / "source.pb"
        read(self.source, spec["lower_source_file_sha256"])
        graph = oracle.native(self.source)
        obs = oracle.parse_tree(graph)[0]
        oracle.check_identity(spec, obs, graph.reference, graph.reference_id)
        ref = [1 << b"ACGT".index(x) for x in graph.reference.upper()]
        columns = [[] for _ in ref]
        for rank, lab in enumerate(sorted(obs)):
            for site, mask in obs[lab]:
                columns[site - 1].append(f"{rank} {mask}")
        self.leaves = len(obs)
        self.sites = len(ref)
        self.head = f"{self.sites} {self.leaves} {sum(map(len, columns))}"
        self.static = [
            (f"{m} {len(col)}", " ".join(col))
            for m, col in zip(ref, columns, strict=True)
        ]
        self.stats = []

    def separate(self, dual, pass_id, residual=None, panels=PANELS):
        """Return rows as ranks, factors and rhs. Missing residuals mean unused capacity."""
        self.stats = []
        require(
            len(panels) == 4
            and all(type(v) is int and 0 <= v <= 1000000 for v in panels),
            "panel caps",
        )
        require(type(pass_id) is int and 1 <= pass_id < 2**64, "pass id")
        residual = {} if residual is None else residual
        body = [f"{self.head} {SCALE} {pass_id} " + " ".join(map(str, panels))]
        point = {}
        for i, (prefix, tail) in enumerate(self.static, 1):
            value = point[i] = nonnegative(dual.get(i, 0))
            slack = nonnegative(residual.get(i, 1))
            require(slack <= 1.000001, "site residual outside unit capacity")
            body.append(f"{prefix} {value} {min(SCALE, round(SCALE * slack))} {tail}")
        read(self.binary, self.pin)
        raw = subprocess.check_output(
            [self.binary], input="\n".join(body) + "\n", text=True, timeout=120
        )
        out = []
        stats = []
        for line in raw.splitlines():
            tag, n, *a = line.split()
            n = int(n)
            if tag == "stats":
                stat = dict(zip(FIELDS, [n, *map(int, a)], strict=True))
                require(
                    n == 4 + len(stats)
                    and stat["panels"] <= panels[n - 4]
                    and stat["emitted"] <= 512,
                    "invalid stats",
                )
                stats.append(stat)
                continue
            require(tag == "row" and stats and n == stats[-1]["tips"], "row order")
            rhs = int(a[0])
            ranks = list(map(int, a[1 : 1 + n]))
            factors = [list(map(int, p.split(":"))) for p in a[1 + n :]]
            require(
                len(ranks) == n
                and ranks == sorted(set(ranks))
                and min(ranks) >= 0
                and max(ranks) < self.leaves,
                "tip ranks",
            )
            require(
                2 <= len(factors) <= 64
                and all(1 <= s <= self.sites and 1 <= w <= 2 for s, w in factors),
                "site factors",
            )
            require(
                [s for s, _ in factors] == sorted({s for s, _ in factors}),
                "duplicate or unordered sites",
            )
            require(sum(w * point[s] for s, w in factors) < rhs, "unviolated proposal")
            out.append({"ranks": ranks, "factors": factors, "rhs": rhs})
        require(
            len(stats) == 4
            and all(
                sum(len(x["ranks"]) == s["tips"] for x in out) == s["emitted"]
                for s in stats
            ),
            "short result",
        )
        self.stats = stats
        return out
