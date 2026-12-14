"""Verify joint grammar persistence and proof recovery on tiny native inputs."""

import argparse
import json
import shutil
import tempfile
from collections import defaultdict
from functools import cache
from hashlib import sha256
from itertools import product
from pathlib import Path

from joint_cli import check_literal, invoke, joint, replay
from repl import (
    assign_tree,
    binary_shapes,
    encode_source,
    load_fixture,
    require,
    score_tree,
)
from replay import native, native_payload


def shapes(path):
    """Enumerate the complete tiny grammar, selecting one child per visited slot."""
    graph = native(path)
    slots, roots = defaultdict(lambda: defaultdict(list)), set(graph.names)
    for parent, group, child, _ in graph.edges:
        slots[parent][group].append(child)
        roots.discard(child)
    (ua,) = roots
    require(set(slots[ua]) == {0}, "missing or repeated UA slot")

    @cache
    def expand(node):
        if not slots[node]:
            return {graph.names[node].decode()}
        groups = [
            set().union(*(expand(child) for child in options))
            for options in slots[node].values()
        ]
        require(len(groups) >= 2, "unary internal node")
        return {tuple(sorted(row, key=repr)) for row in product(*groups)}

    return set().union(*(expand(child) for child in slots[ua][0]))


def clades(shape):
    if isinstance(shape, str):
        return {frozenset([shape])}
    descendants = set().union(*(clades(child) for child in shape))
    return descendants | {frozenset().union(*descendants)}


def instance(root, copies):
    # X and Y tie. W is worse, but supplies the cd clade. The missing ab
    # clade is required at the global optimum, even allowing other exteriors.
    leaves = {
        k: word * copies
        for k, word in zip("abcdz", (b"CCCC", b"CCAA", b"AACA", b"AAAC", b"AAAA"))
    }
    ref = b"AAAA" * copies
    x, y, w = (
        (region, "z")
        for region in [
            (("a", "c"), ("b", "d")),
            (("a", "d"), ("b", "c")),
            ((("c", "d"), "a"), "b"),
        ]
    )
    source = load_fixture(root / "X.pb", ref, leaves, [x])
    donor = load_fixture(root / "XYW.pb", ref, leaves, [x, y, w])
    require(len(shapes(donor)) == 3, "missing donor shape")
    costs = {t: score_tree(t, leaves, ref)[0] for t in binary_shapes(tuple(leaves))}
    require(len(costs) == 105, "binary shape census")
    for has_ab, expected in ((True, 6), (False, 7)):
        prices = [
            c for t, c in costs.items() if (frozenset("ab") in clades(t)) == has_ab
        ]
        require(min(prices) == expected * copies, "wrong branch minimum")
    return source, donor, ref, leaves


def baseline(binary, root, source, donor, copies):
    out = root / "phase-c"
    result, events = joint(
        binary,
        source,
        out,
        "--donor",
        donor,
        "--proof-candidates",
        "0",
        status="optimal",
        rounds=2,
    )
    first = next(event for event in events if event["event"] == "proof")
    require(first["lower_bound"] == result["lower_bound"] == 6 * copies, result)
    require(first["upper_bound"] == (6 if copies == 1 else 28), first)
    require(result["searches"] == (0 if copies == 1 else 1), result)
    require(
        check_literal(out / "witness.pb", result)[0] == (7 if copies == 1 else 24),
        result,
    )
    return out / first["dir"]


