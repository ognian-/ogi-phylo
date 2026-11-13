#include "rs_local_scaffold_materialize.hpp"
#include "rs_local_endpoint_decode_internal.hpp"
#include "rs_local_endpoint_graft_internal.hpp"
#include "rs_envelope_internal.hpp"

namespace ogi_phylo {
bool rs_local_scaffold_access::materialize(const rs_fold& source,uint64_t cut,
    const rs_local_contributor_detail::endpoint& endpoint,rs_fold& out,const load_options& output,
    memory_budget& scratch,rs_context_limits limits,uint64_t& count,bool& cancelled,
    rs_joint_metrics& report,error& err) noexcept {
  rs_materialize_detail::tree local{scratch},whole{scratch};
  rs_context_detail::fixed_tree fixed{scratch};
  if(!rs_local_endpoint_detail::decode_key({endpoint.words.data(),endpoint.words.size()},
      {endpoint.members.data(),endpoint.members.size()},local,scratch,limits,count,cancelled,err))return false;
  rs_context_detail::meter work{limits,count,cancelled,err};
  if(!rs_context_detail::prepare_tree(source,source.root(),source.root(),fixed,work))return false;
  if(!rs_local_endpoint_detail::graft(fixed,local,cut,whole,scratch,limits,count,cancelled,err))return false;
  rs_envelope_limits emission{.work=limits.work,.max_classes=limits.max_classes,.tile_classes=limits.tile_classes,
    .cancellation=limits.cancellation,.retain_rows=false};
  rs_envelope_detail::meter writer{emission,count,cancelled,err};
  return out.emit_fixed_tree(source,whole,output,scratch,writer,report,rs_normalization::explicit_binary,err);
}
} // namespace ogi_phylo
