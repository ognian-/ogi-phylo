"""Follow opening split opportunities into actual offers and paid later witnesses."""

import argparse
import itertools
import json
from pathlib import Path

import frontier_trials as ft
from foundry_time_data import Physical
from frontier_actions import digest, ledger, require, table
from phase_tie_repair import snapshot
from reach_panel_runs import pin
from survive_predict import read_rows
from turns_race_grade import EXTEND, histories, registered
from turns_race_model import RANKERS, SEED


def decode(raw):
    return set(map(int, raw.split(","))) if raw else set()


class Follow:
    def __init__(self, x):
        self.g = Physical(x)
        self.physical = {}
        self.events = {}
        self.observed = None

    def state(self, path, price, kind):
        token = digest(path)
        key = token, kind
        if key not in self.physical:
            t, obs, actual = snapshot(path)
            if self.observed is None:
                self.observed = obs
            free = self.g.price(t)
            require(
                obs == self.observed
                and (free == actual if kind == "witness" else free <= actual),
                "physical observations",
            )
            self.physical[key] = actual, self.g.state(t)[0]
        cost, groups = self.physical[key]
        require(cost == int(price), "wrong price")
        return groups

    def events_after(self, r):
        folder = Path(r["folder"])
        if folder in self.events:
            return self.events[folder]
        root = folder / "run"
        require(digest(root / "LEDGER.jsonl") == r["ledger"], "changed route")
        offset = {"step2": 2, "tail4": 4}[r["step"]]
        out = []
        for event in ledger(root):
            if event["event"] != "commit" or event["reason"] != "search":
                continue
            path = root / event["snapshot"]
            witness = self.state(path / "witness.pb", event["total"], "witness")
            offers = []
            for q in map(json.loads, (path / "LEDGER.jsonl").read_text().splitlines()):
                if q["event"] == "enrichment-offer" and q["admitted"]:
                    target = Path(q["path"])
                    require(target.parent == path and q["settled"], "unowned proposal")
                    offers.append(self.state(target, q["TOTAL"], "offer"))
            out.append(
                (offset + int(event["jobs"]), int(event["total"]), witness, offers)
            )
        require(
            (not out and r["jobs"] == "0")
            or (out and out[-1][0] == offset + int(r["jobs"])),
            "incomplete jobs",
        )
        self.events[folder] = out
        return out

    def branch(self, rows, a):
        first = next(r for r in rows if r["step"] == "step0" and r["arm"] == a)
        initial = self.state(Path(first["witness"]), first["score"], "witness")
        events = [(2, int(first["score"]), initial, [])]
        for r in rows:
            if r["arm"] == a and r["step"] in EXTEND:
                events.extend(self.events_after(r))
        require(
            all(v[0] > u[0] and v[1] <= u[1] for u, v in itertools.pairwise(events)),
            "broken branch",
        )
        return events


def summarize(targets, alone, front, branch):
    require(not targets & branch[0][2], "opening target already present")
    lead_known = set().union(*(s for k, _, w, p in alone for s in [w, *p]))
    acquired = set().union(*(s for _, _, _, p in branch for s in p))
    witnessed = set().union(*(w for _, _, w, _ in branch))
    retained = targets & branch[-1][2]
    base = {k: v for k, v, _, _ in alone}
    incumbent = {k: v for k, v, _, _ in front}
    alt = {k: v for k, v, _, _ in branch}
    record = {
        "last": branch[-1][0],
        "offers": sum(len(x[3]) for x in branch),
        "offered": len(targets & acquired),
        "witnessed": len(targets & witnessed),
        "retained": len(retained),
        "lost": len(targets & witnessed - retained),
        "exclusive": len(retained - lead_known),
        "leader_overlap": len(targets & lead_known),
        "best_gain": branch[0][1] - branch[-1][1],
    }
    for k in (4, 6, 8):
        observed = k in base and k in incumbent and k in alt
        record[f"leader{k}"] = base.get(k, "")
        record[f"front{k}"] = incumbent.get(k, "")
        record[f"alt{k}"] = alt.get(k, "")
        record[f"net{k}"] = base[k] - min(incumbent[k], alt[k]) if observed else ""
        record[f"hit{k}"] = next(
            (len(targets & w) for j, _, w, _ in branch if j == k), ""
        )
    return record


def trace(w):
    pin(w / "race/probe.json")
    plans, pairs = registered(w)
    _, paid = histories(w, plans)
    probes = {(p["case"], p["arm"]): p for p in read_rows(w / "race/probes.tsv")}
    rows = []
    for c, labels in pairs.items():
        follower = Follow(ft.data(f"literal-{SEED}/{c}"))
        a = labels[0]["leader"]
        alone = follower.branch(paid[c, "leader"], a)
        for q in labels:
            b = q["parent"]
            keys = decode(probes[c, b]["strict_keys"])
            require(len(keys) == q["strict"], "lost support")
            purchased = paid[c, "candidate-" + b]
            front = follower.branch(purchased, a)
            branch = follower.branch(purchased, b)
            rows.append(
                {
                    "case": c,
                    "leader": a,
                    "parent": b,
                    "count": len(keys),
                    "margin": alone[-1][1] - min(front[-1][1], branch[-1][1]),
                    **summarize(keys, alone, front, branch),
                }
            )
    summaries = []
    for method in ("both", "zero", "positive", *RANKERS):
        obs = [
            r
            for r in rows
            if method == "both"
            or method == "zero"
            and not r["count"]
            or method == "positive"
            and r["count"]
            or method in RANKERS
            and r["parent"] == plans[r["case"], method]["parent"]
        ]
        summaries.append(
            {
                "method": method,
                "branches": len(obs),
                "paid": sum(r["last"] > 2 for r in obs),
                **{
                    k: sum(r[k] for r in obs)
                    for k in (
                        "count",
                        "margin",
                        "offers",
                        "offered",
                        "witnessed",
                        "retained",
                        "exclusive",
                        "lost",
                        "leader_overlap",
                    )
                },
                "improvements": sum(r["margin"] > 0 for r in obs),
                "winner_hit": sum(r["margin"] > 0 and bool(r["retained"]) for r in obs),
                "winner_exclusive": sum(
                    r["margin"] > 0 and bool(r["exclusive"]) for r in obs
                ),
            }
        )
    changes = []
    for x, y in zip(rows[::2], rows[1::2], strict=True):
        require(x["case"] == y["case"], "unmatched pair")
        d = {
            f"contrast{k}": x[f"net{k}"] - y[f"net{k}"]
            if x[f"net{k}"] != "" and y[f"net{k}"] != ""
            else ""
            for k in (4, 6, 8)
        }
        changes.append(
            {
                "case": x["case"],
                "equal": int(x["count"] == y["count"]),
                "first": x["parent"],
                "second": y["parent"],
                "difference": x["count"] - y["count"],
                **d,
                "final": x["margin"] - y["margin"],
            }
        )
    return {"follow": rows, "uptake": summaries, "changes": changes}


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("w", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for name, batch in trace(args.w.resolve()).items():
        path = args.w / "race" / f"{name}.tsv"
        table(path, batch, check=args.check or path.exists())
        print(name, len(batch))
