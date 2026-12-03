#!/usr/bin/env python3
"""Share one resident Larch3 Source across independently owned SPR lanes."""

import argparse
from collections import Counter
from concurrent.futures import FIRST_COMPLETED, ThreadPoolExecutor, wait
from dataclasses import dataclass, field
from hashlib import sha256
import json
import math
import os
from pathlib import Path
import sys
from time import monotonic, monotonic_ns


@dataclass(frozen=True)
class Policy:
    cpus: tuple[int, ...]
    owner_cpu: int
    max_lanes: int = 3
    worker_width: int = 1
    seconds: float = 180.0
    terminal_reserve: float = 45.0
    quantum: float = 20.0
    worker_tail: float = 9.0
    rpc_seconds: float = 20.0
    seed: int = 2718
    radius: int = 2
    max_radius: int = 16
    min_radius: int = 0
    source_batch: int = 512
    offers: int = 24
    neutral_retained: int = 4
    retention_regret: int = 1
    activation_regret: int = 1
    min_distance: int = 6
    recent_trees: int = 2
    redundant_quanta: int = 2
    scouts_per_generation: int = 2
    repair_events: int = 8192
    repair_slices: int = 16

    def __post_init__(self):
        if (len(set(self.cpus)) != len(self.cpus) or self.owner_cpu not in self.cpus
                or not set(self.cpus) <= os.sched_getaffinity(0)):
            raise ValueError("CPU set must be unique, available and include the authority CPU")
        if not 1 <= self.max_lanes or self.worker_width not in (1, 4):
            raise ValueError("native lane widths are one or four")
        if not self.worker_slots:
            raise ValueError("no complete worker CPU lease remains after reserving the authority CPU")
        if (not all(math.isfinite(v) for v in (self.seconds, self.terminal_reserve, self.quantum,
                                              self.worker_tail, self.rpc_seconds))
                or not 0 < self.terminal_reserve < self.seconds
                or self.quantum <= 0 or self.worker_tail <= 0 or self.rpc_seconds <= 0):
            raise ValueError("invalid measured horizon, chart reserve or native quantum")
        if not 0 <= self.min_radius <= self.radius <= self.max_radius or self.radius <= 0:
            raise ValueError("radius floor must fit the positive initial and maximum radii")
        if (self.source_batch <= 0 or self.offers < 0 or self.neutral_retained < 0
                or min(self.retention_regret, self.activation_regret, self.recent_trees) < 0
                or self.min_distance <= 0 or self.redundant_quanta < 2 or self.scouts_per_generation < 0
                or self.repair_events <= 0 or self.repair_slices < 0):
            raise ValueError("invalid admission, diversity or repair allowance")
        if not 0 <= self.seed < 1 << 64:
            raise ValueError("seed must fit an unsigned 64-bit integer")

    @property
    def worker_slots(self):
        cores = tuple(cpu for cpu in self.cpus if cpu != self.owner_cpu)
        width = self.worker_width
        return tuple(cores[i:i + width] for i in range(0, len(cores) - width + 1, width))[:self.max_lanes]


@dataclass(frozen=True)
class Tree:
    witness: dict
    score: dict

    @classmethod
    def checked(cls, row):
        witness, score = row.get("witness"), row.get("score")
        if witness is None or score is None:
            return None
        total, ua = score.get("TOTAL"), score.get("actual_UA")
        if (type(total) is not int or type(ua) is not int or not 0 <= ua <= total
                or not all(k in witness for k in ("path", "sha256", "bytes"))):
            raise ValueError("checked outcome lacks a valid TREE pin, TOTAL or actual UA")
        return cls(witness, {"TOTAL": total, "actual_UA": ua})

    @property
    def total(self):
        return self.score["TOTAL"]

    def fields(self):
        return {"witness": self.witness, "score": self.score}


@dataclass
class Lane:
    index: int
    cpus: tuple[int, ...]
    current: Tree
    seed_origin: dict
    age: int = 0
    attempts: int = 0
    recent: list[Tree] = field(default_factory=list)
    overlap: list[dict] = field(default_factory=list)

    def evidence(self):
        return {"lane": self.index, "cpus": self.cpus, "age": self.age, "attempts": self.attempts,
                "seed_origin": self.seed_origin, **self.current.fields()}


@dataclass(frozen=True)
class Job:
    lane: Lane
    start: Tree
    generation: int
    source: dict
    seed: int
    attempt: int
    age: int
    directory: Path


