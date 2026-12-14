"""Fresh-process joint interval and untrusted run-directory controls."""

import json
import subprocess
import sys
import tempfile
from hashlib import sha256
from pathlib import Path

from shell_replay import invoke, load_fixture, receipt, require

TOOL = Path(__file__).resolve().parents[2] / "tools/larch3_joint_replay.py"


def exercise(binary, owner):
    leaves = {"a": b"AA", "b": b"AC", "c": b"CA", "d": b"CC"}
    star = load_fixture(
        owner / "source.pb", b"AA", leaves, [tuple(leaves)]
    ).read_bytes()
    split = load_fixture(
        owner / "best.pb", b"AA", leaves, [(("a", "b"), ("c", "d"))]
    ).read_bytes()
    other = {**leaves, "x": leaves["a"]}
    del other["a"]
    foreign = load_fixture(
        owner / "other.pb", b"AA", other, [(("x", "b"), ("c", "d"))]
    ).read_bytes()

    def produce(index, source, work, witness=False):
        name = f"proof-{index:06d}"
        path = owner / name
        path.mkdir()
        (path / "source.pb").write_bytes(source)
        args = "S"
        if witness:
            (path / "witness.pb").write_bytes(split)
            args = "S,W"
        output, _ = invoke(
            binary,
            path,
            "produce",
            f"topology_certify({args},{work},67108864,5000)",
            witness=witness,
        )
        h, _ = receipt(output)
        (path / "proof.txt").write_text(output)
        (path / "verify.l3").write_text("invalid stored script, never execute\n")
        return h, {
            "event": "proof",
            "dir": name,
            "verified": True,
            "lower_bound": h["lower_bound"] if h["lower_available"] else None,
            "upper_bound": h["upper_bound"] if h["upper_available"] else None,
        }

    header, low = produce(0, star, 1000)
    _, high = produce(1, star, 1040, witness=True)
    _, prior = produce(2, split, 100000)
    _, bad = produce(3, foreign, 100000)
    require((low["lower_bound"], low["upper_bound"]) == (3, None), low)
    require((high["lower_bound"], high["upper_bound"]) == (2, 3), high)
    require(prior["upper_bound"] == bad["upper_bound"] == 3, (prior, bad))

    def manifest(entries, lower, upper):
        gap = None if lower is None or upper is None else upper - lower
        result = {
            "controller": "joint",
            "status": "unresolved"
            if gap is None
            else "optimal"
            if gap == 0
            else "bounded",
            "observations_sha256": header["observations_sha256"],
            "reference_sha256": header["reference_sha256"],
            "proofs": [entry["dir"] for entry in entries],
            "lower_bound": lower,
            "upper_bound": upper,
            "gap": gap,
            "globally_optimal": gap == 0,
        }
        omitted = {
            "event": "proof",
            "dir": "proof-000004",
            "verified": False,
            "lower_bound": 99,
            "upper_bound": 99,
        }
        (owner / "RESULT.json").write_text(json.dumps(result))
        (owner / "LEDGER.jsonl").write_text(
            "".join(json.dumps(row) + "\n" for row in [*entries, omitted])
        )
        return result

    def replay(expected=None, *flags):
        argv = [
            sys.executable,
            "-B",
            str(TOOL),
            str(owner),
            "--larch3",
            str(binary),
            *flags,
        ]
        process = subprocess.run(
            argv, capture_output=True, text=True, timeout=30, check=False
        )
        if expected is None:
            require(process.returncode and not process.stdout, process)
            return
        require(not process.returncode, process.stderr)
        checked = json.loads(process.stdout)
        for key in ("lower_bound", "upper_bound", "globally_optimal", "gap", "status"):
            require(checked[key] == expected[key], checked)
        require(checked["proofs"] == len(expected["proofs"]), checked)
        require(checked["source_file_sha256"] == sha256(star).hexdigest(), checked)

    # The limits of the two incomplete proofs meet. Either alone leaves
    # the optimum open. The omitted attempt has no directory to replay.
    replay(manifest([], None, None))
    replay(manifest([low], 3, None))
    replay(manifest([high], 2, 3))
    both = manifest([low, high], 3, 3)
    both.update(lower_proof=low["dir"], upper_proof=high["dir"])
    (owner / "RESULT.json").write_text(json.dumps(both))
    replay(both)
    test_shared(binary, owner, replay, both, low, high, star, split)
    manifest([low, high], 3, 3)
    replay(None, "--work", "1")
    (owner / "RESULT.json").write_text(json.dumps(dict(both, upper_proof=low["dir"])))
    replay()
    replay(manifest([prior], 3, 3))  # Other source bytes, identical observations.
    (owner / "source.pb").write_bytes(foreign)
    replay()
    (owner / "source.pb").write_bytes(star)
    manifest([low, bad], 3, 3)
    replay()
    manifest([dict(low, lower_bound=4)], 4, None)
    replay()
    manifest([dict(low, dir="../proof-000000")], 3, None)
    replay()
    manifest([low], 3, None)
    with (owner / "LEDGER.jsonl").open("a") as out:
        print(json.dumps(high), file=out)
    replay()
    manifest([low, high], 3, 3)
    proof = owner / low["dir"] / "proof.txt"
    original = proof.read_bytes()
    proof.write_bytes(original[:-4])
    replay()
    proof.unlink()
    link_target = owner / "elsewhere.txt"
    link_target.write_bytes(original)
    proof.symlink_to(link_target)
    replay()
    proof.unlink()
    proof.write_bytes(original)
    (owner / high["dir"] / "witness.pb").write_bytes(star)
    replay()


