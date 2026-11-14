# Public cold checkpoint accounting repair — Source contract

Source repair pending Root rebuild and runtime qualification; this note is not
execution evidence. Root's preserved public observation identified a newly
written cold moderate checkpoint that lost previously known trial accounting.
Source authors did not read the actual clients, raw results, checkpoints, ELFs,
failure archives or independent reviews.

The old current-writer selection used the rich normal archive only when a known
acquisition count differed from committed epoch moves, or another rich-history
trigger applied. Equality of two counters does not imply that trial knowledge
is absent. A cold owner can therefore have known accounting while that writer
chooses outer `L3LOCA2`, which has no refinement accounting section. Its reader
correctly treats accounting as unknown.

The repaired writer chooses existing outer `L3LOCA3` whenever its current trial
history is known, including a canonical empty cold history. Existing rich
refinement payloads already encode the knowledge flag and actual counter. The
saved actual floor and ceiling are preserved without an enrichment/refinement
warm-up, policy retagging, new codec version, fabricated trial, reset or resource
grant. No scientific/search behavior changes. Additional rich-section bytes and
codec work consume the existing persistence allowance and held memory/IO caps;
they can cause an honest ordinary resource refusal.

Existing `L3LOCA1`/`L3LOCA2` images remain readable and their genuinely missing
trial knowledge remains unknown. This repair does not recover a count from old
rows, absence of history, or a guessed zero. It also never turns an unknown live
owner into a known one merely by checkpointing it. Existing rich-history triggers
and all reader/validation rules are unchanged.

Public clients can inspect trial accounting before a cold checkpoint and after
normal restore, comparing the actual typed accounting fields when available.
Newly saved known owners use the rich representation automatically; no extra
operation is required. Normal restore still applies existing W/P/provider
ceilings and charges its actual work. Runtime verification remains Root-owned.
