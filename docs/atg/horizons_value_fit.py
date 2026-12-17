"""Fit paid-cursor value tables from earlier archived interventions only."""

import argparse
import json
from dataclasses import dataclass
from pathlib import Path

import numpy as np
from alternatives_rights import read_rows
from construct_panel_donors import seal
from frontier_actions import digest, ledger, require
from stitches_rights import save

SEED = 7719467
SCALE = 10**6
GRID = (2, 4, 6, 12)
OLD = "atg-futures.nXwQj86H"
LAST = "atg-reversals.kWiz1OWq"
PLAN = "02ad880a364adcaa7384e8334a9d95155ca682c912c663f9e6890b069eb4c493"
FIELDS = ("repair_strict", "repair_open", "repair_quotes", "debit")
STOP = SCALE


@dataclass(frozen=True)
class Mark:
    order: str
    total: int
    used: int
    prices: tuple
    probes: tuple
    paths: tuple
    witness: str
    source: str

    def complete(self):
        return all(len(p) == 2 for p in self.probes)

    def inputs(self, side):
        require(self.complete(), "unobserved job")
        pair = (side, 1 - side)
        row = [
            1,
            side,
            self.total,
            *(self.prices[k] - self.total for k in pair),
            *(self.order[::-1].index(str(k)) for k in pair),
            *(v for k in pair for job in self.probes[k] for v in job),
        ]
        require(len(row) == 27, "feature width")
        return tuple(max(-SCALE, min(SCALE, x)) for x in row)


def history(folder, order):
    """Stop parsing at the requested search. No terminal proof or later labels."""
    run = Path(folder) / "run"
    prices = [None, None]
    probes = [(), ()]
    paths = [None, None]
    records = []
    commit = None
    with (run / "LEDGER.jsonl").open("rb") as f:
        for line in f:
            event = json.loads(line)
            if event["event"] == "proof":
                break
            if event["event"] == "commit":
                commit = event
            if event["event"] != "search":
                continue
            i = len(records)
            side = int(order[i])
            require(
                event["cursor"] == side
                and commit["snapshot"] == event["dir"] == f"search-{i:06d}",
                "paid prefix",
            )
            prior = event["cursor_before"]
            require(prices[side] in (None, prior), "cursor drift")
            log = ledger(run / event["dir"])
            moves = [e for e in log if e["event"] == "cursor"]
            jobs = [e for e in log if e["event"] == "enrichment-job"]
            values = []
            for m, j in zip(moves, jobs, strict=True):
                require(
                    m["index"] == side
                    and prior == m["before"] == j["input_TOTAL"] >= m["after"],
                    "cursor movement",
                )
                values.append((prior - m["after"], *(j.get(k, 0) for k in FIELDS)))
                prior = m["after"]
                p = Path(m["path"])
                require(p.is_relative_to(run) and ".." not in p.parts, "unpaid path")
                paths[side] = p
            require(prior == event["cursor_after"] and len(values) <= 2, "local score")
            prices[side] = prior
            probes[side] = tuple(values)
            require(
                not records or commit["total"] <= records[-1].total, "chart regression"
            )
            records.append(
                Mark(
                    order[: i + 1],
                    commit["total"],
                    commit["online_used"],
                    tuple(prices),
                    tuple(probes),
                    tuple(paths),
                    commit["witness_sha256"],
                    commit["source_sha256"],
                )
            )
            if i + 1 == len(order):
                break
    return records


