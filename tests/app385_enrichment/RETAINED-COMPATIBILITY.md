# Truthful legacy reader coverage in App385 v5

This is authored scope, not a new observed test result. Root alone executes the
whole final qualification and all required Release/ASan/UBSan invocations.

| Payload | Positive coverage | New negative/control |
| --- | --- | --- |
| Inner1 | Explicitly constructed legal unprepared downgrade in app385_integration. | Existing malformed cases retained. |
| Inner2 | Explicitly constructed legal unprepared downgrade in app385_integration. | Existing malformed cases retained. |
| Prepared inner3 | Retained genuine completed prepared-history Original, especially CTest app376_prepared_wire. | App385 now constructs empty prepared3 only as a malformed negative, requiring `prepared payload requires a nonempty completed history`. |
| Continued inner4 | Actual public positive-J continuation checkpoint in separately invoked app385_continued. | Its existing profile/unbound cases retained. |
| Enriched inner5 | Actual native/workspace saves and normal same/new-process restores in app385_integration. | Existing hidden-unbound/profile/history cases retained. |
| Enriched continued inner6 | Actual public enrichment after positive-J continuation, separately invoked app385_continued. | Its existing profile/unbound cases retained. |

The retained prepared sources are W/tests/app376_prepared/{fixture.hpp,wire.cpp,
wire.hpp,numerical.cpp,refusals.cpp,workspace.cpp,CONTRACT.md,proposed-CMake.cmake}.
Their four already retained CTest names are app376_prepared_numerical,
app376_prepared_refusals, app376_prepared_wire and app376_prepared_workspace.
The corresponding executable names add the `test_` prefix. Their declared wire
parent creates real nonempty prepared histories through public operations and
checks the prepared payload, normal restore, trial/work preservation and
independent whole scores. It uses retained outer framing as documented in that
Original contract; App385 does not relabel an impossible empty prepared history
as a reader positive.

Root states these retained parents remain in the whole final scope; this packet
neither duplicates their registration nor claims to execute them. They and the
separate continued logical invocation must remain in final sanitizer coverage.
W=/home/ogi-agent/github/ogi-phylo-app376.
