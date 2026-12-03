#!/usr/bin/env python3
"""Schedule live grammar targets above the shared resident Source owner."""

import argparse
from concurrent.futures import FIRST_COMPLETED, ThreadPoolExecutor, wait
from dataclasses import asdict, dataclass
import os
from pathlib import Path
import sys
from time import monotonic


if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.larch3_shared import controller as base


@dataclass(frozen=True)
class TargetPolicy:
    max_targets: int = 48
    inventory_bytes: int = 128 << 20
    target_min_leaves: int = 4
    target_max_leaves: int = 192
    target_quanta: int = 4
    target_flat_quanta: int = 2
    port_work: int = 200_000_000
    port_quotes_per_generation: int = 8

    def __post_init__(self):
        if min(asdict(self).values()) <= 0:
            raise ValueError("target inventory, quote and trial allowances must be positive")
        if not 2 <= self.target_min_leaves <= self.target_max_leaves:
            raise ValueError("proper target covers need at least two leaves and an ordered range")


@dataclass(frozen=True)
class Seed:
    tree: base.Tree
    source: dict
    generation: int
    event: int
    receipts: list

    def evidence(self):
        return {**self.tree.fields(), "source": self.source, "generation": self.generation,
                "seed_event": self.event, "seed_receipts": self.receipts}


@dataclass
class TargetState:
    target: object
    generation: int
    lane: base.Lane | None = None
    observed: bool = True
    needs_price: bool = False
    price: dict | None = None
    parked: str | None = None
    tries: int = 0
    checked: int = 0
    flat: int = 0
    gain: int = 0
    seconds: float = 0.0
    reopened_from: str | None = None

    @property
    def fingerprint(self):
        return self.target.inside, self.target.context

    def evidence(self):
        return {"target": self.target.evidence(), "observed_generation": self.generation,
                "observed": self.observed, "needs_price": self.needs_price, "price": self.price,
                "parked": self.parked, "tries": self.tries, "checked": self.checked,
                "flat": self.flat, "strict_score_gain": self.gain, "worker_wall_s": self.seconds,
                "owner": self.lane.evidence() if self.lane else None}


@dataclass(frozen=True)
class TargetJob(base.Job):
    target: object
    fingerprint: tuple
    carrier: int | None