def test_shared(binary, owner, replay, both, low, high, star, split):
    """Rehashed inconsistencies must fail even when both receipts still verify."""
    root_witness = owner / "witness.pb"
    root_witness.write_bytes(split)
    inspected = subprocess.run(
        [
            binary,
            "joint",
            "--source",
            root_witness,
            "--out",
            "profile",
            "--proof-work",
            "1",
            "--verify-work",
            "1",
            "--rounds",
            "0",
        ],
        cwd=owner,
        capture_output=True,
        timeout=30,
        check=False,
    )
    require(inspected.returncode == 3, inspected)
    profile = json.loads((owner / "profile/RESULT.json").read_text())["best_checked"]
    # The archived absolute path may be stale. Never follow it.
    best = dict(profile, path="/not/the/authority/witness.pb")

    def commit(name, generation, epoch=1, total=None, source=star):
        path = owner / name
        path.mkdir(exist_ok=True)
        amounts = (
            epoch,
            generation,
            best["TOTAL"] if total is None else total,
            best["actual_UA"],
            6,
            5,
        )
        row = dict(
            zip(("epoch", "generation", "total", "ua", "nodes", "edges"), amounts)
        )
        lines = ["LARCH3-G1 " + " ".join(map(str, amounts))]
        for member, data in (
            ("source.pb", source),
            ("witness.pb", split),
            ("trace.jsonl", b"{}\n"),
        ):
            (path / member).write_bytes(data)
            lines.append(sha256(data).hexdigest())
            row[member.split(".")[0] + "_sha256"] = lines[-1]
        body = ("\n".join(lines) + "\n").encode()
        row["commit_sha256"] = sha256(body).hexdigest()
        (path / "COMMIT.txt").write_bytes(body + row["commit_sha256"].encode() + b"\n")
        return dict(row, snapshot=name)

    def proof(base, current):
        return dict(
            base,
            reason="incumbent",
            epoch=current["epoch"],
            generation=current["generation"],
            snapshot=current["snapshot"],
        )

    def publish(first, second, result=None, latest=None, literal=best):
        state = dict(
            both,
            settings={"shared_grammar": True},
            grammar=result or second,
            best_checked=literal,
        )
        (owner / "RESULT.json").write_text(json.dumps(state))
        entries = [
            dict(first, event="commit"),
            proof(low, first),
            dict(second, event="commit"),
            latest or proof(high, second),
        ]
        (owner / "LEDGER.jsonl").write_text(
            "".join(json.dumps(row) + "\n" for row in entries)
        )
        return state

    a, b = "grammar-000000", "search-000001"
    first, second = commit(a, 2), commit(b, 3)
    replay(publish(first, second))
    publish(first, second, result=first)
    replay()
    publish(first, second, latest=proof(high, first))
    replay()
    publish(first, second, latest=high)
    replay()
    publish(first, second, result=dict(second, snapshot="../search-000001"))
    replay()
    publish(first, second, literal=dict(best, TOTAL=best["TOTAL"] + 1))
    replay()
    for fields in (
        {"generation": 1},
        {"generation": 3, "epoch": 2},
        {"generation": 3, "total": best["TOTAL"] + 1},
        {"generation": 3, "source": split},
    ):
        publish(first, commit(b, **fields))
        replay()
    second = commit(b, 3)
    publish(first, second)
    for member in ("trace.jsonl", "source.pb", "witness.pb", "COMMIT.txt"):
        path = owner / a / member
        data = path.read_bytes()
        path.write_bytes(data + b"\n")
        replay()
        path.unlink()
        path.symlink_to(owner / b / member)
        replay()
        path.unlink()
        path.write_bytes(data)
    root_witness.write_bytes(star)
    replay()
    root_witness.write_bytes(split)
    replay(both)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as directory:
        exercise(Path(sys.argv[1]).resolve(), Path(directory))