@dataclass(frozen=True)
class PendingOffer:
    lane: int
    tree: Tree
    joined_event: int
    offer_event: int

    @property
    def order(self):
        return self.tree.total, self.joined_event


class SharedController:
    def __init__(self, owner, worker, output, policy, *, started=None):
        self.owner = owner
        self.worker = worker
        self.output = Path(output).resolve()
        self.output.mkdir(parents=True, exist_ok=True)
        self.started = monotonic() if started is None else started
        self.start_ns = round(self.started * 1_000_000_000)
        self.policy = policy
        self.deadline = self.started + policy.seconds
        self.search_end = self.deadline - policy.terminal_reserve
        self.admission_deadline = None
        self.max_admission_s = 0.0
        self.lanes = {}
        self.retired = []
        self.pending = {}
        self.next_lane = 0
        self.event_number = 0
        self.generation = None
        self.source = None
        self.chart_state = None
        self.owner_status = None
        self.owner_available = True
        self.best_checked = None
        self.best_checked_source = None
        self.best_worker = None
        self.literal_upper = None
        self.transferred = set()
        self.unchanged_offers = set()
        self.offer_queue = {}
        self.representative_cache = {}
        self.paid_samples = set()
        self.scouts = Counter()
        self.search_issues = Counter()
        self.counts = Counter()
        self.worker_cpu_s = 0.0
        self.worker_core_seconds = 0.0
        self.witnesses = []
        self.terminal = None

    def elapsed(self):
        return monotonic() - self.started

    def emit(self, event, **fields):
        row = {"event": event, "id": self.event_number, "monotonic_ns": monotonic_ns(),
               "wall_s": self.elapsed(), "source": self.source, "generation": self.generation, **fields}
        self.event_number += 1
        json.dump(row, self.ledger, allow_nan=False, separators=(",", ":"))
        self.ledger.write("\n")
        self.ledger.flush()
        return row["id"]

    def peers(self):
        return {"peers_pending": sorted(job.lane.index for job in self.pending.values()),
                "peers_running": sorted(job.lane.index for f, job in self.pending.items()
                                        if f.running() and not f.done())}

    def account(self, row):
        generation, source = row.get("generation"), row.get("source")
        if generation is not None and source is not None:
            if self.generation is not None:
                if generation < self.generation:
                    raise ValueError("resident owner returned an older authoritative generation")
                if generation == self.generation and source["sha256"] != self.source["sha256"]:
                    raise ValueError("authoritative Source changed without a new generation")
            self.generation, self.source = generation, source
        self.chart_state = row.get("chart_state", self.chart_state)
        self.owner_status = row
        if row.get("status") in ("indeterminate", "transport_failed"):
            self.owner_available = False
        return row

    def owner_call(self, method, *args, deadline=None, **kwargs):
        deadline = self.search_end if deadline is None else deadline
        if not self.owner_available or monotonic() >= deadline:
            return None
        self.owner.deadline = deadline
        return self.account(getattr(self.owner, method)(*args, **kwargs))

    def remember(self, role, tree, *, source=None, **extra):
        self.witnesses.append({"role": role, "tree": tree.witness, **tree.score,
                               "source": source, "generation": self.generation, **extra})

    def feasible(self, tree, source=None, *, chart=False):
        if self.best_checked is None or tree.total < self.best_checked.total:
            self.best_checked = tree
            self.best_checked_source = source
            self.remember("best", tree, source=source)
        elif source is not None and tree.witness["sha256"] == self.best_checked.witness["sha256"]:
            self.best_checked_source = source
        if not chart and source is not None and (self.literal_upper is None or tree.total < self.literal_upper.total):
            self.literal_upper = tree

    def seed_for(self, purpose, serial, attempt):
        if purpose == "worker" and serial == attempt == 0:
            return self.policy.seed
        raw = f"{self.policy.seed}:{purpose}:{serial}:{attempt}".encode("ascii")
        return int.from_bytes(sha256(raw).digest()[:8], "big")

    def free_slots(self):
        used = {lane.cpus for lane in self.lanes.values()}
        return [cpus for cpus in self.policy.worker_slots if cpus not in used]

    def time_for_worker(self):
        return monotonic() + self.policy.quantum + self.policy.worker_tail <= self.search_end

    def activate(self, tree, *, seed_receipt, seed_event, distance=None):
        if not self.time_for_worker() or not self.free_slots():
            return False
        cpus = self.free_slots()[0]
        lane = Lane(self.next_lane, cpus, tree, {
            "source": self.source, "generation": self.generation, "seed_receipt": seed_receipt,
            "seed_event": seed_event, **tree.fields(),
        })
        self.next_lane += 1
        self.lanes[lane.index] = lane
        self.counts["lanes_activated"] += 1
        self.remember("sample", tree, source=self.source, lane=lane.index)
        self.emit("lane-activated", owner=lane.evidence(), contracted_distance=distance, **self.peers())
        return True

    def sample(self, seed, *, domain, count, exact, **kwargs):
        row = self.owner_call("sample", seed, domain=domain, count=count, exact=exact, **kwargs)
        event = self.emit("sample", draw={"seed": seed, "domain": domain, "count": count, "exact": exact,
                                         **kwargs}, result=row, **self.peers())
        return row, event

    def seed_initial(self):
        row, event = self.sample(self.policy.seed, domain="minimum", count=1, exact=True)
        if row is None:
            return
        samples = row.get("samples", ())
        if len(samples) != 1 or not samples[0].get("verified"):
            return
        tree = Tree.checked(samples[0])
        if tree is not None:
            self.feasible(tree, self.source)
            self.remember("initial", tree, source=self.source)
            self.transferred.add(tree.witness["sha256"])
            self.activate(tree, seed_receipt=row.get("receipts"), seed_event=event)

    def load_profile(self, witness):
        key = witness["sha256"]
        if key not in self.representative_cache:
            # Native lanes keep their CPU leases while the authority process
            # waits for the next request. Geometry borrows its idle core.
            cores = os.sched_getaffinity(0)
            os.sched_setaffinity(0, {self.policy.owner_cpu})
            try:
                value = self.worker.contracted_profile(witness)
            finally:
                os.sched_setaffinity(0, cores)
            limit = 6 + len(self.policy.worker_slots) * (1 + self.policy.recent_trees)
            if len(self.representative_cache) >= limit:
                self.representative_cache.pop(next(iter(self.representative_cache)))
            self.representative_cache[key] = value
        return self.representative_cache[key]

    def profile(self, tree):
        value = self.load_profile(tree.witness)
        if (value["TOTAL"], value["actual_UA"]) != (tree.total, tree.score["actual_UA"]):
            raise ValueError("contracted geometry and verified score disagree")
        return value

    def screen(self, checked):
        references = []
        for lane in self.lanes.values():
            for representative in (lane.current, *lane.recent):
                other = self.profile(representative)
                if (checked["names"], checked["reference"]) != (other["names"], other["reference"]):
                    raise ValueError("cannot compare differently named or referenced lane endpoints")
                delta = len(checked["partitions"] ^ other["partitions"])
                references.append({"lane": lane.index, **representative.fields(), "partition_distance": delta,
                                   "identical": checked["identity"] == other["identity"]})
        return min(r["partition_distance"] for r in references), references

    def scout(self):
        if (not self.lanes or not self.free_slots() or not self.time_for_worker()
                or self.scouts[self.generation] >= self.policy.scouts_per_generation):
            return
        self.scouts[self.generation] += 1
        ordinal = self.scouts[self.generation] - 1
        seed = self.seed_for("sample", self.generation, ordinal)
        reference = min(self.lanes.values(), key=lambda lane: (lane.current.total, lane.index)).current.witness
        args = {"domain": "rf-max", "reference": reference}
        raw, raw_event = self.sample(seed, count=2, exact=False, **args)
        if raw is None:
            return
        samples = raw.get("samples", ())
        seen = set()
        for row in sorted(samples, key=lambda x: (-(x.get("rf_sum") or 0),
                                                 x.get("selection", {}).get("selected_mutations", 0),
                                                 x["sample_id"])):
            signature = row.get("selection_signature")
            if signature is None or signature in seen:
                continue
            seen.add(signature)
            sample_key = (self.generation, signature)
            if sample_key in self.paid_samples:
                self.emit("scout-precheck", raw_event=raw_event, candidate=row,
                          reason="same_source_selection_already_purchased", **self.peers())
                continue
            try:
                raw_distance, raw_refs = self.screen(self.load_profile(row["witness"]))
            except ValueError as error:
                self.emit("scout-precheck", raw_event=raw_event, candidate=row,
                          reason="raw_geometry_unavailable", detail=str(error), **self.peers())
            else:
                near = any(r["identical"] for r in raw_refs) or raw_distance < self.policy.min_distance
                self.emit("scout-precheck", raw_event=raw_event, candidate=row, distance=raw_distance,
                          representatives=raw_refs,
                          reason="raw_assignment_overlap" if near else "screened_for_exact", **self.peers())
                if near:
                    continue
            # Native replays this exact Source/seed/id selection and checks its
            # physical signature before paying for Fitch assignment.
            exact, event = self.sample(seed, count=1, exact=True, start=row["sample_id"],
                                       expected_signature=signature, **args)
            if exact is None or len(exact.get("samples", ())) != 1:
                return
            item = exact["samples"][0]
            winner = Tree.checked(item) if item.get("verified") else None
            if winner is None:
                return
            self.paid_samples.add(sample_key)
            limit = min(self.best_checked.total, self.literal_upper.total) + self.policy.activation_regret
            refs = []
            distance = None
            if winner.total > limit:
                reason = "outside_activation_score_window"
            else:
                distance, refs = self.screen(self.profile(winner))
                if any(r["identical"] for r in refs) or distance < self.policy.min_distance:
                    reason = "too_close_after_assignment_contraction"
                elif not self.time_for_worker():
                    reason = "worker_deadline"
                else:
                    reason = "competitive_distinct"
            self.emit("activation-gate", **winner.fields(), reason=reason, score_limit=limit,
                      normalized_distance=distance, representatives=refs, raw_event=raw_event,
                      assigned_event=event, **self.peers())
            self.feasible(winner, self.source)
            self.transferred.add(winner.witness["sha256"])
            if reason == "competitive_distinct":
                self.activate(winner, seed_receipt=exact.get("receipts"), seed_event=event, distance=distance)
            # One exact charge per scout regardless of the outcome.
            return

    def dispatch(self, executor, lane):
        if not self.time_for_worker() or any(j.lane is lane for j in self.pending.values()):
            return
        self.search_issues[lane.index] += 1
        ordinal = self.search_issues[lane.index]
        path = self.output / "workers" / f"lane-{lane.index:03d}-{ordinal:04d}"
        work = Job(lane, lane.current, self.generation, self.source,
                   self.seed_for("worker", lane.index, lane.attempts), lane.attempts, lane.age, path)
        c = self.policy
        self.emit("worker-issue", owner=lane.evidence(), attempt=work.attempt, seed=work.seed,
                  input_generation=work.generation, input_source=work.source, output=str(path))
        future = executor.submit(self.worker.search, work.start.witness, path, cpus=lane.cpus,
                                 seed=work.seed, seconds=c.quantum, tail=c.worker_tail,
                                 radius=c.radius, max_radius=c.max_radius, min_radius=c.min_radius,
                                 source_batch=c.source_batch)
        self.pending[future] = work
        lane.attempts += 1
        self.counts["workers_issued"] += 1

    def defer(self, candidate):
        key = candidate.tree.witness["sha256"]
        if not self.policy.offers:
            return
        if len(self.offer_queue) >= self.policy.offers:
            worst = max(self.offer_queue.values(), key=lambda item: item.order)
            evicted = candidate if candidate.order >= worst.order else worst
            self.offer_queue.pop(evicted.tree.witness["sha256"], None)
            self.emit("offer-evicted", original_offer=evicted.offer_event, lane=evicted.lane,
                      reason="deferred_offer_allowance", **evicted.tree.fields())
            if evicted is candidate:
                return
        self.offer_queue[key] = candidate

    def admission_cutoff(self):
        deadline = self.search_end if self.admission_deadline is None else self.admission_deadline
        return min(deadline, self.deadline)

    def admission_margin(self):
        # A merger offer spans several requests. A transport timeout during one
        # of them loses the resident chart, even when the previous pin is safe.
        large_source = self.source is not None and self.source["bytes"] > 1 << 20
        return max(5.0 if large_source else 1.0, 1.5 * self.max_admission_s)

    def offer(self, lane, tree, joined_event, *, previous=None):
        p = self.policy
        before = self.generation
        key = tree.witness["sha256"]
        neutral = self.literal_upper is not None and tree.total >= self.literal_upper.total
        if key in self.transferred or (before, key) in self.unchanged_offers:
            refusal = "identical_already_accounted_tree"
        elif key in self.offer_queue:
            refusal = "identical_offer_waiting_for_chart"
        elif self.counts["offers_staged"] >= p.offers and (neutral or not self.protect_strict_offers()):
            refusal = "offer_allowance"
        elif neutral and tree.total > self.literal_upper.total + p.retention_regret:
            refusal = "outside_retention_score_window"
        elif neutral and self.counts["neutral_retained"] >= p.neutral_retained:
            refusal = "neutral_retention_allowance"
        elif not self.owner_available:
            refusal = "authority_unavailable"
        else:
            refusal = None
        offer_id = self.emit("offer", lane=lane, joined_event=joined_event, retry_of=previous, **tree.fields(),
                             known_feasible_upper=self.literal_upper.score if self.literal_upper else None,
                             refusal=refusal, neutral=neutral, **self.peers())
        if refusal is not None:
            self.counts[f"offer_refused_{refusal}"] += 1
            return
        candidate = PendingOffer(lane, tree, joined_event, offer_id)
        deadline = self.admission_cutoff()
        margin = self.admission_margin()
        started = monotonic()
        if deadline - started < margin:
            self.defer(candidate)
            self.counts["offers_deferred_admission_time"] += 1
            self.emit("offer-deferred", offer_id=offer_id, lane=lane, reason="insufficient_admission_time",
                      time_remaining_s=max(0.0, deadline - started), admission_required_s=margin,
                      queued=key in self.offer_queue, **tree.fields())
            return
        self.counts["offer_calls"] += 1
        result = self.owner_call("offer", [{**tree.fields(), "verified": True}], deadline=deadline)
        elapsed = monotonic() - started
        accepted = bool(result and result.get("accepted"))
        if result and result.get("status") in ("admitted", "unchanged", "refused"):
            self.max_admission_s = max(self.max_admission_s, elapsed)
        self.emit("offer-result", lane=lane, offer_id=offer_id, accepted=accepted, result=result,
                  previous_generation=before, admission_s=elapsed, **self.peers())
        if result is None:
            self.defer(candidate)
            return
        if result and result.get("status") == "pended":
            self.defer(candidate)
            self.counts["offers_pended"] += 1
            return
        self.counts["offers_staged"] += 1
        if result and result.get("status") == "unchanged":
            self.unchanged_offers.add((before, key))
        if accepted:
            if self.generation is None or self.generation <= before:
                raise ValueError("native admission lacks a new authoritative Source generation")
            self.counts["offers_admitted"] += 1
            self.counts["neutral_retained"] += neutral
            self.transferred.add(key)
            self.remember("admitted", tree, source=self.source, lane=lane, offer_id=offer_id)
            self.feasible(tree, self.source)

    def protect_strict_offers(self):
        return False

    def retry_offer(self):
        if (not self.offer_queue or self.chart_state != "exact" or not self.owner_available
                or self.admission_cutoff() - monotonic() < self.admission_margin()):
            return False
        saved = min(self.offer_queue.values(), key=lambda item: item.order)
        key = saved.tree.witness["sha256"]
        del self.offer_queue[key]
        self.offer(saved.lane, saved.tree, saved.joined_event, previous=saved.offer_event)
        return key not in self.offer_queue

    def retire_if_redundant(self, lane, improved, joined_event):
        if lane.index == 0 or improved or len(self.lanes) <= 1:
            lane.overlap.clear()
            return
        own = self.profile(lane.current)
        peer = next((r for r in self.lanes.values() if r is not lane and r.current.total <= lane.current.total
                     and self.profile(r.current)["identity"] == own["identity"]), None)
        if peer is None:
            lane.overlap.clear()
            return
        token = (peer.index, own["identity"])
        if lane.overlap and lane.overlap[-1]["token"] != token:
            lane.overlap.clear()
        lane.overlap.append({"token": token, "joined_event": joined_event,
                             "private": lane.current.fields(), "peer": peer.current.fields()})
        if len(lane.overlap) >= self.policy.redundant_quanta:
            self.emit("lane-retired", owner=lane.evidence(), reason="repeated_checked_contracted_overlap",
                      evidence=lane.overlap, **self.peers())
            self.retired.append(lane.evidence())
            del self.lanes[lane.index]
            self.counts["lanes_retired"] += 1

    def join(self, future):
        work = self.pending.pop(future)
        lane = work.lane
        outcome = future.result()
        process = outcome.get("process") or {}
        self.worker_cpu_s += process.get("user_s", 0) + process.get("system_s", 0)
        self.worker_core_seconds += len(lane.cpus) * process.get("wall_s", 0)
        tree = Tree.checked(outcome)
        if tree is not None and tree.total > work.start.total:
            raise ValueError("checked SPR outcome worsened its own input")
        complete = tree is not None and outcome.get("status") == "complete"
        joined = self.emit("worker-joined", lane=lane.index, input_source=work.source,
                           input_generation=work.generation, input=work.start.fields(), age=work.age,
                           attempt=work.attempt, outcome=outcome, checked=complete, **self.peers())
        self.counts["workers_joined"] += 1
        if not complete:
            lane.overlap.clear()
            return
        self.counts["workers_checked"] += 1
        improved = tree.total < work.start.total
        if tree.witness["sha256"] != lane.current.witness["sha256"]:
            lane.recent = [lane.current, *lane.recent][:self.policy.recent_trees]
        lane.current = tree
        lane.age += 1
        if self.best_worker is None or tree.total < self.best_worker.total:
            self.best_worker = tree
        self.feasible(tree)
        self.offer(lane.index, tree, joined)
        self.retire_if_redundant(lane, improved, joined)

    def repair(self, *, deadline=None):
        if self.counts["chart_repairs"] >= self.policy.repair_slices or self.chart_state in (
                "exact", "complete", "capped", "cancelled", "indeterminate", "uninitialized", "closed"):
            return False
        row = self.owner_call("advance", self.policy.repair_events, deadline=deadline)
        if row is None:
            return False
        self.counts["chart_repairs"] += 1
        self.emit("repair", events=self.policy.repair_events, result=row, **self.peers())
        return True

    def run(self, source):
        with (self.output / "LEDGER.jsonl").open("x") as ledger:
            self.ledger = ledger
            opening = self.owner_call("open", source, deadline=self.deadline)
            self.emit("initial", result=opening, dedicated_owner_cpu=self.policy.owner_cpu,
                      worker_slots=self.policy.worker_slots, start_monotonic_ns=self.start_ns)
            if opening and self.source is not None and self.owner_available:
                self.seed_initial()
                with ThreadPoolExecutor(max_workers=len(self.policy.worker_slots)) as executor:
                    for lane in list(self.lanes.values()):
                        self.dispatch(executor, lane)
                    self.scout()
                    for lane in list(self.lanes.values()):
                        self.dispatch(executor, lane)
                    while self.pending:
                        done = {future for future in self.pending if future.done()}
                        if not done:
                            self.retry_offer()
                            self.repair()
                            self.retry_offer()
                            done, _ = wait(self.pending, timeout=1, return_when=FIRST_COMPLETED)
                        if not done:
                            continue
                        # Prioritize the actual completed trial when several
                        # futures become observable in the same host wake-up.
                        first = min(done, key=lambda f: (
                            (f.result().get("process") or {}).get("end_monotonic_ns", 0),
                            self.pending[f].lane.index))
                        self.join(first)
                        for lane in list(self.lanes.values()):
                            self.dispatch(executor, lane)
                        self.scout()
                        for lane in list(self.lanes.values()):
                            self.dispatch(executor, lane)
                self.emit("workers-drained", counts=dict(self.counts))
                while self.retry_offer():
                    if self.chart_state != "exact":
                        break
                while self.repair(deadline=self.deadline):
                    pass
                self.terminal = self.owner_call("finish", deadline=self.deadline)
                if self.terminal:
                    tree = Tree.checked(self.terminal)
                    if (tree and self.terminal.get("status") == "checked"
                            and self.terminal.get("chart_state") == "exact"):
                        self.feasible(tree, self.source, chart=True)
                        self.remember("chart", tree, source=self.source)
            return self.write_result()

    def write_result(self, **details):
        p = self.policy
        result = {"status": self.terminal.get("status") if self.terminal else "unresolved",
                  "source": self.source, "generation": self.generation, "chart_state": self.chart_state,
                  "authority": self.owner_status, "terminal_chart": self.terminal,
                  "terminal_chart_exact": bool(self.terminal and self.terminal.get("status") == "checked"
                                               and self.terminal.get("chart_state") == "exact"),
                  "best_checked": self.best_checked.fields() if self.best_checked else None,
                  "best_checked_membership_source": self.best_checked_source,
                  "best_worker": self.best_worker.fields() if self.best_worker else None,
                  "best_retained_literal": self.literal_upper.fields() if self.literal_upper else None,
                  "lanes": [lane.evidence() for lane in self.lanes.values()], "retired": self.retired,
                  "deferred_offers": [{"lane": saved.lane, "origin": saved.offer_event,
                                       **saved.tree.fields()} for saved in sorted(
                                           self.offer_queue.values(), key=lambda item: item.order)],
                  "counts": dict(self.counts), "wall_s": self.elapsed(), "horizon_s": p.seconds,
                  "start_monotonic_ns": self.start_ns, "search_horizon_s": p.seconds - p.terminal_reserve,
                  "worker_cpu_s": self.worker_cpu_s, "worker_core_seconds": self.worker_core_seconds,
                  "assigned_cpus": p.cpus, "authority_cpu": p.owner_cpu, "worker_slots": p.worker_slots,
                  **details}
        self.emit("terminal", result=result)
        dumps(self.output / "RESULT.json", result)
        dumps(self.output / "VERIFY.json", {"witnesses": self.witnesses, "source": self.source})
        return result


