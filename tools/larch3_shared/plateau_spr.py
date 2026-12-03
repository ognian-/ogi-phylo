"""Spend a fixed SPR phase on a singleton lead and shared drift lanes."""

from concurrent.futures import FIRST_COMPLETED, ThreadPoolExecutor, wait
from time import monotonic

from . import controller as shared, worker


INITIAL_RADIUS = 2
MAX_RADIUS = 128
LEAD_SEED = 2718
LEAD_SEARCH_SECONDS = 420.0
WAVE_SECONDS = 60.0
LARGE_LEAD_SEARCH_SECONDS = 720.0
LARGE_WAVE_SECONDS = 150.0

# These are the productive drift limits from the matched original-tree
# Startmat trial. Each worker's plan retains its exact resource allowances.
DRIFT_LIMITS = {
    "spr-optimizer-passes": 1000,
    "spr-optimizer-commits": 100_000,
    "spr-source-visits": 10_000_000,
    "spr-pairs": 1_000_000_000_000,
    "spr-numeric-work": 1_000_000_000_000,
    "spr-publication-work": 1_000_000_000_000,
    "spr-neutral-pulses": 1000,
    "spr-neutral-steps": 2000,
    "spr-neutral-pairs": 10_000_000_000,
    "max-node-site-work": 20_000_000_000,
}


