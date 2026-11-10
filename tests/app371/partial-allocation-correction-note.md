# App371 V2 partial-allocation public oracle correction

The exact six-file V1 packet and manifest781d5e012d8febdae07a13e71d4e4a2af05984d7c8073ed3a8929bcf77af4e4a
remain untouched in `../original-App/`. No V1 runtime was executed by an author.

ROOT clarified the public compact metric contract: cache payload is a required
extent, and may be nonzero before a failed allocation, with capacity and charge
zero and responses not ready. That is honest mandatory-preparation failure
evidence. V1's unconditional payload<=capacity assertion could reject it.

Only the native and CLI payload assertions change: require payload<=capacity
when responses are ready **or** actual capacity is nonzero. The native's
capacity<=charge, readiness and every mathematical, work, owner, fallback,
failure and lifetime assertion remain unchanged. No new numerical allowance,
fallback, debit, private size formula or forced fit/readiness is introduced.

This correction is source-derived from ROOT's public clarification, not a
production or runtime diagnosis. V2 remains unexecuted, producer/ELF blind and
subject to independent original peer plus ROOT installation/runtime authority.
