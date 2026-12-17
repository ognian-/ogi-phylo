# Continuing proofs from fresh benchmark trials

[benchmark-resume.sh](benchmark-resume.sh) takes complete, checked [benchmark.sh](benchmark.md) outputs. It measures how much additional native certification can improve the bracket from a founder-only solve. The original search and gates stay intact. The harness lives in the research checkout.

## Run

Each suite must include fresh trials. An `all` suite can contain other kinds of trials, which are excluded from continuation. For an example with two successive d10 passes, use a fresh output directory and keep the installed binary fixed during the run.

```bash
L=/path/to/larch3
S=/path/to/benchmark-output
publication/benchmark-resume.sh --binary "$L" --suite "$S" \
    --cases d5,d10 --passes 2 --work 96000000000 --verify-work 120000000000 \
    --seconds 230 --memory-mib 4096 --out /path/to/new-results
```

Omit `--cases` to include every fresh trial. Repeat `--suite DIR` to supply other founders or other independent fresh runs of the same founders. A suite path can appear only once. The harness charges every supplied trial, so avoid listing copied replicas of the same run. Use `--jobs N` to process at most N chains concurrently. The default is one. Additional proof passes for each trial run sequentially. `--passes 0` audits the opening only. The default is one pass and the cap applies independently per chain. A chain stops early if it reaches mathematical equality. Historical target scores have no role in the stopping rule.

The work, seconds and memory settings in the example are the defaults per production call. Separate native checks get 120 billion work units and 600 seconds each, adjustable with `--replay-work` and `--replay-seconds`. All native calls run with `PATH=/nonexistent`. A bounded producer exit of three requires successful independent replay. Missing or regressing passes, failed replays, changed source identities, or inconsistent brackets fail the run. `--require-frontier` also fails a completed run if any case misses either endpoint.

## What gets continued

The harness checks plan and identity pins, regenerates the source suite's gate and metric tables, and calls `verify --solution` for each selected fresh trial. The native report must reproduce the archived solve and verification output. The founder, named observations, fixed reference and targets must match the pinned benchmark. Prior solutions, external plans and donor arguments are excluded. As for the original benchmark, the preserved command and timing files are provenance records. The verifier establishes score claims independently of those records.

For each pass, `certify --resume` reads only the preceding certificate directory. The first call uses the original solution's lower-bound owner. The harness compares the source bytes and prior proof hash, checks the producer's report and runs `verify --certificate` in a separate process. Every next call reads the latest checked directory, even when only discovery state advanced. A scoring tie retains the first owner. The original tree witness can therefore remain the upper-bound owner while another directory supplies the lower-bound proof.

## Read the results

- `plan.tsv`, `suites.tsv` and `limits.tsv` identify inputs and caps. The suite numbers in chain IDs are zero-based in command order.
- `stages.tsv` reports the opening as pass zero, followed by every checked pass. The retained bracket can be tighter than the raw certificate interval. `proof_sha256` identifies the latest proof. `lower_sha256` identifies the scoring proof and `upper_sha256` identifies either the literal tree file or the proof of the upper owner.
- `state.tsv` records discovery file SHA-256, bytes and native restoration diagnostics where available. Older executables lack these fields. A checkpoint has no independent proof credit.
- `results.tsv` gives one cumulative row per independent trial. `gates.tsv` combines only the same case, retaining separate owners and their chain IDs. A lower difference at least zero and an upper difference at most zero meet the two pinned targets. The gate names start with `CONTINUED_` so they cannot be confused with original fresh performance.
- `timing.tsv` contains newly launched native processes. The individual chain directories retain commands, diagnostics and timing. `pins.sha256` covers the binary, harness, benchmark metadata and plan. Each chain's `input.sha256` covers its opening and newly produced proof files.

Work totals add the opening's `RUN.json` proof and internal verification meters to every continuation, including ties. Additional independent certificate replay work has its own column. Native `verify --solution` reports no separate work meter, so the two solution checks contribute times only. The opening's original verification is under `replay_s`, and the harness's second check is under `audit_s`. Wall and CPU sums include all producer and replay processes across selected chains. With parallel jobs the sum of process times can exceed the batch duration. Original optimization and guidance counters remain in the source suite's `metrics.tsv`.

## Tests

```bash
publication/benchmark-resume-test.sh
publication/benchmark-resume-test.sh --binary "$L" --suite "$S"
```

The first command checks synthetic ownership, cumulative costs, ties, missing passes, strict gates and invalid lineage. The second additionally requires a checked d-series suite with d5 already closed and d10 open. It tests changed founder and target metadata, donor contamination, failure handling and two short d10 passes.