class GrammarController(base.SharedController):
    def __init__(self, owner, worker, output, policy, *, inventory, target_policy=None, started=None):
        super().__init__(owner, worker, output, policy, started=started)
        self.inventory = inventory
        self.target_policy = TargetPolicy() if target_policy is None else target_policy
        self.inventory_generation = None
        self.targets = {}
        self.seeds = []
        self.quote_counts = {}

    def remember_seed(self, row, event):
        if not row or row.get("generation") != self.generation or row.get("source") != self.source:
            return None
        samples = row.get("samples", ())
        if len(samples) != 1 or samples[0].get("verified") is not True:
            return None
        item = samples[0]
        if item.get("source", self.source) != self.source or item.get("generation", self.generation) != self.generation:
            return None
        tree = base.Tree.checked(item)
        if tree is None:
            return None
        seed = Seed(tree, self.source, self.generation, event, row.get("receipts", []))
        if not any(old.tree.witness["sha256"] == tree.witness["sha256"] for old in self.seeds):
            self.seeds.append(seed)
        self.feasible(tree, self.source)
        self.transferred.add(tree.witness["sha256"])
        return seed

    def seed_initial(self):
        row, event = self.sample(self.policy.seed, domain="minimum", count=1, exact=True)
        seed = self.remember_seed(row, event)
        if seed is not None:
            self.remember("initial", seed.tree, source=seed.source)

    def busy(self, state):
        return any(job.target.id == state.target.id for job in self.pending.values())

    def park(self, state, reason):
        if state.parked != reason:
            state.parked = reason
            self.counts["targets_parked"] += 1
            self.emit("target-parked", target=state.evidence(), reason=reason,
                      closure_claim=False, **self.peers())
        if state.lane is not None and not self.busy(state):
            self.lanes.pop(state.lane.index, None)

    def reconcile(self):
        if self.source is None or self.inventory_generation == self.generation:
            return
        self.seeds = [seed for seed in self.seeds if seed.generation == self.generation]
        witness = self.seeds[0].tree.witness if self.seeds else None
        active = (key for key, state in self.targets.items()
                  if state.lane is not None and state.lane.index in self.lanes)
        cohort = self.inventory.update(self.source, seed_pin=witness, prefer_ids=active,
                                       deadline=self.search_end)
        new = {target.id: target for target in cohort}
        if len(new) != len(cohort) or any(t.source_sha256 != self.source["sha256"] for t in cohort):
            raise ValueError("duplicate or stale typed target in one inventory")
        self.inventory_generation = self.generation
        self.emit("inventory", receipt=self.inventory.last_receipt, targets=[target.evidence() for target in cohort])
        for key, state in self.targets.items():
            target = new.get(key)
            if target is None:
                if state.observed:
                    state.observed = False
                    self.park(state, "not_observed_in_bounded_inventory")
                continue
            prior_generation, prior = state.generation, state.fingerprint
            prior_park, was_observed = state.parked, state.observed
            state.target, state.generation, state.observed = target, self.generation, True
            changed = prior != state.fingerprint
            if changed:
                state.needs_price = state.lane is not None
                state.price = None
                state.tries = state.checked = state.flat = state.gain = 0
                state.seconds = 0.0
                if prior_park:
                    state.reopened_from = prior_park
                state.parked = None
            elif not was_observed and prior_park == "not_observed_in_bounded_inventory":
                state.reopened_from = prior_park
                state.parked = None
            self.emit("target-context", target=state.evidence(), previous_generation=prior_generation,
                      previous_fingerprint=prior, fingerprint=state.fingerprint,
                      decision="reprice" if changed and state.needs_price else "changed" if changed else "continue",
                      typed_scope=target.id, target_absence_is_retirement=False)
        for target in cohort:
            if target.id not in self.targets:
                state = TargetState(target, self.generation)
                self.targets[target.id] = state
                self.emit("target-observed", target=state.evidence())

    def whole(self, target):
        return target.role in ("whole", "whole-root", "whole_root", "root")

    def carrier(self, state, tree):
        if self.whole(state.target):
            return None
        return self.inventory.carrier(state.target, tree.witness, deadline=self.search_end)

    def supports(self, state, tree):
        if self.whole(state.target):
            return self.inventory.matches(state.target, tree.witness, deadline=self.search_end)
        return self.carrier(state, tree) is not None

    def price(self, state):
        if self.chart_state != "exact":
            if self.chart_state in ("capped", "cancelled", "indeterminate", "closed"):
                self.park(state, "current_chart_has_no_exact_port_authority")
                return True
            return False
        budget = self.target_policy
        spent = self.quote_counts.get(self.generation, 0)
        if self.whole(state.target):
            quote = self.owner_status
            current = quote.get("exact_total")
            price = {"status": "exact" if current is not None else "unresolved",
                     "exact": current is not None, "through_total": current,
                     "scope": "whole_current_source", "receipt": quote.get("receipt")}
        elif spent >= budget.port_quotes_per_generation:
            self.park(state, "current_port_quote_allowance")
            return True
        else:
            port = state.target.native_port
            if port is None:
                self.park(state, "no_current_native_port_binding")
                return True
            self.quote_counts[self.generation] = spent + 1
            row = self.owner_call("price_port", port["parent"], port["clade"], budget.port_work)
            if row is None:
                return False
            quote = row.get("quote") or {}
            exact = (row.get("status") == "exact" and row.get("generation") == self.generation
                     and row.get("source") == self.source and quote.get("exact") == 1
                     and quote.get("through_available") == 1 and quote.get("first_child") in port["children"]
                     and quote.get("alternatives") == port["alternatives"])
            price = {"status": row["status"], "exact": exact, "scope": "one_current_physical_port",
                     "native_port": port, "through_total": quote.get("through_total") if exact else None,
                     "quote": quote, "receipt": row.get("receipt"),
                     "physical_ports_known": state.target.physical_port_count}
        state.price = {**price, "generation": self.generation, "source": self.source,
                       "fingerprint": state.fingerprint}
        self.emit("target-price", target=state.evidence(), price=state.price, **self.peers())
        if not price["exact"]:
            self.park(state, "current_port_quote_unresolved")
        return True

    def eligible_seed(self, state):
        return min((seed for seed in self.seeds if self.supports(state, seed.tree)),
                   key=lambda seed: (seed.tree.total, seed.event), default=None)

    def draw_for(self, state):
        spent = self.scouts[self.generation]
        if spent >= self.policy.scouts_per_generation or not self.time_for_worker():
            return False
        self.scouts[self.generation] += 1
        seed = self.seed_for("target-source", self.generation, spent)
        domain = "minimum" if spent == 0 else "all"
        raw, raw_event = self.sample(seed, domain=domain, count=2, exact=False)
        if not raw:
            return False
        selected = next((row for row in raw.get("samples", ())
                         if row.get("selection_signature") is not None
                         and (self.generation, row["selection_signature"]) not in self.paid_samples
                         and self.inventory.matches(state.target, row["witness"], deadline=self.search_end)), None)
        self.emit("target-draw", target=state.evidence(), raw_event=raw_event, exact_requested=selected is not None,
                  selected=selected, **self.peers())
        if selected is not None:
            signature = selected["selection_signature"]
            self.paid_samples.add((self.generation, signature))
            exact, event = self.sample(seed, domain=domain, count=1, exact=True, start=selected["sample_id"],
                                       expected_signature=signature)
            self.remember_seed(exact, event)
        return True

    def overlap(self, state, other):
        if self.whole(state.target) or self.whole(other.target):
            return True
        return not state.target.disjoint(other.target)

    def rank(self, state):
        active = [other for other in self.targets.values() if other is not state and other.lane
                  and other.lane.index in self.lanes]
        overlap = sum(self.overlap(state, other) for other in active)
        price = state.price or {}
        through = price.get("through_total") if price.get("generation") == self.generation else None
        headroom = max(0, state.lane.current.total - through) if state.lane and through is not None else 0
        rate = state.gain / state.seconds if state.seconds > 0 else 0
        return self.whole(state.target), overlap, state.checked > 0, -headroom, -rate, -state.target.priority, state.target.id

    def activate_target(self, state, seed):
        slots = self.free_slots()
        if not slots:
            return False
        if state.lane is None:
            state.lane = base.Lane(self.next_lane, slots[0], seed.tree, seed.evidence())
            self.next_lane += 1
        else:
            state.lane.cpus = slots[0]
        lane = state.lane
        self.lanes[lane.index] = lane
        if state.reopened_from:
            self.counts["targets_reopened"] += 1
            self.emit("target-reopened", target=state.evidence(), previous_reason=state.reopened_from,
                      **self.peers())
            state.reopened_from = None
        self.counts["lanes_activated"] += 1
        self.emit("lane-activated", owner=lane.evidence(), target=state.target.evidence(), **self.peers())
        return True

    def prepare(self, state):
        old = state.lane.current if state.lane else None
        if state.needs_price:
            price = state.price or {}
            # An intervening publication may leave this target's structural
            # context unchanged while invalidating its current-Source quote.
            if (price.get("generation") != self.generation or price.get("source") != self.source
                    or price.get("fingerprint") != state.fingerprint):
                return self.price(state)
        if state.parked:
            return False
        old_supported = old is not None and self.supports(state, old)
        seed = self.eligible_seed(state)
        through = state.price["through_total"] if state.needs_price else None
        covers_target = self.whole(state.target) or state.target.physical_port_count == 1
        reseed_ruled_out = old_supported and covers_target and through is not None and through >= old.total
        if (state.needs_price and not reseed_ruled_out
                and (seed is None or old_supported and seed.tree.total >= old.total)
                and self.scouts[self.generation] < self.policy.scouts_per_generation):
            return self.draw_for(state)
        if old_supported and (seed is None or seed.tree.total >= old.total):
            if state.needs_price:
                self.emit("target-seed", target=state.target.evidence(), decision="kept_checked_private",
                          current_tree=old.fields(), compared=seed.evidence() if seed else None,
                          exact_quote_rules_out_strict_reseed=reseed_ruled_out,
                          comparison_scope="whole_total_on_target_preserving_tree", **self.peers())
                state.needs_price = False
                return True
        elif seed is None:
            if self.draw_for(state):
                return True
            self.park(state, "no_compatible_checked_seed_within_sample_allowance")
            return True
        if seed is not None and (old is None or not old_supported or seed.tree.total < old.total):
            if old is None and self.best_checked is not None and (
                    seed.tree.total > self.best_checked.total + self.policy.activation_regret):
                self.park(state, "outside_activation_score_window")
                return True
            decision = "new" if old is None else "reopen_without_supported_incumbent" if not old_supported else "reseed_strict"
            if old is not None:
                state.lane.current = seed.tree
                state.lane.seed_origin = seed.evidence()
            self.emit("target-seed", target=state.target.evidence(), decision=decision,
                      previous=old.fields() if old else None, chosen=seed.evidence(), price=state.price,
                      comparison_scope="whole_total_on_target_preserving_tree", **self.peers())
            self.remember("sample", seed.tree, source=seed.source, target=state.target.id, decision=decision)
        state.needs_price = False
        if state.lane is None or state.lane.index not in self.lanes:
            return self.activate_target(state, seed)
        return True

    def issue(self, executor, state):
        lane = state.lane
        if not self.time_for_worker() or self.busy(state):
            return False
        proper = not self.whole(state.target)
        carrier = self.carrier(state, lane.current)
        if proper and carrier is None:
            self.park(state, "checked_endpoint_no_longer_supports_target")
            return True
        target = state.target.evidence()
        directory = self.output / "workers" / f"lane-{lane.index:03d}-{lane.attempts:04d}"
        seed = self.seed_for("worker", lane.index, lane.attempts)
        job = TargetJob(lane, lane.current, self.generation, self.source, seed, lane.attempts,
                        lane.age, directory, state.target, state.fingerprint, carrier)
        self.emit("worker-issue", owner=lane.evidence(), target=target, target_fingerprint=state.fingerprint,
                  carrier=carrier, kernel_scope="regional" if proper else "whole_root",
                  input_generation=self.generation, input_source=self.source, seed=seed, attempt=lane.attempts,
                  **self.peers())
        p = self.policy
        search = self.worker.search_target if proper else self.worker.search
        region = {"carrier": carrier} if proper else {}
        f = executor.submit(search, lane.current.witness, directory, cpus=lane.cpus, seed=seed,
                            seconds=p.quantum, tail=p.worker_tail, radius=p.radius, max_radius=p.max_radius,
                            min_radius=p.min_radius, source_batch=p.source_batch, **region)
        self.pending[f] = job
        state.tries += 1
        lane.attempts += 1
        self.counts["workers_issued"] += 1
        return True

    def join(self, future):
        work = self.pending.pop(future)
        state = self.targets[work.target.id]
        lane = work.lane
        outcome = future.result()
        process = outcome.get("process") or {}
        elapsed = process.get("wall_s", 0)
        self.worker_cpu_s += process.get("user_s", 0) + process.get("system_s", 0)
        self.worker_core_seconds += len(lane.cpus) * elapsed
        score = base.Tree.checked(outcome)
        checked = score is not None and outcome.get("status") == "complete"
        if checked and score.total > work.start.total:
            raise ValueError("checked worker worsened its own input")
        original_support = checked and self.inventory.matches(work.target, score.witness, deadline=self.deadline)
        self.reconcile()
        same_context = state.observed and state.fingerprint == work.fingerprint
        supports = original_support and state.observed and (same_context or self.supports(state, score))
        joined = self.emit("worker-joined", lane=lane.index, target=work.target.evidence(),
                           carrier=work.carrier, input_generation=work.generation, input_source=work.source,
                           input=work.start.fields(), age=work.age, attempt=work.attempt, outcome=outcome,
                           checked=original_support, native_checked=checked, original_target_supported=original_support,
                           current_target_supported=supports, same_context=same_context, **self.peers())
        self.counts["workers_joined"] += 1
        if original_support:
            self.counts["workers_checked"] += 1
            if self.best_worker is None or score.total < self.best_worker.total:
                self.best_worker = score
            self.feasible(score)
            self.offer(lane.index, score, joined)
        elif checked:
            self.emit("target-output-unavailable", target=work.target.evidence(), joined_event=joined,
                      reason="issued_target_not_verified_on_output",
                      match=self.inventory.last_match_receipt, **score.fields())
        if supports and (same_context or score.total < lane.current.total):
            lane.current = score
            lane.age += 1
        if same_context:
            state.seconds += elapsed
            if supports:
                state.checked += 1
                gain = work.start.total - score.total
                state.gain += gain
                state.flat = 0 if gain else state.flat + 1
            if supports and state.flat >= self.target_policy.target_flat_quanta:
                self.park(state, "bounded_nonimproving_target_prefixes")
            elif state.tries >= self.target_policy.target_quanta:
                self.park(state, "target_quantum_allowance")
        if state.parked:
            self.lanes.pop(lane.index, None)

    def schedule(self, executor):
        self.reconcile()
        useful = False
        ready = [state for state in self.targets.values()
                 if state.observed and not state.parked and not self.busy(state)]
        for state in sorted(ready, key=self.rank):
            if not self.time_for_worker():
                break
            active = state.lane is not None and state.lane.index in self.lanes
            if not active:
                if not self.free_slots():
                    continue
                if any(other is not state and other.lane and other.lane.index in self.lanes
                       and self.overlap(state, other) for other in self.targets.values()):
                    continue
            if state.needs_price or not active:
                useful = self.prepare(state) or useful
            elif self.issue(executor, state):
                useful = True
        return useful

    def run(self, source):
        with (self.output / "LEDGER.jsonl").open("x") as ledger:
            self.ledger = ledger
            opening = self.owner_call("open", source, deadline=self.deadline)
            self.emit("initial", result=opening, dedicated_owner_cpu=self.policy.owner_cpu,
                      worker_slots=self.policy.worker_slots, start_monotonic_ns=self.start_ns,
                      lane_identity="live_grammar_target")
            if opening and self.source is not None and self.owner_available:
                self.seed_initial()
                with ThreadPoolExecutor(max_workers=len(self.policy.worker_slots)) as executor:
                    while True:
                        done = [f for f in self.pending if f.done()]
                        if done:
                            chosen = min(done, key=lambda f: (
                                (f.result().get("process") or {}).get("end_monotonic_ns", 0),
                                self.pending[f].lane.index))
                            self.join(chosen)
                            continue
                        if not self.time_for_worker() and not self.pending:
                            break
                        useful = False
                        if self.owner_available:
                            useful = self.schedule(executor)
                            useful = self.retry_offer() or useful
                            useful = self.repair() or useful
                        if self.pending:
                            wait(self.pending, timeout=.25, return_when=FIRST_COMPLETED)
                        elif not useful:
                            break
                self.emit("workers-drained", counts=dict(self.counts))
                while self.retry_offer():
                    if self.chart_state != "exact":
                        break
                while self.repair(deadline=self.deadline):
                    pass
                self.terminal = self.owner_call("finish", deadline=self.deadline)
                if self.terminal and self.terminal.get("status") == "checked" and self.chart_state == "exact":
                    tree = base.Tree.checked(self.terminal)
                    if tree is not None:
                        self.feasible(tree, self.source, chart=True)
                        self.remember("chart", tree, source=self.source)
            self.emit("target-final", inventory_generation=self.inventory_generation,
                      targets=[state.evidence() for state in self.targets.values()])
            base.dumps(self.output / "TARGETS.json", {"source": self.source, "generation": self.generation,
                       "inventory_generation": self.inventory_generation, "limits": asdict(self.target_policy),
                       "targets": [state.evidence() for state in self.targets.values()]})
            return self.write_result()


