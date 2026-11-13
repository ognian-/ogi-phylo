# App379 V4: completed target/class-span lease conservation

The complete V3 packet (twelve payload/receipt files and FROZEN.sha256) was
preserved and verified before edits in history/v3-6fae. Its FROZEN is
6faef7aa75b97397c74131356d0102f2dda80cfcfd1f3efc51cf3f3aedb0a8be;
manifest 193bd9f00736900bd9c2f065487e93135f28ad171affa6b6b3c8c22a6fe49804.
Root separately preserved the actual failure before repair at
../App-numerical-actual-failure1. No producer, ELF or archive body was opened.

The permitted own diagnostic log
../C347-App-R-numerical-lease-diagnostic-v1.log has SHA256
ac6f1df10937e61820a412042155eac3861d460862d8197cdc3bd6c44c60a965.
It reports the completed improving-cut prefix before the old lease assertion
fails. The later final key/whole/J gates were not reached. This is an Original
unit error, not evidence of a production algorithm/counter failure or a full
numerical-parent pass.

V3 assumed one scalar class per target/class lease. The public contract does
not promise that. Root's public clarification permits a lease to cover a
nonempty class span, bounded above by requested tile width T. For C completed
full objectives and the independently established A=3 active classes, each
candidate therefore needs between ceil(3/T) and 3 leases:
C*ceil(3/T) <= completed leases <= 3*C.
Scalar T1 makes both bounds exactly 3*C. T2 need not fully pack every span.
No observed candidate/lease counts or ratio is made a golden.

Root authorized the same correction at exactly two existing equality sites:
the completed improving control and the active-neutral completed SPR-plateau
control. The neutral check runs after its existing full-completion, plateau,
TOTAL71 and exact independent candidate-count gates. No bounds are added to
resource/failure/partial-cut cases.

Each replacement checks T>0, calculates ceil(3/T) as 1+2/T without an overflowing
3+T-1 sum, and uses the already-held checked add/mul functions for the lower
and upper products. No helper or fixture math changes. All score/key/order/
tie/protection/weight/cap/H-positive/J-once/whole/provider assertions remain.
resources.cpp, workspace.cpp and fixture.hpp are byte-held. README changes
only the scalar-class-per-lease overclaim to this span-unit conservation law.

The numerical and README forward/inverse patch files are exact deterministic
V3/V4 diffs. The manifest/FROZEN changes are administrative. Root alone performs
the affected retry in a fresh artifact directory after very narrow peer review.
No author native/configure/build/preprocess/probe/import/test/scorer execution,
canonical/CMake edit, commit, producer/private Source/Source-peer, ELF or
archive-body access occurred.
