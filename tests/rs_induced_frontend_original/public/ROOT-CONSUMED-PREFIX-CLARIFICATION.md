# Root public consumed-prefix/admission clarification

Recorded from Root's explicit public SDK clarification, 2026-11-18; no Producer
implementation or runtime output was acquired to derive this contract.

Whenever emitted, `rs_local_domain_induced NAME` includes attempted=0/1, the
native domain admission flag report.induced.attempted. Dispatched requests with
valid owner/current revision admitted to native processing report1 even if later
parse/resource/cancel/observer processing fails. Pre-admission stale/ownership/
limit refusal reports0; syntax/name/type refusal may emit no operation row and
counts0. Known valid malformed CSV and WORK1 require admission1/consumed count1.
Lexically variable escape/raw-NUL cases use actual readiness/emitted admission
plus held no-charge/paid conservation. A success followed by an admitted failed
request has consumed prefix2. Zero actual kernel WORK does not imply count0.

MACHINE-SESSION.md describes NEW request submission semantics. Re-sending a
payload in a new increasing-ID request starts another operation. Re-dispatching
the same accepted command_frontend submission retains its previous result/count
and emits no new effects or responses. These are separate public contracts.
