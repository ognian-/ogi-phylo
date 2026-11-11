# App372 bootstrap originals

These files were independently authored using public headers, the Root-curated
`App372-public-wire-contract.txt`, and completed older App368/369/371 fixtures.
The author did not inspect selected App372/U340 implementation source, diffs,
source reviews, handoffs, current logs, ELF files or runtime results. The author
did not build, configure, preprocess, probe, import or run these tests. Root owns
all native work and installation. All files remain external to git here.

- `bootstrap_fixture.hpp` creates a balanced fixed binary tree with 103 logical
  names, a proper 101-name primary clade and two frozen outside names. Four raw
  mask patterns (11 explicit sites) include ambiguity, missing states and nonzero
  UA. The direct four-state oracle uses original masks, references and topology.
  The fixture supports up to 300 primary names without old 32-bit member masks.
- `test_native.cpp` covers the selected moderate preset, distinct fresh owners
  and allowances, carrier-only PLAN seeding, source retirement, owned finish,
  failure cleanup, failed reinitialization without refill, and legacy
  <=100-leaf/one-perturbation separation using a completed App368 fixture.
  Old nine refers to script argument count, not a native start limit.
  `--write-native PATH [METADATA.json]` is a Root-run input generator for the
  other tests. Its public checkpoint conversion derives actual root/101-leaf
  PRIMARY IDs and the separate PLAN preorder from that exact PB. Optional
  small metadata records path/byte length/FNV and the exact101 members; FNV
  binds this controlled fixture's bytes, not a cryptographic authority.
- `test_workspace.cpp PATH` creates a bounded original native PB, derives cut
  coordinates by public load/finalize and
  `initialize_checkpoint(..., explicit_binary)` of that exact PB, and
  independently checks the experiment's returned members and full TOTAL/UA.
  It checks initial W once, P's five admitted entry phases plus reported inner
  checkpoint/score work once, P failure prefixes, exclusivity and cleanup.
  Flags describe successful operations, not entry. For tiny extraP0..3 the
  exact hard ledger is min(extra,nextPhase), where nextPhase is1 before open,
  2 before load, 3 before finalize and4 after finalize. Success flags remain
  ordered; a native load may fail within its separate clade allowance. No
  preparation/verification can be entered, clade work stays outside genericP,
  and reported initial227+actualP must remain exact and within the cap.
  The input path must not already exist; this test removes the file at success.
- `test_frontend.cpp` checks effect-free authored ten-role recognition, old
  nine-role signatures, numeric tenth-role validation and append/resume at
  workers 1 and 4. Public frontend interfaces expose no raw 16-word fact or
  eight-capture inspection; exact whole-command behavior is the public control.
- `test_cli.py --larch3 ELF --native-helper ELF --output DIR` performs the
  positive preorder PLAN bootstrap with actual PRIMARY ID through the authored
  command, finish/drop,
  native checkpoint and full original-mask/identity/TOTAL/UA comparison using
  an independent small protobuf reader. It binds metadata to the exact source
  PB and independently verifies all103 names/masks/reference/topology plus the
  mapped101-member PLAN. The whole-PRIMARY refusal uses the derived actual
  root ID, never a presumed root preorder. It adds malformed arity/type/value
  and admission cases. All14 programs remain. It invokes only the supplied
  Root-built binaries, once Root runs the test.

Compile with public include paths and bounded plain test storage, plus
`ogi-phylo/tests` for the completed `app368/app368_fixture.hpp` include.
Link the native test with the ordinary scientific library; workspace/frontend
tests need the resident larch3 library. The transport helpers use C headers
and fixed-capacity arrays/strings/member lists, avoiding hosted STL headers
that conflict with the project's existing standard-namespace shims. Do not
add parallel builds per author.
No archive format tests are owned here; the other helper owns that scope.
The direct native preset's `search.local.max_nodes` cap is 100000. The
workspace's separate source `max_nodes` remains100000, while ordinary search
admission clamps the retained policy field to
`min(100000, workspace_options.max_search_nodes)`. This fixture leaves that
distinct search option at its documented4096 default and requires exactly4096
after admission; it does not enlarge a cap to match the native request.
Moderate geometry separately derives 599 local nodes (2*300-1), 358801 raw
pairs, and 10764030 trial capacity per maximum-size locus; the global scored
trial allowance remains 12672320. Neither enlarges memory grants. All remaining
saved policy and geometry expectations remain exact; mismatch-only diagnostics
print their public values. The CLI cleanup check uses its successful
local-domain/fold drop reports and the established graphs/folds/part-bank/
private-owned/private-reserved zero fields. `has_local_domain` belongs to the
native workspace snapshot, not the CLI formatter contract.

Public API gaps: `detail::conditional_preorder_spec` is only forward-declared
in the public workspace header, so the external public-only C++ original cannot
construct its array. The authored CLI covers that PLAN-preorder entry, while
PRIMARY always uses actual node IDs. The workspace C++ original uses the
exact same public checkpoint conversion to derive direct IDs. No equality
across normalizers or assumed difference between ID and preorder is used.
The originals do not claim shared owner identity across loads.

The native/workspace tests intentionally stop at bootstrap: they make no search
completion, timing, data-scale or biological-improvement claim. Acquisition
batching/trial arithmetic and all archive forms are assigned to other originals.
In particular, geometry assertions at maximum L=300 do not execute an actual
L=101 acquisition. These originals do not establish the per-locus
`min(30*201*201, remaining_global_trials)` bound (1212030 before the remaining
global cap), actual 101-member committed history, or censor behavior in advance.
Those checks remain the acquisition/math original's responsibility; the CLI
asserts zero loci/moves/starts at its bootstrap boundary.
