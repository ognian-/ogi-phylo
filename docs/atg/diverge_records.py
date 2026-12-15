"""Audit all d1–d10 C3 runs from a pinned historical interval table.

python3 -B docs/atg/diverge_records.py ../ogi-phylo-results OUT

Use a fresh output directory. With --check, also require exact equality
with the committed diverge_intervals.tsv. The stable native verifier runs
in a fresh process for every distinct owner, including all emitted ties.
"""

import argparse
import csv
import json
import tempfile
from pathlib import Path

import flow_records as history
from flow_records import read, require, sha

HISTORICAL = "42550301bd1e9600568cf5ef99f3ede02d5f8944e60dd08cd42fa102d2eb9530"
ROOT = "atg-diverge.J37CS3H5/capped"
COLD = {
    "d1": (
        "topology-native-port.XbBPZMJT/panel-private-qualified/d1",
        "4b896e8c3cf9e97f11fcf645794e7aa5783196f586a892e3e6e0e5031baea8e0",
    ),
    "d3": (
        "topology-native-port.XbBPZMJT/panel-private-qualified/d3",
        "86ceafc6eb0c5b03e6326fa978d825f30ff081e4008c0e5117064195468efba2",
    ),
    "d4": (
        "atg-ab.AcpRA1PF/new-extension/premise",
        "9e37dc1c7c4cd1d3ea5e29ff02d1b0f005e030cb13a9b75cbb83d81ce47df66c",
    ),
}
LIMITS = {"native": (16, 24000, 5), "cold": (10, 12000, 4), "restart": (16, 50000, 5)}
OPEN = [c for c in history.CASES if c not in ("d5", "d9")]


def lines(archive):
    raw = read(Path(__file__).with_name("flow_intervals.tsv"), HISTORICAL)
    read(archive / ROOT / "history.tsv", HISTORICAL)
    rows = list(csv.DictReader(raw.decode().splitlines(), delimiter="\t"))
    require([r["case"] for r in rows] == history.CASES, "historical roster")
    require([r["case"] for r in rows if int(r["gap"])] == OPEN, "open cases")
    return rows


def baseline(archive, binary, out, spec):
    """Keep distinct proof and tree owners even if their upper scores tie."""
    owners = {}
    for role in ("lower", "tree"):
        path = spec[f"{role}_owner"]
        source = spec[f"{role}_source_file_sha256"]
        proof = spec[f"{role}_proof_sha256"]
        if path not in owners:
            owners[path] = history.verify(
                archive, binary, out, spec, path, source, proof
            )
        r = owners[path]
        require(
            (r["proof_sha256"], r["source_file_sha256"], r["work"])
            == (proof, source, int(spec[f"{role}_work"])),
            "replay mismatch " + path,
        )
        require(all(r[k] == spec[k] for k in ("scope", "scoring")), "scope mismatch")
    lo, tree = (owners[spec[k + "_owner"]] for k in ("lower", "tree"))
    require(lo["lower"] == int(spec["lower"]) >= tree["lower"], "old lower")
    require(lo["upper"] >= int(spec["upper"]) == tree["upper"], "old upper")
    require(
        lo["version"] == int(spec["version"]) and tree["UA"] == int(spec["UA"]),
        "old attainment",
    )
    require(tree["upper"] - lo["lower"] == int(spec["gap"]), "old gap")
    return owners


def cold(archive, binary, out, spec):
    """Stage historical certify.stdout as proof.txt without altering its bytes."""
    owner, pin = COLD[spec["case"]]
    src = spec["lower_source_file_sha256"]
    with tempfile.TemporaryDirectory() as work:
        d = Path(work) / owner
        d.mkdir(parents=True)
        (d / "source.pb").write_bytes(read(archive / owner / "source.pb", src))
        (d / "proof.txt").write_bytes(read(archive / owner / "certify.stdout", pin))
        return history.verify(Path(work), binary, out, spec, owner, src, pin)


def same_source(row, previous):
    require(
        all(
            row[k] == previous[k]
            for k in (
                "case",
                "source_file_sha256",
                "source_sha256",
                "upper",
                "UA",
                *history.PINS,
            )
        ),
        row["owner"] + " changed source",
    )


def old_pass(archive, binary, out, specs):
    replay = {}
    for spec in specs:
        replay.update(baseline(archive, binary, out, spec))
        if spec["case"] in COLD:
            r = cold(archive, binary, out, spec)
            same_source(r, replay[spec["lower_owner"]])
            replay[r["owner"]] = r
    return replay


def initialize(archive, out):
    specs = lines(archive)
    binary = archive / history.STABLE
    read(binary, history.STABLE_PIN)
    out.mkdir(exist_ok=True, parents=True)
    (out / "logs").mkdir()
    (out / "verify.l3").write_text(history.SCRIPT)
    return specs, binary, old_pass(archive, binary, out, specs)


