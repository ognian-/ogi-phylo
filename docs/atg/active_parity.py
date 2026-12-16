"""Reproduce the d10 active bank, integer witnesses and projection receipts.

Numerical LP or MILP outcomes never confer a bound. Every reported receipt
passes both the existing arithmetic audit and native replay.
"""

import argparse
import re
import subprocess
from pathlib import Path
from time import monotonic

import construct_records_bank as banks
import memory_parity_exchange as p
import memory_parity_merge as wire
import numpy as np
import reach_records as rr
from scipy.optimize._highspy._core import _Highs


def args(description):
    cli = argparse.ArgumentParser(description=description)
    cli.add_argument("work", type=Path)
    cli.add_argument("results", type=Path)
    cli.add_argument("binary", type=Path)
    return cli


def inputs(results):
    return results / "atg-shift.vh99z6DD/records/d10/inputs"


def memory(results):
    return results / "atg-memory.Vqv2L2c4"


def model(b):
    h = _Highs()
    for k, v in (
        ("threads", 1),
        ("time_limit", 45.0),
        ("output_flag", False),
        ("presolve", "off"),
    ):
        h.setOptionValue(k, v)
    n = b.columns
    h.addCols(
        n,
        (np.arange(n) < b.sites).astype(float),
        np.zeros(n),
        np.full(n, np.inf),
        0,
        [],
        [],
        [],
    )
    return h


def add(h, A, B):
    h.addRows(
        A.shape[0], B, np.full(len(B), np.inf), A.nnz, A.indptr, A.indices, A.data
    )


def solve(h, b):
    h.run()
    wire.require(int(h.getModelStatus()) == 7, str(h.getModelStatus()))
    sol = h.getSolution()
    x, y = np.array(sol.col_value), np.array(sol.row_dual)
    return b.base + sum(x[: b.sites]), x, y


def initial(archive, current):
    _, p0, c0 = wire.parse(current)
    first = int(archive.open("rb").readline().split()[4])
    return np.r_[np.arange(len(p0)), first + np.arange(len(c0))]


def selected(out, src, active, required):
    """Retain the inherited prefix plus dependency closure of positive prices."""
    h, prefix, known = wire.parse(required)
    h2, pr, c = wire.parse(src)
    wire.require(
        h == h2 and prefix == pr[: len(prefix)] and known == c[: len(known)],
        "foreign prefix",
    )
    keep = set(range(len(prefix)))
    extra = []
    for i in sorted(set(active)):
        if i < len(pr):
            keep.add(i)
        elif i >= len(pr) + len(known):
            row, r = c[i - len(pr)]
            keep.update(map(int, r.split()[3::2]))
            extra.append((row, r))
    order = {i: j for j, i in enumerate(sorted(keep))}
    known.extend((row, wire.remap(r, order)) for row, r in extra)
    out.write_bytes(p.encode(h, [pr[i] for i in order], known))


def restore(bank, A, B, active, h=None, trace=False):
    """Separate against all dormant rows, retaining a warm working model."""
    t = monotonic()
    if h is None:
        h = model(bank)
        add(h, A[active], B[active])
    for step in range(100):
        v, x, y = solve(h, bank)
        residual = B - A @ x
        ids = np.flatnonzero(residual > 1e-6)
        if trace or not len(ids):
            print(
                step,
                "score",
                v,
                "active",
                len(active),
                "support",
                sum(y > 1e-9),
                "violated",
                len(ids),
                "largest",
                residual.max(),
                round(monotonic() - t, 2),
                flush=True,
            )
        if not len(ids):
            return v, x, y, active
        sample = ids[np.argsort(-residual[ids], kind="stable")[:256]]
        add(h, A[sample], B[sample])
        active = np.r_[active, sample]
    raise RuntimeError("restoration iteration cap")


def compact(a, paths, name, fit, out):
    q = a.work
    archive = q / name
    archive.write_bytes(wire.merge(paths))
    b = banks.load(archive)
    active = initial(archive, paths[0])
    init = banks.load(paths[0])
    wire.require(
        (b.rows[active] - init.rows).nnz == 0
        and np.array_equal(b.rhs[active], init.rhs),
        "foreign start",
    )
    _, x, y, active = restore(b, b.rows, b.rhs, active, trace=True)
    np.savez(q / fit, x=x, y=y, active=active)
    selected(
        q / out,
        archive,
        active[y > 1e-9],
        inputs(a.results).parent / "expanded/bank.txt",
    )


