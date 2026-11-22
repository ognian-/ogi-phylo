# Independent Native grammar port tests (d1)

These tests read only public headers and older qualified `native_dag_chart`
fixtures/oracles. No new production CPP/internal/caller implementation was read.
Root owns compilation, execution, sanitizers and result artifacts.

The fixed universe fits 32 nodes,64 edges,16 original columns,256 parsed trees,
and eight free internal vertices per selected tree. Actual principal fixtures
have 20 or fewer nodes and four or two raw columns. The older tiny oracle
exhaustively enumerates every Source child-group choice and every four-state
internal assignment per raw column, counting the fixed reference-UA edge.
Region/outside profiles are independently enumerated from actual selected edge
subsets. Whole-tree ground truth never uses the compact boundary identity.

`outside.cpp` has three complete positive fixtures:

- Region AAC and outside AAC over reference CCGA, with final invariant A.
  Region B=3 with masks AC/AC/AC/A or A/A/A/A. Actual exterior hard-star and
  binary alternatives give containing-port queries7/9, whole optimum7. Repeated
  C columns and the changed G reference exercise full pattern classes/weights.
- Genuine two-site exterior topology alternatives, disjoint regional/exterior
  names, reference GG. Actual regional root-A/root-C profiles have B=2 and whole
  coherent score7; illegal independent per-site topology choices score6.
- The first fixture plus a bypass: whole optimum6, containing-port queries7/9,
  and min(old whole,query) retains6.

Every outside row must have a supporting edge list equal to an actual parsed
Source context, excluding target cut/descendants. Raw C and S masks are checked
by independent assignment enumeration of that exact context; the complete row
family is compared with coherent-context complete-mask/minimum-baseline dedup.
Every actual regional profile is compared with whole-tree rescoring.

A fresh-owner row-cap sweep1..32 requires both unknown/no-target-row cases and
incomplete owners with attained UB. Partial flags/LB0/UB are checked against exact
whole rescoring. Separate positive construction work/product/context-edge caps,
query-call cap, memory refusal, cancellation, invalid ports/masks, graph clones,
wrong-source/reset/incomplete/nonordinary charts, and same-chart reset/reinitialize
exercise readiness/incarnation guards. Copies test bad paging preservation and
valid end/zero-capacity behavior.

`copy_state_choices` follows actual returned child-state IDs recursively. Its
regional derivation joins a winning outside context and cut edge, giving an
actual Source parse with independent topology optimum7. The public tree emitter
owns that graph and Source maps after all Source/chart/outside providers retire.
It copies literal states; topology optimum is distinct from a new TOTAL/UA
assignment receipt.

`patch.cpp` fixes region `((a,c),b)` with outside d, observations a=b=A,c=d=C,
reference C and old whole optimum2. `a_with_c` adds `((a,b),c)`, whole1;
`b_with_c` adds `((c,b),a)`, whole2. Both run with singleton families and complete
leaf/unary-wrapper families (four old and four new parses). Exact required
root/intermediate child families are asserted. Every old edge-set parse remains;
only the registered old parent/group receives an added attachment and outside
edges stay fixed. Outside on old Source prices the actual new root's independently
enumerated B/masks: min(old whole,query) must equal full patched rescoring for all
four strict/neutral cases.

Original stable node metadata, edges, text/sample/annotation/allele/mutation
prefixes, absolute old genomes, reference and named observations are compared.
Rebuilt adjacency/kinds/genome handles are not compared as raw bytes. Source
fingerprints stay fixed. Canonical inner keys are independently compared by
kind, absolute genome and named-leaf child partition. An existing canonical
(a,b) intermediate missing required unary alternatives refuses instead of being
enriched. A sufficient already-attached root/intermediate reuses IDs unchanged,
retaining eight parses and optimum1.

Seven patch refusals cover output/source/work limits, pre-cancellation, wrong
nested edge/port and provider aliasing. A patched optimum is emitted as one owned
whole tree; missing/duplicate/extra target choices refuse. After provider retirement
that tree validates with unchanged observations and optimum1. Literal stored-state
score2 explicitly distinguishes emission from assignment.

CTest names are `GrammarNativeOutside_Original` and `GrammarNativePatch_Original`,
serial with180-second limits. All finite fixtures and literal expectations were
frozen before Native execution. Review and run outcomes belong in root's external
result record. Source-author checks were text review only; no build/Native run.
