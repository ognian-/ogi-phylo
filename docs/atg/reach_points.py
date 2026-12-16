"""Reproduce the native d1 modular separation comparisons."""

import argparse
import subprocess
import tempfile
from fractions import Fraction
from pathlib import Path
from time import monotonic

import resume_points as rounded
from construct_records import history, inputs, require, sha
from construct_records_run import CAPS, GROUPS, WIDTH, parse


def trials(study, full_basis=False):
    out = study / "points"
    previous = study.parent / "atg-resume.GAZBbePV" / "points"
    joint = previous / "joint/bank.txt"
    merged = previous / "merged/bank.txt"
    warm = out / "joint/warm.txt"
    basis = out / "joint/basis.txt"
    if full_basis:
        for limit in (16, 200):
            yield f"joint-highs{limit}", joint, out / "joint/highs.txt", 2, limit
        return
    yield "joint-control", joint, warm, 0, 0
    for limit in (1, 16, 200):
        yield f"joint-w{limit}", joint, warm, 2, limit
    yield "joint-b16", joint, basis, 2, 16
    yield "merged-b32", merged, study / "counter/basis.txt", 2, 32
    yield "merged-p32w", merged, study / "counter/warm.txt", 0, 32
    for choice in (20, 58):
        bank = (
            study.parent
            / f"atg-shift.vh99z6DD/points/release/choice{choice}.learned.5.all/bank.txt"
        )
        yield f"old{choice}", bank, None, 4, 16


def verify_extension(before, path, report):
    def sections(p):
        header, *body = p.read_bytes().splitlines()
        tag, sites, cols, base, n, k = header.split()
        n, k = int(n), int(k)
        require(tag == b"BANK1" and len(body) == 2 * (n + k), "schema")
        return (
            (sites, cols, base),
            body[:n],
            body[n : n + k],
            body[n + k : n + n + k],
            body[n + n + k :],
        )

    head, p, c, keys, cuts = sections(before)
    head2, q, d, names, recipes = sections(path)
    require(
        head == head2
        and q[: len(p)] == p
        and names[: len(keys)] == keys
        and d[: len(c)] == c
        and recipes[: len(cuts)] == cuts,
        "changed prefix",
    )
    added = len(recipes) - len(cuts)
    require(
        added == report.get("mod_added", 0)
        and len(q) == len(p) + report.get("separated_kept", 0),
        "bank growth",
    )
    if added:
        image = rounded.banks.load(path)
        total = 0
        for offset, recipe in enumerate(recipes[len(cuts) :]):
            tag, *words = recipe.split()
            divisor, n, *rest = map(int, words)
            terms = tuple(rounded.banks.pairs(rest, n))
            require(
                tag == b"K"
                and divisor in (2, 3, 5, 7)
                and 1 <= n <= 48
                and all(0 <= i < len(p) for i, _ in terms),
                "ingredients",
            )
            row = rounded.combine(image, divisor, terms)
            require(
                row == rounded.extract(image, len(q) + len(c) + offset), "cut mismatch"
            )
            total += n
        require(total == report["mod_terms"], "term count")
    return added


def trial(args, spec, name, bank, warm, passes, limit):
    previous = args.study.parent / "atg-resume.GAZBbePV/points/endorse"
    folder = args.out / name
    source = folder / "source.pb"
    records = previous / "prior.txt"
    hints = previous / "point.txt"
    cmd = [
        "joint",
        "--widen-counter",
        "source.pb",
        str(records),
        "proof.txt",
        *map(str, (WIDTH, GROUPS, 0, *CAPS)),
        "--bank-out",
        "bank.txt",
        "--bank-in",
        str(bank),
    ]
    if warm:
        cmd += ["--warm", str(warm)]
    if passes:
        cmd += ["--modular", str(passes), str(limit)]
    elif limit:
        cmd += ["--separate-projections", "1", str(limit)]
    cmd += ["--converge", "--points", str(hints)]
    if not args.check:
        folder.mkdir(parents=True)
        source.write_bytes((previous / "source.pb").read_bytes())
        begin = monotonic()
        result = subprocess.run(
            [args.binary, *cmd],
            cwd=folder,
            timeout=560,
            capture_output=True,
            check=False,
        )
        (folder / "elapsed").write_text(str(monotonic() - begin))
        (folder / "stdout").write_bytes(result.stdout)
        (folder / "stderr").write_bytes(result.stderr)
        require(result.returncode == 0, result)
    require(not (folder / "stderr").read_bytes(), "native diagnostics")
    require(
        sha(source.read_bytes()) == spec["lower_source_file_sha256"]
        and sha(records.read_bytes()) == spec["lower_proof_sha256"],
        "wrong original source",
    )
    v = parse(folder, spec, "start")
    require(
        v["status"] == "verified"
        and v["point_live"] == int(name.startswith("old"))
        and v["rounds"] == 0,
        v,
    )
    if passes:
        require(
            v["mod_passes"] == passes
            and v["mod_limit"] == limit
            and 0 < v["mod_attempts"] <= passes
            and v["mod_added"] <= passes * limit,
            v,
        )
        require(
            v["mod_added"] <= v["mod_candidates"] <= v["mod_priced"]
            and v["solves"] <= passes + 1,
            v,
        )
    if warm:
        require(v["warm_used"] and v["warm_basis"] == int(warm.name != "warm.txt"), v)
    added = verify_extension(bank, folder / "bank.txt", v)
    lower = v["lower"]
    if v["published"]:
        proof = folder / "proof.txt"
        with tempfile.TemporaryDirectory() as td:
            out = Path(td)
            (out / "logs").mkdir()
            checked = history.verify(
                args.out,
                args.binary,
                out,
                spec,
                name,
                sha(source.read_bytes()),
                sha(proof.read_bytes()),
            )
        require(checked["lower"] == lower, "native replay")
    return [
        name,
        v["solves"],
        v["converged"],
        v.get("mod_candidates", 0),
        added,
        v.get("mod_terms", 0),
        str(Fraction(v["pack_n"], v["pack_d"])),
        str(Fraction(v["pack_extra"], v["pack_d"])),
        lower,
        max(11015, lower),
        v["work"],
        v["peak_bytes"],
        sha((folder / "bank.txt").read_bytes()),
    ]


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--full-basis", action="store_true")
    args = cli.parse_args()
    args.study = args.study.resolve()
    args.binary = args.binary.resolve()
    args.out = args.out.resolve()
    spec = next(s for s in inputs(args.study.parent) if s["case"] == "d1")
    rows = [trial(args, spec, *case) for case in trials(args.study, args.full_basis)]
    print(
        "case solves converged candidates added terms charge extra lower standing work peak_bytes sha256"
    )
    for row in rows:
        print(*row)
