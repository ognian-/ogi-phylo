"""Small supplemental count-only partition pilots on archived literal witnesses."""

import argparse
import json
import subprocess
import sys
import time
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tests/topology_certify"))
from replay import native, parse_tree


def features(witness):
    graph = native(witness)
    obs, _, _, total, _ = parse_tree(graph, literal=True)
    costs = Counter(p for *_, mutations in graph.edges for p, _ in mutations)
    assert total == sum(costs.values())
    cols = defaultdict(Counter)
    n = len(obs) + 1
    for i, row in enumerate(obs.values()):
        for p, mask in row:
            cols[p][mask] |= 1 << i
    full = (1 << n) - 1
    parts = {p: (*col.values(), full ^ sum(col.values())) for p, col in cols.items()}
    keys = {
        p: (len(states) - 1 - costs[p], max(state.bit_count() for state in states), p)
        for p, states in parts.items()
    }
    return total, full, parts, keys


def plan(data, k, width, all_sites=False):
    if k <= 0 or not 2 <= width <= 32:
        raise ValueError("use a positive shortlist and width 2..32")
    _, full, parts, keys = data
    active = {
        p: None for p in sorted(keys, key=keys.get) if all_sites or keys[p][0] < 0
    }
    out = ["topology_certify_plan 1"]
    while active:
        block = []
        groups = [full]
        while active and len(block) < width:
            best, candidate = -1, None
            for index, p in enumerate(active):
                if index == k:
                    break
                pieces = [
                    cell
                    for state in parts[p]
                    for group in groups
                    if (cell := group & state)
                ]
                gain = len(pieces) - len(groups) - len(parts[p]) + 1
                if gain > best:
                    best, candidate = gain, (p, pieces)
            if candidate is None:
                break
            p, groups = candidate
            del active[p]
            block.append(p)
        if len(block) > 1:
            out.append(
                "count_block " + str(len(block)) + " " + " ".join(map(str, block))
            )
    return "\n".join(out) + "\n"


def fields(path, key):
    with path.open() as f:
        line = next(s for s in f if s.startswith(key + " S "))
    return dict(word.split("=", 1) for word in line.split() if "=" in word)


