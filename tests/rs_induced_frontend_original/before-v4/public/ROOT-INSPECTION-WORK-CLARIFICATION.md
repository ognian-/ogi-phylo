# Root public inspection WORK clarification

Captured from Root's explicit public SDK clarification on 2026-11-18.
This is a recorded public instruction, not an author inference or Source read.

Fresh native inspect() and workspace domain inspection return
`domain.work == domain.allowances.work_spent` cumulatively, before the first
induced call and after checkpoint/cold restore as well. Fresh-inspection
before/after conservation and durable receipt conservation are intended.
The induced operation's returned q.domain.work is likewise cumulative.

Do not generalize event-return work of every other operation. The older
workspace last-event-inspection comment in the held public snapshot is stale
prose; Root will correct it without a runtime change. All runtime assertions
except the separately authorized cursor iteration-order removal stay held.