def dumps(path, value):
    with Path(path).open("x") as f:
        json.dump(value, f, indent=2, allow_nan=False)
        f.write("\n")


def parse(argv=None):
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--binary", required=True, type=Path)
    p.add_argument("--source", required=True, type=Path)
    p.add_argument("--out", required=True, type=Path)
    p.add_argument("--cpus", type=lambda value: tuple(map(int, value.split(","))),
                   default=tuple(sorted(os.sched_getaffinity(0))[:4]))
    p.add_argument("--owner-cpu", type=int)
    defaults = Policy.__dataclass_fields__
    for name in defaults:
        if name in ("cpus", "owner_cpu"):
            continue
        default = defaults[name].default
        p.add_argument("--" + name.replace("_", "-"), type=type(default), default=default)
    p.add_argument("--max-source-nodes", type=int, default=120_000)
    p.add_argument("--max-source-edges", type=int, default=240_000)
    p.add_argument("--max-snapshot-bytes", type=int, default=16 << 20)
    args = p.parse_args(argv)
    try:
        values = {name: getattr(args, name) for name in defaults}
        if values["owner_cpu"] is None:
            values["owner_cpu"] = args.cpus[0]
        policy = Policy(**values)
        if min(args.max_source_nodes, args.max_source_edges, args.max_snapshot_bytes) <= 0:
            raise ValueError("Source and snapshot budgets must be positive")
    except ValueError as exc:
        p.error(str(exc))
    return args, policy