def check_commit(folder, entry):
    numbers = ("epoch", "generation", "total", "ua", "nodes", "edges")
    frame = "LARCH3-G1 " + " ".join(str(entry[k]) for k in numbers) + "\n"
    graph = native(folder / "source.pb")
    require(
        len(graph.names) == entry["nodes"] and len(graph.edges) == entry["edges"], entry
    )
    for member in ("source.pb", "witness.pb", "trace.jsonl"):
        pin = sha256((folder / member).read_bytes()).hexdigest()
        require(pin == entry[member.split(".")[0] + "_sha256"], entry)
        frame += pin + "\n"
    checksum = sha256(frame.encode()).hexdigest()
    require(checksum == entry["commit_sha256"], entry)
    require(
        (folder / "COMMIT.txt").read_bytes() == (frame + checksum + "\n").encode(),
        entry,
    )
    trace, *rows = [
        json.loads(line) for line in (folder / "trace.jsonl").read_text().splitlines()
    ]
    require(trace["event"] == "snapshot" and trace["settled"], trace)
    require(
        trace["source_sha256"]
        == sha256(native_payload(folder / "source.pb")).hexdigest(),
        trace,
    )
    require(
        trace["retained"] == len(rows) and trace["generation"] == entry["generation"],
        trace,
    )
    require(any(r["id"] == trace["witness_trace"] for r in rows), trace)
    for row in rows:
        incoming = {
            child: edge for _, _, slots in row["stars"] for _, edge, child, _ in slots
        }
        require(len(incoming) == row["selected"], row)
        require(all(incoming.get(n) == inc for n, inc, _ in row["stars"]), row)


def run(binary, source, out, *options, status="optimal", rounds=0):
    argv = [
        binary,
        "joint",
        "--shared-grammar",
        "--source",
        source,
        "--out",
        out,
        "--seconds",
        "60",
        "--search-seconds",
        "20",
        "--memory-mib",
        "2048",
        "--rounds",
        str(rounds),
        "--proof-candidates",
        "0",
        *options,
    ]
    invoke(argv, out.parent, {"invalid": 2, "optimal": 0}.get(status, 3))
    result = out / "RESULT.json"
    if status == "invalid":
        require(not result.exists(), f"invalid run published {result}")
        return
    data = json.loads(result.read_text())
    require(data["status"] == status and data["searches"] <= rounds, data)
    replay(binary, out, data)
    best = data["best_checked"]
    require(
        check_literal(out / "witness.pb", data) == (best["TOTAL"], best["actual_UA"]),
        best,
    )
    if data["lower_bound"] is not None:
        require(data["lower_bound"] <= best["TOTAL"], data)
    grammar = data["grammar"]
    folder = out / grammar["snapshot"]
    require(folder.resolve().parent == out, grammar)
    for member in ("source.pb", "witness.pb", "trace.jsonl", "COMMIT.txt"):
        require((folder / member).is_file(), (folder, member))
    require(
        check_literal(folder / "witness.pb", data) == (grammar["total"], grammar["ua"]),
        grammar,
    )
    events = [
        json.loads(line) for line in (out / "LEDGER.jsonl").read_text().splitlines()
    ]
    commits = [e for e in events if e["event"] == "commit"]
    require(commits and commits[-1]["snapshot"] == grammar["snapshot"], events)
    for event in commits:
        check_commit(out / event["snapshot"], event)
    check_commit(folder, grammar)
    return data, events, folder


def chart(folder, ref, leaves, old, target):
    rights = shapes(folder / "source.pb")
    require(old <= rights, ("lost derivation", old - rights))
    prices = {t: score_tree(t, leaves, ref)[0] for t in rights}
    require(min(prices.values()) == target, prices)
    (witness,) = shapes(folder / "witness.pb")
    require(prices.get(witness) == target, ("witness outside chart", prices))
    return rights