def main(argv=None):
    front = argparse.ArgumentParser(add_help=False, description=__doc__)
    front.add_argument("--lane-mode", choices=("target", "tree"), default="target")
    for name, value in asdict(TargetPolicy()).items():
        front.add_argument("--" + name.replace("_", "-"), type=int, default=value)
    mode, remaining = front.parse_known_args(argv)
    if "-h" in remaining or "--help" in remaining:
        front.print_help()
    if mode.lane_mode == "tree":
        return base.main(remaining)
    args, policy = base.parse(remaining)
    if policy.min_radius:
        front.error("the fixed-exterior regional kernel requires a zero lower radius")
    options = vars(mode).copy()
    del options["lane_mode"]
    tuning = TargetPolicy(**options)
    from tools.larch3_shared import worker, target_worker
    from tools.larch3_shared.machine import MachineSession
    from tools.larch3_shared.targets import TargetInventory
    from tools.larch3_shared.target_owner import TargetOwner

    started = monotonic()
    os.sched_setaffinity(0, set(policy.cpus))
    output = args.out.resolve()
    output.mkdir(parents=True)
    binary, source = worker.pin(args.binary), worker.pin(args.source)
    base.dumps(output / "CONFIG.json", {"binary": binary, "input": source, "settings": asdict(policy),
               "target_settings": options, "lane_mode": "target", "max_source_nodes": args.max_source_nodes,
               "max_source_edges": args.max_source_edges, "max_snapshot_bytes": args.max_snapshot_bytes})

    class Adapter:
        @staticmethod
        def search(witness, directory, **opts):
            return worker.search(worker.validate_pin(binary), worker.validate_pin(witness), directory, **opts)

        @staticmethod
        def search_target(witness, directory, **opts):
            return target_worker.search_target(worker.validate_pin(binary), worker.validate_pin(witness), directory, **opts)

    limits = worker.COMMON | worker.CHART | {"aggregate-bytes": 16 * worker.GIB,
              "chart-max-nodes": args.max_source_nodes, "chart-max-edges": args.max_source_edges}
    inventory = TargetInventory(max_targets=tuning.max_targets, byte_limit=tuning.inventory_bytes,
                                min_leaves=tuning.target_min_leaves, max_leaves=tuning.target_max_leaves,
                                max_parent_leaves=max(768, tuning.target_max_leaves))
    with MachineSession(worker.validate_pin(binary), output / "transport", timeout=policy.rpc_seconds,
                        cpus=(policy.owner_cpu,), options=limits) as session:
        owner = TargetOwner(session, output / "owner", timeout=policy.rpc_seconds,
                            max_source_nodes=args.max_source_nodes, max_source_edges=args.max_source_edges,
                            max_snapshot_bytes=args.max_snapshot_bytes)
        try:
            result = GrammarController(owner, Adapter(), output, policy, inventory=inventory,
                                       target_policy=tuning, started=started).run(source)
        finally:
            owner.close()
    print(result["status"], result["generation"], result["best_checked"], flush=True)
    return 0 if result["best_checked"] else 2


if __name__ == "__main__":
    raise SystemExit(main())
