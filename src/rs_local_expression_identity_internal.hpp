#pragma once
#include <ogi_phylo/rs_fold.hpp>

namespace ogi_phylo::rs_local_contributor_detail {struct expression_bank;}
namespace ogi_phylo::rs_envelope_detail {struct meter;}

namespace ogi_phylo::rs_local_expression_identity_detail {
// Synchronous structural proof for one already validated expression bank and
// one rooted, fixed current tree. POSTORDER comes from the checked current
// traversal; all borrowed sources/providers outlive this lexical owner.
// Preparation is lazy and runs once. Leaf-count/min-rank pairs only locate
// candidate actual clades: exact leaf ranks and binary links prove matches.
class binding {
  struct clade {uint64_t members{},minimum_rank{__UINT64_MAX__},left{__UINT64_MAX__},right{__UINT64_MAX__};};
  memory_budget& memory_;
  const rs_local_contributor_detail::expression_bank& bank_;
  const rs_fold& current_;
  const uint64_t* postorder_{};size_t count_{};
  buffer<clade> clades_;
  buffer<uint64_t> index_,matches_;
  bool attempted_{},ready_{};
  bool prepare(rs_envelope_detail::meter&) noexcept;
  bool candidate(uint64_t members,uint64_t minimum_rank,uint64_t&,
      rs_envelope_detail::meter&) const noexcept;
 public:
  binding(memory_budget& memory,const rs_local_contributor_detail::expression_bank& bank,
      const rs_fold& current,const uint64_t* postorder,size_t count) noexcept
    :memory_{memory},bank_{bank},current_{current},postorder_{postorder},count_{count},
     clades_{memory,true},index_{memory,true},matches_{memory,true}{}
  binding(const binding&)=delete;binding& operator=(const binding&)=delete;
  // Output remains false on failure. Empty expressions cannot match physical
  // clades. No display enumeration, numerical row or objective enters proof.
  bool match(uint64_t expression,uint64_t current_form,bool&,
      rs_envelope_detail::meter&) noexcept;
};
}
