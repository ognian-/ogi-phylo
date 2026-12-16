"""Price paid-core exchanges at a physical cover point and adverse witnesses."""

import time
from pathlib import Path

import numpy as np
from frontier_actions import digest, require
from memory_parity_exchange import Exchange, wire
from memory_spectral import Solver, rr
from scipy.optimize._highspy._core import HighsModelStatus

M = "atg-memory.Vqv2L2c4"
TEST = ("d6", "d10")
TRAIN = (*TEST, "d2", "d8")
NCORE = 288
BATCH = 48
TRIAL = 24
STEPS = 8
SEEDS = (642079, 642101, 642121)
TOLERANCE = 0.02


def inputs(root, case, held):
    m = root.parent / M
    if held:
        folder = m / "release" / ("native-" + case)
        return folder / ("4.bank" if case == "d6" else "2.bank"), folder / "source.pb"
    folder = m / "growth/main" / case
    path = {"d6": "pool.mini", "d10": "ten.mini"}.get(case)
    return (m / "parity" / path if path else folder / "bank.txt"), folder / "source.pb"


def setup(root, case, held):
    path, source = inputs(root, case, held)
    bank = rr.banks.load(path)
    seeds = wire.parse(path)[1]
    codes = rr.columns(*rr.data(source))
    pay = {
        i: tuple(map(int, r.split()[4::2]))
        for i, (r, label) in enumerate(seeds)
        if label.startswith(b"P 5 ")
    }
    require(pay and len(codes) == bank.sites, "identity")
    return bank, Exchange(codes), pay


def install(model, bank, extra):
    if not extra:
        return bank
    full = rr.extend(bank, extra)
    model.add(full.rows[len(bank.rhs) :], full.rhs[len(bank.rhs) :])
    return full


def menu(generator, paid, x, weights, rng):
    # A query is one deletion core times every admissible replacement.
    # No additions and no retained names masquerading as replacements.
    core = {}
    for i, sites in paid.items():
        w = weights[i]
        if w <= 1e-8:
            continue
        for j, removed in enumerate(sites):
            kept = sites[:j] + sites[j + 1 :]
            old = core.get(kept)
            if old is None or old[0] < w:
                core[kept] = (float(w), removed)
    require(len(core) >= NCORE, ("too few paid cores", len(core)))
    order = sorted(core)
    keep = rng.choice(len(order), NCORE, replace=False)
    groups = generator.groups
    choices = np.array([min(J, key=lambda j: x[j]) for J in groups.values()])
    price = generator.cost + x[: len(generator.cost)]
    selected = {}
    offered = 0
    for hit in keep:
        sites = order[hit]
        mass, removed = core[sites]
        labels = np.zeros(len(generator.bits), dtype=np.uint64)
        for k, j in enumerate(sites):
            labels |= generator.states[j] << (2 * k)
        perm = np.argsort(labels)
        bounds = np.r_[0, np.flatnonzero(np.diff(labels[perm])) + 1]
        masks = np.bitwise_or.reduceat(generator.bits[perm], bounds, axis=0)
        size = np.bitwise_count(masks).sum(axis=0).astype(float)
        margin = size - 1 - price[list(sites)].sum() - price[choices]
        eligible = np.flatnonzero(margin > 1e-6)
        best = [
            k for k in eligible if choices[k] != removed and choices[k] not in sites
        ]
        if not best:
            continue
        offered += len(best)
        pick = best[int(np.argmax(margin[best]))]
        for k in (pick, best[int(rng.integers(len(best)))]):
            added = int(choices[k])
            key = tuple(sorted((*sites, added)))
            if key in selected:
                continue
            b = rr.debit(generator.codes, key)
            require(abs(b - x[list(key)].sum() - margin[k]) < 1e-7, "wrong debit")
            base = len(np.unique(labels))
            inc = int(size[k]) - base
            # Save physical identities, including the removed site.
            selected[key] = (b, removed, added, mass, inc, len(best), base)
    return (
        list(selected),
        list(selected.values()),
        [len(core), len(groups) * NCORE, offered],
    )