def issue(optimizer, pool, lane, *, radius, seed, lease, memory, admission_reserve, bootstrap=False):
    tail = min(optimizer.policy.worker_tail, max(2.0, lease / 4))
    seconds = lease - tail
    available = memory - 64 * worker.MIB
    workers = len(lane.cpus)
    if seconds < 1:
        return False
    limits = DRIFT_LIMITS | {
        "aggregate-bytes": available,
        "memory-bytes": min(2 * worker.GIB, available // 12),
        "controller-bytes": min(256 * worker.MIB, available // 10),
        "working-bytes": min(256 * worker.MIB, available // (4 * (workers + 1))),
        "score-bytes": min(4 * worker.GIB, available // (3 * workers)),
        "output-bytes": min(2 * worker.GIB, available // 7),
    }
    if bootstrap and optimizer.deep:
        limits["spr-progress-every"] = 256
    serial = optimizer.search_issues[lane.index]
    directory = optimizer.output / "workers" / f"lane-{lane.index:03d}-{serial:04d}"
    job = shared.Job(lane, lane.current, optimizer.generation, optimizer.source,
                     seed, serial, lane.age, directory)
    optimizer.emit("worker-issue", owner=lane.evidence(), input_generation=job.generation,
                   input_source=job.source, seed=seed, radius=radius, max_radius=MAX_RADIUS,
                   lease_s=lease, admission_reserve_s=admission_reserve, output=str(directory),
                   confirmation=False, drift_profile="startmat_s2000", bootstrap=bootstrap)
    future = pool.submit(
        worker.search, optimizer.binary, worker.validate_pin(job.start.witness), directory,
        cpus=lane.cpus, seed=seed, seconds=seconds, radius=radius, max_radius=MAX_RADIUS,
        source_batch=32_768, tail=tail, limits=limits, memory_bytes=memory)
    optimizer.pending[future] = job
    optimizer.search_issues[lane.index] += 1
    optimizer.counts["workers_issued"] += 1
    lane.attempts += 1
    return True


def advance(optimizer, deadline):
    if not optimizer.settle(deadline):
        return False
    while optimizer.retry_offer():
        if not optimizer.settle(deadline):
            return False
    return True


def collect(optimizer, deadline, radii, jobs, *, bootstrap=False):
    results = []
    while optimizer.pending:
        ready, _ = wait(optimizer.pending, timeout=0.25, return_when=FIRST_COMPLETED)
        if not ready and not bootstrap and optimizer.chart_state in ("pending", "paused"):
            optimizer.repair(deadline=deadline)
        for future in sorted(ready, key=lambda item: optimizer.pending[item].lane.index):
            job = optimizer.pending[future]
            row = future.result()
            native = row.get("optimizer", {})
            score = row.get("score")
            radius = native.get("effective_radius", INITIAL_RADIUS)
            if row["status"] == "complete" and score is not None:
                radii[job.lane.index] = min(MAX_RADIUS, max(radii.get(job.lane.index, INITIAL_RADIUS), radius))
            receipt = {
                "lane": job.lane.index, "seed": job.seed, "input_generation": job.generation,
                "input_total": job.start.total, "TOTAL": score["TOTAL"] if score is not None else None,
                "effective_radius": radius, "status": row["status"], "result": row.get("receipt"),
                "full_passes": native.get("full_passes", 0), "native_stop": native.get("optimizer_stop"),
                "budget_exhausted": native.get("budget_exhausted") == 1,
                "neutral_pulses_started": native.get("neutral_pulses_started", 0),
                "neutral_pulses_completed": native.get("neutral_pulses_completed", 0),
                "native_converged": (native.get("optimizer_completed") == 1
                                     and native.get("converged") == 1),
            }
            results.append(receipt)
            jobs.append(receipt)
            optimizer.join(future)
    return results


def reserve(optimizer, slot_count):
    # A worker may produce a checked tree close to its deadline. Leave time
    # for admission and chart settlement before the grammar fence.
    return max(6.0, 3.0 * slot_count + optimizer.last_chart_s * 1.5)


def lanes_for(optimizer, anchor, slots):
    existing = {lane.cpus: lane for lane in optimizer.lanes.values()}
    used = set()
    for index, cpus in enumerate(slots):
        lane = existing.get(cpus)
        if lane is not None and (lane.current.total > anchor.total + optimizer.policy.activation_regret
                                 or index == 0 and lane.current.total > anchor.total):
            lane.current = anchor
        if lane is None:
            seed = anchor if index == 0 else optimizer.diverse_seed(anchor, used) or anchor
            lane = optimizer.spr_lane(cpus, seed)
        used.add(optimizer.profile(lane.current)["identity"])
        yield lane


def run_spr(optimizer, deadline):
    """Run the drift phase and leave the last checked additive chart live."""
    jobs = []
    radii = {}
    reason = "spr_phase_budget"
    cpu_set = optimizer.policy.cpus
    slots = tuple((cpu,) for cpu in cpu_set if cpu != optimizer.policy.owner_cpu)
    slots = slots[:optimizer.policy.max_lanes] or ((optimizer.policy.owner_cpu,),)
    lead_cpus = tuple(cpu_set[:4]) if len(cpu_set) >= 4 else slots[0]
    worker_memory = optimizer.worker_bytes * len(optimizer.policy.worker_slots)
    lead_seconds = LARGE_LEAD_SEARCH_SECONDS if optimizer.deep else LEAD_SEARCH_SECONDS
    lead_fraction = 0.84 if optimizer.deep else 0.6
    wave_seconds = LARGE_WAVE_SECONDS if optimizer.deep else WAVE_SECONDS
    optimizer.emit("spr-drift-profile", initial_radius=INITIAL_RADIUS, max_radius=MAX_RADIUS,
                   lead_seed=LEAD_SEED, lead_search_seconds=lead_seconds, lead_fraction=lead_fraction,
                   wave_seconds=wave_seconds, bootstrap_cpus=lead_cpus, worker_slots=slots,
                   limits=DRIFT_LIMITS)
    anchor = optimizer.exact_tree(deadline)
    if anchor is None:
        reason = "spr_exact_founder_unavailable"
    else:
        with ThreadPoolExecutor(max_workers=len(slots)) as pool:
            margin = reserve(optimizer, 1)
            available = deadline - monotonic() - margin
            # Preserve enough uninterrupted search to complete deep neutral
            # pulses while keeping a shared multi-lane interval.
            lease = min(lead_seconds + optimizer.policy.worker_tail, lead_fraction * available)
            lead = optimizer.spr_lane(lead_cpus, anchor)
            if lease >= 4 and issue(
                    optimizer, pool, lead, radius=INITIAL_RADIUS, seed=LEAD_SEED, lease=lease,
                    memory=worker_memory, admission_reserve=margin, bootstrap=True):
                collect(optimizer, deadline, radii, jobs, bootstrap=True)
            shared_radius = radii.get(lead.index, INITIAL_RADIUS) if optimizer.deep else INITIAL_RADIUS
            lead.cpus = slots[0]
            while optimizer.owner_available and advance(optimizer, deadline):
                margin = reserve(optimizer, len(slots))
                lease = min(wave_seconds, deadline - monotonic() - margin)
                if lease < 4:
                    break
                anchor = optimizer.exact_tree(deadline - margin)
                if anchor is None:
                    reason = "spr_exact_witness_unavailable"
                    break
                generation = optimizer.generation
                optimizer.spr_wave += 1
                for lane in lanes_for(optimizer, anchor, slots):
                    remaining = min(lease, deadline - monotonic() - margin)
                    if remaining >= 4:
                        seed = optimizer.seed_for("worker", lane.index, lane.attempts)
                        issue(optimizer, pool, lane, radius=radii.get(lane.index, shared_radius),
                              seed=seed, lease=remaining, memory=worker_memory // len(slots),
                              admission_reserve=margin)
                completed = collect(optimizer, deadline, radii, jobs)
                if not completed:
                    break
                if (len(completed) == len(slots)
                        and all(job["native_converged"] and job["full_passes"] and job["effective_radius"] >= MAX_RADIUS
                        and job["TOTAL"] == job["input_total"] == anchor.total for job in completed)
                        and any(job["neutral_pulses_completed"] for job in completed)
                        and advance(optimizer, deadline)
                        and optimizer.generation == generation):
                    reason = "confirmed_spr_plateau"
                    break
            if not advance(optimizer, deadline):
                reason = "spr_chart_incomplete"
    checked = [job for job in jobs if job["status"] == "complete" and job["TOTAL"] is not None]
    return {
        "reason": reason if checked or reason != "spr_phase_budget" else "spr_without_checked_endpoint",
        "issued": len(jobs),
        "checked": len(checked),
        "native_capped": sum(job["budget_exhausted"] for job in jobs),
        "worker_censored": sum(job["status"] == "censored" for job in jobs),
        "completed_flat_passes": [job for job in checked if job["native_converged"] and job["full_passes"]
                                  and job["TOTAL"] == job["input_total"]],
        "completed_drift": [job for job in checked if job["neutral_pulses_completed"]],
        "latest_exact_total": (optimizer.owner_status or {}).get("exact_total"),
        "requested_radius_ceiling": MAX_RADIUS,
    }