def challenge(a):
    q = a.work
    m = memory(a.results) / "parity"
    b = banks.load(q / "archive.bank")
    for tag, file in [("actual", "d10-advance/bank.txt"), ("compact", "ten.selected")]:
        bank = banks.load(m / file)
        wire.require(bank.labels == b.labels and bank.sites == b.sites, "column order")
        x, st = banks.feasibility(bank, banks.groups(bank), 610, seconds=12)
        print(tag, st, "survival", x is not None, flush=True)
        if x is None:
            continue
        wire.require(bank.verify(x[None, :])[0] == 610, "objective")
        (q / f"{tag}-610.point").write_bytes(banks.wire(x[None, :]))
        slack = b.evaluate(x[None, :])[:, 0]
        print(tag, "missed", (slack < 0).sum(), "worst", slack.min(), flush=True)
    active = np.load(q / "last.npz")["active"]
    for step in range(10):
        bank = banks.Bank(b.sites, b.base, b.rows[active], b.rhs[active], b.labels)
        x, status = banks.feasibility(bank, banks.groups(bank), 610, seconds=28)
        print(step, len(active), status, "survival", x is not None, flush=True)
        if x is None:
            break
        slack = b.evaluate(x[None, :])[:, 0]
        (q / f"regenerate-{step}-610.point").write_bytes(banks.wire(x[None, :]))
        np.save(q / f"regenerate-{step}-610.npy", active)
        if min(slack) >= 0:
            break
        ids = np.flatnonzero(slack < 0)
        active = np.r_[active, ids[np.argsort(slack[ids], kind="stable")[:128]]]


def publish(a, dest, archive, cost, indices, weights, extras=None):
    """Encode paid projections as ordinary weighted claims and replay the proof."""
    q = a.work
    source = inputs(a.results)
    binary = a.binary.resolve()
    h, prs, k = wire.parse(archive)
    if extras:
        for sites, debit in extras:
            rec = rr.record(dict.fromkeys(sites, 1), debit).encode()
            # Virtual rows are held after the original cuts in the LP. Insert in the bank and remap.
            prs.append((rec, b"P 5 " + str(debit).encode()))
        last = len(cost) - len(extras)
        first = last - len(k)
        wire.require(len(prs) == first + len(extras), "bad extra row extent")
        indices = np.where(
            indices < first,
            indices,
            np.where(indices < last, indices + len(extras), indices - len(k)),
        )
        cost = np.r_[cost[:first], cost[last:], cost[first:last]]
    folder = q / dest
    folder.mkdir(exist_ok=False)
    selected = {
        int(i): float(y) for i, y in zip(indices, weights, strict=True) if y > 1.0e-10
    }
    nb = len(prs)
    aid = {i for i in selected if i < nb}
    cuts = []
    for i in sorted(selected):
        if i < nb:
            continue
        row, recipe = k[i - nb]
        _, d, n, *terms = recipe.split()
        ids = list(map(int, terms[::2]))
        aid.update(ids)
        cuts.append(i)
        rhs = -(
            -sum(int(cost[j]) * int(v) for j, v in zip(ids, terms[1::2], strict=True))
            // int(d)
        )
        wire.require(rhs >= int(cost[i]), "weakened cut")
        cost[i] = rhs
    order = {i: j for j, i in enumerate(sorted(aid))}
    raw = (source / "prior.txt").read_text()
    n = int(re.search(r" weight_rows=(\d+) ", raw).group(1))
    updates = {}
    rows = []
    for i in order:
        r, t = prs[i]
        if t.startswith(b"P 5 "):
            sites = tuple(map(int, r.split()[4::2]))
            debit = int(cost[i])
            wire.require(debit >= int(r.split()[1]), "weakened projection")
            if sites in updates:
                raise ValueError(("alias", sites))
            index = n + len(updates)
            updates[sites] = debit
            r = rr.record(dict.fromkeys(sites, 1), debit).encode()
            t = f"P 0 {index} 0".encode()
        else:
            wire.require(int(cost[i]) == int(r.split()[1]), "changed inherited cost")
        rows.append((r, t))
    rest = []
    for i in cuts:
        row, recipe = k[i - nb]
        row = b" ".join([b"R", str(int(cost[i])).encode(), *row.split()[2:]])
        rest.append((row, wire.remap(recipe, order)))
    bank = folder / "bank.txt"
    bank.write_bytes(p.encode(h, rows, rest))
    y = np.array([selected.get(i, 0.0) for i in [*order, *cuts]])
    aug = rr.attach_weights(raw, updates, n)
    obj = rr.clipped(bank, banks.load(bank), y)
    (folder / "solution.json").write_bytes(rr.encode(obj))
    print(
        "charge",
        obj["total"],
        obj["endpoint"],
        len(rows),
        len(rest),
        len(updates),
        flush=True,
    )
    prior = rr.native_hybrid.attach(aug, obj)
    (folder / "proof.txt").write_text(prior)
    (folder / "source.pb").write_bytes((source / "source.pb").read_bytes())
    (folder / "verify.l3").write_text(
        'load(S,"source.pb");\ntopology_verify(S,"proof.txt",120000000000,4294967296,480000);\n'
    )
    z = subprocess.run(
        [binary, "--script-mode", "submission", "--script", "verify.l3"],
        check=False,
        cwd=folder,
        text=True,
        capture_output=True,
        timeout=500,
    )
    (folder / "verify.log").write_text(z.stdout + z.stderr)
    print(z.stdout[-380:], z.stderr[-280:], flush=True)
    z.check_returncode()
    wire.require(
        "status=verified" in z.stdout.split() and "accepted=1" in z.stdout.split(),
        "native replay failed",
    )
    wire.require(
        f"lower_bound={obj['endpoint']}" in z.stdout.split(), "wrong native endpoint"
    )
    audit = rr.response_proof.audit(folder / "source.pb", folder / "proof.txt")
    wire.require(audit["lower"] == obj["endpoint"], "audit failed")


