# R20 solution and proof replay

The [release targets](benchmark-r20-release.tsv) describe the ten
founders, including their observation and reference hashes. The
[reference ledger](R20-baseline.tsv) pins the strongest earlier proofs.
The tools below run in the research checkout with Bash, GNU awk,
coreutils, findutils, tar and gzip. Every native check starts a new
process with empty standard input, `LC_ALL=C` and `PATH=/nonexistent`.
The limits are 1,200 seconds, 8,192 MiB and 120 billion verification units.

## Check the ten reference proofs before qualification

Use the installed candidate and the [R19 archive](../../ogi-phylo-results/larch3-r19.FpyeaYQr).
The [receipt reader](benchmark-r20-receipts.sh) checks the compressed
proof archive digest and copies only each proof and its own source into
the new directory. It checks d1 and d10 historical, d4 assisted and the
other seven native receipts. Each proof must reproduce the pinned
version, lower and upper bounds, gap, UA, observations and reference.

~~~bash
set -euo pipefail
bin=/absolute/path/to/installed/larch3
old=$(realpath ../ogi-phylo-results/larch3-r19.FpyeaYQr)
out=$(mktemp -d)
publication/benchmark-r20-receipts.sh references "$bin" "$out" "$old"
publication/benchmark-r20-receipts.sh references "$bin" "$out"
~~~

The second pass needs only the new `references/` tree and the pins in
the checkout. The stored `verify_work` belongs to the verifier that
staged the proof. A later verifier can charge differently.

## Build the two evidence archives

Use the [runner's](benchmark-r20-release.sh) archive root with its
`public/` and `comparison/` directories. Choose a fresh output directory.

~~~bash
archive=/absolute/path/to/r20
bundle=$(mktemp -d)
~~~

Optionally stage individual panels as their reports become available.
For example, the following command checks the repeat comparison.

~~~bash
publication/benchmark-r20-release-solutions.sh "$bin" "$bundle" comparison repeat "$archive"
~~~

Once all four reports are sealed, run the
[finalizer](benchmark-r20-receipts-finalize.sh). It stages missing panels,
checks that both bundles have identical launch rows, compresses them and
replays fresh extractions. It writes the two archive digests to
`proofs.sha256` and `solutions.sha256`. Keep the original attempt
directories, timing records and reports separately.

~~~bash
publication/benchmark-r20-receipts-finalize.sh "$bin" "$bundle" "$old" "$archive"
~~~

* **Solutions** retain all forty launch rows, including failed attempts.
  Every bounded or optimal launch has a compact solution with its founder,
  witness, certificate, optional evidence and `RESULT.json`. The
  [solution checker](benchmark-r20-release-solutions.sh) verifies each
  solution and compares the output byte for byte. It checks literal
  score, UA, both endpoint owners, interval and file hashes against the
  collected rows. The [release scorer](benchmark-r20-release.awk)
  recomputes both paired decisions. Successful replay can accompany a
  failed performance gate. Each panel keeps its replay ledger in
  `solutions/MODE/PANEL/checked.tsv`.
* **Proofs** retain the ten references and a native proof for every
  case. An unchanged native reference serves both roles. The register
  ranks successful launches that equal or improve on the prior literal
  by highest lower bound, then lowest literal. R19 wins ties, followed
  by the public command, then fixed budgets. Within a mode, cold wins
  ties. An improved native result can come from one launch even if the
  pair fails. If the lower proof belongs to evidence or the verified
  upper differs from the literal, the bundle also stores and replays
  that same solution. See `receipts/register.tsv` for the scores and
  `receipts/replay.tsv` for proof hashes, work, source hashes and UA.

## Check the compressed bundles independently

Use the externally recorded archive digests first. From the research
checkout, set `bundle` to the archive directory and `bin` to the installed
verifier. The extracted checks can run without the original raw trials,
checkpoints or R19 archive.

~~~bash
set -euo pipefail
(cd "$bundle" && sha256sum -c proofs.sha256 solutions.sha256)
dest=$(mktemp -d)
tar -C "$dest" -xzf "$bundle/larch3-r20-proofs.tar.gz"
tar -C "$dest" -xzf "$bundle/larch3-r20-solutions.tar.gz"
publication/benchmark-r20-receipts.sh "$bin" "$dest"
publication/benchmark-r20-release-solutions.sh "$bin" "$dest"
~~~

Each pass recomputes the inventories and ledgers. Published tables in the
checkout, when present, must also agree. Run the synthetic nomination
checks with `publication/benchmark-r20-receipts.test.sh`.
