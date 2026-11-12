# Saved trial history and admission ceilings

The acquisition epoch's `policy.search.local.max_trials` limits admission of
new local work. It is separate from already paid trial history and the global
history bounds documented in `RS-LOCAL-ARCHIVE-V3.md` and
`RS-PREPARED-REFINEMENT.md`.

A saved local admission ceiling may be zero or below carried usage. A read-only
restore can retain that state: it preserves the exact saved ceiling, completed
results, histories, RNG and spent allowances, while charging actual restoration
work. It does not reset trials, widen policy or grant new search work.

Prepared admission requires room under both the saved local ceiling and the
global ceiling. Otherwise it refuses with resource exhaustion before opening a
numerical session or granting any new candidate, seed or RNG credit. Refusal
bookkeeping must retain any actual charged work; zero remaining allowance must
never become a positive allowance through unsigned subtraction.

This distinction does not relax archive framing, identity, global trial-history
bounds, or saved W/P consistency. A constructed lower admission ceiling alone
does not make unchanged historical trial counts malformed.