def interrupted(binary, case, source, donor, ref, leaves, committed):
    # Simulate interruption between writing a candidate and publishing its
    # commit record. A stale but well-formed file on this basis must fail too.
    before = {p.name: p.read_bytes() for p in committed.iterdir() if p.is_file()}
    # A joint interval can replay while referring to a damaged search state.
    # Check that the upgraded whole-run replayer refuses such a package.
    copy = case / "replay-damaged"
    shutil.copytree(committed.parent, copy)
    (copy / committed.name / "trace.jsonl").write_bytes(b"{}\n")
    replay(binary, copy, None)
    # Even a correct digest cannot authorize a fictitious chart optimum.
    lines = before["COMMIT.txt"].splitlines()
    fields = lines[0].split()
    fields[3] = b"5"
    frame = b"\n".join([b" ".join(fields), *lines[1:-1], b""])
    forged = frame + sha256(frame).hexdigest().encode() + b"\n"
    for suffix, member, replacement in (
        ("pending", "COMMIT.txt", None),
        ("truncated", "COMMIT.txt", b"incomplete\n"),
        ("oversize", "COMMIT.txt", b"0" * 513),
        ("bad-total", "COMMIT.txt", forged),
        ("stale-trace", "trace.jsonl", b"{}\n"),
        ("stale-source", "source.pb", source.read_bytes()),
        ("stale-tree", "witness.pb", source.read_bytes()),
    ):
        copy = case / suffix
        shutil.copytree(committed, copy)
        if replacement is None:
            (copy / member).unlink()
        else:
            require(before[member] != replacement, suffix)
            (copy / member).write_bytes(replacement)
        run(
            binary,
            source,
            case / f"bad-{suffix}",
            "--grammar-snapshot",
            copy,
            status="invalid",
        )

    # A new command has no access to the earlier owner. Reopen from the
    # durable commit, then compare its grammar against an independent cold load.
    old = shapes(committed / "source.pb")
    for mode, founder, options in [
        ("resumed", source, ["--grammar-snapshot", committed]),
        ("cold", committed / "source.pb", []),
    ]:
        result, _, saved = run(binary, founder, case / mode, *options)
        require(result["lower_bound"] == result["upper_bound"] == 6, result)
        require(chart(saved, ref, leaves, old, 6) == old, "restored rights changed")
    require(
        all((committed / name).read_bytes() == b for name, b in before.items()),
        committed,
    )

    # The donor and the saved founder match all named states, but a change
    # of reference identity alone still changes the problem.
    (x,) = shapes(source)
    wrong = case / "other-reference.pb"
    encode_source(
        wrong, ref, [(x, assign_tree(x, leaves, ref)[0])], reference_name="other"
    )
    run(
        binary,
        wrong,
        case / "wrong-founder",
        "--grammar-snapshot",
        committed,
        status="invalid",
    )
    run(binary, donor, case / "wrong-donor", "--donor", wrong, status="invalid")
    changed = load_fixture(case / "changed.pb", ref, {**leaves, "z": b"AAAC"}, [x])
    run(binary, source, case / "changed-donor", "--donor", changed, status="invalid")


