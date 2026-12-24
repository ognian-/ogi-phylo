"""Offline replay of every debit endpoint and retrospective donor ablations."""
from argparse import ArgumentParser
from collections import defaultdict
from dataclasses import astuple
from pathlib import Path

from campaign import table
from optimal import check
from u29_exchange import rows
from u29_oracle import Oracle, Universe
from u29_pilot import LIMITS, POLICIES, KEY, PAIRS, Scheduler
from u29_region import encode, regions
from u29_report import reading
from u29_walk import Walk, ACTIONS


def champion(w, oracle):
    oracle.audit(w)
    price = w.read().score
    tree = min(b.best for b in w.boards.values() if b.score == price)
    check(w.r.full(tree) == price, "invalid physical replay")
    return encode(tree)


def replay(w, data, out):
    receipts, caps, predicted = defaultdict(list), defaultdict(list), {}
    u = Universe()
    scheduler = Scheduler()
    for r in rows(w/"u29-history.tsv"):
        scheduler.dev[int(r["gap"]), r["action"]].update(
            {k: int(r[k]) for k in ("gain", "work", "calls")})
    for r in rows(w/"actions.tsv"):
        receipts[r["region"], r["policy"]].append(r)
    for r in rows(w/"u29-debit.tsv"):
        caps[r["region"], r["policy"], int(r["calls"])].append(r)
    for r in rows(w/"u29-branches.tsv"):
        predicted[r["region"], int(r["calls"]), r["route"]] = r
    audited, ablated = [], []
    for r in regions(data):
        if r.dev:
            continue
        oracle = Oracle(u, r)
        for policy in POLICIES:
            state = Walk(r, policy == "independent")
            spent = 0
            for event in receipts[r.name, policy]:
                slot = int(event["slot"])
                if policy in ("greedy", "history") and (slot-1) % 12 >= 6:
                    check(event["action"] == scheduler.choose(policy, state), "policy selection changed")
                if int(event["retained"]):
                    check(state.read() == reading(event, "before_"), "inexact restoration")
                    check(state.estimate(event["action"]) == int(event["estimate"]), "different estimate")
                    cost, result = state.execute(event["action"])
                    check(result == reading(event) and cost.total() == int(event["work"]), "replay failure")
                spent += int(event["work"])
                for record in caps.pop((r.name, policy, slot), []):
                    check(state.read() == reading(record) and spent == int(record["work"]), "wrong trial cost")
                    witness = champion(state, oracle)
                    audited.append((r.name, policy, record["budget"], slot, spent, witness))
                if policy == "round" and slot in LIMITS:
                    for pair in PAIRS:
                        other = state.fork()
                        paid = sum(other.execute(k)[0].total() for k in pair)
                        offer = predicted.pop((r.name, slot, pair))
                        check(paid == int(offer["work"]) and other.read() == reading(offer), "wrong alternative")
                        for key in ("greedy", "history"):
                            check(int(offer[key]) == (pair[0] == scheduler.choose(key, state)), "changed forecast")
                        champion(other, oracle)
        # Switch only the two incoming signals to the physical operation.
        # Pricing, incumbent updates and rule admission stay enabled.
        for proof, grammar in ((0, 0), (1, 0), (0, 1), (1, 1)):
            state = Walk(r, False)
            state.proof_donor, state.grammar_donor = proof, grammar
            for j in range(12):
                state.execute(ACTIONS[j % 3])
            if proof and grammar:
                check(state.read() == reading(receipts[r.name, "round"][11]), "round replay mismatch")
            ablated.append((r.name, proof, grammar, state.meter.total(), *astuple(state.read()),
                            champion(state, oracle)))
        print(r.name, len(audited), len(ablated), flush=True)
    check(len(audited) == 360 and not caps and not predicted, "missed audit")
    table(out/"u29-audit.tsv", "region policy budget calls work witness", audited)
    table(out/"u29-ablation.tsv", "region proof grammar work "+KEY+" witness", ablated)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("pilot", type=Path)
    p.add_argument("data", type=Path)
    p.add_argument("out", type=Path)
    args = p.parse_args()
    replay(args.pilot, args.data, args.out)
