"""Export a shared joint run with temporal, retention, routing or proof scheduling.

    python3 docs/atg/temporal_lineage.py RUN --out NEW_DIR [--replay FILE]

Join on run (SHA-256 of RESULT.json) and call. Within a call, marks and
trial indices are zero-based. Blank cells mean unavailable. contacts includes
unmarked edges, enabling joins from a missing contact to a later present
edge. Only lineage spans calls, keyed by observation and reference hashes,
epoch and the two native fingerprint words. Fingerprints can collide.
Start each run with an empty history, including after snapshot restore.

calls pairs a decision with the next search and final checked tree. For later
horizons join events where event=search and seq exceeds the call's seq.
A prefix observes the committed grammar only. It never submits a TREE.
In offers, winner means cheapest in that pass, selected means retained
after the gate. The unmarked baseline is implicit in calls. In contacts,
attempted means enabled in a completed expansion, attempts counts earlier
paid uses in the bank. Menu rank starts at one. Fields f0..f27 reproduce
the native feature order (12 direct, 16 interaction and history channels).
Only use them as a gate observation when expansion_stop is complete.
Work fields at different levels overlap. Chart counters on snapshots are
session counters. Keep unobserved, censored and pending outcomes distinct
from zero gains. Prices, chosen arms, published trees and settled grammar
minima have separate columns. A published tree can beat the last commit.

Runs with --retain also export retention (attempts and interventions),
rights (current forced singletons), retention_pairs (optional prices),
retention_outcomes (each subsequent search) and models (integer weights).
Retention ranks start at zero. A blank rank can mean no offer, abstention
or a cap. An eligible mark has a realizable forced price equal to the
unmarked baseline. Eligibility alone gives no prediction of later benefit.
An explicit rank overrides predictive abstention. The admitted column
requires an accepted, committed offer. Pending offers have no settled price.
Horizon rows follow the realized path, including subsequent interventions.
Root and retention features use distinct coordinates and model weights.

For --retain-focus, models.tsv separates the retain_base direct weights
from the retain history weights. Compare direct_rank and rank in rights.tsv.
An alias matches the direct leader's first 12 features exactly. A bucket
of one allows history to reorder the alias group. In retention.tsv,
changed_top records a switch of the top-ranked mark even for a skipped
or overridden action. Motion counts compare shared partner identities.

For --route, route_work_limit covers all routing decisions,
producer attempts, named requests and conditional queries. Events show
the selected arm, the producer actually run, its allowance and any
route_skip on an unchanged fork. Join the route event's id to route in
subsequent events and calls. In calls, eligible indicates a verified
strict improvement. A verified exchange tie has no admission.

With --access-work, access.tsv records the per-stage paid quote, including
incomplete observations. Each completed trace uses its own local mark IDs.
Only the selected post-request tree can be offered for admission. Proof
priorities are recorded separately from verified gains in priorities.tsv.
For --access-gate, access_gates.tsv includes declined and incomplete
comparisons. The index cost in exchange events is part of exchange_work.
The comparison and any subsequent quote share one access allowance.
For singleton-only measurements the pair price is absent. Incremental
cache work is already in screen and chart work. Witness refreshes cite
the preceding strongest lower proof. Advisory guide retention is tracked
independently of receipt verification.
With obligation scheduling, obligations.tsv reports work already included
in production. In first_queue.tsv, before is the old cut at this position.
Tier, score, cost and measured prices describe the new cut. Lifetime proof
allowances and cumulative charges appear in events.tsv when enabled.

With --rank-work, rank.tsv records each paid probe and its 48 inputs.
Join on run and route to the signed cells in rank_matrix.tsv. Probe
work is included in decision_work. A wide call reusing the prefix reports
only additional work. rank_models.tsv separates r1, r2 and g1 coefficients.
rank_gate.tsv records the decision to buy or bypass the initial probe.
A wait arm skips strict production on the first fork and starts its method
on the next decision. With --rank-watch, join rank_watch.tsv on run and
slot to compare the original contacts across the first two decisions.
The new matrix can have a different panel. A missing mark can still be
installed. Absent and ambiguous contacts have unknown gains.

With --route discover, neutral.tsv records the panel and retained winner,
and neutral_trials.tsv records the extra triples. The extractor checks
dispatch and prices against the observed inputs. It does not refit the
models or recompute phylogenetic costs.

Reads the ledger sequentially and loads one detail file at a time. Checks
commit transport pins, history, feature and decision consistency. If present,
replay.json is compared with RESULT.json. This tool neither runs proof
verification nor grants certification, pruning rights or counterfactual gains.
"""

import argparse
import csv
import hashlib
import math
import re
import sys
import tempfile
from contextlib import ExitStack
from dataclasses import dataclass
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import larch3_joint_replay as replay

require = replay.require
FEATURES = " ".join(f"f{i}" for i in range(28))
PINS = "source_sha256 witness_sha256 trace_sha256 commit_sha256"
WORK = "chart_work producer_work membership_work publication_work trace_work"
PRIOR = "seen age prior_enabled prior_displaced attempts adoptions"
TABLES = {
    "runs": """observations_sha256 reference_sha256 seed root_gate root_order root_model
        root_expand root_probes root_prefix_work root_requests root_work searches attempts
        profile_work request_work conditional_work recovery_work wall_ns pending exhausted
        deferred_donors status stop lower_bound upper_bound gap final_total final_ua
        literal_sha256 replay_checked""",
    "events": """seq event parent snapshot epoch generation reason kind index tree duplicate
        topology_sha256 literal_sha256 candidate id dir proof root_request request decision
        status stop verified eligible accepted exact qualified cutoff cut site other_site
        positions present absent required forbidden start_total total ua actual_ua direct_gain
        improved lower_bound upper_bound work verify_work guide_work elapsed_ns peak_bytes""",
    "snapshots": f"""seq event parent snapshot epoch generation reason donor root_request
        request offered_total chart_below_offer accepted exhausted stop total ua nodes edges
        states jobs rounds combinations {WORK} {PINS}""",
    "calls": f"""seq call event id snapshot epoch generation commit_sha256 candidate incumbent
        incumbent_ua literal_sha256 inputs gate tick previous previous_ua previous_gain
        nominated preview_capped present absent positions cut baseline marks priced rejected
        truncated winner exact_row first_pass first_total first_ua expansion_stop seeds
        neighbors added pivot supports order best_index expanded_total expanded_ua evaluated
        chosen arm selected_total verified eligible total ua stop work peak_bytes grammar_work
        selection_work mode_work index_work expansion_chart_work frontier_work
        chart_work discovery_work repair_work preview_work lineage_work probe_work lookup_work
        update_work decision_work history_generation matched changed adopted expired size
        positive negative joint_only {FEATURES} publication admission accepted admission_snapshot
        admission_total chart_below_offer request_seq request_total search_seq search
        start_total search_total search_exact search_improved final_total final_ua""",
    "contacts": f"""call mark edge lineage present {PRIOR} partners enabled displaced
        seed pivot rank direct score attempted offers priced frontier first expanded selected""",
    "offers": """call pass index root marks baseline forecast nested total ua winner selected""",
    "probes": "call a b baseline ca cb cab effect joint_only",
}
WEIGHTS = "intercept " + " ".join(f"w{i}" for i in range(28))
RETAIN_TABLES = {
    **TABLES,
    "runs": TABLES["runs"]
    + """ retain retain_batch retain_panel retain_degree retain_order
        retain_plan retain_model retain_work_limit retentions retention_work""",
    "events": TABLES["events"] + " retention mark rank skipped",
    "snapshots": TABLES["snapshots"] + " retention",
    "models": f"kind version {WEIGHTS}",
    "retention": """seq call id snapshot epoch generation commit_sha256 candidate incumbent
        incumbent_ua literal_sha256 round batch_index plan inputs degree order tick baseline complete
        marks panel eligible skipped mark rank edge lineage forced_cost verified total ua
        stop work peak_bytes grammar_work chart_work panel_work price_work transport_work
        selection_work layout_work publication admission accepted admitted admission_snapshot
        admission_total chart_below_offer request_seq request_total search_seq search
        start_total search_total search_exact search_improved final_total final_ua""",
    "rights": f"""call mark edge lineage ambiguous cost single eligible rank selected pair_sum pair_best
        pair_count triple_sum triple_best triple_count partner other temporal value {FEATURES}""",
    "retention_pairs": "call a b baseline ca cb cab effect joint_only",
    "retention_outcomes": """call horizon search_seq search later_attempts later_admissions start_total
        search_total search_ua search_exact search_improved snapshot commit_sha256
        chart_total pending""",
}


FOCUS_FIELDS = """focus alias_work aliases overlap births losses moves flips
    distinct intervention evidence"""
FOCUS_TABLES = {
    **RETAIN_TABLES,
    "runs": RETAIN_TABLES["runs"] + " retain_focus retain_base",
    "events": RETAIN_TABLES["events"] + " " + FOCUS_FIELDS,
    "retention": RETAIN_TABLES["retention"]
    + " "
    + FOCUS_FIELDS
    + " direct_leader leader changed_top",
    "rights": RETAIN_TABLES["rights"]
    + " direct effective bucket motion flips rises falls alias direct_rank",
}
ROUTE_FEATURES = """route_nodes route_edges route_sites route_total route_ua
    route_gap route_donors route_gain route_loss route_better route_worse route_opposed"""
PRODUCER_REFS = {
    "root_repair": "root_request",
    "retention": "retention",
    "uphill": "uphill_request",
    "exchange": "exchange_request",
}
RANK_ARMS = ("wide", "exchange", "abstain", "wait-wide", "wait-exchange")
RANK_FIXED = (*RANK_ARMS, "discover")
RANK_FEATURES = " ".join(f"x{i}" for i in range(48))
RANK_INPUTS = """marks partitions roots root_replies root_width at_incumbent
    near_incumbent near_cheapest root_gain single_gain branching max_fan
    local_products observed_products degree2_products wide_products exchange_products
    exchange_width exchange_bits exchange_wide singles strict joint_only votes vote_gain
    lift count mass distinct chosen modular positive negative participation_ppm
    stable_ppm largest_ppm"""
RANK_WEIGHTS = " ".join(f"w{i}" for i in range(48))
RANK_STRUCTURE = """slots branching marked_slots max_arity max_fan height
    local_products local_wide observed_products observed_width exchange_products
    exchange_width exchange_wide degree2_products degree2_width wide_products
    wide_width observed_bits degree2_bits wide_bits exchange_bits"""
RANK_TABLES = {
    "rank": f"""seq route policy selected reason candidate snapshot epoch generation
        budget allowance complete stop work prefix_work grammar_work base_work
        partitions roots probe_work hub_policy
        structure_work collect_work index_work chart_work matrix_work spectrum_work
        marks products rows width active reused baseline incumbent cheapest root_replies
        root_width at_baseline at_incumbent at_cheapest near_baseline near_incumbent
        near_cheapest root_gain single_gain singles strict joint_only hub hub_cost votes
        vote_gain lift complements count chosen pick0 pick1 pick2 gain0 gain1 gain2
        rank positive negative modular distinct mass participation_ppm
        stable_ppm largest_ppm wide_score exchange_score abstain_score
        wait_wide_score wait_exchange_score
        {RANK_STRUCTURE} {RANK_FEATURES}""",
    "rank_matrix": """route i j mark_i mark_j gain_i gain_j value""",
    "rank_models": f"""version arm margin threshold cost intercept {RANK_WEIGHTS}""",
}
WATCH_FIELDS = """complete initial work baseline count present missing absent
    ambiguous changed_single changed_conditional"""


