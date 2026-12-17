"""Fresh v2 bank elimination, independent replay, caps and negative controls."""

import json
import random
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

from joint_cli import invoke, replay
from repl import require
from shell_replay import verify
from window_cli import events, fixture


def source(root, name, n, letters, length):
    rng = random.Random(0)

    def shape(i, j):
        if j == i + 1:
            return chr(97 + i)
        mid = (i + j) // 2
        return shape(i, mid), shape(mid, j)

    def word():
        return bytes(rng.choice(letters) for _ in range(length))

    data = (shape(0, n), word(), [word() for _ in range(n)])
    return fixture(root, name, data)[0]


def run(exe, root):
    binary = source(root, "binary", 25, b"AC", 81)
    multi = source(root, "multi", 9, b"ACGT", 48)
    compact = "--compact-proofs"

    def trial(tag, src, *options, valid=True, rounds=0):
        out = root / tag
        command = [
            exe,
            "joint",
            "--source",
            src,
            "--out",
            out,
            "--rounds",
            str(rounds),
            "--proof-candidates",
            "0",
            *options,
        ]
        invoke(command, root, 3 if valid else 2)
        if not valid:
            require(not out.exists(), tag)
            return
        summary = json.loads((out / "RESULT.json").read_text())
        replay(exe, out, summary)
        rows = [e for e in events(out) if e["event"] == "proof"]
        require(
            rows
            and summary["settings"].get("compact_proofs", False)
            == (compact in options),
            tag,
        )
        return out, rows, summary

    shared = "--shared-grammar"
    trial("unshared", binary, compact, valid=False)
    trial("repeat", binary, shared, compact, compact, valid=False)
    trial("collide", binary, shared, compact, "--proof-compact", valid=False)

    def final(tag, src, plan, *options):
        out, rows, summary = trial(
            tag,
            src,
            shared,
            "--unguided",
            "--online-work",
            "64000000",
            "--online-release",
            "--final-proofs",
            plan,
            *options,
        )
        require(summary["online_used"] <= summary["online_work"] == 64000000, tag)
        require(sum(r["work"] for r in rows) == summary["fresh_proof_work"], tag)
        require(
            sum(r["verify_work"] for r in rows) == summary["fresh_verify_work"], tag
        )
        return out, rows

    def header(folder):
        with (folder / "proof.txt").open() as stream:
            return dict(k.split("=", 1) for k in stream.readline().split()[2:])

    # The full receipt already exceeds the first verification ceiling.
    # A fresh second attempt at one work unit must remain unresolved.
    plan = "1500000/1000000,1500000/1"
    old, full = final("original", binary, plan)
    new, rows = final("limited", binary, plan, compact)
    require(not any(r["verified"] or "compact_status" in r for r in full), full)
    require([r["verified"] for r in rows] == [True, False], rows)
    require(rows[1]["verify_work"] <= 1 and rows[1]["lower_bound"] is None, rows)
    for r, f in zip(rows, full, strict=True):
        require(r["compact_status"] == "compact" and r["work"] == f["work"], r)
        a, b = header(old / r["dir"]), header(new / r["dir"])
        require(a["lower_phase"] == b["lower_phase"] == "blocks", a)
        for key in (
            "lower_bound",
            "upper_bound",
            "actual_ua",
            "source_pin_available",
            "witness_sha256",
            "observations_sha256",
            "reference_sha256",
        ):
            require(a[key] == b[key], key)
        for bank, count in (
            ("blocks", "structural_rows"),
            ("clauses", "structural_clause_rows"),
            ("weights", "weight_rows"),
            ("cutoffs", "reprice_rows"),
        ):
            require(
                int(a[count]) == r["omitted_" + bank] > 0 and b[count] == "0", count
            )

    # The advice still uses the original structural solution. The compact
    # proof is independently checked even when it omits that structure.
    guide = [
        shared,
        "--slice-jobs",
        "1",
        "--paths-after",
        "0",
        "--path-work",
        "10000",
        "--search-seconds",
        "16",
        "--proof-work",
        "1500000",
        "--verify-work",
        "100000000",
    ]
    _, a, _ = trial("guided", binary, *guide, rounds=1)
    _, b, _ = trial("guided-compact", binary, *guide, compact, rounds=1)
    require(
        a[0]["guide_method"] == "structure" and b[0]["compact_status"] == "compact",
        (a, b),
    )
    for key in (
        "guide_method",
        "guide_work",
        "positive_sites",
        "groups",
        "lower_bound",
        "upper_bound",
    ):
        require(a[0][key] == b[0][key], key)

    # Cheap independent floor, then an ineligible refinement claim.
    another, pair = final("cheap", multi, "128000/1000000,3000000/5000000", compact)
    require([r["compact_status"] for r in pair] == ["compact", "full"], pair)
    require(all(r["verified"] for r in pair), pair)
    require(header(another / pair[0]["dir"])["lower_phase"] == "cheap", pair)
    require(header(another / pair[1]["dir"])["refinement_rows"] == "1", pair)

    # A prior belongs to another production cycle. Even an eligible prior
    # must be copied verbatim, without a new claim of compaction.
    owner = old / full[0]["dir"]
    imported, prior, _ = trial(
        "import",
        binary,
        shared,
        compact,
        "--unguided",
        "--prior",
        owner,
        "--proof-work",
        "128000",
        "--verify-work",
        "100000000",
    )
    require(prior[0]["compact_status"] == "prior" and prior[0]["verified"], prior)
    require(
        (imported / prior[0]["dir"] / "proof.txt").read_bytes()
        == (owner / "proof.txt").read_bytes(),
        "prior",
    )

    # Projecting a dependency does not confer any privilege on the header.
    folder = new / rows[0]["dir"]
    text = (folder / "proof.txt").read_text()
    verify(exe, folder, proof="proof.txt", name="clean", witness=True)
    choice = next(
        line
        for line in text.splitlines(True)
        if line.startswith("topology_certify_block ")
    )
    for bad in (
        text.replace(choice, "", 1),
        text.replace("weight_rows=0 ", "weight_rows=1 ", 1),
    ):
        require(bad != text, "missing mutation")
        (folder / "mutated.txt").write_text(bad)
        verify(
            exe,
            folder,
            proof="mutated.txt",
            name="mutated",
            witness=True,
            status="invalid",
        )

    ledger = new / "LEDGER.jsonl"
    original = ledger.read_bytes()
    for change in (
        {"compact_status": "full"},
        {"omitted_structural_lower": rows[0]["lower_bound"]},
        {"omitted_cutoffs": -1},
        {"compact_proofs": 1},
    ):
        log = events(new)
        next(e for e in log if e["event"] == "proof").update(change)
        ledger.write_text("".join(json.dumps(e) + "\n" for e in log))
        replay(exe, new, None)
        ledger.write_bytes(original)


if __name__ == "__main__":
    with TemporaryDirectory() as tmp:
        run(Path(sys.argv[1]).resolve(), Path(tmp))
