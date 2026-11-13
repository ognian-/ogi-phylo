# Inspecting an owned local domain's language

An owned `rs_local_domain_handle` identifies the current local owner and its
owned conditional language. It is a different handle mode from a resident
`rs_conditional_chart_builder_handle`.

Use these read-only workspace operations after initialization, query/refresh
or normal restore:

```cpp
bool inspect_rs_local_domain_language(rs_local_domain_handle,
    rs_conditional_chart_metrics&, error&) const noexcept;
bool inspect_rs_local_domain_language_port(rs_local_domain_handle,
    uint64_t ordinal, rs_conditional_port_metrics&, error&) const noexcept;
```

Both operations validate the workspace owner and local-domain generation,
then delegate to the existing native language's const inspection methods.
They return value observations only. They allocate nothing, debit no W/P/J,
change no search/RNG/archive state and expose no borrowed language pointer or
resident builder alias. Every failure preserves the caller's output. Missing,
foreign or stale local-domain handles and unavailable port ordinals fail
through the ordinary handle/native inspection guards.

The aggregate metrics describe the actual current language. A port ordinal
indexes that current language; obtain fresh metadata after adoption or context
refresh rather than treating an earlier ordinal as a durable identity.
`rs_conditional_port_metrics` retains the native definitions of cut/preorder,
parent/depth, leaf count, role, partition/selector counts and revision fields.

`resident_rs_local_domain_report::builder` is source-builder provenance. It
does not register or alias the owned language, and may be empty after owned
initialization or restore. Passing it to resident builder inspection does not
inspect this local domain. The resident builder API remains for independently
registered resident builders. Direct native callers may continue using the
existing caller-confined `rs_local_domain::language_view` contract; these
workspace operations create no longer borrowed lifetime.