def table_writer(stack, folder, run_id, settings):
    tables = {}
    folder.mkdir()
    retain, focus = settings.get("retain"), settings.get("retain_focus")
    schema = FOCUS_TABLES if focus else RETAIN_TABLES if retain else TABLES
    schema = dict(schema)
    if settings.get("proof_compact"):
        schema["runs"] += " proof_compact"
        schema["events"] += (
            " compact_cover cover_credit omitted_cutoffs omitted_clauses omitted_weights"
        )
    if settings.get("proof_discover"):
        schema["runs"] += """ proof_discover proof_discover_ordinary proof_discoveries
            verified_discoveries discovery_gain discovery_work"""
        schema[
            "events"
        ] += """ discovery_method discovery_work discovery_ns basis_blocks proposed_blocks
            block_shortlist block_width lower_gain upper_gain"""
    if settings.get("proof_refresh"):
        schema["runs"] += " proof_refresh proof_refreshes verified_refreshes"
        schema["events"] += " refresh previous_lower_proof"
    if settings.get("proof_keep_guide"):
        schema["runs"] += " proof_keep_guide kept_guides"
        schema["events"] += " kept_guide"
    if settings.get("proof_refresh_guide"):
        schema["runs"] += " proof_refresh_guide refreshed_guides"
        schema["events"] += """ guide_cached guide_cache_work guide_cache_bytes
            refreshed_guide guide_origin"""
    if settings.get("proof_keep_guide") or settings.get("proof_refresh_guide"):
        schema["events"] += " guided guide_method"
    if "proof_total_work" in settings or "verify_total_work" in settings:
        schema["runs"] += """ proof_total_work verify_total_work fresh_proof_work
            fresh_verify_work proof_skips"""
        schema["events"] += """ proof_allowance guide_allowance verify_allowance
            fresh_proof_work fresh_verify_work"""
        if settings.get("proof_reserve"):
            schema["runs"] += " proof_reserve proof_deferrals"
            schema["events"] += " production_reserve verification_reserve"
    if "proof_priority" in settings:
        schema["runs"] += " proof_priority"
        schema["priorities"] = """seq dir snapshot previous_snapshot mode status
            seed previous_generation allowance work peak_bytes previous_covers
            current_covers added removed eligible count nominated changed_nominated
            probe_cases receipt_cases verified lower_gain upper_gain"""
        if settings["proof_priority"] in ("obligation", "obligation-shuffle"):
            schema["obligations"] = """seq dir snapshot mode status verified work
                probe_updates receipt_updates rounds ranked feedback moved competitive
                reordered first_target"""
            schema["first_queue"] = (
                """seq dir position before cut tier score cost present omitted"""
            )
    if "route" in settings:
        schema["runs"] += """ route route_model route_work_limit routes route_work
            route_remaining decision_work uphill_calls uphill_work exchange_calls exchange_work
            uphill uphill_panel uphill_order uphill_source uphill_trials uphill_close"""
        schema[
            "events"
        ] += f""" policy selected producer route budget allowance contested
            can_retain estimate previous_cost searches incumbent complete admissible
            uphill_request exchange_request {ROUTE_FEATURES}"""
        schema["snapshots"] += " uphill_request exchange_request"
        if "access_work" in settings:
            schema[
                "runs"
            ] += """ access_work_limit access_work access_rounds access_calls
                access_panel access_screen access_request_only post_request post_repairs"""
            schema["access"] = """seq id round stage snapshot generation epoch candidate
                mode screened prior incumbent inputs request route allowance work remaining
                complete stop eligible verified total actual_ua lower_bound upper_bound
                roots marks newly a0 a1 a2 selected products rows peak_bytes grammar_work
                identity_work screen_work chart_work quote_work repair_work publication_work trace"""
            schema["snapshots"] += " access"
            if settings.get("access_singleton"):
                schema["runs"] += " access_singleton access_incremental"
                schema["access"] += """ singleton incremental reused_nodes reused_rows
                    reused_roots invalidated cache_bytes cache_work"""
            if "access_gate" in settings:
                schema[
                    "runs"
                ] += """ access_gate access_explore access_gates access_gate_work
                    access_buys access_explorations novelty_work"""
                schema["events"] += " novelty_work novelty_bytes novelty_valid"
                schema[
                    "access_gates"
                ] = """seq id round snapshot generation epoch candidate
                    prior_candidate mode request route allowance work remaining complete stop
                    peak_bytes novel new_rules new_roots opportunities profile_work lost gained
                    draw explore buy reason"""
        schema["calls"] += """ route allowance producer complete admitted panel
            panel_work price_work seed_work rank_work layout_work
            anchor debit gain closure_stop closure_selected closure_total closure_work"""
        if retain:
            schema["retention"] += " route allowance"
        if "rank_work" in settings:
            schema.update(RANK_TABLES)
            schema["runs"] += " rank_hub rank_panel rank_work_limit rank_work"
            schema["events"] += (
                " rank_complete rank_stop rank_allowance rank_work reused_rank"
            )
            schema["calls"] += " reused_rank"
            if settings.get("rank_watch"):
                schema["runs"] += " rank_watch"
                schema["rank"] += "".join(" watch_" + k for k in WATCH_FIELDS.split())
                schema["rank_watch"] = """route slot hi lo status mark single_gain
                    conditional_gain changed_single changed_conditional"""
            if settings.get("rank_gate"):
                schema["runs"] += " rank_gate"
                schema[
                    "rank_gate"
                ] = """route available threshold gap buy choice estimate
                    wide_score exchange_score abstain_score wait_wide_score wait_exchange_score"""
        if settings["route"] == "discover":
            schema["runs"] += (
                " neutral_mode neutral_panel neutral_triples neutral_rotate"
            )
            schema["neutral"] = """call route mode stop complete truncated hub hub_cost
                votes lift panel positive zero base_total panel_total total marks winner
                triple scanned work reserve selection_work panel_work triple_work
                products rows width"""
            schema["neutral_trials"] = "call route trial a b c total selected"
            if settings["neutral_mode"] in ("parent", "context"):
                schema["neutral"] += " fallback fallback_total fallback_work"
            if settings["neutral_mode"] == "context":
                schema["neutral"] += (
                    " context_work local checks distinct targets arrow_count arrows_logged"
                )
                schema["neutral_arrows"] = "call route id source target c_hi c_ij c_hij"
    for name, fields in schema.items():
        stream = stack.enter_context(
            (folder / f"{name}.tsv").open("x", encoding="utf-8", newline="")
        )
        tables[name] = csv.DictWriter(
            stream,
            ["run", *fields.split()],
            delimiter="\t",
            lineterminator="\n",
            extrasaction="ignore",
        )
        tables[name].writeheader()

    def emit(table, row):
        tables[table].writerow(dict(row, run=run_id))

    return emit


def mix(value):
    mask = (1 << 64) - 1
    value = ((value ^ (value >> 30)) * 0xBF58476D1CE4E5B9) & mask
    value = ((value ^ (value >> 27)) * 0x94D049BB133111EB) & mask
    return value ^ (value >> 31)


def matches(row, **expected):
    for k, v in expected.items():
        require(row[k] == v and type(row[k]) is type(v), f"{k} differs from {v!r}")


def coefficients(model):
    require(
        isinstance(model, str) and re.fullmatch(r"v1(?:,-?[0-9]+){29}", model),
        "expected v1 and 29 integer weights",
    )
    values = list(map(int, model.split(",")[1:]))
    require(all(abs(v) <= 10**9 for v in values), "coefficient outside native range")
    return values


def fingerprint(namespace, hi, lo):
    edge = f"{replay.unsigned(hi):016x}{replay.unsigned(lo):016x}"
    return edge, hashlib.sha256(namespace + bytes.fromhex(edge)).hexdigest()