def request_and_admission(binary, case, source, donor, ref, leaves, old, records):
    (proposed,) = [r for r in records if r["event"] == "request" and r["verified"]]
    require(
        proposed["scope"] == "advisory"
        and proposed["required"]
        and not proposed["represented"]
        and proposed["cut"] == 3,
        proposed,
    )
    require(
        (proposed["present"], proposed["cutoff"], proposed["absent"]) == (24, 27, 28),
        proposed,
    )
    require((proposed["total"], proposed["actual_ua"]) == (24, 0), proposed)
    detail = json.loads((case / "shared/request-000000.json").read_text())
    quote = detail["source_quote"]
    require(
        quote["complete"] and quote["present"] is None and quote["absent"] == 28, quote
    )
    replacement = detail["replacement"]
    require(
        replacement["new_named_clade"]
        and replacement["complement_reused"]
        and replacement["donor_edges"],
        replacement,
    )
    (condition,) = [e for e in records if e["event"] == "condition"]
    require(
        condition["scope"] == "restricted"
        and condition["complete"]
        and condition["feasible"],
        condition,
    )
    require(
        condition["generation"] == proposed["generation"]
        and condition["snapshot"] == proposed["snapshot"],
        condition,
    )
    # The ab and ac originals jointly cost 3 on X and 4 on each of Y and W.
    # All three alternatives visit this parent. A bypass is infeasible.
    costs = [row["minimum"] for row in condition["prices"] if row["edge"] is not None]
    require(sorted(costs) == [3, 4, 4] and condition["minimum"] == 3, condition)
    (bypass,) = [row for row in condition["prices"] if row["edge"] is None]
    require(bypass["minimum"] is None, condition)
    before, after = [r for r in records if r["event"] == "proof"]
    require(
        before["dir"] == proposed["proof"]
        and before["verified"]
        and before["grammar_cases"] > 0,
        before,
    )
    require(
        after["verified"]
        and after["upper_bound"] == 24
        and after["generation"] > before["generation"],
        after,
    )

    # Use one fewer combination than the exact run. The verified attainment
    # survives, but its pending grammar cannot replace the old committed DAG.
    last = [r for r in records if r["event"] == "commit"][-1]
    limit = last["combinations"] - 1
    out = case / "admission-cap"
    data, events, saved = run(
        binary,
        source,
        out,
        "--donor",
        donor,
        "--grammar-combinations",
        str(limit),
        rounds=1,
    )
    require(
        data["pending"] and data["exhausted"] and data["best_checked"]["TOTAL"] == 24,
        data,
    )
    require(
        data["grammar"]["total"] == 28
        and data["lower_bound"] == data["upper_bound"] == 24,
        data,
    )
    (pending,) = [r for r in events if r["event"] == "pending"]
    require(pending["accepted"] and pending["combinations"] == limit, pending)
    require(not (out / pending["snapshot"] / "COMMIT.txt").exists(), pending)
    require(chart(saved, ref, leaves, old, 28) == old, data)
    run(
        binary,
        source,
        case / "reject-pending",
        "--grammar-snapshot",
        out / pending["snapshot"],
        status="invalid",
    )
    duplicate, tape, same = run(
        binary,
        source,
        case / "duplicate",
        "--donor",
        donor,
        "--donor",
        donor,
        status="bounded",
    )
    first, repeated = [
        e for e in tape if e["event"] == "commit" and e["reason"] == "donor"
    ]
    require(first["accepted"] and not repeated["accepted"], tape)
    for key in ("generation", "source_sha256", "total", "combinations"):
        require(first[key] == repeated[key], key)
    require(chart(same, ref, leaves, old, 28) == old, duplicate)


def invalid_options(binary, source, case):
    out = case / "invalid-flags"
    basic = [binary, "joint", "--source", source, "--out", out]
    for key in (
        "--slice-jobs",
        "--request-work",
        "--recovery-work",
        "--grammar-combinations",
    ):
        for options in ([key, "1"], ["--shared-grammar", key, "0"]):
            invoke([*basic, *options], case, 2)
            require(not out.exists(), options)
    for options in (
        ["--grammar-snapshot", case],
        ["--shared-grammar", "--shared-grammar"],
        ["--shared-grammar", "--grammar-combinations", "1000001"],
        ["--shared-grammar", "--memory-mib", "2047"],
    ):
        invoke([*basic, *options], case, 2)
        require(not out.exists(), options)