# Owner path -> SHA of raw run files. Only use the stdout publication
# bit as a routing and integrity check. Records always use verifier output.
def inventory(archive, runs):
    files = {}
    for phase, d in runs:
        directory = archive / ROOT / phase / d
        for file in ("source.pb", "command.txt", "stdout", "stderr", "proof.txt"):
            path = directory / file
            if file == "proof.txt" and not path.exists():
                continue
            files[f"{phase}/{d}/{file}"] = sha(path.read_bytes())
    return files


def table(path, rows):
    """Match the LF-terminated historical table in the source checkout."""
    with path.open("x", newline="") as stream:
        writer = csv.DictWriter(
            stream, fieldnames=list(rows[0]), delimiter="\t", lineterminator="\n"
        )
        writer.writeheader()
        writer.writerows(rows)


def encode(value):
    return (json.dumps(value, indent=2, sort_keys=True) + "\n").encode()


RUN_PIN = "bfee4082f5deb3c8d18a46d41db10d24854c432dc47b1698bdd8366da1978de1"
PRODUCER = "53b35a1d7eacbb747e2c9be0541814f0aa559ee520e658aa05cb0072e9f0aa2f"


def widen(archive, binary, out, spec, phase, files, replay):
    case = spec["case"]
    tag = f"{phase}/{case}"
    owner = f"{ROOT}/{tag}"
    p = archive / owner
    path = spec["lower_owner"]
    receipt = "proof.txt"
    if phase == "cold":
        path = COLD[case][0]
        receipt = "certify.stdout"
    elif phase == "restart":
        path = f"{ROOT}/native/{case}"
    prior = replay[path]
    cmd = (p / "command.txt").read_text().strip().rsplit(" ", 3)
    require(
        cmd[0].endswith("/" + path + "/" + receipt)
        and tuple(map(int, cmd[1:])) == LIMITS[phase],
        tag + " premise or budgets",
    )
    source = files[tag + "/source.pb"]
    require(source == prior["source_file_sha256"], tag + " changed literal")
    text = read(p / "stdout", files[tag + "/stdout"]).decode().splitlines()
    require(len(text) == 1 and text[0].startswith("widen "), tag + " report")
    fields = [word.split("=", 1) for word in text[0].split()[1:]]
    values = dict(fields)
    require(
        len(fields) == len(values) and values["published"] in ("0", "1"),
        tag + " duplicate fields or invalid publication bit",
    )
    v = {k: (x if k in ("status", "stop") else int(x)) for k, x in values.items()}
    require(
        (v["width"], v["group_limit"], v["rounds"]) == LIMITS[phase], tag + " limits"
    )
    require(
        v["work"]
        == sum(v[k + "_work"] for k in ("intake", "discovery", "replay", "write")),
        tag + " accounting",
    )
    require(
        v["work"] <= 120000000000 and v["peak_bytes"] <= 4294967296,
        tag + " outside budget",
    )
    require(v["prior"] == prior["lower"], tag + " prior")
    digest = files.get(tag + "/proof.txt")
    require(bool(digest) == bool(v["published"]), tag + " publication disagreement")
    checked = None
    if digest:
        checked = history.verify(archive, binary, out, spec, owner, source, digest)
        same_source(checked, prior)
        require(
            checked["version"] == 5
            and checked["lower"] == v["lower"] >= prior["lower"],
            owner,
        )
        require(
            v["candidate_bytes"] == v["write_work"] == (p / "proof.txt").stat().st_size,
            tag + " emitted bytes",
        )
        # The writer retains dependencies of selected rows, so emitted_rows
        # can exceed the number of positive-weight selections.
        require(
            v["prime"] == int(checked["hybrid_prime"]),
            tag + " candidate identity",
        )
        replay[owner] = checked
    else:
        require(
            v["lower"] == prior["lower"] and v["write_work"] == 0,
            tag + " unsupported change",
        )
    require(
        v["status"] == "verified" and v["stop"] == "none", tag + " incomplete trial"
    )
    bound = checked or prior
    delta = bound["lower"] - int(spec["lower"])
    return {
        "case": case,
        "phase": phase,
        "owner": owner,
        "input_owner": path,
        "history": int(spec["lower"]),
        "tree_upper": int(spec["upper"]),
        "published": v["published"],
        "decision": (
            "no_replacement"
            if not checked
            else "improved"
            if delta > 0
            else "tie"
            if delta == 0
            else "below_history"
        ),
        "input_lower": prior["lower"],
        "verified_lower": bound["lower"],
        "gain_input": bound["lower"] - prior["lower"],
        "gain_history": delta,
        "verified_owner": bound["owner"],
        "emitted_rows": int(checked["hybrid_rows"]) if checked else None,
        "independent_work": checked["work"] if checked else None,
        "proof_sha256": digest,
        "prior_sha256": prior["proof_sha256"],
        "source_file_sha256": source,
        **{k: x for k, x in v.items() if k not in ("published", "lower", "prior")},
    }


