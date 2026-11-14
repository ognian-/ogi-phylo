# Generic Root measurement client proposal

This is an unexecuted client design. It names no real dataset, archive, result,
input selection or experiment grant.

A Root-owned client can accept explicit `--owner-checkpoint PATH`,
`--matching-ordinary PATH`, `--part 0|1`, `--radius N`, `--cap N`,
`--neutral N`, `--improving N`, `--rounds N`, `--objectives N`,
`--cells N`, `--retained N`, `--work N`, `--provider-bytes N`, and
`--output-checkpoint PATH`. It must restore the actual existing owner without
refilling W/P/J or enrichment history, inspect both complete mandatory PLAN
member/name sets, and load a separately owned explicit ordinary graph. All
nine provider roles remain distinct. A fresh `query_basis` is taken immediately
before each requested one-part call.

For each call the client records parameters, input/result revisions, all
nineteen history cells, every public call phase work/copy metric, ordinary
baseline/trial completed objectives, actual baseline/query node+edge cells,
conditional context objectives, exact structural-choice counts and topology
keys, provider CURRENT/PEAK and real wall/CPU/RSS. It emits current history even
when a later call fails. Ordinary and contextual work/objectives remain separate
from inclusive existing owner J. A finite CAP prefix is reported as incomplete
when applicable, with no plateau or full-neighborhood claim.

Any whole improvement goes through the existing independently verified strict
`query_and_adopt` authority. The client never adopts during enrichment. After
adoption it rejects an older ordinary graph; a later call needs an explicitly
prepared matching new graph. It saves normal owned output only after requested
calls complete, retires all transient owners, and reports physical costs even
when language publication fails. Root alone selects a new authorized real-data
experiment after small-test qualification and reserves exclusive timing/native
resources according to the shared repository policy.
