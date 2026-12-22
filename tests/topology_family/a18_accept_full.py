"""Reprice the complete frozen offer pool once, then audit its acceptance quotient."""
import json
from pathlib import Path
import subprocess
import sys

from a18_accept_lock import PANELS, baseline, check, count, write


def reprice(tool, source, work, name, inputs):
    menu = work / (name + ".list")
    menu.write_text("".join(f"{p}\n" for p in inputs))
    dest = work / name
    for cmd, flag, action in (("symbolic-topologies", "--out", "produce"), ("verify-symbolic", "--result", "verify")):
        args = [tool, cmd, "--source", source, "--menus", menu, "--memory-mib", "4608", "--seconds", "1200",
                "--work", "80000000000", flag, dest]
        with (work / f"{name}-{action}.json").open("w") as out:
            subprocess.run(args, check=True, stdout=out)
        print(name, action, count(dest), flush=True)
    return dest


def main():
    root, d = (Path(s).resolve() for s in sys.argv[1:])
    subprocess.run(["sha256sum", "--check", "d10-accept-lock.sha256"], check=True, cwd=d)
    source = root / "larch3-A15-B15.PsYgo0iE/founder/starts/12-menu-anchor-0-42-8.pb"
    rows = []
    for tag in PANELS:
        base, grammar = baseline(root, d, tag)
        raw = base / grammar
        dest = reprice(d / "tool", source, d, tag + "-full", (raw, d / f"{tag}.splits.tsv"))
        check(int(count(dest)) > int(count(base)), "no growth")
        for mode, folder, path in (("before", base, raw), ("after", dest, dest / "repriced.tsv")):
            prefix = d / f"{tag}-{mode}"
            out = subprocess.check_output([d / "audit", "build", d / "obs.txt", path, count(folder), prefix, "support"],
                                          text=True).strip().split("\t")
            rows.append((tag, mode, *out[:-2]))
            print(*rows[-1], flush=True)
        args = [d / "audit", "compare", d / f"{tag}-before.q.tsv", count(base), d / f"{tag}-after.q.tsv", count(dest)]
        data = subprocess.check_output(args, text=True).strip().split("\t")
        check(data[15] == count(base) and int(data[16]) == 0, "incumbent inclusion")
        check(int(data[-5]) == 0 and int(data[-6]) == 0, "unexpected unpaired increment")
        (d / f"{tag}-intersection.tsv").write_text("\t".join(data[:-2]) + "\n")
    write(d / "d10-accept-graphs.tsv", "panel mode states rules spans splits named classes products signature_entries comparisons", rows)


if __name__ == "__main__":
    main()
