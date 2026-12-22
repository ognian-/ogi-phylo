"""Cross-check T18 adoption and native continuation records."""

from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path

from a15_founder import check, table
from a15_founder_native import digest, read
from t18_founder_predict import attest


def summarize(out, publish):
    attest(out)
    episodes = read(out / "events.tsv")
    prior = read(out / "training.tsv")
    presence = Counter()
    for context, events in (("T17", prior), ("T18", episodes)):
        for r in events:
            stage = "first-five" if int(r["step"]) < 5 else "later"
            kind = "unknown" if r.get("id") == "-1" else "present" if r["active"] == "1" else "dormant"
            presence[context, stage, kind] += 1
    table(publish / "t18-founder-coverage.tsv", "panel stage admission count",
          [[*k, v] for k, v in sorted(presence.items())])

    for folder in (out, out / "validation"):
        for r in read(folder / "parent-history.tsv"):
            check(digest(folder / r["path"]) == r["sha256"], "parent witness mismatch")
    tally = defaultdict(Counter)
    samples = {}
    for stem in ("", "control-"):
        for r in read(publish / f"t18-founder-{stem}walks.tsv"):
            if not r["lineage"].endswith("de-novo"):
                continue
            row = tally[r["method"]]
            for k in ("source", "baseline", "score", "steps", "reactivated", "hidden_gain",
                      "legality", "probes", "joins"):
                row[k] += int(r[k])
            row["start_count"] += 1
            row["already_equal"] += int(r["baseline"] == r["score"])
        paths = defaultdict(list)
        for r in read(out / f"{stem}resume-paths.tsv"):
            paths[r["sample"]].append(r)
        for key, path in paths.items():
            value = digest(out / "advance" / f"{key}.pb")
            for i, r in enumerate(path):
                check(r["source"] == value and int(r["step"]) == i and
                      digest(out / r["path"]) == r["target"], "broken native continuation")
                check((r["start"] == r["end"]) == (i == len(path)-1), "premature stop")
                value = r["target"]
            samples[key] = value, len(path), sum(int(r["work"]) for r in path)
        for r in read(publish / f"t18-founder-{stem}resume.tsv"):
            row = tally[r["method"]]
            check(samples[r["replay"]] == (r["sha256"], int(r["remaining"]), int(r["remaining_work"])),
                  "mismatched scan accounting")
            for k in ("scans", "work", "remaining", "remaining_work", "terminal"):
                row[k] += int(r[k])
            row["win" if int(r["regret"]) < 0 else "tie" if int(r["regret"]) == 0 else "loss"] += 1
    headings = ("source baseline score steps reactivated hidden_gain legality probes joins already_equal "
                "scans work remaining remaining_work terminal win tie loss")
    check(all(r["start_count"] == 30 for r in tally.values()), "incomplete walks")
    table(publish / "t18-founder-summary.tsv", "method " + headings,
          [[name, *(str(s[k]) if k in headings.split()[:10] or "terminal" in s else "-" for k in headings.split())]
           for name, s in sorted(tally.items())])
    review = read(publish / "t18-founder-replication.tsv")
    check(len(review) == 24 and len({(r["lineage"], r["mode"]) for r in review}) == 24, "coverage")
    for r in read(out / "validation/resume-paths.tsv"):
        p = out / "validation" / r["sample"] / (r["step"] + ".pb")
        check(digest(p) == r["target"], "validation witness")
    paired = defaultdict(list)
    for r in read(publish / "t18-founder-second.tsv"):
        paired[r["lineage"], r["price"], r["rank"]].append(r["panel"])
        check(digest(out / "second" / r["sample"] / "0.pb") == r["sha256"], "native pair witness")
    check(all(sorted(p) == ["nni", "remembered"] for p in paired.values()), "unpaired initial edits")


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("publish", type=Path)
    args = p.parse_args()
    summarize(args.out, args.publish)
