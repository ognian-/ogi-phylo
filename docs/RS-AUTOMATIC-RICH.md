# Automatic induced-rich FULL_LINE sessions

This is the operator behavior contract. The bounded integration passes22 affected calls in each Release/ASan/UBSan profile and real full-pattern continuation; see [qualification](../../ogi-phylo-results/rs-auto-rich.ivroiphp/RESULTS.md). It does not establish full RS scaling or overall parity.

New FULL_LINE sessions automatically run coherent induced-rich optimization alongside the existing per-part line work. Earlier ordinary/enrichment phases can already improve or enrich the grammar. Attribute rich gains to their recorded input/result and part, rather than to a whole-session score change alone. The authored interface is unchanged:

```text
rs_local_domain_line_begin(NAME,REV,WORK,TRIALS,ROUNDS,QUANTA,SEED,TIERS)
rs_local_domain_session_advance(NAME,STEPS)
rs_local_domain_session_status(NAME)
rs_local_domain_session_discard(NAME)
```

Begin on an existing current local domain at its positive revision. WORK is1..600000000000, TRIALS is positive finite, ROUNDS is1..4, QUANTA is1..4096, and SEED accepts every uint64. TIERS is0..7: bit1 enables repartition, bit2 seams, and bit4 joint chart work. These tier bits do not disable the captured automatic rich policy. `rs_local_domain_session_begin` still selects the separate scoped controller.

Positive STEPS bounds controller logical attempts. Zero is pure observation, as is status; neither starts a query or grants budget. Successful observations count as consumed authored commands. A failed or cancelled positive call can also be consumed because an admitted prefix already paid work. Use `accepted`, `request_attempted`, `begun` and `discarded`, rather than publication or success alone, to interpret command consumption. Discard an initialized controller before explicitly beginning a replacement; discard preserves the domain and paid history.

**Captured limits and one visit allowance.** Status reports `captured_language`, `automatic_rich_enabled` and the captured `rich_*` caps. Typed rich defaults use finite structure/prefix/objective limits:1000000 nodes,4000000 edges,100000 prefixes and100000 objectives, with a WORK ceiling of600000000000 before narrowing. Workspace ceilings and retained owner/session policy narrow these caps. `rich_round_limit` exposes the per-part rich-query cap from ROUNDS.

Legacy and rich work share **one original fair visit W/J allowance**. Rich credit is reserved up front; actual legacy use is deducted before the rich call. The rich lane does not receive a fresh full allowance after legacy work or publication. A zero share yields incomplete work and never invokes an unlimited quota0 path. Paid W and admitted objective evaluations, including failed prefixes, remain charged. No begin, adoption, checkpoint or restore refills W/P/J.

**Which language is optimized.** Let `L_r` be the accumulated conditional language at input revision `r`, `S` one proper actual current-clade part, and `E0` the current whole exterior topology. The rich lane searches the current identity together with `R_S(L_r)` substituted into that one exterior, with exterior labels free:

```text
F(S,E0) = {CURRENT} union
          {splice(CURRENT,CUT,T) : T belongs to R_S(L_r)}
```

This exact induced family can enlarge the old whole language. It is not an independently chosen exterior marginal product, and its completed search is not a certificate for the old whole-grammar optimum. Partial-choice classwise bounds are not coherent endpoints.

A completely scored nonidentity endpoint can enrich the grammar even when neutral or worse; old alternatives survive. Only a fresh verified strict **whole TOTAL** reduction adopts a carrier. Whole TOTAL/UA checks use the original observations. A reported rich candidate contextual TOTAL is separate from a fresh whole score or UA receipt. Publication and adoption are separate events.

**Live internal work and explicit external changes.** Automatic rich publication is part of the controller's owned transaction. It synchronizes the owned revision and invalidates older proof stamps while leaving the controller live. The explicit `rs_local_domain_induced_optimize(NAME,REV,PORT,WORK,PREFIXES)` command remains an external operation: a published revision leaves the old controller revision unchanged and fences positive advancement stale. Use explicit discard/begin to replace that controller; there is no implicit reset or refill. Status and advance0 can still expose stale state without querying or debiting it.

**Reading progress and completion.** Rich query/completion/censor/publication/adoption/work/objective aggregates are historical counters. `rich_last_*` describes one last part and its input/result revisions, not every part. No new per-part rich-record getter is exposed by these commands. Old `line_*`, full-grammar and retained-pool brackets keep their separate meanings.

`rich_last_refuted` is a historical input-revision stamp. The derived `rich_last_current_refutation` additionally requires a completed optimal uncensored unchanged attempt, no publication/adoption, a non-stale session, matching last/session/actual-owner revisions, and exposed fresh `identity_verified`. A last-part flag cannot establish all-part completion.

The new completion labels are `full_line_rich_schedule` and `full_line_rich_neighborhood`. Rich schedule completion requires unchanged uncensored current-revision rich refutations for every live proper internal part. Rich neighborhood additionally requires the legacy clean neighborhood proof. Prefix, objective, round, work, trial and cancellation stops remain honest censors; a completed or published endpoint does not make the remaining neighborhood complete. None of these labels claims unrestricted phylogenetic or exact old whole-grammar optimality.

**Checkpoint migration and cold authority.** Restored inner session payloads1..3 retain frozen-plan behavior; they are not silently upgraded to the new language. Payload4 retains its captured frozen-plan or induced-rich policy. Existing frozen-plan completion labels retain their historical scope.

Cold restore preserves logical rich stamps, paid counters and the last summary, like old line history. It temporarily withholds fresh numerical/current-refutation and completion authority until the existing fresh whole bracket/identity gate. It does not clear history, replay the same paid rich proof or refill budgets merely to reread an unchanged archive. Read captured language, revision/currentness, availability and completion fields together.

Cancellation belongs to the returned operation report. Later status/inspection is a fresh observation and does not retain that cancelled-call flag. Session copy diagnostics include the outer held-provider increment once plus existing detached temporary contributions; they are not W/P/J authority.

The policy and report types are public in [rs_local_session.hpp](../include/ogi_phylo/rs_local_session.hpp). This guide describes the bounded contract; the linked results distinguish actual completion, censoring and retained regression coverage.
