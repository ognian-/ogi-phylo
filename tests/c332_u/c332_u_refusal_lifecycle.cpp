#include "c332_u_chart_refusal.hpp"
#include "c332_u_spr_refusal.hpp"
#include "c332_u_owner_fence.hpp"
int main() {
  U332_CHECK(u332::owner_fence_cases());U332_CHECK(u332::chart_refusal_cases());U332_CHECK(u332::spr_refusal_cases());
  puts("C332 U real allocation refusals, partial lane prefixes, cancellation, induced sibling failure and live-provider drainage: PASS");
}
