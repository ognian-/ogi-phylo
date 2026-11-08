#include "c332_u_chart_cases.hpp"
#include "c332_u_spr_cases.hpp"
int main() {
  U332_CHECK(u332::chart_lifecycle_cases());U332_CHECK(u332::conditional_durable_compatibility());U332_CHECK(u332::spr_lifecycle_cases());
  puts("C332 U four public workflows lifecycle, mathematical values/ranks, source retirement and durable compatibility: PASS");
}
