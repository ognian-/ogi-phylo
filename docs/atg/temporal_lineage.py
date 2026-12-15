"""Export one shared `joint --temporal` run as linked, advisory TSV tables.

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

Reads the ledger sequentially and loads one root detail at a time. Checks
commit transport pins, history, feature and decision consistency. If present,
replay.json is compared with RESULT.json. This tool neither runs proof
verification nor grants certification, pruning rights or counterfactual gains.
"""

import argparse
import csv
import hashlib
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


def table_writer(stack, folder, run_id):
    tables = {}
    folder.mkdir()
    for name, fields in TABLES.items():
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


def matches(row, **expected):
    for k, v in expected.items():
        require(row[k] == v and type(row[k]) is type(v), f"{k} differs from {v!r}")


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
            edge = f"{hi:016x}{lo:016x}"
            lineage = hashlib.sha256(namespace + bytes.fromhex(edge)).hexdigest()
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
        version, *values = model.split(",")
        require(version == "v1" and len(values) == 29, "invalid temporal model")
        allow = sum(int(w) * v for w, v in zip(values, [1, *f])) > 0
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


def extract(run, result, receipt, emit):
    settings = result["settings"]
    matches(result, controller="joint")
    matches(settings, shared_grammar=True, temporal=True)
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
    names = set()

    def flush(search=None):
        for c in waiting:
            # Intake can run out of work after root publication but before
            # the controller adds its independently checked profile.
            if c["verified"] and "publication" not in c:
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
            emit("calls", c)
        waiting.clear()

    with replay.regular(run, "LEDGER.jsonl") as stream:
        for seq, raw in enumerate(stream, 1):
            e = replay.metadata(raw)
            event = e["event"]
            e.update(seq=seq, parent=parent.get("snapshot"))
            if event == "profile":
                require(
                    replay.identity(e) == pins and e["index"] == len(profiles),
                    "inconsistent profile",
                )
                profiles[e["index"]] = e
                if e["kind"] == "root_repair":
                    require(
                        waiting and waiting[-1]["event"] == "root_repair",
                        "orphan root TREE",
                    )
                    c = waiting[-1]
                    require(
                        c["verified"] and "publication" not in c, "unexpected root TREE"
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
                    if e["reason"] == "root_repair":
                        require(
                            waiting and waiting[-1]["event"] == "root_repair",
                            "orphan admission",
                        )
                        c = waiting[-1]
                        require(
                            c["eligible"] and not c.get("admission"),
                            "unexpected admission",
                        )
                        matches(
                            e,
                            root_request=c["id"],
                            donor=c["publication"],
                            offered_total=c["total"],
                        )
                        c.update(
                            admission=event,
                            accepted=e["accepted"],
                            admission_snapshot=e["snapshot"],
                            admission_total=e.get("total"),
                            chart_below_offer=e["chart_below_offer"],
                        )
                last_snapshot = e
                emit("snapshots", e)
            elif event in ("root_repair", "root_prefix"):
                observe = event == "root_prefix"
                require(
                    parent and not pending and not exhausted,
                    "root without a committed parent",
                )
                matches(
                    e,
                    scope="advisory",
                    **{k: parent[k] for k in ("epoch", "generation", "snapshot")},
                )
                owner = profiles[e["candidate"]]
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
                require(
                    e["work"]
                    <= settings["root_prefix_work" if observe else "root_work"],
                    "work limit exceeded",
                )
                work += e["work"]
                done = e["verified"] or e["stop"] == "no_strict_gain"
                if done:
                    previous, previous_ua = owner["total"], owner["actual_ua"]
                c = {
                    **t,
                    **e,
                    **end,
                    **dict(zip(FEATURES.split(), t["features"])),
                    "call": name,
                    "commit_sha256": parent["commit_sha256"],
                    "incumbent": owner["total"],
                    "incumbent_ua": owner["actual_ua"],
                    "literal_sha256": owner["literal_sha256"],
                }
                try:
                    detail = load(run, name + ".json")
                except FileNotFoundError:
                    require(not done, "missing completed root detail")
                else:
                    contacts = inspect_trace(e, detail, c, settings, emit)
                    history.visit(detail, c, contacts, pins, emit, done)
                    del contacts, detail
                waiting.append(c)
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
            emit("events", e)
    flush()
    matches(
        result,
        root_work=work,
        root_requests=roots,
        searches=searches,
        pending=pending,
        exhausted=exhausted,
    )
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
            emit = table_writer(stack, data, hashlib.sha256(raw).hexdigest())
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
