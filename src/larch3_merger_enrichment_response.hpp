#pragma once
#include <stdio.h>
namespace ogi_phylo {struct error;}
namespace ogi_phylo::larch3 {
struct resident_merger_enrichment_report;
bool write_merger_enrichment_response(FILE*,const char* family_name,const char* best_name,
    const resident_merger_enrichment_report&,bool accepted,const error&) noexcept;
}
