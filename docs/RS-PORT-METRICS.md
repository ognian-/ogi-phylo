# Conditional port metrics

`rs_conditional_port_metrics::parent` and `depth` describe declared-port nesting.
The parent is a declared port ordinal, or `UINT64_MAX` when there is no declared
parent. Depth is one-based: a top-level port has depth1. A single mandatory port
at a proper carrier cut therefore has no parent and depth1, independently of the
cut's depth in the carrier tree. Carrier cut and preorder coordinates are current
carrier coordinates and must be rebound after adoption, refresh or restoration.

`active_words` counts coherent active conditional words rooted at that port,
including choices in referenced nested ports. It is not a scored-candidate or
topology-distinct endpoint count. Whole-language word count is the product over
top-level ports. With one mandatory top-level port and fixed outside, its count
and availability flag equal those of the whole language. Overflow or unavailable
counts set `active_words_available` false and the value to0; the flag is required
when interpreting the value.

The workspace owned-domain language and port getters return these existing native
metrics by value. They introduce no alternate depth or word-count convention.
