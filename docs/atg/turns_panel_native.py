"""One checked budget purchase, with request and proof allowances frozen before launch."""

from contextvars import ContextVar
from pathlib import Path
from unittest.mock import patch

import cursors_panel_native as engine
from directed_oracle import native as load_graph
from directed_oracle import parse_tree
from frontier_actions import digest, ledger, read, require
from geo_actions_grade import checked_tree, replay
from memory_panel_runs import lanes
from realize_actions import SESSION
from response_schedule import save
from response_work import intake
from turns_panel_plan import BOOT, CAP, install

_lease = ContextVar("turns_allowances")


class Installed:
    """Map the earlier audited call protocol to the promoted solver."""

    def __init__(self, d):
        self.path = install(d)

    def __truediv__(self, key):
        require(key == "release/budget", "unexpected archived dependency")
        return self.path


def allowance(limit, step, defer):
    expected, purse = _lease.get()
    require(expected == (limit, step, defer), "changed native request")
    return purse


def workers(items, cpus, pay):
    with patch.object(engine, "allowances", allowance):
        return lanes(items, cpus, pay)


def initial(spec, basis):
    snap = Path(spec["snapshot"])
    run = snap.parent
    folder = run.parent
    result = read(run / "RESULT.json")
    receipt = read(folder / "check.stdout")
    events = ledger(run)
    commits = [e for e in events if e["event"] == "commit"]
    proofs = replay(run, events, commits, result, receipt)
    require(len(commits) == 1 and len(proofs) == result["attempts"], "bootstrap")
    entry = commits[0]
    checked_tree(snap / "witness.pb", basis, entry["total"], entry["ua"])
    cost = {k: entry[k] for k in SESSION}
    cost.update(
        profile_work=intake(run, events, commits),
        proof_work=result["fresh_proof_work"],
        verify_work=result["fresh_verify_work"],
        coordinate=0,
    )
    require(
        sum(cost.values())
        == int(spec["work"])
        == result["online_used"]
        <= BOOT
        == result["online_work"],
        "initial cost",
    )
    score = int(spec["admission"])
    lower = int(spec["floor"] or 0)
    require(
        score == entry["total"] and lower == (receipt["lower_bound"] or 0),
        "wrong owner",
    )
    evidence = next((x for x in receipt["evidence"] if x["lower_bound"] == lower), None)
    unresolved = int(
        not lower and any(p["stop"] == "verification_unresolved" for p in proofs)
    )
    require(unresolved == int(spec["trigger"]), "trigger drift")
    return {
        "case": spec["case"],
        "arm": "initial",
        "step": "initial",
        "folder": str(folder),
        "source": spec["source"],
        "limit": BOOT,
        "deferred": 0,
        "first": 59000000,
        "purse": 60000000,
        "work": int(spec["work"]),
        **cost,
        "score": score,
        "start": score,
        "arrival": score,
        "snapshot": str(snap),
        "witness": str(snap / "witness.pb"),
        "literal": spec["literal"],
        "commit": spec["commit"],
        "ledger": digest(run / "LEDGER.jsonl"),
        "receipt": spec["receipt"],
        "lower": lower,
        "proof": str(run / evidence["dir"] / "proof.txt") if evidence else "",
        "unresolved": unresolved,
        "attempts": len(proofs),
        "verified": receipt["proofs"],
        "stop": result["stop"],
        "jobs": 0,
        "complete": 1,
        "paths": 0,
        "paid": 0,
        "j1": 0,
        "j2": 0,
        "solve_cpu": float(spec["solve_cpu"]),
        "check_cpu": float(spec["check_cpu"]),
        "rss_kib": int(spec["rss_kib"]),
        "cap": 3000000,
    }


class Cashier:
    def __init__(self, d, spec, offers, cpu, check, subdir):
        self.loc = Installed(d)
        self.root = d / "panel/live" / spec["case"] / subdir
        self.spec = spec
        self.offers = offers
        self.cpu = cpu
        self.check = check
        g = load_graph(Path(spec["source"]))
        self.basis = g.reference, parse_tree(g, literal=True)[0]
        self.cache = {}

    def buy(self, a, step, owner, limit, purse):
        cap, first, total = purse
        require(
            0 < first <= total and 0 < cap and 2 * (cap + total) <= limit <= CAP,
            "bad proof allowance",
        )
        defer = purse == (1, 1, 1)
        key = a, step, owner["commit"], limit, purse
        if key not in self.cache:
            folder = self.root / f"{len(self.cache):03d}-{a}-{step}"
            folder.mkdir(parents=True, exist_ok=True)
            save(
                folder / "request.json",
                {
                    "arm": a,
                    "step": step,
                    "owner": owner["commit"],
                    "limit": limit,
                    "defer": defer,
                    "purse": list(purse),
                },
                self.check,
            )
            token = _lease.set(((limit, step, defer), purse))
            try:
                row = engine.native(
                    self.loc,
                    folder,
                    self.spec,
                    self.basis,
                    a,
                    step,
                    owner,
                    limit,
                    defer,
                    self.offers,
                    self.cpu,
                    self.check,
                )
            finally:
                _lease.reset(token)
            self.cache[key] = {**row, "cap": cap}
        return self.cache[key]
