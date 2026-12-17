"""Exploratory physical carryover from each paid branch into proposals and winning trees."""

import itertools
import json
from pathlib import Path
from unittest.mock import patch

import repairs_rights as old
from frontier_actions import digest, ledger, require
from futures_race_grade import GROUPS, key_indices, market, run
from futures_race_metrics import differences
from futures_race_model import SEED
from futures_race_profile import owner, profile, tip_tree
from phase_tie_repair import snapshot
from repairs_rights_chart import DNA
from survive_predict import read_rows


def groups(t):
    result = set()

    def descend(u):
        if isinstance(u, int):
            return u
        k = sum(descend(v) for v in u)
        result.add(k)
        return k

    descend(t)
    return result


def trail(folder, dna, order, initial, expected):
    out = []
    local = initial.copy()
    for e in ledger(folder):
        if e["event"] != "search" or "cursor" not in e:
            continue
        slot = int(e["cursor"])
        chosen = order[slot]
        require(int(e["cursor_before"]) == local[chosen], "unpaid branch state")
        require(
            slot
            == (len(out) if len(out) < 2 else int(local[order[1]] < local[order[0]])),
            "wrong chooser",
        )
        local[chosen] = int(e["cursor_after"])
        base = folder / e["dir"]
        tree, observations, price = snapshot(base / "witness.pb")
        require(
            price == int(e["total"]) and observations == expected,
            "price or observations",
        )
        offers = []
        for item in map(json.loads, (base / "LEDGER.jsonl").read_text().splitlines()):
            if item["event"] == "enrichment-offer" and item["admitted"]:
                target = Path(item["path"])
                require(target.parent == base and item["settled"], "unsettled donor")
                offer, obs, cost = snapshot(target)
                require(obs == expected and cost == item["TOTAL"], "donor price")
                offers.append(groups(tip_tree(dna, offer)))
        out.append(
            {
                "arm": chosen,
                "slot": slot,
                "price": price,
                "own": local[chosen],
                "clades": groups(tip_tree(dna, tree)),
                "offers": set().union(*offers),
                "files": len(offers),
            }
        )
    return out


def profile_row(group, case, race, meta, initial, quotes):
    with patch.object(old, "SEED", SEED):
        dna = DNA(old.inputs(case, group == "multi"))
    states = {}
    expected = None
    for name in ("t", "l"):
        row = initial[name]
        path = Path(row["witness"])
        t, obs, price = snapshot(path)
        if expected is None:
            expected = obs
        require(
            obs == expected
            and digest(path) == row["winner"]
            and price == int(row["price"]),
            "wrong start",
        )
        states[name] = profile(dna, tip_tree(dna, t), price)
    t, l = states["t"], states["l"]
    menu = profile(dna, tip_tree(dna, json.loads(quotes["shape"])), quotes["price"])
    local = {k: v["price"] for k, v in states.items()}
    path = Path(race["folder"]) / "run"
    logs = trail(path, dna, race["cursor"], local, expected)
    require("".join(e["arm"] for e in logs) == race["order"], "trajectory mismatch")
    private = l["rights"] - t["rights"] - t["splits"]
    exclusive = l["splits"] - t["splits"]
    first_t = next((x for x in logs if x["arm"] == "t"), None)
    first_l = next((x for x in logs if x["arm"] == "l"), None)
    offered = set().union(*(e["offers"] for e in logs if e["arm"] == "l"))
    terminal, obs, score = snapshot(Path(race["tree"]))
    require(obs == expected and score == int(race["price"]), "final repricing")
    final = groups(tip_tree(dna, terminal))
    return {
        "group": group,
        "case": case,
        **meta,
        "menu_price": menu["price"],
        "actual": l["price"],
        "change": int(menu["splits"] != l["splits"]),
        "price_change": menu["price"] - l["price"],
        "rights_lost": len(menu["rights"] - l["rights"]),
        "rights_added": len(l["rights"] - menu["rights"]),
        "label": len(l["rights"]),
        "tbr": len(t["rights"]),
        "private": len(private),
        "private_in_probe": len(private & first_l["offers"]) if first_l else 0,
        "offered": len(private & offered),
        "retained": len(private & final),
        "shared_with_t": len(private & first_t["offers"]) if first_t else 0,
        "exclusive": len(exclusive),
        "kept": len(exclusive & final),
        "local_l": l["price"] - first_l["own"] if first_l else "",
        "local_t": t["price"] - first_t["own"] if first_t else "",
        "winner_switch": sum(
            a["clades"] != b["clades"] for a, b in itertools.pairwise(logs)
        ),
        "files": sum(e["files"] for e in logs),
        **{
            f"carried_{2 * j}": len(private & e["clades"])
            for j, e in enumerate(logs, 1)
        },
    }


def summarize(rows):
    for group in GROUPS:
        cohort = [q for q in rows if q["group"] == group]
        for tag in (
            "all",
            "survivor",
            "displaced-survivor",
            "displaced-stop",
            "improved",
            "harms",
            "tie",
        ):
            subset = []
            for q in cohort:
                if {
                    "all": True,
                    "survivor": q["survive"] == 1,
                    "displaced-survivor": q["displaced"] and q["survive"] == 1,
                    "displaced-stop": q["displaced"] and q["survive"] == 0,
                    "improved": q["gain"] > 0,
                    "harms": q["gain"] < 0,
                    "tie": q["gain"] == 0,
                }[tag]:
                    subset.append(q)
            yield {
                "group": group,
                "scope": tag,
                "n": len(subset),
                **{
                    k: sum(r[k] for r in subset)
                    for k in (
                        "displaced",
                        "change",
                        "price_change",
                        "rights_lost",
                        "rights_added",
                        "label",
                        "private",
                        "private_in_probe",
                        "offered",
                        "retained",
                        "shared_with_t",
                        "exclusive",
                        "kept",
                        "gain2",
                        "gain4",
                        "gain6",
                        "gain8",
                        "control",
                        "floor",
                    )
                },
                "with_private": sum(bool(r["private"]) for r in subset),
                "with_hit": sum(bool(r["retained"]) for r in subset),
                "late": sum(r["gain4"] <= 0 < r["gain8"] for r in subset),
                "reversed": sum(r["gain4"] * r["gain8"] < 0 for r in subset),
                "won": sum(r["gain8"] > 0 for r in subset),
                "lost": sum(r["gain8"] < 0 for r in subset),
            }


def trace(f):
    trials, _ = market(f)
    right = f / "rights"
    maps = {
        k: {owner(r): r for r in read_rows(right / p)}
        for k, p in (("t", "tbr.tsv"), ("l", "label.tsv"), ("menu", "entry/roster.tsv"))
    }
    rows = []
    for group in GROUPS:
        for index in key_indices(group):
            rows.append(
                profile_row(
                    *index,
                    trials[index, "race"],
                    differences(trials, index),
                    {k: maps[k][index] for k in ("t", "l")},
                    maps["menu"][index],
                )
            )
    return {"follow": rows, "uptake": summarize(rows)}


if __name__ == "__main__":
    run(trace)