def collect(parent):
    files = []
    rows = {}
    seen = set()
    for cohort, archive, rel in (
        ("T", OLD, "tail"),
        ("H", OLD, "hold"),
        ("R", LAST, "panel"),
        ("L", LAST, "panel/long"),
    ):
        path = parent / archive / rel / "live.tsv"
        files.append(path)
        subjects = set()
        for r in read_rows(path):
            order = r["policy"]
            if not order.startswith("01"):
                continue
            seq = history(r["folder"], order)
            require(len(seq) >= 2 and seq[-1].total == int(r["price"]), "paid label")
            subjects.add(r["alignment"])
            for i in range(2, min(len(seq) + 1, len(order))):
                mark = seq[i - 1]
                if not mark.complete():
                    continue
                side = int(order[i])
                for h in GRID:
                    j = i + h // 2
                    if j > len(order) or order[i:j] != str(side) * (h // 2):
                        continue
                    stop = seq[min(len(seq), j) - 1]
                    key = (cohort, r["group"], r["case"], order[:i], side, h)
                    entry = dict(
                        zip(
                            ("cohort", "group", "case", "prefix", "side", "jobs"),
                            key,
                            strict=True,
                        )
                    )
                    entry.update(
                        alignment=r["alignment"],
                        features=",".join(map(str, mark.inputs(side))),
                        gain=mark.total - stop.total,
                        used=stop.used - mark.used,
                        censored=int(j > len(seq)),
                    )
                    require(
                        key not in rows or rows[key] == entry,
                        "duplicated path diverged",
                    )
                    rows[key] = entry
        require(len(subjects) == (32 if cohort == "L" else 80), "cohort")
        require(
            (subjects <= seen if cohort == "L" else not subjects & seen),
            "historical overlap",
        )
        seen.update(subjects)
    return list(rows.values()), files


def arrays(rows):
    x = np.array([list(map(int, r["features"].split(","))) for r in rows], float)
    y = np.array([r["gain"] for r in rows], float)
    h = np.array([r["jobs"] for r in rows], int)
    return x, y, h


def ridge(x, y, p):
    x = x[:, 1:]
    center = x.mean(0)
    scale = np.maximum(1, x.std(0))
    z = (x - center) / scale
    w = np.linalg.solve(z.T @ z + p * np.eye(x.shape[1]), z.T @ (y - y.mean())) / scale
    return np.r_[y.mean() - w @ center, w]


def learn(x, y, h):
    """Each horizon has its own mean plus slopes shrunk toward the pooled fit."""
    tables = []
    for j in GRID:
        for head in range(2):
            ok = (y > 0) if head else np.ones(len(y), bool)
            label = y if head else (y > 0).astype(float)
            shared = ridge(x[ok], label[ok], 128)
            active = ok & (h == j)
            w = shared + ridge(x[active], (label - x @ shared)[active], 96)
            tables.append(np.rint(SCALE * w).astype(np.int64))
    return np.array(tables).reshape(4, 2, 27)


def encode(model):
    require(
        model.shape == (4, 2, 27) and np.max(np.abs(model)) <= 10**9, "token bounds"
    )
    return "v1," + ",".join(map(str, model.ravel()))


def decode(token):
    nums = token.strip().split(",")
    require(nums[0] == "v1" and len(nums) == 217, "table schema")
    a = np.array(list(map(int, nums[1:])), dtype=np.int64).reshape(4, 2, 27)
    require(encode(a) == token.strip(), "model token")
    return a


def quote(model, x, jobs):
    p, size = map(int, model[GRID.index(jobs)] @ x)
    p = min(SCALE, max(0, p))
    size = max(size, 0)
    return p, size, p * size // SCALE


def fit(root, check):
    q = root / "value"
    plan = q / "plan.json"
    frozen = Path(__file__).with_name("horizons_value_plan.json").resolve()
    if not plan.exists() and not check:
        plan.write_bytes(frozen.read_bytes())
    require(digest(plan) == digest(frozen) == PLAN, "registered study")
    rows, files = collect(root.parent)
    x, y, h = arrays(rows)
    for j in GRID:
        print(j, (h == j).sum(), (y[h == j] > 0).sum(), y[h == j].mean())
    model = learn(x, y, h)
    native = q / "native.txt"
    if not check and not native.exists():
        native.write_text(encode(model) + "\n")
    require(np.array_equal(decode(native.read_text()), model), "native model")
    save(q / "training.tsv", rows, check)
    seal(
        q / "training.json",
        [Path(__file__).resolve(), plan, frozen, *files, q / "training.tsv", native],
        check,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    fit(args.archive.resolve(), args.check)
