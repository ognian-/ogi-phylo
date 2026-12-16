"""Founder-paired comparisons of checked portfolio outcomes."""

import numpy as np

from frontier_actions import require, table
from next_fresh import CASES
from next_policy import ALL, TAGS


def maximum(rows):
    return max((int(row["floor"]) for row in rows if row["floor"]), default=None)


def outcome(case, policy, ids, rows, slots=None, planner=0, events=()):
    require(1 <= len(ids) <= 3 and len(ids) == len(set(ids)), "invalid portfolio")
    chosen = [rows[i] for i in ids]
    score = min(int(r["literal"]) for r in chosen)
    best = min(int(r["literal"]) for r in rows)
    first = int(chosen[0]["literal"])
    lower = maximum(chosen)
    menu = maximum(rows)
    require(menu is None or menu <= best, "cross-branch contradiction")
    cpu = sum(
        round(float(r[k]) * 1e9) for r in chosen for k in ("check_cpu", "solve_cpu")
    )
    work = sum(int(r["work"]) for r in chosen)
    slots = 0 if slots is None else sum(int(slots[k]) for k in ids)
    extra = sum((round(float(r["check_cpu"]) * 1e9) + 79) // 80 for r in chosen)
    return {
        "case": case,
        "policy": policy,
        "actions": ",".join(ALL[i] for i in ids),
        "calls": len(ids),
        "score": score,
        "oracle": best,
        "loss": score - best,
        "missed": int(score != best),
        "saved": first - score,
        "lower": lower,
        "best_lower": menu,
        "absent": int(lower is None),
        "missing": int(lower != menu),
        "unavailable": int(menu is None),
        "attempts": sum(int(r["attempts"]) for r in chosen),
        "native": work,
        "verify": sum(int(r["verify_work"]) for r in chosen),
        "planner": planner,
        "slot_work": slots,
        "external": extra,
        "charged": work + extra + slots + planner,
        "branch_cpu_ns": cpu,
        "insurance": sum(r["insurance"] for r in events),
        "stalls": events[-1]["stalls"] if events else 0,
        "survivors": events[0]["support"].bit_count() if events else 0,
        "mass": events[0]["mass"] if events else 0,
    }


def summarize(name, rows):
    require([r["case"] for r in rows] == CASES, "unpaired")
    skip = {"case", "policy", "actions", "lower", "best_lower"}
    return {
        "policy": name,
        **{k: sum(r[k] for r in rows) for k in rows[0] if k not in skip},
        "branch_cpu_s": round(sum(r["branch_cpu_ns"] for r in rows) / 1e9, 6),
    }


def contrast(data, index, base, challenger):
    old, new = data[base], data[challenger]
    paired = list(zip(old, new, strict=True))
    out = {
        "base": base,
        "challenger": challenger,
        "first_changed": sum(
            x["actions"].split(",")[0] != y["actions"].split(",")[0] for x, y in paired
        ),
        "changed": sum(
            set(x["actions"].split(",")) != set(y["actions"].split(","))
            for x, y in paired
        ),
        "wins": sum(x["score"] > y["score"] for x, y in paired),
        "losses": sum(x["score"] < y["score"] for x, y in paired),
        "proofs_gained": sum(x["absent"] > y["absent"] for x, y in paired),
        "proofs_lost": sum(x["absent"] < y["absent"] for x, y in paired),
    }
    for k in ("score", "calls", "charged", "branch_cpu_ns"):
        delta = np.array([a[k] - b[k] for a, b in paired], dtype=np.int64)
        lo, hi = np.quantile(delta[index].sum(axis=1), [0.025, 0.975])
        out[k + "_saved"] = int(delta.sum())
        out[k + "_lo"] = round(float(lo), 3)
        out[k + "_hi"] = round(float(hi), 3)
        if k == "score":
            out["omit_min"] = int(delta.sum() - delta.max())
            out["omit_max"] = int(delta.sum() - delta.min())
    return out


def pairs():
    primary = "direct-slot-bellman2"
    yield "direct-plain-bellman2", primary
    for key in (
        "hold",
        "quoted",
        "direct-single",
        "direct-fixed_pair",
        "pure-slot-bellman2",
    ):
        yield key, primary
    for key in ("direct-slot", "direct-plain", "pure-slot", "pure-plain"):
        for a, b in (
            ("greedy2", "bellman2"),
            ("bellman2", "bellman3"),
            ("bellman3", "bellman3i"),
            ("greedy3", "greedy3i"),
        ):
            yield key + "-" + a, key + "-" + b
    for p in ("bellman2", "greedy2", "bellman3i"):
        for tag in TAGS:
            yield f"{tag}-plain-{p}", f"{tag}-slot-{p}"
        for slots in ("slot", "plain"):
            for a, b in (
                ("raw", "spectral"),
                ("shuffle", "spectral"),
                ("direct", "spectral"),
                ("trajectory", "direct"),
                ("pure", "direct"),
            ):
                yield f"{a}-{slots}-{p}", f"{b}-{slots}-{p}"


def export(root, rows, check):
    data = {}
    for r in rows:
        data.setdefault(r["policy"], []).append(r)
    totals = [summarize(name, group) for name, group in data.items()]
    rng = np.random.default_rng(27092).integers(len(CASES), size=(5000, len(CASES)))
    tests = [contrast(data, rng, *p) for p in dict.fromkeys(pairs())]
    for name, panel in (("allocations", rows), ("summary", totals), ("paired", tests)):
        file = root / (name + ".tsv")
        table(file, panel, check=check or file.exists())
    print(tests[0], flush=True)
