# External measurement evidence

Large measurement artifacts live outside Git at
`/home/ogi-agent/github/ogi-phylo-results` (the sibling `../ogi-phylo-results`
from the project root). Small summaries, test logs and workload metadata remain
tracked here. Do not commit large manifests, raw run packets or bulk TSVs.

The 2026-10-20 move externalized 43 tracked files of at least 1 MiB, totaling
623,728,239 bytes. [ARCHIVE.tsv](ARCHIVE.tsv) lists their original paths, archive
filenames, byte sizes and SHA-256 checksums. The external directory also has
`INDEX.tsv`. Evidence bytes were preserved exactly, including original paths
and identities embedded inside historical manifests; these are historical
records, not rewritten to pretend acquisition happened elsewhere.

Ignored local symlinks preserve the old `results/FILENAME` paths in this
checkout. Historical document links to these large files are therefore local
evidence links, not files hosted by GitHub. A fresh checkout needs the external
archive to use them. To recreate the compatibility links, run from this directory:

```sh
while IFS="$(printf '\t')" read -r original archive bytes sha256; do
  case "$original" in original_path) continue ;; esac
  target="../../ogi-phylo-results/$archive"
  test -f "$target" || continue
  test -e "$archive" || test -L "$archive" || ln -s -- "$target" "$archive"
done < ARCHIVE.tsv
```

Benchmark tools already accept external output paths. For new acquisitions use,
for example, `--output ../ogi-phylo-results/campaign34.tsv`; adjacent full
manifests/raw packets stay there too. Pass prior proof manifests from the same
external directory. Continue using fresh paths and retain failures; moving
storage does not authorize overwriting completed evidence or reacquiring history.
Keep concise findings in `RESULTS.md`, with references into this local archive.

The unpublished pre-move tip `2b1c1b288ba0ec522329029db46072e33132dcf7` is backed up
in `../ogi-phylo-results/backups/ogi-phylo-before-results-move.bundle` relative
to the project root. It contains the three unpublished commits and requires the
already-published `cfbdba7e73ad7647cbae6ebe10bf5bbf9ed6cb89` history. Only the tip
commit was replaced to remove its oversized blob from the pending push;
published history is unchanged. Older published blobs still exist in that
history; purging them would be a separate coordinated history rewrite.
