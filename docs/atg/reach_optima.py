"""Issue a standalone proof with the optimal source, rechecking all evidence."""

import argparse
from pathlib import Path
from tempfile import TemporaryDirectory

import response_proof
from construct_records import history, read, require, sha, tab, table
from reach_ledger import INTERVALS
from resume_records import inventory


def bind(raw, tree):
    """Reuse only a topology-independent derivation on the same observations."""
    old = history.parse(raw.decode(), "topology_certify")
    target = history.parse(tree.decode(), "topology_certify")
    for h in old, target:
        require(h["scope"] == "all_topologies" and h["incumbent"] == "source", "scope")
        require(
            h["source_pin_available"] == "1" and h["witness_pin_available"] == "0",
            "pin",
        )
    for field in [*history.PINS, "scoring"]:
        require(old[field] == target[field], "observation or scoring mismatch")
    require(old["lower_bound"] == target["upper_bound"], "gap remains")
    if old["source_sha256"] == target["source_sha256"]:
        require(old["globally_optimal"] == "1", "inconsistent closure")
        return raw
    # Change the source and upper claim, preserving the lower-bound evidence.
    # This candidate is usable only after verified replay on the new source.
    update = {
        k: target[k]
        for k in (
            "source_sha256",
            "source_generation",
            "source_total",
            "source_actual_ua",
            "upper_bound",
            "actual_ua",
            "choice_rows",
            "chart_exact",
            "chart_work",
            "chart_peak_bytes",
            "target",
        )
    }
    update.update(status="optimal", globally_optimal="1", gap="0")
    header, sep, body = raw.partition(b"\n")
    prefix = header.decode()
    require(
        prefix.startswith("topology_certify S ") and sep and body,
        "expected native frame",
    )
    h = prefix.split()
    for i, token in enumerate(h):
        k = token.partition("=")[0]
        if k in update:
            h[i] = k + "=" + update.pop(k)
    require(not update, "missing source fields")
    tag = b"topology_certify_choice "
    choices = [r for r in tree.splitlines(keepends=True) if r.startswith(tag)]
    require(len(choices) == int(target["choice_rows"]), "missing attainment choices")
    rows = body.splitlines(keepends=True)
    # A legacy complement split encodes the incumbent cutoff minus its
    # retained charge. Require the exact same split and arm floors on the
    # tree owner and only transfer its new cutoff.
    case = b"topology_certify_case "

    def by_arm(line):
        return tuple(t for t in line.split() if not t.startswith(b"target="))

    matched = {
        by_arm(line): line
        for line in tree.splitlines(keepends=True)
        if line.startswith(case)
    }
    for i, line in enumerate(rows):
        if line.startswith(case):
            require(by_arm(line) in matched, "no matching legacy split and arm floors")
            rows[i] = matched[by_arm(line)]
    indices = [i for i, r in enumerate(rows) if r.startswith(tag)]
    require(
        indices and len(indices) == int(old["choice_rows"]), "missing original choices"
    )
    first = indices[0]
    merged = rows[:first] + choices + [r for r in rows[first:] if not r.startswith(tag)]
    return " ".join(h).encode() + sep + b"".join(merged)


def issue(study, binary, out):
    (out / "logs").mkdir(parents=True)
    records = []
    original = read(Path(__file__).with_name("resume_records_intervals.tsv"), INTERVALS)
    for spec in tab(original):
        name = spec["case"]
        if name not in ("d2", "d5", "d7", "d8", "d9"):
            continue
        tree = study.parent / spec["tree_owner"]
        source = read(tree / "source.pb", spec["tree_source_file_sha256"])
        prior = read(tree / "proof.txt", spec["tree_proof_sha256"])
        raw = (
            (study / "diversity/final" / name / "proof.txt").read_bytes()
            if name in ("d2", "d7", "d8")
            else prior
        )
        proof = bind(raw, prior)
        case = out / name
        case.mkdir()
        (case / "source.pb").write_bytes(source)
        (case / "proof.txt").write_bytes(proof)
        (case / "verify.l3").write_text(history.SCRIPT)
        grade = history.verify(out, binary, out, spec, name, sha(source), sha(proof))
        require(grade["lower"] == grade["upper"] == int(spec["upper"]), "unclosed")
        if grade["version"] == 5:
            require(
                response_proof.audit(case / "source.pb", case / "proof.txt")["lower"]
                == grade["upper"],
                "mixed charge",
            )
        records.append(
            dict(grade, incoming_sha256=sha(raw), tree_owner=spec["tree_owner"])
        )
    table(out / "receipts.tsv", records)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    args.out.parent.mkdir(parents=True, exist_ok=True)
    require(args.check or not args.out.exists(), "choose a fresh output directory")
    with TemporaryDirectory(dir=args.out.parent) as work:
        result = Path(work) / "optima"
        issue(args.study.resolve(), args.binary.resolve(), result)
        if args.check:
            require(
                inventory(result) == inventory(args.out), "changed standalone receipt"
            )
        else:
            result.rename(args.out)
