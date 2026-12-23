"""Recompute B26 blocker summaries from receipts, independent of the native program."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path

from a15_founder import check, table
from a15_founder_native import digest, read
from b26_block_freeze import FILES, LOCK
from b26_block_run import HEADER, MENU, OLD, STUDY
from b26_block_witness import witness
from t25_response_acquire import writepins


HERE = Path(__file__).parent
KEY = "panel group packet step".split()
FROZEN = "8317e02c96f136339b38ccc57337bad1666a7ff7e65dacb9cfdf70b1a0dda0fe"
TRANS = ("bans minimal impossible recovered positive_recovery finite lost changed "
         "same_usage hidden_gap hidden_count still_finite")
GRADE = ("bans changed gap_exact count_exact both_exact calls changed_exact false_alarm "
         "infinite recovered forecast_recovery hit_recovery false_recovery")
DIAGNOSTICS = ("origins", "panels", "dissection", "intersection")


def grade(c, before, actual, proposal):
    old, gap, predicted = before[0], actual[0], proposal[0]
    change = gap != old
    event = old == "inf"
    recovery = event and gap != "inf"
    call = event and predicted != "inf"
    c.update(bans=1, changed=int(change), gap_exact=int(gap == predicted),
             count_exact=int(actual[1] == proposal[1]), both_exact=int(actual == proposal),
             calls=int(predicted != old), changed_exact=int(change and predicted == gap),
             false_alarm=int(not change and predicted != old), infinite=int(event),
             recovered=int(recovery), forecast_recovery=int(call), hit_recovery=int(call and recovery),
             false_recovery=int(call and not recovery))


def coordinates(r):
    return tuple(r[k] for k in KEY)


def summarize(out):
    published = {}

    def emit(name, keys, values, fields):
        published[name] = (keys+" "+fields, [[*k, *(c[f] for f in fields.split())]
                                             for k, c in sorted(values.items())])

    menus = {coordinates(r): r for r in read(out/"menus.tsv")}
    check(len(menus) == 30+78*4, "incomplete blocker panel")
    totals, panels, costs, changes, forecasts = [defaultdict(Counter) for _ in range(5)]
    for key, r in menus.items():
        panel, group, packet, step = key
        c = panels[panel, step]
        c["receivers"] += 1
        for f in MENU.split()[2:]:
            if f.startswith("max_"):
                c[f] = max(c[f], int(r[f]))
            else:
                c[f] += int(r[f])
    for r in read(out/"classes.tsv"):
        c = totals[coordinates(r)]
        c.update(classes=1, responses=int(r["outcomes"]), members=int(r["names"]))
    for r in read(out/"ties.tsv"):
        c = totals[coordinates(r)]
        n = sum(map(int, r["private"].split(",")))
        check(0 < n <= int(r["count"]) and n+int(r["alt"]) == int(r["boundary"]),
              "bad boundary tie")
        c["ties"] += 1
    for r in read(out/"work.tsv"):
        check(int(r["pairs"])*int(r["questions"]) == int(r["full"]), "direct transition ledger")
        c = costs[r["panel"],]
        for field in HEADER["work"].split()[4:]:
            c[field] += int(r[field])
    prediction = {(r["group"], r["packet"], r["ban"]): r
                  for r in read(out/"frozen/predictions.tsv")}
    heads = {(r["group"], r["packet"]): r for r in read(out/"frozen/receivers.tsv")}
    check(len(heads) == 78 and len(prediction) == 16418, "prospective lock size")
    for (g, j), r in heads.items():
        costs["selected" if j == "0" else "other",]["screen"] += int(r["screen_pairs"])
    seen, observed = set(), {}
    for r in read(out/"labels.tsv"):
        key = coordinates(r)
        panel, g, j, step = key
        k = panel, g, j, r["ban"]
        w = r["width"]
        gap = r["gap"]
        n = int(r["n"])
        check((not n) == (gap == "inf") and int(w) == r["ban"].count(",")+1 and
              (k, step) not in seen, "malformed label")
        seen.add((k, step))
        if int(r["current"]):
            check(gap != "0", "ban missed a winner")
            c = totals[key]
            f = {"2": "pair", "3": "triple"}.get(w, "wider")
            c[f] += 1
            if gap != "inf":
                c["finite_"+f] += 1
        if not int(r["original"]):
            continue
        if step == "0":
            observed[k] = (gap, n)
            if panel != "T25":
                p = prediction[g, j, r["ban"]]
                check(observed[k] == (p["gap"], int(p["n"])), "opening changed")
            continue
        prev, count = observed[k]
        current = int(r["current"])
        same = int(r["same_usage"])
        hidden = same and prev != gap
        c = changes[panel, step, w]
        c.update(bans=1, minimal=current, impossible=int(prev == "inf"),
                 recovered=int(prev == "inf" and gap != "inf"),
                 positive_recovery=int(prev == "inf" and gap not in ("inf", "0")),
                 finite=int(prev != "inf"), lost=int(gap == "0"), changed=int(prev != gap),
                 same_usage=same, hidden_gap=int(hidden),
                 hidden_count=int(same and gap != "inf" and prev == gap and count != n),
                 still_finite=int(current and prev != "inf" and gap != "inf"))
        if panel == "T25":
            continue
        p = prediction[g, j, r["ban"]]
        suffix = "1" if step == "1" else "2"
        for model, guess in (("persist", (prev, count)),
                             ("stress", (p["gap"+suffix], int(p["n"+suffix])))):
            grade(forecasts[panel, step, w, model], (prev, count), (gap, n), guess)
    for k in observed:
        for step in (("1", "stop") if k[0] == "T25" else ("1", "2", "stop")):
            check((k, step) in seen, "missing original blocker follow-up")
    for key, r in menus.items():
        c = totals[key]
        for f in ("classes", "responses", "pair", "triple", "wider", "finite_pair",
                  "finite_triple", "finite_wider"):
            check(int(r[f]) == c[f], "counts do not reconcile")
        check(c["members"] == c["pair"]+c["triple"]+c["wider"] and
              c["ties"] == c["finite_pair"]+c["finite_triple"]+c["finite_wider"],
              "missing frontier")
    emit("census", "panel step", panels, "receivers "+" ".join(MENU.split()[2:]))
    emit("work", "panel", costs, "screen "+" ".join(HEADER["work"].split()[4:]))
    emit("transitions", "panel step width", changes, TRANS)
    emit("forecast", "panel step width model", forecasts, GRADE)
    rows = read(out/"dissection.tsv")
    check(len(rows) == 3 and len(read(out/"panels.tsv")) == 512 and
          len(read(out/"intersection.tsv")) == 198, "incomplete dissection")
    published["triple"] = (" ".join(list(rows[0])[:-1]), [list(r.values())[:-1] for r in rows])
    published["controls"] = (HEADER["literal"], [list(r.values()) for r in read(out/"literal.tsv")])
    return published


def inventory(root, live, out, publish, names):
    # Prefix relative names keep a replay in an arbitrary scratch root portable.
    yield "data", root, Path("larch3-r21.e5SIe8JE/candidate/panels/public/cold/d10/solution/witness.pb")
    for f in ("dual.tsv", "squares.tsv", "trajectories.tsv"):
        yield "data", root, STUDY/f
    for f in ("lineages.tsv", "choices.tsv"):
        yield "data", root, OLD/f
    for g in range(10):
        for f in ("donors.tsv", "offers.tsv"):
            yield "data", root, OLD/f"install-{g}"/f
        for f in ("witnesses.tsv", "runs.tsv", "events.tsv"):
            yield "data", root, OLD/f"live-{g}"/f
        for f in ("native.tsv", "actions.tsv", "donors.tsv"):
            yield "live", live, Path(f"prefix-{g}")/f
        for phase in ("open", "main"):
            for f in ("events.tsv", "donors.tsv", "runs.tsv"):
                yield "live", live, Path(f"{phase}-{g}")/f
        yield "live", live, Path(f"open-{g}/candidates.tsv")
    for f in (*HEADER, *DIAGNOSTICS):
        yield "detail", out, Path(f+".tsv")
    for f in (*FILES, "freeze.sha256"):
        yield "detail", out, Path("frozen")/f
    for f in sorted(names):
        yield "published", publish, Path(f"b26-block-{f}.tsv")


def report(root, live, out, publish, check_only):
    frozen = out/"frozen"
    check(digest(HERE/"b26_block_protocol.txt") == LOCK and
          digest(frozen/"freeze.sha256") == FROZEN and
          (frozen/"freeze.sha256").read_text() == writepins(frozen, FILES), "forecast lock")
    if not check_only:
        witness(root, live, out)
        publish.mkdir(parents=True, exist_ok=True)
    records = summarize(out)
    for name, (header, rows) in records.items():
        path = publish/f"b26-block-{name}.tsv"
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
        check(path.read_text() == manifest, "changed B26 source or records")
    else:
        path.write_text(manifest)
    print("B26 blockers", digest(path))


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("--check", action="store_true")
    for field in ("root", "temporal", "out", "publish"):
        cli.add_argument(field, type=Path)
    args = cli.parse_args()
    report(args.root, args.temporal, args.out, args.publish, args.check)