def run(job):
    (
        path,
        exe,
        producer,
        src,
        witness,
        spec,
        limit,
        verify_cap,
        initial,
        upper,
        check,
    ) = job
    path.mkdir(parents=True, exist_ok=True)
    load = f'load(S,"{src}");\nload(W,"{witness}");\n'

    def invoke(phase, command, output):
        script = path / f"{phase}.l3"
        if check:
            assert script.read_text() == load + command + ";\n"
            return
        script.write_text(load + command + ";\n")
        args = [
            str(producer if spec and phase == "certify" else exe),
            "--script-mode",
            "submission",
            "--script",
            f"{phase}.l3",
        ]
        with (path / output).open("w") as out, (path / f"{phase}.err").open("w") as err:
            subprocess.run(
                args, cwd=path, check=True, stdout=out, stderr=err, timeout=90
            )

    suffix = ""
    if spec:
        if check:
            assert (path / "plan.txt").read_text() == spec
        else:
            (path / "plan.txt").write_text(spec)
        suffix = ',"plan.txt"'
    invoke(
        "certify",
        f"topology_certify(S,W,{limit},1073741824,30000{suffix})",
        "proof.txt",
    )
    cert = fields(path / "proof.txt", "topology_certify")
    invoke(
        "verify",
        f'topology_verify(S,W,"proof.txt",{verify_cap},1073741824,30000)',
        "verify.txt",
    )
    verify = fields(path / "verify.txt", "topology_verify")
    lower = int(cert.get("lower_bound", 0))
    assert cert["observations_sha256"] == initial["observations_sha256"]
    assert cert["reference_sha256"] == initial["reference_sha256"]
    assert int(cert["upper_bound"]) == upper
    assert int(cert["work"]) <= limit and int(verify["work"]) <= verify_cap
    success = verify["status"] == "verified"
    if success:
        assert verify["upper_available"] == verify["lower_available"] == "1"
        assert int(verify["lower_bound"]) == lower
        assert int(verify["upper_bound"]) == upper
    verified = lower if success else None
    r = {
        "case": path.parent.name,
        "method": path.name,
        "initial": initial["lower_bound"],
        "upper": upper,
        "lower": lower,
        "verified": verified,
        "gain": max(0, (verified or 0) - initial["lower_bound"]),
        "cap": limit,
        "producer": int(cert["work"]),
        "replay": int(verify["work"]),
        "status": verify["status"],
        "phase": cert.get("lower_phase", "multiblock"),
        "count": int(cert["multiblock_rows"]),
        "connector": int(cert["multiblock_connector_lower"]),
        "split": int(cert["multiblock_split_lower"]),
        "sha256": sha256((path / "proof.txt").read_bytes()).hexdigest(),
    }
    print(*list(r.values())[:-1], flush=True)
    return r


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("exe", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--private", type=Path, required=True)
    parser.add_argument("--pilot", action="store_true")
    parser.add_argument(
        "--check",
        action="store_true",
        help="Recompute plans and check the recorded replay outputs, without running Larch3.",
    )
    parser.add_argument(
        "--cases", nargs="+", default=["d7", "d8", "d4", "d9", "d6", "d2", "d10", "d5"]
    )
    parser.add_argument("--caps", nargs="+", type=int, default=[20])
    parser.add_argument("--methods", nargs="+", default=["k24w12", "ordinary"])
    parser.add_argument("--verify", type=int, default=120)
    args = parser.parse_args()
    jobs = []
    inputs = {}
    args.output.mkdir(parents=True, exist_ok=True)
    for case in args.cases:
        arm = "keep-refresh" if case == "d8" else "refresh"
        root = args.archive / (
            f"natural/pilot/{case}/run"
            if args.pilot
            else f"natural/runs/main/{case}/{arm}/run"
        )
        initial = json.loads((root / "RESULT.json").read_text())
        previous = root / initial["lower_proof"]
        receipt = fields(previous / "proof.txt", "topology_certify")
        replay = fields(previous / "verify.stdout", "topology_verify")
        assert replay["status"] == "verified"
        assert (
            int(replay["lower_bound"])
            == int(receipt["lower_bound"])
            == initial["lower_bound"]
        )
        for key in ("observations_sha256", "reference_sha256"):
            assert receipt[key] == initial[key]
        src = root / initial["grammar"]["snapshot"] / "source.pb"
        witness = root / "witness.pb"
        data = features(witness)
        inputs[case] = {
            "source": sha256(src.read_bytes()).hexdigest(),
            "witness": sha256(witness.read_bytes()).hexdigest(),
            "sec": {},
        }
        for method in args.methods:
            t = time.process_time()
            spec = None
            if method != "ordinary":
                k, width = map(int, method.rstrip("a")[1:].split("w"))
                spec = plan(data, k, width, method.endswith("a"))
            inputs[case]["sec"][method] = time.process_time() - t
            for cap in args.caps:
                dest = args.output / case / f"{method}-{cap}"
                jobs.append(
                    (
                        dest,
                        args.exe,
                        args.private,
                        src,
                        witness,
                        spec,
                        cap * 1000000,
                        args.verify * 1000000,
                        initial,
                        data[0],
                        args.check,
                    )
                )
    inputs["exe"] = sha256(args.exe.read_bytes()).hexdigest()
    inputs["private"] = sha256(args.private.read_bytes()).hexdigest()
    inputs["argv"] = sys.argv
    manifest = args.output / "inputs.json"
    if args.check:
        old = json.loads(manifest.read_text())
        for tag in ("exe", "private"):
            assert old[tag] == inputs[tag]
        for case in args.cases:
            for key in ("source", "witness"):
                assert old[case][key] == inputs[case][key]
    else:
        manifest.write_text(json.dumps(inputs, indent=2) + "\n")
    with ThreadPoolExecutor(max_workers=2) as pool:
        results = list(pool.map(run, jobs))
    target = args.output / "results.json"
    if args.check:
        assert results == json.loads(target.read_text())
    else:
        target.write_text(json.dumps(results, indent=2) + "\n")


if __name__ == "__main__":
    main()
