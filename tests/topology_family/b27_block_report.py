"""Reconcile prospective locks, exact live receipts and compact B27 tables."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from dataclasses import dataclass, field
from itertools import product
from pathlib import Path

from a15_founder import check, table
from a15_founder_native import digest, read
from b26_block_native import WORK
from b27_block_delta import METERS
from b27_block_freeze import FILES, LOCK, MODELS
from b27_block_run import FROZEN, HEADER, seal
from b27_block_stress import STRESS, T26
from t21_menu import uncode
from t25_install import A18

HERE = Path(__file__).parent
PLAN = "df3560f8ba4360fa18811bcbac083745449f8673dcb43adaeda7112d3830b0fb"
OPEN = "4590aa2800604e5cedd0f766af9c0dacc122fb519214a4de5679cf49c8d227db"
HORIZONS = ("1", "2", "stop")
CENSUS = ("menus factors blockers binary triples broader finite finite_triples finite_broader "
          "queries "+METERS+" "+WORK)
TRANS = ("before after persisted emerged lost zero changed_gap changed_n recovered positive "
         "same_usage hidden_gap hidden_n boundary_comparable boundary_changed hidden_boundary "
         "hidden_ratio hidden_unit")
HITS = ("receivers exact_set exact_score exact_mass before after emerged proposed_new "
        "new_hit exact_new exact_new_n lost proposed_loss loss_hit new_groups new_hit_groups "
        "loss_groups loss_hit_groups")
GRADE = ("bans gap_exact both_exact changed calls changed_hit wrong_change false_alarm "
         "impossible recovered called_recovery recovery_hits positive positive_hits "
         "count_changes count_hits")
ZERO = "0"
INF = "inf"


@dataclass
class View:
    price: int
    count: int
    current: set = field(default_factory=set)
    quotes: dict = field(default_factory=dict)
    usage: dict = field(default_factory=dict)
    boundary: dict = field(default_factory=dict)

    def accept(self, r):
        b, gap, n = r["ban"], r["gap"], int(r["n"])
        check(b not in self.quotes and (n == 0) == (gap == INF), "ambiguous deletion")
        self.quotes[b] = (gap, n)
        k = b.count(",")+1
        if r["current"] == "1":
            check(gap != ZERO, "ineffective blocker")
            self.current.add(b)
        if "avoidance" not in r:
            return
        v = tuple(map(int, r["avoidance"].split(",")))
        check(k == int(r["width"]) and len(v) == (1 << k)-1 and v[-1] ==
              (n if gap == ZERO else 0) and all(0 <= a <= self.count for a in v),
              "bad avoidance signature")
        self.usage[b] = v
        if b in self.current:
            private = sum(v[-k-1:-1])
            check(private == int(r["private"]) and all(v[-k-1:-1])
                  and private <= self.count and private+n == int(r["boundary"]),
                  "private-count drift")
            self.boundary[b] = private+n


def panel(j):
    return "selected" if j == "0" else "alternate"


def collect(out):
    frozen = out/"frozen"
    initial = read(frozen/"menus.tsv")
    predictions = {(r["group"], r["index"]): View(int(r["price"]), int(r["count"]))
                   for r in initial}
    for r in read(frozen/"predictions.tsv"):
        predictions[r["group"], r["index"]].accept(r)
    for r in initial:
        v = predictions[r["group"], r["index"]]
        check((len(v.current), len(v.quotes)) == (int(r["blockers"]), int(r["queries"])),
              "forecast panel count")
    models, ledger = {}, defaultdict(Counter)
    for r in read(frozen/"plans.tsv"):
        g, j, h, m, i = (r[f] for f in ("group", "packet", "h", "model", "index"))
        k = g, j, h, m
        check(k not in models and m in MODELS, "duplicate proposal")
        models[k] = predictions[g, i]
        extra = 0 if r["added"] == "-" else r["added"].count(",")+1
        ledger[panel(j), h, m].update(plans=1, altered=int(extra > 0), added=extra)
    views, receipts, paths = {}, {}, defaultdict(list)
    for r in read(out/"menus.tsv"):
        k = g, j, step = tuple(r[f] for f in ("group", "packet", "step"))
        check(k not in views and (step == "stop" or int(step) == int(r["delay"])),
              "duplicate transition")
        views[k] = View(int(r["price"]), int(r["count"]))
        receipts[k] = {f: int(r[f]) for f in list(r)[3:]}
        paths[g, j].append(step)
    for r in read(out/"labels.tsv"):
        views[r["group"], r["packet"], r["step"]].accept(r)
    expected = {(str(g), str(j)) for g in range(10) for j in range(7 if g == 8 else 8)}
    check(paths.keys() == expected and len(models) == len(expected)*len(MODELS)*2,
          "incomplete T27 proposals")
    for (g, j), steps in paths.items():
        end = receipts[g, j, "stop"]["delay"]
        check(steps == ([str(h) for h in range(end)] if j == "0" else ["0", "1", "2"])+["stop"],
              "missing receiver checkpoint")
        v = views[g, j, "0"]
        check(v.current == v.quotes.keys(), "opening has legacy blockers")
        for h, m in product(("1", "2"), MODELS):
            target = models[g, j, h, m]
            check(v.current <= target.quotes.keys(), "incomplete predicted coverage")
            if m == "prior":
                check((v.price, v.count, v.current, v.quotes) ==
                      (target.price, target.count, target.current, target.quotes),
                      "native and prediction opening disagree")
    return views, receipts, paths, models, ledger


def transitions(prior, now, c):
    keep = prior.current & now.current
    c.update(before=len(prior.current), after=len(now.current), persisted=len(keep),
             emerged=len(now.current-prior.current), lost=len(prior.current-now.current))
    for b in prior.current:
        old, m = prior.quotes[b]
        gap, n = now.quotes[b]
        same = all(x*now.count == y*prior.count for x, y in
                   zip(prior.usage[b], now.usage[b], strict=True))
        moved = old != gap
        resized = old == gap and m != n
        recovered = old == INF and gap != INF
        boundary = b in keep and bool(m or n)
        changed = boundary and prior.boundary[b] != now.boundary[b]
        ratio = boundary and prior.boundary[b]*now.count != now.boundary[b]*prior.count
        # With unchanged incidence, private counts scale in proportion to
        # the winning mass. Only avoiders exactly one unit up affect this tie.
        unit = boundary and (m if old == "1" else 0)*now.count != (
            n if gap == "1" else 0)*prior.count
        c.update(zero=int(gap == ZERO), changed_gap=int(moved), changed_n=int(resized),
                 recovered=int(recovered), positive=int(recovered and gap != ZERO),
                 same_usage=int(same), hidden_gap=int(same and moved),
                 hidden_n=int(same and resized), boundary_comparable=int(bool(boundary)),
                 boundary_changed=int(changed), hidden_boundary=int(same and changed),
                 hidden_ratio=int(same and ratio), hidden_unit=int(same and unit))


def compare(before, future, pred, c, grade, groups, g):
    new = future.current-before.current
    lost = before.current-future.current
    proposals = pred.current-before.current
    gone = before.current-pred.current
    hits = proposals & new
    found = lost & gone
    c.update(receivers=1, exact_set=int(future.current == pred.current),
             exact_score=int(future.price == pred.price), exact_mass=int(future.count == pred.count),
             before=len(before.current), after=len(future.current), emerged=len(new),
             proposed_new=len(proposals), new_hit=len(hits),
             exact_new=sum(pred.quotes[b][0] == future.quotes[b][0] for b in hits),
             exact_new_n=sum(pred.quotes[b] == future.quotes[b] for b in hits),
             lost=len(lost), proposed_loss=len(gone), loss_hit=len(found))
    for k, seen in (("new", new), ("new_hit", hits), ("loss", lost), ("loss_hit", found)):
        if seen:
            groups[k+"_groups"].add(g)
    for b in before.current:
        old, m = before.quotes[b]
        gap, n = future.quotes[b]
        pred_gap, p = pred.quotes[b]
        altered, call, hit = old != gap, old != pred_gap, gap == pred_gap
        recovery = old == INF and gap != INF
        positive = recovery and gap != ZERO
        resize = not altered and m != n
        grade.update(bans=1, gap_exact=int(hit), both_exact=int(hit and n == p),
                     changed=int(altered), calls=int(call), changed_hit=int(altered and hit),
                     wrong_change=int(altered and call and not hit),
                     false_alarm=int(call and not altered), impossible=int(old == INF),
                     recovered=int(recovery), called_recovery=int(old == INF and pred_gap != INF),
                     recovery_hits=int(recovery and pred_gap != INF), positive=int(positive),
                     positive_hits=int(positive and hit), count_changes=int(resize),
                     count_hits=int(resize and hit and p == n))


def donors(out, live, models, views):
    edits = {(r["group"], r["h"], r["model"]): r for r in read(out/"frozen/edits.tsv")}
    plans = {(r["group"], r["h"], r["model"]): uncode(r["added"])
             for r in read(out/"frozen/plans.tsv") if r["packet"] == "0"}
    rows = []
    for i in range(10):
        g = str(i)
        folder = live/f"main-{g}"
        events = [r for r in read(folder/"events.tsv") if r["method"] == "shortcut"]
        runs = [r for r in read(folder/"runs.tsv") if r["method"] == "shortcut"]
        grants = frozenset()
        for h in ("1", "2"):
            event, run = events[int(h)-1], runs[int(h)-1]
            check(event["wave"] == run["wave"] == str(int(h)+1), "donor order")
            grants |= uncode(event["fresh"])-uncode(event["released"])
            for m in ("history", "nni"):
                edit, planned = edits[g, h, m], plans[g, h, m]
                check(h != "1" or run["source"] == edit["source"], "wrong origin")
                exact = [v.current == views[g, j, h].current
                         for (k, j, s, p), v in models.items() if (k, s, p) == (g, h, m)]
                rows.append([g, h, m, edit["tested"], edit["joins"], run["physical"],
                             edit["price"], int(run["donor"] == edit["proposal"]),
                             len(grants), len(planned), len(grants & planned),
                             len(exact), sum(exact)])
    return ("group step model tested joins physical predicted identical actual_rights "
            "proposed_rights overlap receivers exact_sets", rows)


def summarize(out, live):
    views, receipts, paths, models, ledger = collect(out)
    census, work, trans, forecast, grade = [defaultdict(Counter) for _ in range(5)]
    groups = defaultdict(lambda: defaultdict(set))
    for (g, j), steps in paths.items():
        opening = views[g, j, "0"]
        prior = None
        who = panel(j)
        for h in steps:
            v = views[g, j, h]
            r = receipts[g, j, h]
            check(len(v.current) == r["blockers"] == r["reused"]+r["generated"] and
                  r["factors"] == r["direct_duals"] ==
                  r["retained"]+r["repinned"]+r["new"]+r["grown"]+r["rebuilt"]
                  and r["full"] == r["pairs"]*r["queries"] >= r["repair"],
                  "bad family or sparse work ledger")
            row = Counter(menus=1)
            row.update({k: r[k] for k in CENSUS.split() if k in r})
            for b in v.current:
                w = b.count(",")+1
                kind = {2: "binary", 3: "triples"}.get(w, "broader")
                row[kind] += 1
                if v.quotes[b][0] != INF:
                    row["finite"] += 1
                    if w > 2:
                        row["finite_"+kind] += 1
            check(row["blockers"] == row["binary"]+row["triples"]+row["broader"],
                  "blocker width ledger")
            targets = [work[who, "update" if prior else "initial"]]
            if h in ("0", *HORIZONS):
                targets.append(census[who, h])
            for c in targets:
                largest = c["max_states"]
                c.update(row)
                c["max_states"] = max(largest, row["max_states"])
            if prior:
                check(v.quotes.keys() == v.current | opening.current | prior.current,
                      "incomplete legacy quotes")
                if j == "0":
                    transitions(prior, v, trans[who, "each"])
            prior = v
            if h not in HORIZONS:
                continue
            transitions(opening, v, trans[who, h])
            for m in MODELS:
                key = who, h, m
                pred = models[g, j, "1" if h == "1" else "2", m]
                compare(opening, v, pred, forecast[key], grade[key], groups[key], g)
    for key, c in forecast.items():
        for name, ids in groups[key].items():
            c[name] = len(ids)
        r = grade[key]
        check(r["changed_hit"]+r["false_alarm"]+r["wrong_change"] == r["calls"],
              "forecast change accounting")
    published = {}

    def emit(name, keys, values, fields):
        published[name] = (keys+" "+fields, [[*k, *(c[f] for f in fields.split())]
                                              for k, c in sorted(values.items())])

    emit("checkpoints", "panel step", census, CENSUS.split(" rules")[0])
    emit("work", "panel phase", work, CENSUS)
    emit("changes", "panel step", trans, TRANS)
    emit("families", "panel step model", forecast, HITS)
    emit("forecast", "panel step model", grade, GRADE)
    emit("probes", "panel step model", ledger, "plans altered added")
    controls = defaultdict(Counter)
    for r in read(out/"controls.tsv"):
        name = "partial" if r["case"].startswith("partial") else r["case"]
        c = controls[name,]
        c["menus"] += 1
        for f in ("blockers", "queries", "finite", "repaired", "direct", "grown", "rebuilt"):
            c[f] += int(r[f])
        for f in ("width", "max_states"):
            c[f] = max(c[f], int(r[f]))
    emit("controls", "series", controls,
         "menus max_states grown rebuilt width blockers finite queries direct repaired")
    stress = read(out/"stress.tsv")
    check(len(stress) == 14 and all(int(r["finite"]) == 64 for r in stress), "T26 control")
    published["stress"] = STRESS, [list(r.values()) for r in stress]
    published["donors"] = donors(out, live, models, views)
    return published


def inventory(root, live, out, publish, names):
    yield "data", root, Path("larch3-r21.e5SIe8JE/candidate/panels/public/cold/d10/solution/witness.pb")
    yield "data", root, Path(A18)/"dictionary.tsv"
    for f in ("opening.sha256", "prospective.sha256"):
        yield "live", live, Path(f)
    for g in range(10):
        for f in ("native.tsv", "actions.tsv", "donors.tsv"):
            yield "live", live, Path(f"prefix-{g}")/f
        for phase in ("open", "main"):
            for f in ("events.tsv", "donors.tsv", "runs.tsv"):
                yield "live", live, Path(f"{phase}-{g}")/f
        yield "live", live, Path(f"open-{g}/candidates.tsv")
    for folder, files in (("prefix-4", ("native", "actions", "donors")),
                          ("open-4", ("events", "donors", "runs", "candidates")),
                          ("main-4", ("events", "donors", "runs"))):
        for f in files:
            yield "data", root, T26/folder/(f+".tsv")
    for f in (*HEADER, "controls", "stress"):
        yield "detail", out, Path(f+".tsv")
    for f in (*FILES, "freeze.sha256"):
        yield "detail", out, Path("frozen")/f
    for f in sorted(names):
        yield "published", publish, Path(f"b27-block-{f}.tsv")


def report(root, live, out, publish, check_only):
    seal(out)
    check(digest(HERE/"b27_block_protocol.txt") == LOCK and
          digest(HERE/"b27_block_freeze.py") == PLAN and
          digest(live/"opening.sha256") == OPEN and
          FROZEN+"  packets/frozen/freeze.sha256" in
          (live/"prospective.sha256").read_text().splitlines(), "forecast chronology")
    records = summarize(out, live)
    if not check_only:
        publish.mkdir(parents=True, exist_ok=True)
    for name, (header, rows) in records.items():
        path = publish/f"b27-block-{name}.tsv"
        if check_only:
            expected = [header.split(), *[list(map(str, r)) for r in rows]]
            check([s.split("\t") for s in path.read_text().splitlines()] == expected,
                  "edited blocker summary")
        else:
            table(path, header, rows)
    manifest = "".join(f"{digest(folder/path)}  {label}/{path}\n"
                       for label, folder, path in inventory(root, live, out, publish, records))
    path = out/"manifest.sha256"
    if check_only:
        check(path.read_text() == manifest, "changed B27 source or records")
    else:
        path.write_text(manifest)
    print("B27 blockers", digest(path))


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("--check", action="store_true")
    for name in ("root", "temporal", "out", "publish"):
        cli.add_argument(name, type=Path)
    args = cli.parse_args()
    report(args.root, args.temporal, args.out, args.publish, args.check)