def main(argv=None):
    args, policy = parse(argv)
    if not __package__:
        sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
    from tools.larch3_shared import worker
    from tools.larch3_shared.machine import MachineSession
    from tools.larch3_shared.owner import ResidentOwner

    started = monotonic()
    os.sched_setaffinity(0, set(policy.cpus))
    output = args.out.resolve()
    output.mkdir(parents=True)
    binary, source = worker.pin(args.binary), worker.pin(args.source)
    dumps(output / "CONFIG.json", {"binary": binary, "input": source, "settings": vars(policy),
                                  "max_source_nodes": args.max_source_nodes, "max_source_edges": args.max_source_edges,
                                  "max_snapshot_bytes": args.max_snapshot_bytes})

    class Adapter:
        contracted_profile = staticmethod(worker.contracted_profile)

        @staticmethod
        def search(witness, directory, **options):
            return worker.search(worker.validate_pin(binary), worker.validate_pin(witness), directory, **options)

    options = worker.COMMON | worker.CHART | {"aggregate-bytes": 16 * worker.GIB,
                                              "chart-max-nodes": args.max_source_nodes,
                                              "chart-max-edges": args.max_source_edges}
    with MachineSession(worker.validate_pin(binary), output / "transport", timeout=policy.rpc_seconds,
                        cpus=(policy.owner_cpu,), options=options) as session:
        owner = ResidentOwner(session, output / "owner", timeout=policy.rpc_seconds,
                              max_source_nodes=args.max_source_nodes, max_source_edges=args.max_source_edges,
                              max_snapshot_bytes=args.max_snapshot_bytes)
        try:
            result = SharedController(owner, Adapter(), output, policy, started=started).run(source)
        finally:
            owner.close()
    print(result["status"], result["generation"], result["best_checked"], flush=True)
    return 0 if result["best_checked"] else 2


if __name__ == "__main__":
    raise SystemExit(main())
