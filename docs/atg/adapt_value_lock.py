"""Write exact contingent policy trees from prefix forecasts alone."""

import argparse
import hashlib
import json
from pathlib import Path

import numpy as np
from adapt_value import Portfolio, dispatch

PRIOR = "atg-response.ipIBLdJA"
ACTIONS = [f"{i}-{pack}" for i in range(3) for pack in ("packed", "split", "graft")] + [
    "anchor",
    "cross",
    "hold",
]
MODES = {
    "oracle": ((0, 1, 2, 3, 4), (0, 1, 2, 3, 4)),
    "producer": ((0, 2, 4), (0, 1, 2)),
}
RULES = ("marginal", "fixed", "greedy", "terminal", "trajectory")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read(path):
    return json.loads(path.read_bytes())


def publish(path, payload, check):
    if check:
        require(payload == path.read_bytes(), str(path))
    else:
        with path.open("xb") as stream:
            stream.write(payload)


def encode(x):
    return (json.dumps(x, sort_keys=True, separators=(",", ":")) + "\n").encode()


def tree(plan, names):
    if plan.action is None:
        return None
    return [
        names[plan.action],
        [[key, tree(child, names)] for key, child in plan.children],
    ]


def inputs(root, cohort):
    source = root if cohort == "fresh" else root.parent / PRIOR
    schedule = source / "schedule"
    predictions = read(schedule / "forecast.json")
    files = [schedule / "forecast.json", schedule / "freeze.json"]
    ns = 96 if cohort == "fresh" else 120
    if cohort == "fresh":
        menu = root / "spectrum"
        pin = menu / "menu.json"
        require(read(files[1])["all"] == ACTIONS, "fresh action mapping")
    else:
        menu = source / "intervene"
        pin = menu / "freeze.json"
        require(read(pin)["actions"] == ACTIONS, "history action mapping")
    path = menu / "preview.npz"
    require(sha(path) == read(pin)["files"][path.name], "preview pin")
    files.extend([pin, path])
    with np.load(path) as arrays:
        w, v, c = (arrays[k] for k in ("weights", "scores", "codes"))
    weights = np.rint(w * 120).astype(int)
    require(
        len(predictions) == ns
        and v.shape == (ns, 50, 12, 5)
        and np.allclose(weights, w * 120)
        and np.all(weights.sum(axis=1) == 120),
        "panel shape or weights",
    )
    for i, pred in enumerate(predictions):
        require(pred["case"] == f"test-{i:03d}", "case order")
        if cohort == "fresh":
            require(
                np.array_equal(pred["scores"], v[i])
                and np.array_equal(pred["weights"], weights[i]),
                "forecasters disagree",
            )
        else:
            require(
                all(
                    np.array_equal(c[i, :, j], pred["codes"]["response"][name])
                    for j, name in enumerate(ACTIONS)
                ),
                "history response order",
            )
    return predictions, weights, v, files


def solve(menu, names, cap, rule):
    if rule in ("marginal", "fixed"):
        loss, calls, picks = menu.fixed(cap, greedy=rule == "marginal")
        return {"loss": loss, "calls": calls, "fixed": [names[i] for i in picks]}
    terminal = rule == "terminal"
    plan, states = menu.adaptive(cap, terminal=terminal, greedy=rule == "greedy")
    # Walk all latent rows independently through the returned policy,
    # checking that its realized loss and number of calls match the DP.
    loss = calls = 0
    for row, w in zip(menu.rows, menu.w, strict=True):
        chosen = dispatch(plan, row.__getitem__, terminal=terminal)
        require(0 < len(chosen) <= cap, "call budget")
        loss += w * min(row[i][-1] for i in chosen)
        calls += w * len(chosen)
    require((loss, calls) == (plan.loss, plan.calls), "policy value")
    return {"loss": loss, "calls": calls, "states": states, "tree": tree(plan, names)}


def lock(root, cohort, check):
    predictions, weights, v, files = inputs(root, cohort)
    entries = []
    for panel, (steps, _) in MODES.items():
        count = (
            len(predictions)
            if panel == "oracle"
            else len(predictions) // 2
            if cohort == "fresh"
            else 32
        )
        for i, pred in enumerate(predictions[:count]):
            names = pred["queue"]["full"]
            require(sorted(names) == sorted(ACTIONS), "action order")
            columns = [ACTIONS.index(k) for k in names]
            menu = Portfolio(weights[i], v[i][:, columns, :][:, :, steps])
            for cap in (2, 3):
                plans = {rule: solve(menu, names, cap, rule) for rule in RULES}

                def value(rule, plans=plans):
                    p = plans[rule]
                    return p["loss"], p["calls"]

                require(
                    value("trajectory")
                    <= value("terminal")
                    <= value("fixed")
                    <= value("marginal")
                    and value("trajectory") <= value("greedy")
                    and value("trajectory")[0] >= menu.floor,
                    "information nesting",
                )
                entries.append(
                    {
                        "case": pred["case"],
                        "panel": panel,
                        "cap": cap,
                        "floor": menu.floor,
                        "plans": plans,
                        "distinct": len(menu.rows),
                        "actions": len(menu.actions),
                    }
                )
    out = root / "value" / cohort
    out.mkdir(parents=True, exist_ok=True)
    path = out / "policies.json"
    publish(path, encode(entries), check)
    manifest = {
        "study": "Exploratory equal calls, no claim of equal work. Score at search4. Fixed uses the exact open-loop optimum. Greedy uses the best conditional one-step gain. Terminal uses final forecast step only. Trajectory uses every simulated checkpoint. Off-support feedback stops the policy.",
        "denominator": 120,
        "modes": MODES,
        "inputs": {str(p.relative_to(root.parent)): sha(p) for p in files},
        "policy": sha(path),
        "files": {
            f: sha(Path(__file__).with_name(f))
            for f in ("adapt_value.py", "adapt_value_lock.py")
        },
    }
    publish(out / "freeze.json", encode(manifest), check)
    print(cohort, sha(out / "freeze.json"))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("cohort", choices=("history", "fresh"))
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    lock(args.archive.resolve(), args.cohort, args.check)
