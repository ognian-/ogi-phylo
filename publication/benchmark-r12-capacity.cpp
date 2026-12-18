// Diagnostic on the original d4 transfer. Reconstruct the validated
// selection, hold every non-bridge payment fixed, and ask whether private
// copies of occurrences can be funded by redistributing bridge payments.
// This is an attribution diagnostic. It does not issue proofs.
#include "larch3_certificate_cli.hpp"
#include "topology_certify_discovery_state.hpp"
#include "topology_certify_verify_internal.hpp"
#include <larch3/larch3_workspace.hpp>
#include <stdio.h>
#include <stdlib.h>

using namespace matsen;
using namespace matsen::larch3;
using namespace matsen::larch3::topology_receipt_detail;

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d, %s failed\n", __LINE__, #x); return 1; } } while (0)
int main(int argc, char** argv) {
  CHECK(argc==3);
  memory_budget memory{4096ULL << 20};
  topology_bound_meter work{240'000'000'000ULL};
  work.deadline_ns=clock_ns()+1200'000'000'000ULL;
  error err{};
  verified_opening v{memory};
  discovery_state before{memory},after{memory};
  auto load=[&](const char* path, discovery_state& d) {
    char file[4096];
    int n=snprintf(file,sizeof file,"%s/discovery.bin",path);
    bool witness{},plan{};
    v=verified_opening{memory};
    return n>0 && size_t(n)<sizeof file && open_refit_input(path,v,witness,plan,memory,work,err) &&
      load_discovery(file,v.expected,v.input,v.structure,v.weights,d,memory,work,err);
  };
  CHECK(load(argv[1],before));
  const auto parent=v.expected;
  CHECK(load(argv[2],after));
  CHECK(same_digest(parent.observation,v.expected.observation) &&
        same_digest(parent.reference,v.expected.reference));
  const auto& b=after.bank;
  const auto n=after.rows.primitives.size(),p=before.rows.primitives.size(),c=before.rows.cuts.size();
  CHECK(before.bank.columns==b.columns && n>=p && after.rows.cuts.size()>=c);
  // Ordinal ranges of a pure transfer: target primitives, imported
  // primitives, target cuts, imported cuts. Verify the old coefficients.
  for (size_t j=0;j<p+c;++j) {
    const auto& x=before.bank.rows[j];
    const auto& y=b.rows[j<p?j:n+j-p];
    CHECK(x.rhs==y.rhs && x.divisor==y.divisor && x.count==y.count);
    for (size_t k=0;k<x.count;++k) {
      auto a=before.bank.coefficients[x.first+k], z=b.coefficients[y.first+k];
      CHECK(a.column==z.column && a.value==z.value);
    }
  }
  using I=__int128_t;
  struct load_pair { I x{},y{}; };
  buffer<load_pair> costs{memory,true};
  buffer<I> bridge{memory,true};
  buffer<size_t> first{memory,true};
  const auto blocks=v.structure.blocks.size();
  CHECK(costs.resize(b.columns,err) && bridge.resize(blocks,err) && first.resize(blocks,err));
  for (size_t i=0;i<n;++i) {
    const auto& r=after.rows.primitives[i];
    if (r.kind==hybrid_kind::bridge) first[r.index]=i+1;
  }
  const auto& fit=after.packing;
  CHECK(fit.lower==v.expected.lower && fit.denominator);
  for (size_t i=0;i<after.rows.selection.size();++i) {
    const auto j=after.rows.selection[i].row;
    const auto weight=I(fit.prices[b.columns+i]);
    if (j<n && after.rows.primitives[j].kind==hybrid_kind::bridge) {
      bridge[after.rows.primitives[j].index]+=weight;
      continue;
    }
    const auto& row=b.rows[j];
    const bool own=j<p || (j>=n && j<n+c);
    for (size_t k=0;k<row.count;++k) {
      const auto a=b.coefficients[row.first+k];
      if (a.column<b.sites) continue;
      auto& slot=costs[a.column];
      (own ? slot.x : slot.y)+=weight*a.value;
    }
  }
  size_t coupled{}, saving{}, shortfall{}, infeasible{};
  I total{};
  printf("block\ttarget_need\tdonor_need\tshared_need\tpaid\tmin_site_slack\tscale\n");
  for (size_t j=0;j<blocks;++j) {
    CHECK(first[j]);
    const auto& r=b.rows[first[j]-1];
    CHECK(r.divisor==1);
    I x{},y{},z{},slack=I(UINT64_MAX);
    for (size_t k=0;k<r.count;++k) {
      const auto a=b.coefficients[r.first+k];
      if (a.column<b.sites) {
        CHECK(a.value==1);
        I room=fit.prices[a.column];
        if (room<slack) slack=room;
      } else {
        CHECK(a.value==-1);
        const auto s=costs[a.column];
        if (s.x>x) x=s.x;
        if (s.y>y) y=s.y;
        if (s.x+s.y>z) z=s.x+s.y;
        CHECK(bridge[j]-s.x-s.y==I(fit.prices[a.column]));
      }
    }
    CHECK(bridge[j]>=z && x+y>=z && x+y<=I(UINT64_MAX) && bridge[j]<=I(UINT64_MAX));
    if (x+y>z) {
      ++saving;
      total+=x+y-z;
      printf("%zu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\n",j,uint64_t(x),uint64_t(y),uint64_t(z),
             uint64_t(bridge[j]),uint64_t(slack),fit.denominator);
    }
    coupled+=x>0 && y>0;
    shortfall+=x+y>bridge[j];
    infeasible+=x+y>bridge[j]+slack;
  }
  CHECK(total<=I(UINT64_MAX));
  fprintf(stderr,"blocks=%zu coupled=%zu saving=%zu shortfall=%zu infeasible=%zu "
                 "mass_saved=%lu/%lu work=%lu\n",blocks,coupled,saving,shortfall,infeasible,
          uint64_t(total),fit.denominator,work.used);
}