def exercise(binary, root):
    for copies in (1, 4):
        case = root / str(copies)
        case.mkdir()
        source, donor, ref, leaves = instance(case, copies)
        prior = baseline(binary, case, source, donor, copies)
        old = shapes(donor)
        result, records, saved = run(
            binary, source, case / "shared", "--donor", donor, rounds=2
        )
        target = 6 * copies
        require(result["lower_bound"] == result["upper_bound"] == target, result)
        require(result["best_checked"]["TOTAL"] == target, result)
        bootstrap, admitted, *_ = [e for e in records if e["event"] == "commit"]
        require(
            bootstrap["reason"] == "bootstrap" and admitted["reason"] == "donor",
            records,
        )
        require(admitted["generation"] > bootstrap["generation"], records)
        chart(
            case / "shared" / bootstrap["snapshot"],
            ref,
            leaves,
            shapes(source),
            7 * copies,
        )
        merged = case / "shared" / admitted["snapshot"]
        chart(merged, ref, leaves, old, 7 * copies)
        trace = json.loads((merged / "trace.jsonl").read_text().splitlines()[0])
        require(trace["unknown_dags"] == 1, trace)
        new = chart(saved, ref, leaves, old, target) - old
        require(any(frozenset("ab") in clades(t) for t in new), new)
        if copies == 1:
            invalid_options(binary, source, case)
            # Even without a search round or a named request, recover a
            # concrete tree from the reverified score-only receipt.
            resumed, events, receipt = run(
                binary, source, case / "prior", "--prior", prior, "--unguided"
            )
            proofs = [e for e in events if e["event"] == "proof"]
            require(proofs[0]["verified"] and proofs[0]["reason"] == "prior", proofs)
            require(resumed["best_checked"]["TOTAL"] == 6, resumed)
            chart(receipt, ref, leaves, shapes(source), 6)
            require(
                any(
                    e["event"] == "recovery" and e["target"] == 6 and e["recovered"]
                    for e in events
                ),
                events,
            )
            capped, blocked, limited = run(
                binary,
                source,
                case / "recovery-cap",
                "--recovery-work",
                "1",
                "--unguided",
            )
            require(capped["lower_bound"] == capped["upper_bound"] == 6, capped)
            require(capped["best_checked"]["TOTAL"] == 7, capped)
            require(capped["witness_gap"] == 1, capped)
            require(
                not any(e["event"] == "recovery" and e["recovered"] for e in blocked),
                blocked,
            )
            chart(limited, ref, leaves, shapes(source), 7)
            interrupted(binary, case, source, donor, ref, leaves, saved)
        else:
            request_and_admission(
                binary, case, source, donor, ref, leaves, old, records
            )
            # A bounded search slice must retain prior physical choices and
            # resume at the next unpaid producer, even without named proposals.
            slices, jobs, last = run(
                binary,
                source,
                case / "slices",
                "--donor",
                donor,
                "--slice-jobs",
                "1",
                "--unguided",
                rounds=2,
                status="bounded",
            )
            require(slices["searches"] == 2, slices)
            require(not any(e["event"] == "request" for e in jobs), jobs)
            cursors = []
            for step in range(2):
                folder = case / "slices" / f"search-{step:06}"
                rows = [
                    json.loads(line)
                    for line in (folder / "LEDGER.jsonl").read_text().splitlines()
                ]
                (snap,) = [e for e in rows if e["event"] == "plateau-snapshot"]
                cursors.append(snap["menu_cursor"])
                chart(folder, ref, leaves, old, 28)
            require(cursors[0] < cursors[1], cursors)
            require(last.name == "search-000001", last)
            # One request unit cannot authorize an exclusion or a new right.
            capped, attempts, first = run(
                binary,
                source,
                case / "limited",
                "--donor",
                donor,
                "--request-work",
                "1",
                "--slice-jobs",
                "1",
                rounds=1,
                status="bounded",
            )
            (attempt,) = [r for r in attempts if r["event"] == "request"]
            require(
                attempt["work"] <= 1
                and not attempt["verified"]
                and attempt["status"] == "resource_limit",
                attempt,
            )
            require((capped["lower_bound"], capped["upper_bound"]) == (24, 28), capped)
            require(chart(first, ref, leaves, old, 28) == old, capped)
            # An independently checked new donor changes the committed language.
            improved, _, second = run(
                binary,
                source,
                case / "added",
                "--grammar-snapshot",
                first,
                "--donor",
                saved / "witness.pb",
            )
            require(improved["best_checked"]["TOTAL"] == 24, improved)
            chart(second, ref, leaves, old, 24)
    print("Joint grammar enumeration, persistence, recovery and replay passed")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        exercise(args.binary.resolve(strict=True), Path(tmp).resolve())


if __name__ == "__main__":
    main()
