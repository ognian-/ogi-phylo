#include "native_context_checked.hpp"
#include "native_context_search_internal.hpp"
namespace ogi_phylo::native_context_detail {
namespace {
struct phase {uint64_t& out;const uint64_t& spent;uint64_t before;~phase(){out+=spent-before;}};
bool finite(uint64_t value) noexcept {return value&&value!=none;}
bool concrete_observations(const state& first,context_work& work,bool& concrete) noexcept {
  const auto& observations=first.observed();buffer<uint8_t> seen{first.scratch,true};
  if(!seen.resize(size_t(observations.payload_count()),work.problem))return false;
  concrete=true;
  for(const auto id:first.shared_witness->sorted){
    if(!work.take())return false;const auto logical=first.logical_leaf(id),payload=observations.payload_id(logical);
    if(payload>=seen.size())return fail(work.problem,errc::invalid_graph,id,"active context observation payload is absent");
    if(seen[size_t(payload)])continue;seen[size_t(payload)]=1;uint64_t checked{};bool equal{};
    const bool okay=observations.matches_genome(logical,first.witness.genome_storage,first.witness.nodes[id].genome,
      {work.limit-work.spent},checked,equal,work.problem);
    if(!work.account(checked)||!okay||!work.take(0))return false;
    if(!equal){concrete=false;return true;}
  }
  return true;
}
bool classify(state* const* states,size_t count,buffer<uint8_t>& united,context_work& work,native_context_boundary_batch_report& report) noexcept {
  const auto& observed=states[0]->observed();const auto classes=observed.class_count();
  if(!united.resize(size_t(classes),work.problem))return false;
  for(size_t j=0;j<count;++j)if(!states[j]->variable.resize(size_t(classes),work.problem))return false;
  uint64_t sites{};
  for(uint64_t cl=0;cl<classes;++cl){
    if(!work.take())return false;const auto* info=observed.class_info(cl);
    if(!info||!info->weight||!checked_add(sites,info->weight,sites))return fail(work.problem,errc::invalid_graph,cl,"active context original class weight is invalid");
    for(size_t j=0;j<count;++j){
      auto& s=*states[j];uint8_t first{};
      if(!work.take()||!observed.mask(s.logical_leaf(s.leaf_ids[0]),info->representative_site,first,work.problem))return false;
      if(!first||(first&(first-1)))return fail(work.problem,errc::invalid_graph,cl,"checked active context leaf is not concrete");
      bool variable{};
      for(size_t leaf=1;leaf<s.leaf_ids.size();++leaf){uint8_t mask{};
        if(!work.take()||!observed.mask(s.logical_leaf(s.leaf_ids[leaf]),info->representative_site,mask,work.problem))return false;
        if(!mask||(mask&(mask-1)))return fail(work.problem,errc::invalid_graph,cl,"checked active context leaf is not concrete");
        if(mask!=first){variable=true;break;}
      }
      if(variable){s.variable[size_t(cl)]=1;united[size_t(cl)]=1;++s.variable_count;
        if(!checked_add(s.variable_sites,info->weight,s.variable_sites))return fail(work.problem,errc::overflow,cl,"active context original-site weight sum overflows");}
    }
    if(united[size_t(cl)]){++report.active_classes;if(!checked_add(report.active_sites,info->weight,report.active_sites))return fail(work.problem,errc::overflow,cl,"active context union weight overflows");}
  }
  if(sites!=observed.site_count()||report.active_sites>sites)return fail(work.problem,errc::invalid_graph,sites,"active context original weights do not partition reference columns");
  report.inactive_classes=classes-report.active_classes;report.inactive_sites=sites-report.active_sites;
  for(size_t j=0;j<count;++j)states[j]->variable_statistics=true;
  report.active_statistics_available=true;return true;
}
bool semantic(error problem) noexcept {return problem.code==errc::invalid_graph||problem.code==errc::malformed||problem.code==errc::overflow;}
}
bool prepare_context_active(state* const* states,size_t count,uint64_t baseline,native_context_preparation_mode mode,
    const active_profile_request& request,context_work& work,native_context_boundary_batch_report& report) noexcept {
  auto& first=*states[0];const auto& w=first.witness;const auto& observations=first.observed();
  report.original_classes=observations.class_count();report.original_sites=observations.site_count();
  if(!first.shared_witness||baseline>=infinity)return fail(work.problem,errc::invalid_graph,0,"active preparation needs checked same-frame observations");
  const bool profiles=request.sink!=nullptr;
  if((request.count&&!profiles)||(profiles&&(!request.nodes||!request.count||!finite(request.max_nodes)||request.count>request.max_nodes)))
    return fail(work.problem,errc::invalid_graph,request.count,"active profile request is not bounded");
  buffer<uint64_t> requested{first.scratch,true},minima{first.scratch,true};buffer<uint8_t> masks{first.scratch,true};
  if(profiles){
    const auto before=work.spent;phase observed{report.profile_work,work.spent,before};
    if(!requested.resize(request.count,work.problem))return false;
    for(size_t j=0;j<request.count;++j){
      if(!work.take())return false;const auto id=request.nodes[j];
      if(id>=w.nodes.size()||w.nodes[id].kind==node_kind::ua)return fail(work.problem,errc::invalid_graph,id,"active profile node is not an original non-UA node");
      requested[j]=id;
    }
  }
  bool concrete{};
  {const auto before=work.spent;phase observed{report.admission_work,work.spent,before};if(!concrete_observations(first,work,concrete))return false;}
  if(!concrete){
    report.full_fallback=true;
    if(profiles)report.profile_error={errc::unsupported,0,"active profiles require concrete original observations"};
    return prepare_context_outside(states,count,work,report.shared_dp_work,&report.processed_classes);
  }
  buffer<uint8_t> united{first.scratch,true};
  {const auto before=work.spent;phase observed{report.classification_work,work.spent,before};if(!classify(states,count,united,work,report))return false;}
  const bool projected=mode==native_context_preparation_mode::active;
  for(size_t j=0;j<count;++j)states[j]->projected=projected;
  buffer<uint64_t> dp{first.scratch,true};uint64_t cells{};
  if((report.active_classes||!projected)&&(!checked_mul(w.nodes.size(),4,cells)||cells>__SIZE_MAX__||!dp.resize(size_t(cells),work.problem)))return false;
  if(profiles&&report.active_classes&&(!minima.resize(request.count,work.problem)||!masks.resize(request.count,work.problem)))return false;
  uint64_t full_identity{},profile_rows{};bool sink_live=profiles;
  for(uint64_t cl=0;cl<observations.class_count();++cl){
    const bool active=united[size_t(cl)]!=0;if(projected&&!active)continue;uint64_t identity{};
    {const auto before=work.spent;phase observed{report.shared_dp_work,work.spent,before};if(!context_class_dp(first,cl,dp.data(),identity,work))return false;}
    ++report.processed_classes;const auto* info=observations.class_info(cl);uint64_t weighted{};
    if(!checked_mul(identity,info->weight,weighted))return fail(work.problem,errc::overflow,cl,"active original identity weight overflows");
    if(!projected&&!checked_add(full_identity,weighted,full_identity))return fail(work.problem,errc::overflow,cl,"reference identity sum overflows");
    if(active&&!checked_add(report.active_identity_total,weighted,report.active_identity_total))return fail(work.problem,errc::overflow,cl,"union active identity sum overflows");
    for(size_t j=0;j<count;++j){auto& s=*states[j];const bool variable=s.variable[size_t(cl)]!=0;
      if(variable&&!checked_add(s.active_identity_total,weighted,s.active_identity_total))return fail(work.problem,errc::overflow,cl,"carrier active identity sum overflows");
      if((variable||!projected)&&!context_class_outside(s,cl,dp.data(),work))return false;
    }
    if(active&&sink_live){
      {const auto before=work.spent;phase observed{report.profile_work,work.spent,before};
        for(size_t j=0;j<requested.size();++j){
          if(!work.take(4))return false;const auto* value=dp.data()+4*requested[j];auto minimum=value[0];
          for(unsigned state=1;state<4;++state)if(value[state]<minimum)minimum=value[state];uint8_t mask{};
          for(unsigned state=0;state<4;++state)if(value[state]==minimum)mask|=uint8_t(1u<<state);minima[j]=minimum;masks[j]=mask;
        }
      }
      error problem{};const active_class_view row{cl,info->representative_site,info->weight,identity,info->reference,minima.data(),masks.data(),requested.size()};
      const bool received=request.sink(request.context,row,problem);
      if(!work.take(0))return false;
      if(!received){
        report.profile_error=problem.code==errc::none?error{errc::io,cl,"active profile sink refused"}:problem;sink_live=false;
        if(semantic(report.profile_error)){work.problem=report.profile_error;return false;}
      }else ++profile_rows;
    }
  }
  if(!projected&&full_identity!=baseline)return fail(work.problem,errc::invalid_graph,full_identity,"full reference identity differs from checked baseline");
  if(report.active_identity_total>baseline)return fail(work.problem,errc::invalid_graph,report.active_identity_total,"union active identity exceeds checked baseline");
  report.inactive_total=baseline-report.active_identity_total;report.projected=projected;
  for(size_t j=0;j<count;++j){auto& s=*states[j];
    if(s.active_identity_total>baseline)return fail(work.problem,errc::invalid_graph,s.active_identity_total,"carrier active identity exceeds checked baseline");
    s.inactive_total=baseline-s.active_identity_total;
    if(projected&&!checked_add(s.outside_constant,s.inactive_total,s.outside_constant))return fail(work.problem,errc::overflow,j,"active exterior plus inactive constant overflows");
  }
  report.profile_ready=profiles&&sink_live&&profile_rows==report.active_classes;
  return finish_context_outside(states,count,baseline,work);
}
} // namespace ogi_phylo::native_context_detail
