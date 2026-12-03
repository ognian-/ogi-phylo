#pragma once
#include <stdio.h>
namespace matsen {struct error;}
namespace matsen::larch3 {
struct resident_native_chart_portfolio_report;
bool write_native_chart_portfolio_response(FILE*,const char*,const resident_native_chart_portfolio_report&,bool,const error&) noexcept;
}
