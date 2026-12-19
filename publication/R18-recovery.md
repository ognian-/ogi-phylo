# R18 recovery snapshot, 18 December 2026

This note records the interruption before qualification. For the final
binary, results and replay commands, see the [R18 report](R18.md).

R14 through R17 were committed at `b6a3e2fa`,
`6e4750f5`, `cbb0e9bf` and `eaec52ad` respectively. The
[R18 plan](R17.md#recommended-r18-work) follows the R17 result of six
qualifying pairs out of eleven. The R18 implementation, tests and
research scripts were in the working tree. The older edits to `PLAN.md`,
`RS-DIRECTION.md`, the 59,699 handoff and `tools/startmat_hamming_*.py`
belong to separate work.

## Checked restart

The [research archive](../../ogi-phylo-results/larch3-r18.5ojYkZo9/)
contains the original pilot failure log and all surviving trials.
The public import audit rejected `lseek` in the checkpoint reader.
The reader now uses a bounded read-only mapping for the digest.
The first restart also exposed boolean stage indices in `RUN.json`.
The corrected pilot emits indices as numbers and uses `null` for
absent stages. The stage table reports these as −1.

The recovery used **`pilot/checked/larch3`**. The earlier `pilot/larch3` retains
the reporting bug. The corrected build passed the runtime audit,
[73 production tests](../../ogi-phylo-results/larch3-r18.5ojYkZo9/recovery/checked/build.log)
and the [gate smoke test](../../ogi-phylo-results/larch3-r18.5ojYkZo9/recovery/checked/smoke.log).

On the saved R17 d3 tree, the challenger opening and four two-sweep
continuations reached 7,909 → 7,955 → 7,972 → 7,984 → **7,995**.
The original [pass 38 checkpoint](../../ogi-phylo-results/larch3-r18.5ojYkZo9/d3/challenger-two4/run/)
survived. A 12 billion unit restart reached **7,996–9,364** at pass 40.
The remaining work could not restore the next stage. The solver kept
stage 0 in `certificate/` with 40,557 rows. Both recovery builds produced
identical proofs and checkpoint bytes. The installed R17 verifier
[replayed the solution](../../ogi-phylo-results/larch3-r18.5ojYkZo9/recovery/checked/resume-check/replay.json).
This is a warm result, 27 above the R17 lower bound.

From the repository root, verify the saved solution and locate the
checkpoint for further warm work.

~~~bash
archive=$(realpath ../ogi-phylo-results/larch3-r18.5ojYkZo9)
bin=$archive/pilot/checked/larch3
run=$archive/recovery/checked/resume-check/run
sha256sum --check "$archive/recovery/checked/pilot.sha256"
"$bin" verify --solution "$run" --seconds 120 --memory-mib 8192 --verify-work 12000000000
prior=$run/certificate
~~~

The pre-recovery patch, untracked files, original d3 checkpoint and
checksums are under [recovery/](../../ogi-phylo-results/larch3-r18.5ojYkZo9/recovery/).
The corrected working tree snapshot is under `recovery/checked/`.

## Work outstanding at the restart

| Area | Surviving evidence | Next comparison |
|---|---|---|
| d4 | The R17 controller stayed at 11,047 at the larger budget in `depth/control/`. | Run [the common-prefix comparisons](benchmark-r18-depth-plan.md) at both d4 budgets, with d1 and d3 controls. |
| d1 and d3 | d1 reached 10,997 in `d1/rows-depth/`. Both structural studies used saved trees. | Measure automatic partition selection and both screening charges from original founders. |
| d10 | At 48 billion units both 50% restore trials advanced from pass 80 to 96. Both defaults repeated pass 16. All four and both bundle trials verified 619–629. | Check continuity and repeated-state handling under the automatic controller. |
| Startmat | Short and long leader runs both scored 59,441 with UA 1. | Test the two tied scouts with targeted rule replacements per `startmat/design.md`. |
| Qualification | The [gate harness](R18-gate.md) passed smoke tests. The frozen d3 comparison is 7,969. | Freeze the final binary and budget table. Run two cold launches for each of the 11 founders, record the new d3 mark separately, then replay and package the results. |

At this point neither R18 qualifying panel had run.
