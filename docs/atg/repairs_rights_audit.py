"""Small-language post-lock checks of physical, direct and conditional forecasts."""

from pathlib import Path

from alternatives_rights import native, read_rows, verify_pins
from memory_temporal_physical import rights
from repairs_rights import configuration, inputs, require, seal, table
from repairs_rights_chart import DNA, SETUPS, Envelope


def run(archive, terminal, check):
    root = archive / "rights"
    base = root / ("terminal" if terminal else "entry")
    locks = [base / "menu.json", base / "paid.json", root / "forecast.json"]
    for path in locks:
        verify_pins(path)
    paid = {(r["group"], r["case"]): r for r in read_rows(base / "paid.tsv")}
    alternatives = {
        (r["group"], r["case"], int(r["width"]), int(r["context"])): r
        for r in read_rows(base / "other.tsv")
    }
    rows = []
    for r in read_rows(base / "roster.tsv"):
        g, c = r["group"], r["case"]
        prefix = int(r["before"])
        realized = int(paid[g, c]["price"]) if (g, c) in paid else prefix
        dna = DNA(inputs(c, g == "multi"))
        existing = rights(native(Path(r["checkpoint"]) / "source.pb"), dna.tips)
        exact = dna.verify(existing, prefix)
        env = Envelope(dna, existing)
        if exact["exact"] is not None:
            require(exact["exact"] <= realized <= prefix, "repair outside envelope")
        for beam in SETUPS:
            record = r if beam == SETUPS[0] else alternatives[g, c, *beam]
            _shape, stats, _timing = env.scan(*beam)
            require(all(record[k] == str(v) for k, v in stats.items()), "changed beam")
            value = min(prefix, int(record["price"]))
            if exact["exact"] is not None:
                require(stats["sitewise"] <= exact["exact"] <= value, "bound inversion")
            rows.append(
                {
                    "group": g,
                    "case": c,
                    "before": prefix,
                    "realized": realized,
                    **exact,
                    **stats,
                    "candidate": value,
                    "regret": value - exact["exact"]
                    if exact["exact"] is not None
                    else "",
                }
            )
        if len(rows) % 80 == 0:
            print("audited", len(rows), flush=True)
    out = base / "audit.tsv"
    table(out, rows, check=check or out.exists())
    seal(base / "audit.json", [Path(__file__).resolve(), *locks, out], check)


if __name__ == "__main__":
    cli = configuration()
    cli.add_argument("--terminal", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.terminal, args.check)