@dataclass
class Record:
    last: int = 0
    measured: int = 0
    present: bool = False
    seen: int = 0
    enabled: int = 0
    displaced: int = 0
    attempts: int = 0
    adoptions: int = 0
    effect: tuple = (0, 0, 0)

    def prior(self, now):
        age = now - self.measured
        return [
            self.seen,
            age,
            self.enabled >> (age // 4),
            self.displaced >> (age // 4),
            self.attempts,
            self.adoptions,
        ]

    def observe(self, now, effect, attempted):
        self.last = now
        self.present = False
        self.attempts += attempted
        if self.seen and (not effect[2] or effect == self.effect):
            return
        old = self.prior(now)
        self.enabled = max(effect[0], old[2] // 2)
        self.displaced = max(effect[1], old[3] // 2)
        self.seen += 1
        self.measured, self.effect = now, effect

    def retention(self):
        return (
            -self.last,
            not (self.attempts or self.adoptions),
            not (self.enabled or self.displaced),
        )


class History:
    """Replay only the bounded advisory bank, with deferred updates on success."""

    def __init__(self):
        self.bank = {}
        self.generation = self.tick = 0

    def visit(self, trace, call, contacts, pins, emit, done):
        h, t = trace["history"], trace["temporal"]
        now = self.generation
        matches(h, version=1, generation=now, size=len(self.bank), tick=t["tick"])
        matches(trace["lineage"], version=1)
        require(len(h["marks"]) == len(contacts), "incomplete history rows")
        call["history_generation"] = now
        current = {k: r for k, r in self.bank.items() if now - r.last < 16}
        expired = len(self.bank) - len(current)
        matched = adopted = changed = 0
        namespace = bytes.fromhex("".join(pins)) + call["epoch"].to_bytes(8, "big")
        seen = set()
        count = 0
        for mark, hi, lo in trace["lineage"]["edges"]:
            key = (replay.unsigned(hi), replay.unsigned(lo))
            require(key not in seen, "ambiguous lineage within a call")
            seen.add(key)
            edge, lineage = fingerprint(namespace, hi, lo)
            old = current.get(key)
            row = {
                "call": call["call"],
                "mark": mark,
                "edge": edge,
                "lineage": lineage,
                "present": mark is None,
            }
            prior = old.prior(now) if old else [0] * 6
            row.update(zip(PRIOR.split(), prior))
            if mark is None:
                if old:
                    adopted += 1
                    if done:
                        old.adoptions += int(not old.present)
                        old.present = True
                        old.last = now + 1
            else:
                require(replay.unsigned(mark) == count, "non-contiguous mark IDs")
                count += 1
                require(h["marks"][mark] == prior, f"incorrect history for mark {mark}")
                row.update(contacts[mark])
                effect = (row["enabled"], row["displaced"], row["partners"])
                if old:
                    matched += 1
                    changed += int(bool(effect[2]) and effect != old.effect)
                if done:
                    r = current.setdefault(key, Record())
                    r.observe(
                        now + 1,
                        effect,
                        row["attempted"] and (not t["tick"] or self.tick != t["tick"]),
                    )
            emit("contacts", row)
        require(count == len(contacts), "incomplete lineage")
        matches(h, present=adopted, expired=expired, matched=matched, changed=changed)
        matches(
            t,
            adopted=adopted,
            expired=expired,
            matched=matched,
            changed=changed,
            size=len(self.bank),
        )
        if done:
            if len(current) > h["capacity"]:
                keys = sorted(current, key=lambda k: (current[k].retention(), k))
                current = {k: current[k] for k in keys[: h["capacity"]]}
            self.bank, self.generation, self.tick = current, now + 1, t["tick"]


def probes(trace, call, limit, emit):
    n, base = call["marks"], trace["baseline"]
    partners = n - 1 if limit and trace["degree"] == 2 else 0
    rows = [
        {
            "enabled": 0,
            "displaced": 0,
            "partners": partners,
            "offers": 0,
            "priced": 0,
            "frontier": 0,
        }
        for _ in range(n)
    ]
    p = trace.get("probes")
    require(bool(limit) == bool(p), "probe configuration differs")
    if not p:
        matches(trace["temporal"], positive=0, negative=0, joint_only=0)
        return rows
    matches(
        p,
        scope="original_chart",
        baseline=base,
        marks=n,
        degree=trace["degree"],
        limit=limit,
    )
    matches(
        trace["temporal"], **{k: p[k] for k in ("positive", "negative", "joint_only")}
    )
    seen = set()
    for i, en, dis, count in p["effects"]:
        require(
            0 <= i < n and i not in seen and count == partners and (en or dis),
            "invalid sparse effect",
        )
        seen.add(i)
        rows[i].update(enabled=en, displaced=dis)
    seen.clear()
    pos = neg = joint = 0
    for a, b, ca, cb, cab in p["pairs"]:
        require(0 <= a < b < n and (a, b) not in seen, "invalid probe IDs")
        seen.add((a, b))
        require(0 <= cab <= min(ca, cb) <= max(ca, cb) <= base, "invalid probe prices")
        effect = ca + cb - cab - base
        for i in (a, b):
            require(
                -rows[i]["displaced"] <= effect <= rows[i]["enabled"],
                "inconsistent probe extrema",
            )
        only = ca == cb == base > cab
        pos += effect > 0
        neg += effect < 0
        joint += only
        emit(
            "probes",
            {
                "call": call["call"],
                "a": a,
                "b": b,
                "baseline": base,
                "ca": ca,
                "cb": cb,
                "cab": cab,
                "effect": effect,
                "joint_only": only,
            },
        )
    matches(
        p,
        sampled=len(seen),
        sample_positive=pos,
        sample_negative=neg,
        sample_joint_only=joint,
    )
    return rows


def decision(trace, contacts, model):
    """Reconstruct the native 12 direct and 16 interaction/history features."""
    t, x = trace["temporal"], trace["expansion"]
    i, row = min(enumerate(x["frontier"]), key=lambda item: item[1]["total"])
    matches(t, candidate=row["total"], ua=row["ua"])
    prior = [trace["history"]["marks"][m] for m in row["marks"]]
    diff = t["present"] - t["absent"]
    gain = max(x["before"] - row["total"], 0)
    f = [
        trace["baseline"],
        trace["baseline"] - x["before"],
        gain,
        t["before_ua"],
        row["ua"],
        int(t["nominated"]),
        int(t["nominated"] and diff > 0),
        max(0, diff),
        max(0, -diff),
        t["positions"],
        x["seeds"],
        x["neighbors"],
        t["positive"],
        t["negative"],
        t["joint_only"],
        int(trace["truncated"]),
        *(sum(contacts[m][k] for m in row["marks"]) for k in ("enabled", "displaced")),
        sum(r[0] != 0 for r in prior),
        *(sum(r[j] for r in prior) for j in (2, 3, 4, 1)),
        t["matched"],
        t["adopted"],
        t["request"],
        t["previous_gain"],
        t["tick"] // 1000,
    ]
    f = [min(10**9, replay.unsigned(v)) for v in f]
    direction = not t["nominated"] or bool(f[6])
    balance = max(0, f[2] - max(0, f[3] - f[4])) + f[7] + f[19] - f[8] - f[20]
    if t["gate"] == "predictive":
        allow = sum(w * v for w, v in zip(coefficients(model), [1, *f])) > 0
    else:
        allow = {
            "expand": True,
            "base": False,
            "direction": direction,
            "temporal": balance > 0 or (balance == 0 and direction),
        }[t["gate"]]
    matches(t, features=f, evaluated=bool(gain), chosen=bool(gain) and allow)
    matches(x, best=row["total"], winner=i if t["chosen"] else None)
    return i


def expansion_summary(call, x):
    call.update(
        expansion_stop=x["stop"],
        expansion_chart_work=x["chart_work"],
        **{
            k: x[k]
            for k in (
                "seeds",
                "neighbors",
                "added",
                "pivot",
                "supports",
                "order",
                "selection_work",
                "mode_work",
                "index_work",
                "frontier_work",
            )
        },
    )


def inspect_trace(e, trace, call, settings, emit):
    """Recover both contenders, including rejected offers and exact fallback."""
    for k in ("scope", "baseline", "winner", "exact_row", "truncated", "temporal"):
        require(e[k] == trace[k], f"ledger/trace mismatch for {k}")
    matches(
        trace,
        scope="advisory",
        degree=settings["root_degree"],
        contacts=settings["root_contacts"],
    )
    roots = {r["root"]: r["baseline"] for r in trace["roots"]}
    matches(e, roots=len(roots), baseline=min(roots.values()))
    t = trace["temporal"]
    contacts = probes(trace, call, settings["root_probes"], emit)
    x = trace.get("expansion", {})
    require(bool(x) == ("expansion" in e), "missing expansion")
    if x:
        matches(x, **e["expansion"])
        matches(
            x,
            order=settings["root_order"],
            cold=settings["root_cold"],
            supports=len(x["frontier"]),
            seeds=len(x["seed_ids"]),
            neighbors=len(x["menu"]),
        )
        expansion_summary(call, x)
    complete = x.get("stop") == "complete"
    seeds = set(x.get("seed_ids", []))
    menu = {q["id"]: (rank, q) for rank, q in enumerate(x.get("menu", []), 1)}
    added = x.get("added", 0)
    require(
        not seeds.intersection(menu)
        and added <= len(menu)
        and len(menu) == x.get("neighbors", 0)
        and len(seeds) == x.get("seeds", 0)
        and all(0 <= m < len(contacts) for m in seeds.union(menu)),
        "invalid expansion menu",
    )
    for m, c in enumerate(contacts):
        rank, q = menu.get(m, (None, {}))
        c.update(
            seed=m in seeds,
            pivot=m == x.get("pivot"),
            rank=rank,
            direct=q.get("direct"),
            score=q.get("score"),
            attempted=complete and (m in seeds or m in menu and rank <= added),
        )

    base = trace["baseline"]
    first = ("baseline", None, {"total": base, "marks": []})
    priced = 0
    for i, r in enumerate(trace["offers"]):
        matches(r, baseline=roots[r["root"]])
        if r["total"] is not None:
            priced += 1
            if r["total"] < first[2]["total"]:
                first = ("offer", i, r)
    matches(e, priced=priced, rejected=len(trace["offers"]) - priced)
    if trace["exact_row"] is not None:
        # Without expansion or publication the native trace gives the
        # exact row's support but can omit its price. Leave it unavailable.
        total = x.get("before", e["total"])
        require(total is None or total < first[2]["total"], "invalid exact fallback")
        first = (
            "exact",
            trace["exact_row"],
            {
                "root": trace["exact_root"],
                "marks": trace["exact_marks"],
                "total": total,
            },
        )
    stage, index, row = first
    matches(trace, winner=index if stage == "offer" else None)
    if x:
        matches(x, before=row["total"])
    if complete:
        best = decision(trace, contacts, settings.get("root_model"))
        if "ua" in row:
            matches(t, before_ua=row["ua"])
    else:
        matches(t, candidate=None, evaluated=False, chosen=False, features=[0] * 28)
        best = None
    outcome = x["frontier"][best] if t["chosen"] else row
    if e["verified"]:
        matches(e, total=outcome["total"])
        if "ua" in outcome:
            matches(e, ua=outcome["ua"])
    call.update(
        first_pass=stage,
        first_total=row["total"],
        first_ua=row.get("ua", t["before_ua"]),
        best_index=best,
        expanded_total=t["candidate"],
        expanded_ua=t["ua"],
        arm="observe"
        if e["event"] == "root_prefix"
        else "expansion"
        if t["chosen"]
        else "base",
        selected_total=outcome["total"],
    )
    first_ids = set(row["marks"])
    expanded = set() if best is None else set(x["frontier"][best]["marks"])
    for m, c in enumerate(contacts):
        c.update(
            first=m in first_ids, expanded=m in expanded, selected=m in outcome["marks"]
        )

    def offer(phase, i, q, won):
        marks = q["marks"]
        require(
            q["root"] in roots
            and marks == sorted(set(marks))
            and len(marks) <= trace["contacts"],
            "invalid offer",
        )
        for m in marks:
            require(0 <= m < len(contacts), "invalid offer mark")
            c = contacts[m]
            if phase == "frontier":
                require(c["attempted"], "unselected expansion support")
                c["frontier"] += 1
            elif phase == "offer":
                c["offers"] += 1
                c["priced"] += q["total"] is not None
        emit(
            "offers",
            dict(
                q,
                call=call["call"],
                index=i,
                marks=",".join(map(str, marks)),
                winner=won,
                selected=won and (phase == "frontier") == t["chosen"],
                **{"pass": phase},
            ),
        )

    for i, q in enumerate(trace["offers"]):
        offer("offer", i, q, i == trace["winner"])
    if stage == "exact":
        offer(stage, index, row, True)
    for i, q in enumerate(x.get("frontier", [])):
        offer("frontier", i, q, i == best)
    return contacts


def retention_pairs(trace, rows, name, emit):
    """Check optional prices, then recover the marginal gains of each tie."""
    base = trace["baseline"]
    prices = {m: {} for m in rows}
    for a, b, ca, cb, both in trace["pairs"]:
        require(
            a in rows and b in rows and a < b and b not in prices[a],
            "invalid panel pair",
        )
        require(
            ca == rows[a]["single"]
            and cb == rows[b]["single"]
            and 0 <= both <= min(ca, cb),
            "inconsistent optional price",
        )
        prices[a][b] = prices[b][a] = both
        emit(
            "retention_pairs",
            {
                "call": name,
                "a": a,
                "b": b,
                "baseline": base,
                "ca": ca,
                "cb": cb,
                "cab": both,
                "effect": ca + cb - base - both,
                "joint_only": ca == cb == base > both,
            },
        )
    for i, r in rows.items():
        require(len(prices[i]) == len(rows) - 1, "incomplete retention pairs")
        cost = r["cost"]
        matches(r, single=base if cost is None else min(base, replay.unsigned(cost)))
        gains = {
            m: rows[m]["single"] - p
            for m, p in prices[i].items()
            if r["eligible"] and p < rows[m]["single"]
        }
        top = max(gains.values(), default=0)
        matches(r, pair_sum=sum(gains.values()), pair_count=len(gains), pair_best=top)
        if not r["triple_count"]:
            partner = min((m for m, g in gains.items() if g == top), default=None)
            matches(r, partner=partner, other=None, triple_sum=0, triple_best=0)
        else:
            a, b = r["partner"], r["other"]
            require(
                trace["degree"] == 3
                and r["eligible"]
                and a < b
                and a in prices[i]
                and b in prices[i]
                and a not in gains
                and b not in gains
                and 0 < r["triple_best"] <= prices[a][b]
                and r["triple_best"]
                <= r["triple_sum"]
                <= r["triple_best"] * r["triple_count"],
                "inconsistent hidden triple",
            )
    return prices


def retention_signals(trace, rows, prices, previous, weights, focused=False):
    """Align the two endpoints by lineage and check all 28 retention features."""
    ceiling = 10**7
    base, tick = trace["baseline"], trace["tick"]
    keys = [r["lineage"] for r in rows.values()]
    unique = {k for k in keys if keys.count(k) == 1}
    current = {}

    def mean(value, n):
        return (1 if value >= 0 else -1) * (1024 * abs(value) // n) if n else 0

    for i, r in rows.items():
        key = r["lineage"]
        prior = previous.get(key) if key in unique else None
        first, seen, positive, negative, partners, past = prior or (
            tick,
            0,
            0,
            0,
            0,
            {},
        )
        now = {}
        effects = []
        old = [0] * 6
        shared = drift = stable = 0
        rises = falls = flips = 0
        for j, both in prices[i].items():
            own, other = r["single"], rows[j]["single"]
            z = (own + other - base - both, own - both, other - both)
            effects.append(z[0])
            partner = rows[j]["lineage"]
            if partner not in unique:
                continue
            now[partner] = z
            if partner not in past:
                continue
            shared += 1
            delta = sum(abs(x - y) for x, y in zip(z, past[partner]))
            drift += delta
            stable += delta == 0
            if focused:
                before, after = past[partner][0], z[0]
                rises += after > before
                falls += after < before
                flips += after * before < 0
            for n, v in enumerate(past[partner]):
                old[2 * n + (v < 0)] += abs(v)
        up = [d for d in effects if d > 0]
        down = [-d for d in effects if d < 0]
        f = [
            base - r["single"],
            r["pair_sum"],
            r["pair_best"],
            r["pair_count"],
            r["triple_sum"],
            r["triple_best"],
            r["triple_count"],
            ceiling if r["cost"] is None else r["cost"] - base,
            sum(up),
            sum(down),
            max(up, default=0),
            max(down, default=0),
            seen,
            (tick - first) // 1000,
            shared,
            len(effects) - shared,
            partners - shared,
            mean(old[0] + old[1], shared),
            *old,
            drift,
            stable,
            positive,
            negative,
        ]
        f = [min(ceiling, max(0, v)) for v in f]
        value = sum(w * v for w, v in zip(weights, [1, *f]))
        temporal = (
            1024 * (f[0] + f[2] + f[5])
            + mean(f[1], f[3])
            + mean(f[4], f[6])
            + mean(f[8] - f[9], f[14] + f[15])
            + mean(f[18] - f[19] + f[20] - f[21] + f[22] - f[23] - f[24], 3 * f[14])
            + mean(f[26] - f[27], f[14] + f[16])
        )
        matches(r, features=f, value=value, temporal=temporal)
        if focused:
            matches(r, motion=shared - stable, rises=rises, falls=falls, flips=flips)
        r.update(zip(FEATURES.split(), f))
        r["ambiguous"] = key not in unique
        if key in unique:
            current[key] = (
                first,
                seen + 1,
                (positive + f[8]) // 2 if prior else f[8],
                (negative + f[9]) // 2 if prior else f[9],
                len(effects),
                now,
            )
    return current


def check_focus(c, rows, weights, priority):
    """Rebuild the direct tie class and check the gate before intervention."""
    for r in rows.values():
        direct = sum(w * v for w, v in zip(weights, [1, *r["features"]]))
        matches(r, direct=direct)
    eligible = sorted((r for r in rows.values() if r["eligible"]), key=priority)
    for rank, r in enumerate(eligible):
        r["direct_rank"] = rank
    c["direct_leader"] = eligible[0]["mark"] if eligible else None
    group = [r for r in eligible if r["features"][:12] == eligible[0]["features"][:12]]
    distinct = len({tuple(r["features"][12:]) for r in group}) > 1
    moves = sum(r["rises"] + r["falls"] for r in group)
    flips = sum(r["flips"] for r in group)
    if not distinct:
        evidence = "none"
    elif flips:
        evidence = "flip"
    elif moves:
        evidence = "motion"
    elif any(r["motion"] for r in group):
        evidence = "drift"
    else:
        evidence = "exposure"
    intervene = (
        distinct and {"ties": True, "motion": moves > 0, "flip": flips > 0}[c["focus"]]
    )
    matches(
        c,
        aliases=len(group),
        distinct=distinct,
        evidence=evidence,
        intervention=intervene,
        overlap=sum(r["f14"] for r in group),
        births=sum(r["f15"] for r in group),
        losses=sum(r["f16"] for r in group),
        moves=moves,
        flips=flips,
    )
    members = {r["mark"] for r in group}
    for r in rows.values():
        r["alias"] = r["mark"] in members
        active = intervene and r["alias"]
        matches(r, bucket=int(active), effective=r["value" if active else "direct"])


class Retention:
    """Keep one previous panel and at most eight actions per native run."""

    def __init__(self, settings, emit):
        self.settings, self.emit = settings, emit
        self.work = 0
        self.calls = []
        self.previous = {}
        self.weights = [0] * 29
        self.focus = settings.get("retain_focus")
        require(
            (self.focus is not None) == ("retain_base" in settings),
            "incomplete focus settings",
        )
        if self.focus is not None:
            require(
                self.focus in ("ties", "motion", "flip")
                and settings["retain_order"] == "predictive",
                "invalid focus settings",
            )
            self.base = coefficients(settings["retain_base"])
            require(not any(self.base[13:]), "direct model contains history terms")
            emit(
                "models",
                {
                    "kind": "retain_base",
                    "version": "v1",
                    **dict(zip(WEIGHTS.split(), self.base)),
                },
            )
        self.plan = (
            settings["retain_plan"].split(",") if "retain_plan" in settings else []
        )
        require(
            1 <= settings["retain"] <= 8
            and 1 <= settings["retain_batch"] <= 8
            and 1 <= settings["retain_panel"] <= 128
            and settings["retain_degree"] in (2, 3)
            and settings["retain_order"]
            in ("direct", "random", "pair", "triple", "temporal", "predictive"),
            "invalid retention settings",
        )
        require(
            len(self.plan) <= settings["retain"]
            and all(
                p in ("-", "*")
                or re.fullmatch("[0-9]+", p)
                and int(p) < replay.MAX_UINT
                for p in self.plan
            ),
            "invalid retention intervention plan",
        )
        for kind in ("root", "retain"):
            token = settings.get(kind + "_model")
            if token is None:
                continue
            weights = coefficients(token)
            if kind == "retain":
                self.weights = weights
            emit(
                "models",
                {"kind": kind, "version": "v1", **dict(zip(WEIGHTS.split(), weights))},
            )
        require(
            ("retain_model" in settings) == (settings["retain_order"] == "predictive"),
            "retention model and order differ",
        )

    def visit(self, run, c, pins, searches):
        s = self.settings
        index = len(self.calls)
        matches(
            c,
            id=index,
            tick=self.work,
            searches=searches,
            degree=s["retain_degree"],
            order=s["retain_order"],
        )
        require(c.get("focus") == self.focus, "ledger focus differs from settings")
        if self.focus:
            require(
                replay.unsigned(c["alias_work"]) <= c["work"]
                and (not c["complete"] or c["alias_work"] > 0),
                "inconsistent focus work",
            )
        batch = sum(r["round"] == searches for r in self.calls)
        require(
            index < s["retain"]
            and batch < s["retain_batch"]
            and c["work"] <= (c["allowance"] if "route" in s else s["retain_work"]),
            "retention budget exceeded",
        )
        name = f"retain-{index:06d}"
        plan = self.plan[index] if index < len(self.plan) else "*"
        c.update(
            call=name, round=searches, batch_index=batch, plan=plan, admitted=False
        )
        self.calls.append(c)
        tick = self.work
        self.work += c["work"]
        namespace = bytes.fromhex("".join(pins)) + c["epoch"].to_bytes(8, "big")
        if c["mark"] is not None:
            c["edge"], c["lineage"] = fingerprint(namespace, c["hi"], c["lo"])
        if c["verified"]:
            matches(c, complete=True, total=c["incumbent"], skipped=False)
        try:
            trace = load(run, name + ".json")
        except FileNotFoundError:
            require(not c["complete"], "missing retention detail")
            return
        require(trace.get("focus") == self.focus, "detail focus differs from settings")
        matches(
            trace,
            version=1,
            scope="advisory",
            tick=tick,
            degree=s["retain_degree"],
            order=s["retain_order"],
            epoch=c["epoch"],
            generation=c["generation"],
            id=index,
            panel=min(trace["marks"], s["retain_panel"]),
            unmarked=trace["baseline"],
        )
        for k in (
            "marks",
            "baseline",
            "unmarked",
            "tick",
            "order",
            "degree",
            "panel",
            "eligible",
            "mark",
            "rank",
            "skipped",
            "forced_cost",
            "panel_work",
            "price_work",
            "transport_work",
            "selection_work",
            "layout_work",
            *(FOCUS_FIELDS.split() if self.focus else ()),
        ):
            matches(c, **{k: trace[k]})
        rows = {}
        require(
            len(trace["rights"]) == trace["panel"] <= 128,
            "invalid retention panel size",
        )
        for r in trace["rights"]:
            m = replay.unsigned(r["mark"])
            require(m < trace["marks"] and m not in rows, "invalid retention mark")
            require(
                all(type(v) is int for v in r["features"]), "invalid retention features"
            )
            edge, lineage = fingerprint(namespace, r["hi"], r["lo"])
            r.update(
                call=name,
                edge=edge,
                lineage=lineage,
                eligible=r["cost"] == trace["baseline"],
                selected=m == trace["mark"],
            )
            for key in (
                "value",
                "temporal",
                *(("direct", "effective") if self.focus else ()),
            ):
                require(
                    isinstance(r[key], str) and re.fullmatch(r"-?[0-9]+", r[key]),
                    "invalid signed decimal",
                )
                r[key] = int(r[key])
            rows[m] = r
        require(list(rows) == sorted(rows), "unsorted retention panel")
        prices = retention_pairs(trace, rows, name, self.emit)
        current = retention_signals(
            trace, rows, prices, self.previous, self.weights, bool(self.focus)
        )
        self.select(c, rows)
        if c["mark"] is not None:
            matches(trace, hi=c["hi"], lo=c["lo"])
        for r in rows.values():
            self.emit("rights", r)
        if c["complete"]:
            self.previous = current

    def select(self, c, rows):
        order = c["order"]

        def priority(r, direct=False):
            if order == "random":
                seed = self.settings["seed"] ^ 0x9E3779B97F4A7C15
                return mix(r["lo"] ^ mix(r["hi"] ^ seed)), r["mark"]
            values = []
            if self.focus:
                values.extend(
                    (0, r["direct"]) if direct else (r["bucket"], r["effective"])
                )
            elif order in ("predictive", "temporal"):
                values.append(r["value" if order == "predictive" else "temporal"])
            if order in ("triple", "predictive", "temporal"):
                values.extend((r["triple_best"], r["triple_sum"]))
            if order != "direct":
                values.extend((r["pair_best"], r["pair_sum"]))
            return (*(-v for v in values), r["mark"])

        if self.focus:
            check_focus(c, rows, self.base, lambda r: priority(r, True))
        eligible = sorted((r for r in rows.values() if r["eligible"]), key=priority)
        if self.focus and eligible:
            c["leader"] = eligible[0]["mark"]
            c["changed_top"] = c["leader"] != c["direct_leader"]
        matches(c, eligible=len(eligible))
        for i, r in enumerate(eligible):
            r["rank"] = i
        plan = c["plan"]
        rank = 0 if plan in ("*", "-") else replay.unsigned(int(plan))
        skip = None
        if plan == "-":
            skip = "skip"
        elif c["incumbent"] != c["baseline"]:
            skip = "owner_changed"
        elif not eligible:
            skip = "no_neutral"
        elif rank >= len(eligible):
            skip = "rank_unavailable"
        elif (
            order == "predictive"
            and plan == "*"
            and eligible[0]["direct" if self.focus else "value"] <= 0
        ):
            skip = "abstain"
        if skip:
            matches(
                c,
                skipped=True,
                verified=False,
                mark=None,
                rank=None,
                forced_cost=None,
            )
            if c["complete"]:
                matches(c, stop=skip)
        else:
            chosen = eligible[rank]
            matches(
                c,
                skipped=False,
                rank=rank,
                mark=chosen["mark"],
                hi=chosen["hi"],
                lo=chosen["lo"],
                forced_cost=chosen["cost"],
            )
            c.update(edge=chosen["edge"], lineage=chosen["lineage"])
            if c["complete"]:
                matches(c, verified=True, total=chosen["cost"])

    def search(self, e, searches, parent, pending):
        for c in self.calls:
            self.emit(
                "retention_outcomes",
                {
                    "call": c["call"],
                    "horizon": searches - c["round"],
                    "search_seq": e["seq"],
                    "search": e["dir"],
                    "later_attempts": len(self.calls) - 1 - c["id"],
                    "later_admissions": sum(
                        x["admitted"] for x in self.calls[c["id"] + 1 :]
                    ),
                    "start_total": e["start_total"],
                    "search_total": e["total"],
                    "search_ua": e["actual_ua"],
                    "search_exact": e["exact"],
                    "search_improved": e["improved"],
                    "snapshot": parent["snapshot"],
                    "commit_sha256": parent["commit_sha256"],
                    "chart_total": parent["total"],
                    "pending": pending,
                },
            )

    def check(self, result):
        matches(result, retentions=len(self.calls), retention_work=self.work)


def load(run, name):
    with replay.regular(run, name) as f:
        return replay.metadata(f.read())


def check_receipt(run, result, path, commits):
    with replay.directory(path.parent) as folder:
        r = load(folder, path.name)
    for k in (
        "observations_sha256",
        "reference_sha256",
        "lower_bound",
        "upper_bound",
        "gap",
        "globally_optimal",
        "status",
    ):
        matches(r, **{k: result[k]})
    matches(
        r,
        proofs=len(result["proofs"]),
        grammar_commits=commits,
        source_file_sha256=replay.snapshot_hash(run, "source.pb"),
    )
    require(r.get("grammar") == result.get("grammar"), "replay grammar differs")
    b = result["best_checked"]
    matches(
        r["best_checked"],
        file_sha256=replay.snapshot_hash(run, "witness.pb"),
        TOTAL=b["TOTAL"],
        actual_UA=b["actual_UA"],
        literal_sha256=b["literal_sha256"],
    )


def rank_model(token, emit, gate=False):
    """Parse gates and utility models in the native tie-breaking order."""
    require(isinstance(token, str), "expected model token")
    parts = token.split(",")
    version = parts[0]
    arms = RANK_ARMS[:3] if version == "r1" else RANK_ARMS
    width = 14 if gate else 50
    require(
        version in (("g1",) if gate else ("r1", "r2"))
        and len(parts) == 2 + width * len(arms),
        "invalid rank model token",
    )
    if gate:
        margin = signed_cell(parts[1])
        require(
            parts[1] == "-1" or (parts[1].isdigit() and margin <= 10**18),
            "invalid gate threshold",
        )
    else:
        require(re.fullmatch(r"[0-9]+", parts[1]), "expected unsigned rank margin")
        margin = int(parts[1])
        require(margin <= 10**9, "rank margin exceeds the native limit")
    models = {}
    for i, arm in enumerate(arms):
        cost, *weights = parts[2 + width * i : 2 + width * (i + 1)]
        require(
            re.fullmatch(r"[0-9]+", cost) and int(cost) < replay.MAX_UINT,
            "invalid rank cost",
        )
        require(arm != "abstain" or int(cost) == 0, "abstention must be free")
        require(
            all(re.fullmatch(r"-?[0-9]+", v) and abs(int(v)) <= 10**9 for v in weights),
            "invalid rank weight",
        )
        w = list(map(int, weights))
        models[arm] = int(cost), w
        emit(
            "rank_models",
            {
                "version": version,
                "arm": arm,
                "threshold" if gate else "margin": margin,
                "cost": int(cost),
                "intercept": w[0],
                **dict(zip(RANK_WEIGHTS.split(), w[1:])),
            },
        )
    return margin, models


def utilities(models, inputs, reported, row):
    scores = {}
    for arm, (_, weights) in models.items():
        score = sum(w * v for w, v in zip(weights, [1, *inputs], strict=True))
        scores[arm] = row[arm.replace("-", "_") + "_score"] = score
    require(
        list(map(signed_cell, reported)) == list(scores.values()),
        "wrong utility scores",
    )
    return scores


def exact_rank(matrix):
    """Integer elimination for the small signed matrix, independent of the native primes."""
    pivots = {}
    for row in matrix:
        for i in range(len(row)):
            if not row[i]:
                continue
            if i not in pivots:
                divisor = math.gcd(*row)
                pivots[i] = [x // divisor for x in row]
                break
            pivot = pivots[i]
            row = [x * pivot[i] - y * row[i] for x, y in zip(row, pivot)]
    return len(pivots)


def signed_cell(v):
    require(
        isinstance(v, str) and re.fullmatch(r"-?[0-9]+", v),
        "expected a signed decimal string",
    )
    require(-(1 << 63) <= int(v) < (1 << 63), "signed value out of range")
    return int(v)


def rank_matrix(q, panel, route, emit):
    if not q["complete"]:
        return
    n = replay.unsigned(q["count"])
    ids, gains = q["ids"], q["gains"]
    matrix = [list(map(signed_cell, row)) for row in q["matrix"]]
    require(
        n <= panel
        and len(ids) == len(set(ids)) == len(gains) == len(matrix) == n
        and all(replay.unsigned(m) < q["marks"] for m in ids)
        and all(len(row) == n for row in matrix)
        and q["hub"] not in ids
        and n == min(q["votes"], panel)
        and (not n or replay.unsigned(q["hub"]) < q["marks"]),
        "invalid rank panel",
    )
    order = [(-replay.unsigned(g), m) for g, m in zip(gains, ids)]
    require(order == sorted(order), "rank panel is out of order")
    for i, row in enumerate(matrix):
        require(
            0 < replay.unsigned(gains[i]) == row[i], "gain differs from rank diagonal"
        )
        for j, v in enumerate(row):
            require(
                v == matrix[j][i]
                and gains[i] + gains[j] - q["hub_cost"] <= v <= min(gains[i], gains[j]),
                "inconsistent rank matrix",
            )
            emit(
                "rank_matrix",
                {
                    "route": route,
                    "i": i,
                    "j": j,
                    "mark_i": ids[i],
                    "mark_j": ids[j],
                    "gain_i": gains[i],
                    "gain_j": gains[j],
                    "value": v,
                },
            )
    picks = []
    predicted = []
    for _ in range(min(n, 3)):
        gain, _, i = max(
            (gains[i] - sum(matrix[i][j] for j in picks), -m, i)
            for i, m in enumerate(ids)
            if i not in picks
        )
        if gain <= 0:
            break
        picks.append(i)
        predicted.append(gain)
    matches(q, chosen=len(picks), picks=[ids[i] for i in picks], predicted=predicted)
    matches(
        q,
        modular=exact_rank(matrix),
        distinct=len(set(map(tuple, matrix))),
        mass=sum(row[i] for i, row in enumerate(matrix)),
        rank=q["positive"] + q["negative"],
    )
    require(
        q["mass"] <= q["vote_gain"] and (n < q["votes"] or q["mass"] == q["vote_gain"]),
        "invalid rank gains",
    )
    if not n:
        matches(q, rank=0, participation_ppm=0, stable_ppm=0, largest_ppm=0)
        return
    # The trace of M^4 is the squared Frobenius norm of the symmetric M^2.
    # Allow one final rounding unit for the native floating-point eigensolve.
    norm2 = sum(v * v for row in matrix for v in row)
    norm4 = sum(sum(x * y for x, y in zip(a, b)) ** 2 for a in matrix for b in matrix)
    scale = math.gcd(*gains, *(v for row in matrix for v in row))
    tolerance = int(max(abs(v) for row in matrix for v in row) > scale * (1 << 23))
    ppm = (10**6 * norm2**2 + norm4 // 2) // norm4
    require(
        abs(q["participation_ppm"] - ppm) <= tolerance,
        "inconsistent spectral participation",
    )
    require(
        0 < q["rank"] <= n
        and abs(q["largest_ppm"] * q["stable_ppm"] - 10**12) <= 10**6 * (n + 1),
        "inconsistent spectral summary",
    )


def check_probe(e, row, panel):
    """Reconstruct the work split, including partial probes under a cap."""
    parts = ("structure", "collect", "index", "chart", "matrix", "spectrum")
    probe = sum(replay.unsigned(row[k + "_work"]) for k in parts)
    reserve = 256 + 3 * 48 + 2 * panel * panel
    prefix = replay.unsigned(row["prefix_work"])
    matches(row, probe_work=probe)
    matches(row["structure"], work=row["structure_work"])
    require(
        prefix
        >= replay.unsigned(row["grammar_work"]) + replay.unsigned(row["base_work"]),
        "invalid rank prefix",
    )
    if row["complete"] or probe or row.get("watch_work"):
        matches(row, work=prefix + reserve + probe + row.get("watch_work", 0))
    elif prefix:
        require(row["work"] in (prefix, prefix + reserve), "invalid rank charge")
    # Failure before entering the probe can still consume some initial work.
    stops = ("no_hub", "degenerate", "complete")
    if not row["complete"]:
        require(row["stop"] not in stops, "inconsistent incomplete rank status")
        return
    matches(
        row,
        stop=stops[min(row["count"], 2)],
        incumbent=e["incumbent"],
        root_gain=row["baseline"] - row["cheapest"],
        features=e["features"]
        + [min(10**7, replay.unsigned(row[k])) for k in RANK_INPUTS.split()],
    )
    require(
        row["cheapest"] <= row["baseline"] <= row["incumbent"]
        and row["marked_slots"] <= row["branching"] <= row["slots"]
        and row["single_gain"] <= row["root_gain"]
        and row["joint_only"] <= row["strict"],
        "invalid rank counters",
    )
    for key in ("products", "width", "bits"):
        counts = [
            row[mode + "_" + key]
            for mode in ("observed", "degree2", "wide", "exchange")
        ]
        require(counts == sorted(counts), "inconsistent structural counts")
    for prefix in ("at_", "near_"):
        require(
            0
            < row[prefix + "cheapest"]
            <= row[prefix + "baseline"]
            <= row[prefix + "incumbent"]
            <= row["root_replies"],
            "inconsistent reply counts",
        )


def check_watch(row, original, emit):
    """Track the original hub and panel in order, even after the local IDs change."""
    watch = row["watch"]
    first = row["route"] == 0
    matches(watch, initial=first, complete=row["complete"])
    row.update({"watch_" + k: watch.get(k) for k in WATCH_FIELDS.split()})
    replay.unsigned(watch["work"])
    if not watch["complete"]:
        require(not watch.get("contacts"), "partial watch contains contacts")
        return
    contacts = watch["contacts"]
    ids = [row["hub"], *row["ids"]] if row["count"] else []
    matches(watch, baseline=row["baseline"], count=len(ids if first else original))
    require(
        len(contacts) == watch["count"] and watch["work"] >= 32 + 24 * len(contacts),
        "wrong watch contact count or work",
    )
    counts = dict.fromkeys(("present", "missing", "absent", "ambiguous"), 0)
    changes = {"changed_single": 0, "changed_conditional": 0}
    for i, c in enumerate(contacts):
        state = c["status"]
        counts[state] += 1
        slot = {"route": row["route"], "slot": i, **c}
        hi, lo = replay.unsigned(c["hi"]), replay.unsigned(c["lo"])
        if first:
            if state != "ambiguous":
                matches(c, status="missing", mark=ids[i])
                if not i:
                    matches(c, single_gain=row["baseline"] - row["hub_cost"])
                elif contacts[0]["single_gain"] is not None:
                    matches(c, conditional_gain=row["gains"][i - 1])
        else:
            matches(original[i], hi=hi, lo=lo)
            if original[i]["status"] == "ambiguous":
                matches(c, status="ambiguous")
        if state == "missing":
            require(replay.unsigned(c["mark"]) < row["marks"], "invalid watch mark")
        else:
            matches(c, mark=None)
        for kind in ("single", "conditional"):
            key = kind + "_gain"
            known = state in ("present", "missing") and (
                kind == "single" or (i and contacts[0]["single_gain"] is not None)
            )
            gain = c[key]
            if known:
                if kind == "single":
                    require(
                        replay.unsigned(gain) <= row["single_gain"],
                        "invalid singleton gain",
                    )
                else:
                    joint = replay.unsigned(gain) + contacts[0]["single_gain"]
                    require(
                        c["single_gain"] <= joint <= row["root_gain"],
                        "invalid joint gain",
                    )
                    if contacts[0]["status"] == "present":
                        matches(c, conditional_gain=c["single_gain"])
                if state == "present":
                    matches(c, **{key: 0})
            else:
                matches(c, **{key: None})
            if not first and known and original[i][key] is not None:
                changed = gain != original[i][key]
                slot["changed_" + kind] = changed
                changes["changed_" + kind] += changed
        emit("rank_watch", slot)
    matches(watch, **counts, **changes)
    if first:
        original.extend(contacts)


class RankSchedule:
    """Audit fixed and rank schedules, with optional gate and second measurement."""

    def __init__(self, settings, emit):
        self.emit = emit
        self.policy = settings["route"]
        self.limit = replay.unsigned(settings.get("rank_work", 0))
        if "rank_work" in settings:
            self.panel = replay.unsigned(settings["rank_panel"])
            self.hub = settings["rank_hub"]
            require(
                self.policy in (*RANK_ARMS, "rank")
                and 2 <= self.panel <= 12
                and 0 < self.limit < replay.MAX_UINT
                and self.hub in ("votes", "interaction"),
                "invalid rank settings",
            )
        else:
            require(self.policy in RANK_FIXED, "missing rank settings")
        self.models = {}
        if "route_model" in settings:
            require(self.policy == "rank", "unexpected rank model")
            self.margin, self.models = rank_model(settings["route_model"], emit)
        self.gate = {}
        if "rank_gate" in settings:
            require(len(self.models) == 5, "gate requires r2")
            self.threshold, self.gate = rank_model(
                settings["rank_gate"], emit, gate=True
            )
        self.watch = settings.get("rank_watch", False)
        if "rank_watch" in settings:
            require(
                self.watch is True
                and self.limit
                and self.policy in RANK_ARMS
                and settings["rounds"] >= 2,
                "invalid watch settings",
            )
        self.original = []
        self.remeasure = False
        self.work = 0
        self.schedule = None
        self.active = None
        self.reuse = False

    def predict(self, q, row, available):
        scores = utilities(self.models, q["features"], q["scores"], row)
        feasible = [
            a for a in self.models if a != "abstain" and self.models[a][0] <= available
        ]
        if not feasible:
            return "abstain", "rank_budget"
        best = max(feasible, key=scores.get)
        if scores[best] <= scores["abstain"] + self.margin:
            return "abstain", "rank_abstain"
        return best, "rank_model"

    def gate_decision(self, e, available):
        g = e["gate"]
        row = {**g, "route": e["id"]}
        scores = utilities(self.gate, e["features"], g["scores"], row)
        feasible = [a for a in self.gate if self.gate[a][0] <= available]
        feasible.sort(key=scores.get, reverse=True)
        best = feasible[0]
        gap = scores[best] - scores[feasible[1]] if len(feasible) > 1 else 10**18
        matches(
            g,
            available=available,
            choice=best,
            estimate=self.gate[best][0],
            threshold=str(self.threshold),
            gap=gap,
            buy=gap <= self.threshold,
        )
        self.emit("rank_gate", row)
        return g

    def measure(self, e, available):
        q = e["rank"]
        work = replay.unsigned(q["work"])
        self.work += work
        require(
            work <= e["work"] and work <= q["allowance"],
            "rank subcharge exceeds allowance",
        )
        matches(q, allowance=min(self.limit, available + work), hub_policy=self.hub)
        require(type(q["complete"]) is bool, "invalid rank status")
        f = list(map(replay.unsigned, q["features"]))
        require(
            len(f) == 48
            and f[:12] == e["features"]
            and (q["complete"] or not any(f[12:])),
            "inconsistent rank features",
        )
        e.update(
            rank_complete=q["complete"],
            rank_stop=q["stop"],
            rank_allowance=q["allowance"],
            rank_work=work,
        )
        row = {
            **q,
            **{
                k: e[k]
                for k in (
                    "seq",
                    "candidate",
                    "snapshot",
                    "epoch",
                    "generation",
                    "policy",
                    "reason",
                    "selected",
                    "budget",
                )
            },
            "route": e["id"],
            **dict(zip(RANK_FEATURES.split(), f)),
        }
        structure = q["structure"]
        for k in RANK_STRUCTURE.split():
            row[k] = replay.unsigned(structure[k])
        rank_matrix(q, self.panel, e["id"], self.emit)
        require(("watch" in q) == self.watch, "unexpected rank watch")
        if self.watch:
            check_watch(row, self.original, self.emit)
        check_probe(e, row, self.panel)
        if q["complete"]:
            for i, (pick, gain) in enumerate(
                zip(q["picks"], q["predicted"], strict=True)
            ):
                row[f"pick{i}"] = pick
                row[f"gain{i}"] = gain
        else:
            matches(
                q,
                count=0,
                chosen=0,
                ids=[],
                gains=[],
                picks=[],
                predicted=[],
                matrix=[],
            )
        evaluated = bool(q["complete"] and self.models)
        require(("scores" in q) == evaluated, "unexpected model evaluation")
        prediction = self.predict(q, row, available) if evaluated else None
        self.remeasure = self.watch and not e["id"] and q["complete"]
        self.reuse = self.active == "wide" and q["complete"]
        self.emit("rank", row)
        return prediction

    def decide(self, e):
        self.active = e["selected"]
        self.fork = {k: e[k] for k in ("candidate", "generation")}
        self.reuse = False
        first = not e["id"]
        available = e["budget"] - replay.unsigned(e["work"])
        q = e.get("rank")
        before = available + (replay.unsigned(q["work"]) if "rank" in e else 0)
        if self.active == "off":
            require(
                (not available and e["reason"] == "work_cap")
                or e["reason"] == "deadline",
                "unexplained route stop",
            )
        else:
            require(available > 0, "producer selected after exhaustion")
        if before and e["features"][2] < 10**7 and e["reason"] != "deadline":
            # The ordinary six-arm reserve covers the five gate evaluations.
            matches(
                e, budget=before + 48 + 6 * 14 + 4 * e["features"][2] * e["features"][6]
            )
        gated = bool(first and self.gate and before and e["reason"] != "deadline")
        require(("gate" in e) == gated, "wrong gate timing")
        gate = self.gate_decision(e, before) if gated else None
        paid = (first and self.limit and not self.gate) or (gate and gate["buy"])
        require(("rank" in e) == bool(paid or self.remeasure), "wrong probe timing")
        prediction = self.measure(e, available) if q else None
        if first:
            self.schedule = self.active.removeprefix("wait-")
        if self.active == "off":
            return
        if not first:
            continued = self.policy == "rank" or self.policy.startswith("wait-")
            matches(
                e,
                selected=self.schedule,
                reason="continuation" if continued else "fixed",
            )
        elif self.policy != "rank":
            matches(e, selected=self.policy, reason="fixed")
        elif gate and not q:
            matches(
                e, selected=gate["choice"], reason="gate", estimate=gate["estimate"]
            )
        elif gate and not q["complete"]:
            if gate["estimate"] <= available:
                matches(
                    e,
                    selected=gate["choice"],
                    reason="gate_incomplete",
                    estimate=gate["estimate"],
                )
            else:
                matches(e, selected="abstain", reason="gate_budget", estimate=0)
        elif not q["complete"]:
            matches(e, selected="abstain", reason="rank_incomplete")
        elif self.models:
            arm, reason = prediction
            matches(e, selected=arm, reason=reason, estimate=self.models[arm][0])
        else:
            structure = q["structure"]
            if available < q["prefix_work"] // 4 or q["cheapest"] >= q["incumbent"]:
                arm = "abstain"
            elif (
                not q["root_gain"]
                or q["modular"] >= 2
                or structure["exchange_bits"] > structure["wide_bits"] + 2
            ):
                arm = "wide"
            else:
                arm = "exchange"
            matches(e, selected=arm, reason="rank_heuristic")

    def producer(self, e):
        require(
            self.active in ("wide", "exchange", "discover"),
            "unexpected strict producer",
        )
        matches(e, producer=self.active, **self.fork)
        if e["event"] != "route_skip":
            matches(e, event="exchange" if self.active == "exchange" else "root_repair")
            require(e.get("reused_rank", False) is self.reuse, "wrong rank reuse")
            if self.reuse:
                matches(e, grammar_work=0, chart_work=0)
        self.active = None


def check_neutral(run, settings, call, emit):
    """Reconstruct the incumbent after each completed panel or triple price."""
    q = call["neutral"]
    cap, triples = settings["neutral_panel"], settings["neutral_triples"]
    panel, marks, trials = q["panel"], q["marks"], q["trials"]
    ref = {"call": call["call"], "route": call["route"]}
    parts = ("selection_work", "panel_work", "triple_work")
    protected = q["mode"] in ("parent", "context")
    context = q["mode"] == "context"
    extra = {}
    matches(
        q,
        mode=settings["neutral_mode"],
        complete=q["stop"] in ("complete", "scan_cap", "context_cap"),
        work=sum(replay.unsigned(q[k]) for k in parts),
    )
    matches(call, discovery_work=q["work"])
    require(
        (protected or q["mode"] in ("positive", "slots", "random"))
        and ("fallback" in q) == protected
        and ("arrows" in q) == context
        and (q["stop"] != "context_cap" or context)
        and 2 <= cap <= 12
        and 0 <= triples <= 64
        and len(trials) <= triples
        and len(trials) <= q["scanned"] <= 64 + 128 * triples
        and len(set(panel)) == len(panel) == q["positive"] + q["zero"] <= cap
        and replay.unsigned(q["zero"])
        <= {"positive": 0, "parent": cap}.get(q["mode"], 2)
        and replay.unsigned(q["positive"]) <= replay.unsigned(q["votes"])
        and q["hub"] not in panel
        and marks == sorted(set(marks))
        and all(replay.unsigned(m) < call["marks"] for m in panel + marks)
        and q["work"]
        + sum(call[k] for k in ("grammar_work", "chart_work", "repair_work"))
        <= call["work"],
        "invalid discovery counters",
    )
    if q["complete"]:
        matches(
            q,
            truncated=q["stop"] in ("scan_cap", "context_cap"),
            positive=min(q["votes"], cap - q["zero"]),
        )
        require(
            (q["hub"] is None) == (q["panel_total"] is None) == (not panel),
            "incomplete discovery panel",
        )
        scan_cap = q["scanned"] == 64 + 128 * triples and len(trials) < triples
        require(scan_cap == (q["stop"] == "scan_cap"), "wrong neutral scan stop")
    winner, best, index = "base", q["base_total"], None
    if best is not None:
        require(
            replay.unsigned(best) <= call["baseline"] <= call["incumbent"],
            "wrong base price",
        )
    if q["hub"] is not None:
        require(
            replay.unsigned(q["hub"]) < call["marks"]
            and best <= q["hub_cost"] <= call["baseline"],
            "invalid discovery hub",
        )
    if protected:
        fallback, paid = q["fallback"], q["fallback_total"]
        extra["fallback"] = ",".join(map(str, fallback))
        require(
            replay.unsigned(q["fallback_work"]) <= q["panel_work"]
            and len(fallback) == len(set(fallback)) <= cap
            and q["hub"] not in fallback
            and all(replay.unsigned(i) < call["marks"] for i in fallback)
            and (not fallback or len(fallback) == min(q["votes"], cap))
            and panel[: q["positive"]] == fallback[: q["positive"]]
            and not set(fallback).intersection(panel[q["positive"] :])
            and (paid is not None or not panel)
            and (not q["complete"] or (paid is None) == (q["hub"] is None)),
            "invalid protected positive prefix",
        )
        if paid is not None:
            require(
                fallback
                and q["fallback_work"]
                and replay.unsigned(paid) < q["hub_cost"],
                "fallback lost a positive voter",
            )
            if paid < best:
                winner, best = "fallback", paid
        if q["mode"] == "parent" and q["panel_total"] is not None:
            matches(q, positive=len(fallback))
        if q["panel_total"] is not None and q["positive"] == len(fallback):
            require(
                q["panel_total"] <= paid and (q["zero"] or q["panel_total"] == paid),
                "larger panel lost the protected price",
            )
    if context:
        local, checks, distinct, count = (
            replay.unsigned(q[k])
            for k in ("local", "checks", "distinct", "arrow_count")
        )
        targets, arrows = q["targets"], q["arrows"]
        prefix = panel[: q["positive"]]
        n = min(local, 24)
        pairs = n * (n - 1) // 2
        extra.update(targets=",".join(map(str, targets)), arrows_logged=len(arrows))
        require(
            replay.unsigned(q["context_work"]) <= q["selection_work"]
            and local + q["votes"] + (q["hub"] is not None) <= call["marks"]
            and distinct <= checks <= pairs + n * len(prefix)
            and count <= checks + pairs
            and len(arrows) == min(32, count)
            and len(targets) == len(set(targets)) <= min(count, n)
            and all(replay.unsigned(i) < call["marks"] for i in targets)
            and not set(targets).intersection([q["hub"], *fallback])
            and (not local or (q["context_work"] and q["fallback_total"] is not None))
            and (
                not q["complete"]
                or q["stop"] == "scan_cap"
                or (q["stop"] == "context_cap") == (local > 24)
            ),
            "invalid conditional pair accounting",
        )
        if checks or q["panel_total"] is not None:
            require(
                checks >= pairs and (not n or (checks - pairs) % n == 0),
                "partial conditional pair set",
            )
        slots = min(len(targets), q["zero"])
        require(
            panel[len(prefix) : len(prefix) + slots] == targets[:slots],
            "missed a stronger target",
        )
        edges, strength, strict, sources = set(), {}, set(), {}
        previous = ()
        for k, row in enumerate(arrows):
            i, j, hi, ij, hij = map(replay.unsigned, row)
            require(
                i != j
                and (i, j) not in edges
                and j in targets
                and (i in prefix or i in targets)
                and q["base_total"] <= hi <= q["hub_cost"]
                and q["base_total"] <= ij <= call["baseline"]
                and hij < hi
                and hij <= ij
                and (hi == q["hub_cost"]) == (i in targets),
                "invalid conditional arrow",
            )
            if i in targets:
                # Neutral partners always generate two consecutive
                # opposite arrows. Only the final logged row can be cut.
                other = k + (1 if i < j else -1)
                require(
                    (0 <= other < len(arrows) and arrows[other] == [j, i, hi, ij, hij])
                    or (other == 32 and count > 32),
                    "missing reciprocal neutral arrow",
                )
                order = (1, min(i, j), max(i, j), i > j)
            else:
                require(sources.setdefault(i, hi) == hi, "inconsistent voter price")
                order = (0, prefix.index(i), j)
            require(order > previous, "conditional arrows out of order")
            previous = order
            if hij < ij:
                strict.add(tuple(sorted((i, j))))
            if i in panel and j in panel and q["panel_total"] is not None:
                require(q["panel_total"] <= hij, "panel lost a measured opportunity")
            edges.add((i, j))
            strength[j] = max(strength.get(j, 0), hi - hij)
            emit(
                "neutral_arrows",
                {
                    **ref,
                    "id": k,
                    "source": i,
                    "target": j,
                    "c_hi": hi,
                    "c_ij": ij,
                    "c_hij": hij,
                },
            )
        if sources:
            require(
                n * len(sources) + pairs <= checks
                and list(sources) == sorted(sources, key=lambda i: (sources[i], i)),
                "wrong conditional voters",
            )
        require(len(strict) <= distinct, "too many strict three-contact gains")
        if len(arrows) == count:
            matches(q, targets=sorted(strength, key=lambda j: (-strength[j], j)))
    if q["panel_total"] is not None:
        price = replay.unsigned(q["panel_total"])
        require(price <= q["hub_cost"], "panel lost its hub price")
        if price < best:
            winner, best = "panel", price
    seen = set()
    for i, (a, b, c, price) in enumerate(trials):
        require(
            0 <= a < b < c < call["marks"]
            and (a, b, c) not in seen
            and replay.unsigned(price) <= call["baseline"],
            "invalid neutral trial",
        )
        seen.add((a, b, c))
        if price < best:
            winner, best, index = "triple", price, i
        emit(
            "neutral_trials",
            {
                **ref,
                "trial": i,
                "a": a,
                "b": b,
                "c": c,
                "total": price,
                "selected": i == q["triple"],
            },
        )
    matches(q, total=best, winner=winner, triple=index)
    if winner == "base":
        require(len(marks) <= 2, "wrong base support")
    elif winner in ("panel", "fallback"):
        selected = q[winner]
        require(
            3 <= len(marks) <= 4 and set(marks) <= {q["hub"], *selected},
            "wrong panel support",
        )
    else:
        require(marks == trials[index][:3], "wrong triple support")
    if call["complete"]:
        matches(
            call,
            verified=best < call["incumbent"],
            total=best if call["verified"] else None,
        )
        trace = load(run, call["call"] + ".json")
        matches(
            trace,
            scope="advisory",
            degree=2,
            contacts=4,
            baseline=call["baseline"],
            exact_row=call["exact_row"],
            exact_marks=marks if winner == "base" else [],
            offers=[],
            neutral=q,
        )
    emit(
        "neutral",
        {
            **q,
            **ref,
            **extra,
            "panel": ",".join(map(str, panel)),
            "marks": ",".join(map(str, marks)),
        },
    )


class RouteBudget:
    """Reconcile the shared allowance with dispatch and unchanged-fork skips."""

    def __init__(self, settings, emit, observations):
        self.settings = settings
        self.seed = int(observations[:16], 16) ^ settings["seed"]
        self.emit = emit
        self.novelty_work = self.buys = self.explorations = 0
        self.pending_quote = None
        self.last_gate_round = -1
        self.left = replay.unsigned(settings["route_work"])
        self.counts = dict.fromkeys(
            ("route", "uphill", "exchange", "request", "condition"), 0
        )
        self.post_repairs = 0
        self.last_stage = (-1, -1)
        if "access_work" in settings:
            self.counts["access"] = 0
            if settings.get("access_singleton") or settings.get("access_incremental"):
                require(
                    settings["access_singleton"]
                    and settings["access_screen"]
                    and settings["access_request_only"]
                    and settings["post_request"] == "single"
                    and "access_gate" not in settings,
                    "invalid singleton access settings",
                )
            if "access_gate" in settings:
                self.counts["access_gate"] = 0
                require(
                    settings["route"] == "exchange"
                    and settings["access_request_only"]
                    and settings["access_screen"]
                    and settings["post_request"] == "single"
                    and settings["access_gate"] in ("novelty", "transfer", "loss")
                    and 0 <= settings["access_explore"] <= 1_000_000,
                    "invalid access gate",
                )
            require(
                1 <= settings["access_rounds"] <= settings["rounds"]
                and 1 <= settings["access_panel"] <= 64
                and settings.get("post_request", "observe")
                in ("observe", "new", "single", "pair"),
                "access settings",
            )
        self.costs = dict.fromkeys(self.counts, 0)
        self.tried = set()
        if "rank_work" not in settings:
            require(
                not {"rank_gate", "rank_watch", "rank_hub", "rank_panel"}.intersection(
                    settings
                ),
                "rank options require an allowance",
            )
        require(
            ("neutral_mode" in settings) == (settings["route"] == "discover"),
            "wrong discovery settings",
        )
        if "neutral_rotate" in settings:
            require(
                settings["route"] == "discover"
                and settings["neutral_rotate"] is True
                and settings["neutral_triples"] > 0,
                "rotation requires discovery triples",
            )
        self.rank = (
            RankSchedule(settings, emit)
            if settings["route"] in (*RANK_FIXED, "rank") or "rank_work" in settings
            else None
        )
        require(
            self.left > 0 and not {"root_work", "retain_work"}.intersection(settings),
            "inconsistent routing limits",
        )

    def visit(self, e, searches, parent):
        event = e["event"]
        if self.pending_quote:
            require(event == "access", "paid gate missing its quote")
        if self.rank and (event in PRODUCER_REFS or event == "route_skip"):
            self.rank.producer(e)
        if event == "route_skip":
            matches(
                e,
                route=self.counts["route"] - 1,
                generation=parent["generation"],
                reason="unchanged",
            )
            require(
                (e["candidate"], e["generation"], e["producer"]) in self.tried,
                "skipped producer has no earlier attempt on this fork",
            )
            return
        if event not in self.counts and event not in ("root_repair", "retention"):
            require(event not in ("access", "access_gate"), "unbudgeted access")
            return
        matches(
            e,
            scope="restricted" if event == "condition" else "advisory",
            **{k: parent[k] for k in ("epoch", "generation", "snapshot")},
        )
        cap = self.left
        if event == "access_gate":
            cap = min(cap, self.settings["access_work"])
            request = self.counts["request"] - 1
            require(
                request >= 0
                and self.last_gate_round < searches < self.settings["access_rounds"]
                and e["new_roots"] <= e["new_rules"]
                and e["profile_work"] <= e["work"],
                "inconsistent access comparison",
            )
            self.last_gate_round = searches
            draw = mix(self.seed ^ mix(request + 1)) % 1_000_000
            passed = bool(e["novel"] and (e["new_roots"] or e["opportunities"]))
            if self.settings["access_gate"] == "transfer":
                passed &= e["lost"] >= max(1, e["opportunities"])
            elif self.settings["access_gate"] == "loss":
                matches(
                    e,
                    new_rules=0,
                    new_roots=0,
                    opportunities=0,
                    work=min(12, cap) + e["profile_work"],
                )
                passed = e["lost"] >= 4
            explore = (
                e["work"] < cap
                and e["complete"]
                and not passed
                and draw < self.settings["access_explore"]
            )
            buy = e["work"] < cap and (not e["complete"] or passed or explore)
            matches(
                e,
                allowance=cap,
                round=searches,
                mode=self.settings["access_gate"],
                route=self.counts["route"] - 1,
                request=request,
                remaining=self.left - e["work"],
                draw=draw,
                novel=bool(e["new_rules"]),
                explore=explore,
                buy=buy,
            )
            self.buys += buy
            self.explorations += explore
            if buy:
                self.pending_quote = e
            self.emit("access_gates", e)
        elif event == "access":
            phase = ("before", "repair", "request", "search").index(e["stage"])
            if self.settings.get("access_request_only"):
                require(phase == 2, "unexpected access outside the request boundary")
            arm = (
                self.settings.get("post_request", "observe")
                if phase == 2
                else "observe"
            )
            k = searches - int(phase == 3)
            require(
                0 <= k < self.settings["access_rounds"]
                and (k, phase) > self.last_stage,
                "misordered access observation",
            )
            self.last_stage = k, phase
            cap = min(cap, self.settings["access_work"])
            if "access_gate" in self.counts:
                gate = self.pending_quote
                require(gate is not None, "quote missing its gate")
                matches(
                    e,
                    **{
                        k: gate[k]
                        for k in ("candidate", "round", "route", "request", "snapshot")
                    },
                )
                cap = gate["allowance"] - gate["work"]
                self.pending_quote = None
            matches(
                e,
                allowance=cap,
                round=k,
                remaining=self.left - e["work"],
                screened=self.settings["access_screen"],
                incumbent=parent["total"],
            )
            require(
                e["mode"] == arm or (phase == 2 and e["mode"] == "observe"),
                "unexpected access action",
            )
            if phase == 2:
                require(self.counts["request"] > 0, "orphan request observation")
                matches(e, request=self.counts["request"] - 1)
            if self.counts["route"]:
                matches(e, route=self.counts["route"] - 1)
            self.post_repairs += e["eligible"]
        elif event == "route":
            matches(e, searches=searches, policy=self.settings["route"], budget=cap)
            if self.rank:
                self.rank.decide(e)
            else:
                require("rank" not in e and "gate" not in e, "unexpected rank probe")
            e.update(
                zip(
                    ROUTE_FEATURES.split(),
                    map(replay.unsigned, e["features"]),
                    strict=True,
                )
            )
        else:
            require(self.counts["route"] > 0, "missing route decision")
            if event in ("request", "condition"):
                cap = min(cap, self.settings["request_work"])
            matches(e, route=self.counts["route"] - 1, allowance=cap)
            if event in ("root_repair", "exchange", "uphill"):
                if (
                    event == "exchange"
                    and "access_gate" in self.counts
                    and self.settings["access_gate"] != "loss"
                    and searches < self.settings["access_rounds"]
                ):
                    require(
                        0 <= e["novelty_work"] <= e["work"],
                        "exchange index exceeded allowance",
                    )
                    self.novelty_work += e["novelty_work"]
                fork = (e["candidate"], e["generation"], e["producer"])
                require(
                    not self.rank or fork not in self.tried,
                    "repeated producer on unchanged fork",
                )
                self.tried.add(fork)
        work = replay.unsigned(e["work"])
        require(0 < cap and work <= cap, "routing allowance exceeded")
        self.left -= work
        if event in self.counts:
            index = (
                self.counts["request"] - 1
                if event == "condition"
                else self.counts[event]
            )
            matches(e, id=index)
            self.counts[event] += 1
            self.costs[event] += work

    def check(self, result):
        if "access_gate" in self.counts:
            require(self.pending_quote is None, "gate still awaiting a quote")
            matches(
                result,
                access_gates=self.counts["access_gate"],
                access_gate_work=self.costs["access_gate"],
                access_buys=self.buys,
                access_explorations=self.explorations,
                novelty_work=self.novelty_work,
            )
        if "access" in self.counts:
            matches(
                result,
                access_calls=self.counts["access"],
                access_work=self.costs["access"],
                post_repairs=self.post_repairs,
            )
        if self.rank and self.rank.limit:
            matches(result, rank_work=self.rank.work)
        else:
            require("rank_work" not in result, "unexpected rank costs")
        matches(
            result,
            routes=self.counts["route"],
            route_work=self.settings["route_work"] - self.left,
            route_remaining=self.left,
            decision_work=self.costs["route"],
            uphill_calls=self.counts["uphill"],
            uphill_work=self.costs["uphill"],
            exchange_calls=self.counts["exchange"],
            exchange_work=self.costs["exchange"],
            requests=self.counts["request"],
            request_work=self.costs["request"],
            conditional_work=self.costs["condition"],
        )


def check_access(run, settings, e, owner, emit):
    """Reconcile the charged observation with the published, local-ID sidecar."""
    matches(e, incumbent=owner["total"], eligible=e["verified"])
    row = dict(e)
    singleton = settings.get("access_singleton", False)
    if singleton:
        matches(e, singleton=True, incremental=settings["access_incremental"])
        if e["incremental"]:
            require(
                replay.unsigned(e["cache_work"]) <= e["screen_work"] + e["chart_work"]
                and e["reused_roots"] <= e["roots"],
                "inconsistent chart reuse",
            )
    if not e["complete"]:
        require("trace" not in e and not e["verified"], "partial access publication")
    else:
        matches(e, trace=f"access-{e['id']:06d}.json")
        t = load(run, e["trace"])
        matches(
            t,
            version=1,
            scope="advisory",
            mode="new_single" if e["mode"] == "new" else e["mode"],
            marks=e["marks"],
            newly=e["newly"],
            screened=e["screened"],
            panel=settings["access_panel"],
            prior=e["prior"],
        )
        if singleton:
            matches(t, singleton=True)
            if e["incremental"]:
                matches(
                    t["incremental"],
                    **{
                        k: e[k]
                        for k in (
                            "reused_nodes",
                            "reused_rows",
                            "reused_roots",
                            "invalidated",
                            "cache_work",
                            "cache_bytes",
                        )
                    },
                )
            matches(t["envelope"], pairs=[], priced=0)
            a, b = map(replay.unsigned, e["curve"])
            c = None
        else:
            a, b, c = map(replay.unsigned, e["curve"])
        require(
            e["incumbent"] >= a >= b
            and (singleton or b >= c)
            and len(t["roots"]) == e["roots"],
            "inconsistent access curve",
        )
        matches(t["envelope"], curve=e["curve"])
        selected = t["selected"]
        if selected is None:
            matches(e, eligible=False, total=None, actual_ua=None, selected=[])
        else:
            matches(
                e,
                stage="request",
                eligible=True,
                total=selected["total"],
                actual_ua=selected["ua"],
                selected=selected["marks"],
            )
            require(
                e["mode"] in ("new", "single", "pair")
                and (b if singleton else c) <= e["total"] < a
                and 1 <= len(e["selected"]) <= (2 if e["mode"] == "pair" else 1)
                and all(replay.unsigned(k) < e["marks"] for k in e["selected"]),
                "invalid post-request support",
            )
            if e["mode"] == "new":
                require(
                    e["prior"] and e["newly"] and e["total"] >= b, "invalid new contact"
                )
            else:
                matches(e, total=c if e["mode"] == "pair" else b)
        row.update(a0=a, a1=b, a2=c, selected=",".join(map(str, e["selected"])))
    emit("access", row)


def extract(run, result, receipt, emit):
    settings = result["settings"]
    matches(result, controller="joint")
    matches(settings, shared_grammar=True)
    temporal = settings.get("temporal", False)
    retained = Retention(settings, emit) if settings.get("retain") else None
    routed = (
        RouteBudget(settings, emit, result["observations_sha256"])
        if "route" in settings
        else None
    )
    require(
        temporal is True
        or retained is not None
        or routed is not None
        or any(
            k in settings
            for k in (
                "proof_priority",
                "proof_total_work",
                "verify_total_work",
                "proof_compact",
                "proof_refresh",
            )
        ),
        "expected a temporal, retention, routing or proof scheduling run",
    )
    pins = replay.identity(result)
    final = result["best_checked"]
    end = {"final_total": final["TOTAL"], "final_ua": final["actual_UA"]}
    pending = exhausted = prefix = False
    work = previous = previous_ua = roots = searches = commits = 0
    profiles = {}
    parent = {}
    history = History()
    waiting = []
    last_snapshot = {}
    post = None
    names = set()
    lower_source = None
    floor = upper = None
    discoveries = verified_discoveries = discovery_gain = discovery_work = 0
    production = verification = 0
    refreshes = verified_refreshes = kept_guides = refreshed_guides = 0
    guide_origin = None

    def flush(search=None):
        for c in waiting:
            # Intake can run out of work after root publication but before
            # the controller adds its independently checked profile.
            if c["verified"] and c.get("eligible", True) and "publication" not in c:
                require(
                    search is None and result["stop"] == "resource_limit",
                    "published root TREE lacks matching profile",
                )
            if search:
                c.update(
                    search_seq=search["seq"],
                    search=search["dir"],
                    start_total=search["start_total"],
                    search_total=search["total"],
                    search_exact=search["exact"],
                    search_improved=search["improved"],
                )
            emit("retention" if c["event"] == "retention" else "calls", c)
        waiting.clear()

    with replay.regular(run, "LEDGER.jsonl") as stream:
        for seq, raw in enumerate(stream, 1):
            e = replay.metadata(raw)
            event = e["event"]
            e.update(seq=seq, parent=parent.get("snapshot"))
            if routed:
                routed.visit(e, searches, parent)
            if discoveries:
                require(
                    event == "proof" and e["reason"] == "discovery",
                    "nonterminal discovery",
                )
            if (
                settings.get("proof_discover")
                and event == "proof"
                and e["reason"] not in {"prior", "g4"}
            ):
                production += e["work"] + e["guide_work"]
                verification += e["verify_work"]
                matches(e, fresh_proof_work=production, fresh_verify_work=verification)
            if event == "proof" and (
                settings.get("proof_refresh") or settings.get("proof_keep_guide")
            ):
                if "guide_cached" in e:
                    require(
                        settings.get("proof_refresh_guide")
                        and e["guide_cache_work"] <= e["guide_work"]
                        and e["guide_cache_bytes"] <= 16 << 20,
                        "invalid guide cache accounting",
                    )
                    if not e["guide_cache_bytes"]:
                        guide_origin = None
                    if e["guide_cached"]:
                        matches(e, verified=True, refresh=False)
                        require(e["guide_cache_bytes"] > 0, "missing guide cache")
                        guide_origin = e["dir"]
                    if e["refreshed_guide"]:
                        refreshed_guides += 1
                        require(guide_origin is not None, "missing guide source")
                        matches(
                            e,
                            refresh=True,
                            verified=True,
                            guided=True,
                            guide_method="structure",
                            guide_origin=guide_origin,
                        )
                if e["reason"] == "discovery":
                    discoveries += 1
                    require(
                        settings.get("proof_discover")
                        and discoveries <= 2
                        and floor is not None
                        and upper is not None
                        and floor < upper
                        and upper <= profiles[e["candidate"]]["total"]
                        and e["previous_lower_proof"] == lower_source
                        and e["discovery_method"]
                        in {
                            "ordinary",
                            "cover",
                            "witness_blocks",
                            "support_blocks",
                            "complement",
                        }
                        and (
                            not settings["proof_discover_ordinary"]
                            or e["discovery_method"] == "ordinary"
                        )
                        and 0
                        < e["discovery_work"]
                        <= e["work"]
                        <= e["proof_allowance"]
                        <= settings["proof_work"]
                        and e["verify_work"]
                        <= e["verify_allowance"]
                        <= settings["verify_work"]
                        and not e.get("production_reserve")
                        and not e.get("verification_reserve"),
                        "invalid terminal proof discovery",
                    )
                    matches(e, refresh=False, guided=False, guide_work=0)
                    require(
                        0 <= e.get("discovery_ns", 0) <= e["production_ns"],
                        "discovery timing",
                    )
                    if e["discovery_method"] != "ordinary":
                        require(
                            "proof_priority" not in e and not e.get("grammar_work"),
                            "focused proof paid for grammar cuts",
                        )
                    if e["verified"]:
                        verified_discoveries += 1
                    gain = (
                        max(0, (e["lower_bound"] or 0) - floor) if e["verified"] else 0
                    )
                    matches(e, lower_gain=gain)
                    discovery_gain += gain
                    discovery_work += e["discovery_work"]
                if e.get("refresh"):
                    refreshes += 1
                    profile = profiles[e["candidate"]]
                    require(
                        settings.get("proof_refresh")
                        and floor is not None
                        and e["previous_lower_proof"] == lower_source
                        and (upper is None or profile["total"] < upper)
                        and e["guided"] == e.get("refreshed_guide", False)
                        and (settings.get("proof_refresh_guide") or not e["guide_work"])
                        and not e.get("grammar_work")
                        and not e.get("compact_cover")
                        and "proof_priority" not in e,
                        "invalid witness refresh",
                    )
                    if e["verified"] and e["upper_bound"] is not None:
                        verified_refreshes += 1
                        matches(
                            e,
                            upper_bound=profile["total"],
                            actual_ua=profile["actual_ua"],
                        )
                if e.get("kept_guide"):
                    kept_guides += 1
                    require(
                        settings.get("proof_keep_guide")
                        and e["verified"]
                        and e["compact_cover"]
                        and e["guided"]
                        and e["guide_method"] == "structure",
                        "invalid retained guidance",
                    )
                if e["verified"]:
                    lo, hi = e["lower_bound"], e["upper_bound"]
                    if lo is not None and (floor is None or lo > floor):
                        floor, lower_source = lo, e["dir"]
                    if hi is not None and (upper is None or hi < upper):
                        upper = hi
            if event == "access":
                require(routed and not pending, "access without routed commit")
                check_access(run, settings, e, profiles[e["candidate"]], emit)
                if e["eligible"]:
                    post = dict(e)
            elif event == "proof" and "proof_priority" in e:
                q = e["proof_priority"]
                matches(q, mode=settings["proof_priority"], seed=settings["seed"])
                require(
                    q["work"] <= q["allowance"]
                    and q["count"] == len(q["selected_nodes"]),
                    "inconsistent proof priority",
                )
                emit("priorities", {**e, **q})
                if q["mode"] in ("obligation", "obligation-shuffle"):
                    a = q["obligation"]
                    require(
                        a["reordered"] <= a["competitive"] <= a["rounds"]
                        and a["moved"] <= a["ranked"]
                        and a["feedback"] <= a["ranked"]
                        and a["work"] <= e["work"],
                        "inconsistent obligation schedule",
                    )
                    emit("obligations", {**e, **q, **a})
                    fields = (
                        "before",
                        "order",
                        "tiers",
                        "scores",
                        "costs",
                        "present",
                        "omitted",
                    )
                    queue = [a["first_" + f] for f in fields]
                    require(
                        sorted(queue[0]) == sorted(queue[1])
                        and len(set(queue[0])) == len(queue[0]) <= a["ranked"]
                        and all(len(col) == len(queue[0]) for col in queue)
                        and all(c > 0 for c in queue[4]),
                        "inconsistent obligation queue",
                    )
                    keys = (
                        "before",
                        "cut",
                        "tier",
                        "score",
                        "cost",
                        "present",
                        "omitted",
                    )
                    for i, row in enumerate(zip(*queue)):
                        emit(
                            "first_queue",
                            dict(zip(keys, row), seq=seq, dir=e["dir"], position=i),
                        )
            elif event == "profile":
                require(
                    replay.identity(e) == pins and e["index"] == len(profiles),
                    "inconsistent profile",
                )
                profiles[e["index"]] = e
                if e["kind"] == "post_request":
                    require(
                        post and "publication" not in post,
                        "orphan post-request witness",
                    )
                    matches(e, total=post["total"], actual_ua=post["actual_ua"])
                    post["publication"] = e.get("duplicate", e["index"])
                if e["kind"] in PRODUCER_REFS:
                    require(
                        waiting and waiting[-1]["event"] == e["kind"],
                        "orphan published TREE",
                    )
                    c = waiting[-1]
                    require(
                        c["verified"] and c["eligible"] and "publication" not in c,
                        "unexpected TREE",
                    )
                    matches(e, total=c["total"], actual_ua=c["ua"])
                    c["publication"] = e.get("duplicate", e["index"])
            elif event in ("commit", "pending", "restore"):
                if event == "restore":
                    require(not parent, "restore after bootstrap")
                    e["snapshot"] = "import"
                require(e["snapshot"] not in names, "duplicate snapshot")
                names.add(e["snapshot"])
                if event != "pending":
                    snap = replay.snapshot_fields(e, restoring=event == "restore")
                    replay.check_snapshot(run, snap)
                    if parent:
                        if parent["snapshot"] == "import":
                            matches(
                                snap,
                                epoch=parent["epoch"] + 1,
                                total=parent["total"],
                                nodes=parent["nodes"],
                                edges=parent["edges"],
                            )
                        else:
                            matches(snap, epoch=parent["epoch"])
                            require(
                                snap["generation"] >= parent["generation"]
                                and snap["total"] <= parent["total"],
                                "nonmonotone commit",
                            )
                    parent = snap
                    commits += event == "commit"
                if event != "restore":
                    pending, exhausted = event == "pending", e["exhausted"]
                    if e["reason"] == "post_request":
                        require(
                            post and "publication" in post,
                            "orphan post-request admission",
                        )
                        matches(
                            e,
                            access=post["id"],
                            request=post["request"],
                            donor=post["publication"],
                            offered_total=post["total"],
                        )
                        post = None
                    if e["reason"] in PRODUCER_REFS:
                        require(
                            waiting and waiting[-1]["event"] == e["reason"],
                            "orphan admission",
                        )
                        c = waiting[-1]
                        require(
                            c["verified"] and not c.get("admission"),
                            "unexpected admission",
                        )
                        ref = PRODUCER_REFS[c["event"]]
                        matches(
                            e,
                            **{ref: c["id"]},
                            donor=c["publication"],
                            offered_total=c["total"],
                        )
                        c.update(
                            admission=event,
                            accepted=e["accepted"],
                            admitted=event == "commit" and e["accepted"],
                            admission_snapshot=e["snapshot"],
                            admission_total=e.get("total"),
                            chart_below_offer=e["chart_below_offer"],
                        )
                last_snapshot = e
                emit("snapshots", e)
            elif event in PRODUCER_REFS or event == "root_prefix":
                observe = event == "root_prefix"
                require(
                    parent and not pending and not exhausted,
                    "attempt without a committed parent",
                )
                matches(
                    e,
                    scope="advisory",
                    **{k: parent[k] for k in ("epoch", "generation", "snapshot")},
                )
                owner = profiles[e["candidate"]]
                c = {
                    **e,
                    **end,
                    "commit_sha256": parent["commit_sha256"],
                    "incumbent": owner["total"],
                    "incumbent_ua": owner["actual_ua"],
                    "literal_sha256": owner["literal_sha256"],
                }
                waiting.append(c)
                if event == "retention":
                    require(retained is not None, "unexpected retention attempt")
                    matches(e, incumbent=parent["total"])
                    matches(owner, total=parent["total"], actual_ua=parent["ua"])
                    retained.visit(run, c, pins, searches)
                    emit("events", e)
                    continue
                if event in ("uphill", "exchange"):
                    require(routed is not None, "producer without routing")
                    matches(e, producer=event, incumbent=owner["total"])
                    strict = e["verified"] and e["total"] < owner["total"]
                    matches(
                        e, **{"admissible" if event == "uphill" else "eligible": strict}
                    )
                    if e["verified"]:
                        matches(e, complete=True)
                    c.update(call=f"{event}-{e['id']:06d}", eligible=strict)
                    if event == "uphill":
                        q = e["uphill"]
                        for k in (
                            "order",
                            "probe_work",
                            "rank_work",
                            "layout_work",
                            "anchor",
                            "debit",
                            "gain",
                        ):
                            c[k] = q[k]
                        closure = q.get("closure", {})
                        c.update(
                            closure_stop=closure.get("stop"),
                            closure_selected=closure.get("selected"),
                            closure_total=closure.get("total"),
                            closure_work=closure.get("work"),
                        )
                    emit("events", e)
                    continue
                if observe:
                    require(
                        not prefix and roots == 0 and settings.get("root_prefix_work"),
                        "unexpected prefix",
                    )
                    prefix = True
                    matches(owner, total=parent["total"], actual_ua=parent["ua"])
                    name = "root-prefix"
                else:
                    matches(
                        e, id=roots, incumbent=owner["total"], eligible=e["verified"]
                    )
                    name = f"root-{roots:06d}"
                    roots += 1
                c["call"] = name
                if routed:
                    discover = settings["route"] == "discover"
                    require(("neutral" in e) == discover, "unexpected discovery panel")
                    if discover:
                        check_neutral(run, settings, c, emit)
                if routed and "expansion" in e:
                    x = e["expansion"]
                    expansion_summary(c, x)
                    c.update(
                        first_total=x["before"],
                        expanded_total=x["best"],
                        chosen=x["winner"] is not None,
                    )
                if temporal:
                    t = e["temporal"]
                    matches(
                        t,
                        version=1,
                        epoch=e["epoch"],
                        generation=e["generation"],
                        tick=work,
                        gate="base" if observe else settings["root_gate"],
                        request=e.get("id", 0),
                        previous=previous,
                        previous_ua=previous_ua,
                        previous_gain=max(0, previous - owner["total"]),
                    )
                    c.update({**t, **c, **dict(zip(FEATURES.split(), t["features"]))})
                if not routed:
                    require(
                        e["work"]
                        <= settings["root_prefix_work" if observe else "root_work"],
                        "work limit exceeded",
                    )
                work += e["work"]
                done = e["verified"] or e["stop"] == "no_strict_gain"
                if done:
                    previous, previous_ua = owner["total"], owner["actual_ua"]
                if temporal:
                    try:
                        detail = load(run, name + ".json")
                    except FileNotFoundError:
                        require(not done, "missing completed root detail")
                    else:
                        contacts = inspect_trace(e, detail, c, settings, emit)
                        history.visit(detail, c, contacts, pins, emit, done)
                        del contacts, detail
            elif event == "request":
                matches(
                    e, **{k: parent[k] for k in ("epoch", "generation", "snapshot")}
                )
                for c in waiting:
                    c.update(request_seq=seq, request_total=e["total"])
            elif event == "search":
                require(
                    e["dir"] == last_snapshot["snapshot"] == f"search-{searches:06d}",
                    "orphan search",
                )
                matches(
                    e,
                    exact=last_snapshot["event"] == "commit",
                    generation=last_snapshot["generation"],
                )
                e["parent"] = last_snapshot["parent"]
                searches += 1
                flush(e)
                if retained:
                    retained.search(e, searches, parent, pending)
            emit("events", e)
    flush()
    matches(
        result,
        searches=searches,
        pending=pending,
        exhausted=exhausted,
    )
    if routed:
        routed.check(result)
    if settings.get("proof_discover"):
        require(
            settings.get("proof_refresh")
            and production <= settings["proof_total_work"]
            and verification <= settings["verify_total_work"],
            "invalid discovery budget",
        )
        matches(
            result,
            proof_discoveries=discoveries,
            verified_discoveries=verified_discoveries,
            discovery_gain=discovery_gain,
            discovery_work=discovery_work,
            fresh_proof_work=production,
            fresh_verify_work=verification,
        )
    if settings.get("proof_refresh"):
        matches(
            result, proof_refreshes=refreshes, verified_refreshes=verified_refreshes
        )
    if settings.get("proof_keep_guide"):
        matches(result, kept_guides=kept_guides)
    if settings.get("proof_refresh_guide"):
        matches(result, refreshed_guides=refreshed_guides)
    if settings.get("proof_refresh") or settings.get("proof_keep_guide"):
        matches(result, lower_bound=floor, upper_bound=upper)
    if settings.get("root_work") or routed:
        matches(result, root_work=work, root_requests=roots)
    else:
        require(not roots and not prefix, "unexpected root calls")
    if retained:
        retained.check(result)
    require((result.get("grammar") or {}) == parent, "final committed grammar differs")
    matches(
        profiles[final["candidate"]],
        total=final["TOTAL"],
        actual_ua=final["actual_UA"],
        literal_sha256=final["literal_sha256"],
    )
    if receipt is not None:
        check_receipt(run, result, receipt, commits)
    emit(
        "runs",
        {
            **settings,
            **result,
            **end,
            "retain_work_limit": settings.get("retain_work"),
            "route_work_limit": settings.get("route_work"),
            "access_work_limit": settings.get("access_work"),
            "rank_work_limit": settings.get("rank_work"),
            "literal_sha256": final["literal_sha256"],
            "replay_checked": receipt is not None,
        },
    )


def export(run, out, receipt=None):
    if receipt is None and (run / "replay.json").exists():
        receipt = run / "replay.json"
    require(not out.exists(), "choose a new output directory")
    out.parent.mkdir(parents=True, exist_ok=True)
    with (
        replay.directory(run) as owner,
        tempfile.TemporaryDirectory(dir=out.parent) as temp,
    ):
        data = Path(temp) / "tables"
        with replay.regular(owner, "RESULT.json") as f:
            raw = f.read()
        result = replay.metadata(raw)
        with ExitStack() as stack:
            emit = table_writer(
                stack, data, hashlib.sha256(raw).hexdigest(), result["settings"]
            )
            extract(owner, result, receipt, emit)
        data.rename(out)


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("run", type=Path)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument(
        "--replay",
        type=Path,
        help="saved replay summary (default RUN/replay.json if present)",
    )
    args = parser.parse_args()
    try:
        export(args.run, args.out, args.replay)
    except (OSError, ValueError, TypeError, KeyError, IndexError, OverflowError) as err:
        parser.error(str(err))


if __name__ == "__main__":
    main()