def incidence(keys, n):
    from scipy.sparse import csr_matrix

    length = sum(map(len, keys))
    return csr_matrix(
        (
            np.ones(length),
            np.array([j for key in keys for j in key]),
            np.cumsum([0, *map(len, keys)]),
        ),
        shape=(len(keys), n),
    )


def adverse(bank, basis, value, normal, budget=TOLERANCE):
    # Always price in the old bank, including every auxiliary variable.
    aux = Solver(bank, basis)
    h = aux.h
    h.addRow(
        0,
        value - bank.base + budget,
        bank.sites,
        np.arange(bank.sites, dtype=np.int32),
        np.ones(bank.sites),
    )
    h.changeColsCost(bank.columns, np.arange(bank.columns, dtype=np.int32), -normal)
    h.run()
    require(h.getModelStatus() == HighsModelStatus.kOptimal, "failed adverse LP")
    p = np.array(h.getSolution().col_value)
    require(
        min(p) >= -1e-6
        and np.min(bank.rows @ p - bank.rhs) > -1e-6
        and abs(max(0, p[: bank.sites].sum() - value + bank.base - budget)) < 1e-6,
        "invalid adverse",
    )
    return p, int(h.getInfo().simplex_iteration_count)


def prepare(gen, paid, bank, solution, model, seed, t, history, rich):
    v, x, weights, _ = solution
    rng = np.random.default_rng(np.random.SeedSequence([seed, t, 7]))
    tic = time.process_time()
    keys, meta, counts = menu(gen, paid, x, weights, rng)
    require(len(keys) > 0, ("thin menu", len(keys)))
    entries = np.array(meta)
    b = entries[:, 0]
    old = entries[:, 1].astype(int)
    new = entries[:, 2].astype(int)
    A = incidence(keys, bank.columns)
    price = b - A @ x
    widths = np.array(list(map(len, keys)))
    require(min(price) > 1e-6, "inactive")
    order = np.argsort(-price, kind="stable")
    # Identity preserved across all arms. The distribution is common
    # within each menu, independent of which sub-batch will be retained.
    m = min(16, len(order))
    normal = np.asarray(A[order[:m]].sum(axis=0)).ravel() / m
    base = np.column_stack(
        [
            price,
            price / np.sqrt(widths),
            entries[:, 3],
            price * entries[:, 3],
            widths,
            b,
            entries[:, 4:],
            x[old],
            x[new],
            gen.cost[old],
            gen.cost[new],
        ]
    )
    scan_cpu = time.process_time() - tic
    tic = time.process_time()
    if rich:
        challenge, pivots = adverse(bank, model.h.getBasis(), v, normal)
        S = b[:, None] - A @ np.column_stack([*history, x, challenge])
        y = S[:, -1]
        base = np.column_stack(
            [
                base,
                y,
                price - y,
                (y > 1e-7),
                y * entries[:, 3],
                S.mean(1),
                S.min(1),
                S.max(1),
                (S > 1e-7).mean(1),
                (np.abs(S) < 1e-7).mean(1),
                np.abs(np.diff(S, axis=1)).mean(1),
                ((S[:, :-1] <= 1e-7) & (S[:, 1:] > 1e-7)).mean(1),
            ]
        )
        history.extend((x, challenge))
    else:
        pivots = 0
        challenge = None
    return (
        keys,
        meta,
        counts,
        base,
        normal,
        challenge,
        pivots,
        scan_cpu,
        time.process_time() - tic,
    )


def pin(path, data, check=False):
    if check:
        require(path.read_bytes() == data, str(path))
    else:
        with path.open("xb") as f:
            f.write(data)


def source_pins(root, case, held):
    return {str(p): digest(p) for p in (*inputs(root, case, held), Path(__file__))}


def run_probe(root, case):
    bank, gen, paid = setup(root, case, False)
    model = Solver(bank)
    solution = model.solve(bank)
    print(case, "initial", solution[0], flush=True)
    state = prepare(gen, paid, bank, solution, model, 7353, 0, [], True)
    print(case, len(state[0]), state[2], state[3].shape, state[-3:], flush=True)
