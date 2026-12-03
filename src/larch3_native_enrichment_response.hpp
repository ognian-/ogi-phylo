#pragma once
#include <stdio.h>
namespace matsen {struct error;}
namespace matsen::larch3 {
struct resident_native_enrichment_report;struct resident_native_grammar_price_report;
bool write_native_grammar_price_response(FILE*,const char*,const resident_native_grammar_price_report&,bool,const error&) noexcept;
bool write_native_enrichment_response(FILE*,const char*,const char*,const resident_native_enrichment_report&,bool,const error&) noexcept;
}