def consolidate(spec, replay, candidates):
    """The historical tree stays the designated upper owner even on ties."""
    previous = replay[spec["lower_owner"]]
    tree = replay[spec["tree_owner"]]
    improved = [r for r in candidates if r["lower"] > previous["lower"]]
    best = history.consolidate(spec, [previous, tree], improved)
    for k in ("owner", "work", "proof_sha256", "source_file_sha256"):
        best["tree_" + k] = tree[k]
    require(
        best["tree_owner"] == spec["tree_owner"]
        and best["upper"] == int(spec["upper"]),
        spec["case"],
    )
    return best


def finish(archive, binary, out, specs, replay, restarts):
    runs = [("native", n) for n in OPEN] + [("cold", n) for n in COLD]
    files = inventory(archive, runs)
    require(sha(encode(files)) == RUN_PIN, "changed native or cold run")
    read(archive / ROOT / "install/bin/larch3", PRODUCER)
    require(len(restarts) == len(set(restarts)), "duplicate restart")
    extra = [("restart", n) for n in restarts]
    files.update(inventory(archive, extra))
    initial = len(replay)
    by = {s["case"]: s for s in specs}
    events = [
        widen(archive, binary, out, by[n], phase, files, replay)
        for phase, n in runs + extra
    ]
    boxes = []
    for spec in specs:
        case = spec["case"]
        candidates = [
            replay[r["owner"]] for r in events if r["case"] == case and r["published"]
        ]
        record = consolidate(spec, replay, candidates)
        boxes.append(record)
        if case not in OPEN:
            events.append(
                {
                    "case": case,
                    "phase": "native",
                    "history": int(spec["lower"]),
                    "tree_upper": int(spec["upper"]),
                    "decision": "already_closed",
                    "verified_lower": int(spec["lower"]),
                    "verified_owner": spec["lower_owner"],
                    "gain_history": 0,
                }
            )
    events.sort(key=lambda r: (list(LIMITS).index(r["phase"]), int(r["case"][1:])))
    totals = {}
    for phase in LIMITS:
        group = [
            r
            for r in events
            if r["phase"] == phase and r["decision"] != "already_closed"
        ]
        if not group:
            continue
        totals[phase] = {
            "trials": len(group),
            "published": sum(r["published"] for r in group),
            "strict_input": sum(r["gain_input"] > 0 for r in group),
            **{
                d: sum(r["decision"] == d for r in group)
                for d in ("no_replacement", "improved", "tie", "below_history")
            },
            **{
                k: sum(r[k] for r in group)
                for k in (
                    "work",
                    "discovery_work",
                    "replay_work",
                    "write_work",
                    "dp_attempts",
                    "dp_complete",
                    "groups",
                    "cuts",
                    "selected",
                    "truncated",
                )
            },
        }
    require(
        len(replay) == initial + sum(r.get("published", 0) for r in events),
        "incomplete independent checks",
    )
    require(
        inventory(archive, runs + extra) == files, "panel changed during verification"
    )
    read(binary, history.STABLE_PIN)
    table(out / "receipts.tsv", [dict(sorted(r.items())) for r in replay.values()])
    table(out / "comparison.tsv", events)
    table(out / "intervals.tsv", boxes)
    (out / "inputs.json").write_bytes(encode(files))
    summary = {
        "stable": history.STABLE,
        "binary_sha256": history.STABLE_PIN,
        "producer_sha256": PRODUCER,
        "script_sha256": sha(history.SCRIPT.encode()),
        "prior_intervals_sha256": HISTORICAL,
        "inputs_sha256": sha(encode(files)),
        "historical_replays": initial,
        "total_replays": len(replay),
        "independent_work": sum(v["work"] for v in replay.values()),
        "records_changed": sum(r["improvement"] > 0 for r in boxes),
        "solved": sum(r["gap"] == 0 for r in boxes),
        "stages": totals,
        "restart": restarts,
        "files": {p.name: sha(p.read_bytes()) for p in sorted(out.glob("*.tsv"))},
    }
    (out / "run.json").write_bytes(encode(summary))
    print(encode(summary).decode())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--restart", nargs="+", choices=list(COLD), default=[])
    parser.add_argument("--check", action="store_true")
    a = parser.parse_args()
    archive, out = a.archive.resolve(), a.out.resolve()
    specs, binary, replay = initialize(archive, out)
    (out / "historical.json").write_bytes(encode(list(replay.values())))
    finish(archive, binary, out, specs, replay, a.restart)
    if a.check:
        expected = Path(__file__).with_name("diverge_intervals.tsv")
        require(
            expected.read_bytes() == (out / "intervals.tsv").read_bytes(),
            "committed intervals differ",
        )


if __name__ == "__main__":
    main()
