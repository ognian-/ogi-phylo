#pragma once
#include <stdio.h>
namespace matsen {struct native_enrichment_round_policy;struct native_enrichment_round_report;}
namespace matsen::larch3 {
struct retained_enrichment_response_names {
  const char* summary;const char* candidate;const char* region;const char* start;const char* scope;const char* parent_request;
};
bool write_retained_enrichment_rows(FILE*,const char*,const native_enrichment_round_policy&,
    const native_enrichment_round_report&,const retained_enrichment_response_names&,bool consistent) noexcept;
}
