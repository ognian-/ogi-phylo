# R20 · Qualification of the release sources

The [source review](R20-source.md) checks the selected code against
official main. This report covers compilation, installation and the
checks run before measuring record recovery. The [paired test](R20-gate.md)
makes a separate decision about eligibility.

## Build identity

| Item | Revision or SHA-256 |
|---|---|
| Research sources | `758d5279436196524df179f05c420ed992a2bd9d` |
| Upstream main | `e2e79d42b0d4e2d85c1ddf9a738f73269ae1b044` |
| Ckit | `1719a57c50e123839b8b3b064de22117d1e7e486` |
| libogi | `35fb1a55e1f6a94cfe2cdc083dcdba33919fbe76` |
| [Source archive](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/larch3-r20-source.tar.gz) | `f84a5a27273d779fcda7116a4e7be725fc5c3a1362fdc635ff283266b88f2059` |
| [Manifest of source hashes](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/final/sources.sha256) | `9763179a60d2099d766c26c1a16ea2e7903b26ab799fcc97b5cf7768533146c3` |
| [Installed executable](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/final/install/bin/larch3) | `610c059a02f64c4c28cfd7e8588750485070367f0c4bf822324902dc3d5e1fa1` |
| [Local review patch](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/larch3-r20-review.patch) | `3be903b82ed955cca1845059d096984818ae594695163f09e22fc7e67f940aa0` |

The [toolchain](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/final/toolchain.txt)
was GCC 17.0.0 experimental dated 20260530, CMake 4.3.4 and Ninja 1.13.2.
Both dependency checkouts were clean and matched the bootstrap pins.
The builds used Linux x86-64, Release mode, six parallel compilation jobs,
native testing enabled and Python discovery disabled.
No network fetch was needed for compilation.

~~~bash
root=$(mktemp -d)
publication/inventory.sh --check
publication/export.sh --clean --dest "$root/source" --apply
publication/qualify.sh "$root/source" --build "$root/qualified" --jobs 6 \
    --compiler "$HOME/install/gcc-trunk/bin/g++-trunk" \
    --ckit "$HOME/github/public/ckit" --libogi "$HOME/github/public/libogi"
~~~

The [development suite](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/setup/integrated9.test.log)
passed all 73 tests with research controls enabled. The
[standalone suite](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/final/test.log)
passed all 66. The [compiler log](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/final/build.log)
includes 177 misleading-indentation and seven pedantic warnings in
23 files unchanged from R19. The [actual dependency inventory](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/final/compiled.txt)
matched the native subset of the manifest. No source or include path
reached the research checkout. The installed binary's
[ELF dependencies](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/final/elf.txt)
list only `libc.so`. The two installed notices and README match the export.

## Independent checks

The [qualification script](qualify.sh) exercised installed help, workspace
commands and plan paths. The original plateau runner was copied from the
pinned main before synchronization. Its [four workflows](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/setup/installed-plateau/upstream.tsv)
tested arguments, founder handling, unpinned execution and four pinned
workers against the installed command and the native test oracle.
Python was used only for this external compatibility check and research
audits.

The [release harness tests](benchmark-r20-release.test.sh) ran on a
private copy of the installed binary. The [log](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/frontier-tests.log)
covers public and comparison syntax, damaged inputs and outputs, failure
retention, interruption recovery, stage and checkpoint validation, and
rejection of pairs that divide the endpoints across launches. The
[receipt tests](benchmark-r20-receipts.test.sh) also checked ranking,
prior ties and failed attempts. None of the smoke runs count as a
measurement.

The same installed verifier independently accepted all
[ten reference proofs](R20-references.tsv) before the measured runs.
They included the two version 2 proofs, seven version 5 proofs and
the historical version 6 split proof. The checks matched both endpoints,
UA, proof identity, observations and reference. Historical proofs were
never passed to the measured solver.

## Local review

The upstream check advanced the previous pin from `6182c00` to
`e2e79d4` to include the optional plan path. A separate clone and
detached worktree were used. Remote main still matched the new pin
immediately before applying the [preview](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/setup/review.plan).
The [staged paths](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/setup/review.names)
match those 242 actions with Git rename detection disabled. All 458
source files matched the clean export. No changes were made to the
existing upstream checkouts and nothing was pushed.

A [second clean build](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/review-qualification.log)
in the detached worktree passed all 66 tests and installation checks.
The [two executables](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/setup/binaries.sha256)
and both source hash lists compared byte for byte. The frozen launcher
compares its private copy with the original installation before each
panel. Research measurement tools were committed at `9cf09ccd` before
the first scored run. The native source remained unchanged.

I also extracted the source archive and compared it recursively with
the qualified snapshot. Applying the patch to an independent Git index
at the upstream pin recreated all 458 paths and the exact staged tree
`ad5a0299f75593b5be0e9a012aaa160a039e5c41`.
