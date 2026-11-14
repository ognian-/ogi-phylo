# Scaffold whole-score receipts

On successful published scaffold-experiment initialization, `round` and `final`
are freshly completed whole-score receipts with positive work. A `winner` is
conditional: it is freshly scored only for a strict whole-TOTAL improvement.

When adoption occurs, `winner` is completed with positive work and a TOTAL below
the source. The round and final TOTAL/UA match that winner. When no adoption
occurs, `winner` remains its default unavailable receipt (`completed == false`,
`work == 0`); the fresh round and final TOTAL/UA match the unchanged source.
Successful publication does not require a biological improvement or a winner.

Scope these relationships to successful publication. A failed later prefix can
retain a completed winner phase as diagnostic evidence even though adoption was
withdrawn. Such a receipt does not authorize publication or turn the failure
into a successful adoption. Ordinary checkpoint and independent whole-data
qualification obligations remain separate and unchanged.
