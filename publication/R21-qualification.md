# R21 · Qualification of the d10 candidate

The [native patch](../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/larch3-r21-review.patch)
targets the [pinned upstream main](upstream.commit). This is a local
review artifact. Neither the upstream checkout nor a remote branch
was changed. The [R21 results](R21.md) cover the founder measurements.

## Candidate identity

| Item | Revision or SHA-256 |
|---|---|
| Native source | `c73a1c3ba4da4e3bf54b139b28c5b3d7ae62abdd` |
| Pinned upstream | `e2e79d42b0d4e2d85c1ddf9a738f73269ae1b044` |
| Ckit | `1719a57c50e123839b8b3b064de22117d1e7e486` |
| libogi | `35fb1a55e1f6a94cfe2cdc083dcdba33919fbe76` |
| [Source archive](../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/larch3-r21-source.tar.gz) | `c28c33453206b534855e109fd6b4b673d65c9f3d2ec8a8bef497919b97ab7a9b` |
| [Manifest of source hashes](../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/final/sources.sha256) | `e958d864cc7a7ce1b5e12b3dc7c65a43c506c677033516f56f61296113dd8166` |
| [Installed command](../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/final/install/bin/larch3) | `a6a3b9773bec9f15e8e4f666dd80c53f96a345d70ad5bd587da043015c5c60c1` |
| Local patch | `384c8c879ec45d0171c5a0624d9e5e6ba1d0e31766e5d617d1a498c56279a81f` |
| Patched Git tree | `9b4f162f6bb55277a7113a506e3f05102f39a5c9` |

## Build and review

~~~bash
set -euo pipefail
out=$(mktemp -d)
publication/inventory.sh --check
publication/export.sh --clean --dest "$out/source" --apply
publication/qualify.sh "$out/source" --build "$out/build" --jobs 4 \
  --compiler "$HOME/install/gcc-trunk/bin/g++-trunk" \
  --ckit "$HOME/github/public/ckit" --libogi "$HOME/github/public/libogi"
~~~

The [development build](../../ogi-phylo-results/larch3-r21.e5SIe8JE/setup/check-dev4.log)
passed all 73 tests with research controls. The
[standalone release](../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/final/test.log)
passed all 66 native tests with Python discovery disabled.
The [toolchain](../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/final/toolchain.txt)
used GCC 17.0.0 experimental dated 20260530, Ninja 1.13.2 and CMake 4.3.4
on Linux x86-64. The [build log](../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/final/build.log)
has the same 177 misleading-indentation and seven pedantic warnings as
R20. The [ELF check](../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/final/elf.txt)
found just `libc.so` among the installed command's shared dependencies.

The [publication safety checks](../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/public-test.log)
passed on a local clone at the upstream pin. Preview and actual export
matched on 180 additions, 58 changes and four removals. The standalone
export, the unpacked source archive and the synchronized clone agreed
on all 458 files. Applying the patch to an independent Git index at
the pin recreated the tree above. Against the R20 export, 12 source
files and five tests changed. The inventory, public defaults and
proof format are unchanged. The experimental runners, ledgers, older
proofs and source inputs stay outside the release.

The [17 changed paths](../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/changes.tsv)
matched the native Git diff. A scan of those additions found no
benchmark identifiers, founder hashes, archive paths or d10 targets.
The [staged paths](../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/staged.tsv)
match the [synchronization preview](../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/preview.log)
with rename detection disabled. See the [earlier source review](R20-source.md)
for license notices, omitted files and compatibility defaults.

## Compatibility and proof replay

All [eight compatibility checks](../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/compat/summary.tsv)
passed. The four upstream workflows exercised arguments, founder
handling, pinned workers and unpinned execution. The original CLI
test script matched the pinned upstream commit. The launcher and
receipt tests exercised scoring and failure handling. The new
[pair regression](benchmark-r21-d10-gate.test.sh) also reproduced
the two R20 misses at 624 despite accepting both verified intervals.

The installed R21 checker independently verified all
[ten historical references](../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/compat/references.log)
and [fourteen R20 register entries](../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/compat/receipts.log),
including the version 6 d10 proof at 628. The old runs still score
nine of ten. The new public solves consumed none of these receipts.
See the [commands](../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/compat/commands.log)
and [input hashes](../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/compat/inputs.sha256).

## Second build

A [second clean build](../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/rebuild.log)
from the synchronized clone also passed 66 tests and installation
checks. Its installed executable and the complete list of source hashes
matched the standalone build byte for byte. The
[artifact checksums](../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/review.sha256)
identify the candidate. A [frozen launcher](../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/panels/public/inputs.sha256)
pins the command, schedules, founders and readers during measurement.

## Earlier build

One [separate cold launch](../../ogi-phylo-results/larch3-r21.e5SIe8JE/panels/final/cold/d10/run.tsv)
was already in progress on native commit `f699ebeb` when review found a
late scheduling issue. The controller used a fixed 160 billion work
estimate for a call that could receive up to 320 billion after a
costly restore. It could also defer the closing search with no steps
left. The selected candidate uses the actual grant when reserving
240 billion for a traversal, with a check for another available step.
The 1,000-second threshold is a scheduling heuristic. It cannot
guarantee that both searches finish before the wall limit.

That earlier run completed in 3,724.4 seconds, spent 873.751 billion
work units and verified at 628–629. The unchanged R20 checker also
[verified step 14 in isolation](../../ogi-phylo-results/larch3-r21.e5SIe8JE/setup/integrated-check.json).
The last fitted value reached 627.39867957 without proving 629.
All measurements of the selected candidate use **new** launches.
The directory named `candidate/` holds the selected artifacts. The
older binary, patch and first trial remain at the archive root for
audit purposes.