def trial(a, folder, bank, options):
    src = inputs(a.results).resolve()
    out = a.work / folder
    out.mkdir()
    (out / "source.pb").write_bytes((src / "source.pb").read_bytes())
    command = [
        a.binary.resolve(),
        "joint",
        "--widen-counter",
        "source.pb",
        src / "prior.txt",
        "proof.txt",
        "16",
        "24000",
        "0",
        "120000000000",
        "4294967296",
        "480000",
        "--bank-out",
        "bank.txt",
        "--bank-in",
        (a.work / bank).resolve(),
        *options.split(),
        "--converge",
        "--points",
        src / "points.txt",
    ]
    z = subprocess.run(
        command, check=False, cwd=out, capture_output=True, text=True, timeout=500
    )
    (out / "stdout").write_text(z.stdout)
    (out / "stderr").write_text(z.stderr)
    z.check_returncode()
    wire.require("status=verified" in z.stdout.split(), "trial replay failed")


if __name__ == "__main__":
    cli = args(__doc__)
    cli.add_argument(
        "stage", choices=["compact", "challenge", "trials", "merge", "stir"]
    )
    a = cli.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    m = memory(a.results)
    u = m / "parity"
    if a.stage == "compact":
        paths = [
            u / "d10-advance/bank.txt",
            m / "exchange/repeat/d10/bank.txt",
            m / "exchange/advance/d10/bank.txt",
            u / "ten.all",
            u / "ten.bank",
            m / "growth/baseline/d10/bank.txt",
        ]
        compact(a, paths, "archive.bank", "last.npz", "seed.bank")
    elif a.stage == "challenge":
        challenge(a)
    elif a.stage == "trials":
        trial(
            a,
            "seed",
            "seed.bank",
            "--modular 4 24 --parity 4 16 --growth 6 16 180 317 --exchange-growth 4 1600 --carry --devex --pivots 65536",
        )
        trial(
            a,
            "wider",
            "seed.bank",
            "--modular 8 96 --parity 6 24 --separate-projections 6 96 --growth 10 16 180 777 --exchange-growth 8 4096 --carry --devex --pivots 65536",
        )
    elif a.stage == "merge":
        compact(
            a,
            [a.work / n for n in ("wider/bank.txt", "archive.bank", "seed/bank.txt")],
            "step1.bank",
            "step1.npz",
            "step1.mini",
        )
    else:
        trial(
            a,
            "stir",
            "step1.mini",
            "--modular 8 72 --parity 6 24 --separate-projections 6 96 --growth 10 30 180 1277 --exchange-growth 8 2048 --carry --devex --pivots 65536",
        )
