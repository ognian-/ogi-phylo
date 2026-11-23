// Private compiled continuation, included inside the trial caller's namespace.
struct current_usage {
 uint64_t probes{},promotions{},attempts{},states{},products{},choices{},discovery{},epochs{},selection_work{},refresh_work{},selection_ns{},geometry_builds{},geometry_reuses{},witness_prepare_calls{},witness_prepare_reuses{},direct_matches{},response_work{},response_unknown{},complement_used{},pool_considered{},pool_retained{},pool_selected{};
 bool response_attempted{},response_incomplete{};
};
// Insert after current_usage inside the private continuation namespace.
// Optional measurement failures return true with complete=false; semantic,
// basis, mask, IO and nonoptional arithmetic failures return false.
struct current_response_result {
 uint64_t rows{},new_masks{},cheaper{},equal{},dominated{},saving{};
 bool complete{},unknown{true},useful{};
};
class current_response_frame {
 struct row {uint64_t hash{},baseline{none};};
 memory_budget& memory_;const buffer<dag_fitch_chart_pattern_descriptor>& patterns_;
 arm_budget& budget_;current_usage& used_;buffer<row> rows_;buffer<uint8_t> masks_,scratch_;
 uint64_t epoch_{none};bool attempted_{},available_{};
 struct selection_timer {
  arm_budget& budget;bool owned;
  selection_timer(arm_budget& b,bool scan) noexcept:budget{b},owned{scan&&!b.selection_began}{if(owned)budget.begin_selection();}
  ~selection_timer(){if(owned)budget.end_selection();}
 };
 static bool optional(const error& err) noexcept {return err.code==errc::resource_limit||err.code==errc::unsupported;}
 static uint64_t copy_delta(uint64_t before,uint64_t after) noexcept {
  return before==none||after==none||after<before?none:after-before;
 }
 bool charge(uint64_t count,stage phase,uint64_t began,error& err) noexcept {
  if(!budget_.live(phase,began,err))return false;
  if(used_.response_work>response_novelty::max_work||count>response_novelty::max_work-used_.response_work)
   return fail(err,errc::resource_limit,used_.response_work,"Current response lifetime WORK cap");
  if(!budget_.pay(count,phase,err))return false;used_.response_work+=count;return true;
 }
 template<class T> bool reserve(buffer<T>& values,uint64_t count,stage phase,uint64_t began,error& err) noexcept {
  if(count<=values.capacity())return true;
  uint64_t capacity{},bytes{},copy{};
  if(!checked_mul(values.capacity(),2,capacity))capacity=count;if(capacity<count)capacity=count;
  if(capacity>__SIZE_MAX__||!checked_mul(capacity,sizeof(T),bytes)||bytes>__SIZE_MAX__||
     !checked_mul(values.size(),sizeof(T),copy))
   return fail(err,errc::resource_limit,count,"Current response bounded storage plane unavailable");
  // buffer::reserve observes the actual relocation copy itself. Pay that
  // existing prefix before any allocation can invalidate its old storage.
  return charge(copy,phase,began,err)&&values.reserve(size_t(capacity),err);
 }
 bool descriptors(const graph& source,const dag_fitch_chart& chart,uint64_t began,error& err) noexcept {
  if(!source.finalized||!chart.is_pattern_basis_for(source,source))
   return fail(err,errc::invalid_graph,0,"Current response chart identity/basis mismatch");
  if(!charge(1,stage::selection,began,err))return false;dag_fitch_chart_metrics state{};
  if(!chart.inspect(state,err))return false;
  if(!state.initialized||!state.completed||!state.optimal||!state.pattern_descriptors_ready)
   return fail(err,errc::resource_limit,0,"Current response exact chart unavailable");
  if(state.profile_basis||state.objective!=dag_fitch_chart_objective::reference_ua||
     state.patterns!=patterns_.size()||state.sites!=source.reference_sequence.size)
   return fail(err,errc::invalid_graph,0,"Current response needs the full ordinary weighted basis");
  if(patterns_.size()>1000000)return fail(err,errc::resource_limit,patterns_.size(),"Current response existing pattern cap");
  uint64_t weight{};
  for(uint64_t first=0;first<patterns_.size();){dag_fitch_chart_pattern_descriptor cells[64]{};size_t copied{};
   const auto count=size_t(smaller(64,patterns_.size()-first));
   if(!charge(uint64_t(count)*2,stage::selection,began,err)||!chart.copy_patterns(first,cells,count,copied,err))return false;
   if(copied!=count)return fail(err,errc::invalid_graph,first,"Current response descriptor copy incomplete");
   memory_.note_copy(uint64_t(count)*sizeof(*cells));
   for(size_t j=0;j<count;++j){const auto& got=cells[j];const auto& wanted=patterns_[first+j];
    if(got.pattern!=first+j||got.pattern!=wanted.pattern||got.representative_site!=wanted.representative_site||
       got.weight!=wanted.weight||got.reference!=wanted.reference||!got.weight||got.reference>3||
       !got.representative_site||got.representative_site>state.sites||!checked_add(weight,got.weight,weight)||weight>state.sites)
     return fail(err,errc::invalid_graph,first+j,"Current response original descriptor contradiction");
   }first+=count;
  }
  return weight==state.sites||fail(err,errc::invalid_graph,weight,"Current response basis omits original columns");
 }
 bool chart_masks(const dag_fitch_chart& chart,uint64_t node,uint64_t ordinal,uint64_t began,error& err) noexcept {
  for(uint64_t first=0;first<patterns_.size();){dag_fitch_chart_profile_cell cells[64]{};size_t copied{};
   const auto count=size_t(smaller(64,patterns_.size()-first));
   if(!charge(uint64_t(count)*2,stage::selection,began,err)||!chart.copy_profile(node,ordinal,first,cells,count,copied,err))return false;
   if(copied!=count)return fail(err,errc::invalid_graph,ordinal,"Current response profile copy incomplete");
   memory_.note_copy(uint64_t(count)*sizeof(*cells));
   for(size_t j=0;j<count;++j){const auto& got=cells[j];const auto& wanted=patterns_[first+j];
    if(got.pattern!=wanted.pattern||got.representative_site!=wanted.representative_site||got.weight!=wanted.weight||
       got.reference!=wanted.reference||got.mask<1||got.mask>15)
     return fail(err,errc::invalid_graph,first+j,"Current response profile basis/mask contradiction");
    scratch_[first+j]=got.mask;
   }memory_.note_copy(count);first+=count;
  }return true;
 }
 bool locate(uint64_t& hash,uint64_t& index,stage phase,uint64_t began,error& err) noexcept {
  hash=1469598103934665603ULL;index=none;
  if(!charge(patterns_.size(),phase,began,err))return false;
  for(size_t j=0;j<patterns_.size();++j){hash^=scratch_[j];hash*=1099511628211ULL;}
  for(uint64_t at=0;at<rows_.size();++at){if(!charge(1,phase,began,err))return false;
   if(rows_[at].hash!=hash)continue;bool same=true;const auto first=at*patterns_.size();
   // Zero patterns compare an empty tuple without null-pointer arithmetic.
   for(uint64_t j=0;j<patterns_.size();++j){if(!charge(1,phase,began,err))return false;
    if(masks_[first+j]!=scratch_[j]){same=false;break;}}
   if(same){index=at;break;}
  }return true;
 }
 bool append(uint64_t hash,uint64_t baseline,uint64_t& index,uint64_t began,error& err) noexcept {
  if(rows_.size()>=response_novelty::max_rows)
   return fail(err,errc::resource_limit,rows_.size(),"Current response unique-mask cap");
  uint64_t next{},writes{};
  if(!checked_add(masks_.size(),patterns_.size(),next)||next>__SIZE_MAX__||
     !checked_mul(patterns_.size(),2,writes)||!checked_add(writes,sizeof(row),writes))
   return fail(err,errc::resource_limit,rows_.size(),"Current response bounded mask plane unavailable");
  if(!reserve(rows_,rows_.size()+1,stage::selection,began,err)||
     !reserve(masks_,next,stage::selection,began,err)||!charge(writes,stage::selection,began,err))return false;
  index=rows_.size();const auto first=masks_.size();
  if(!masks_.resize(size_t(next),err)||!rows_.push({hash,baseline},err))return false;
  for(size_t j=0;j<patterns_.size();++j)masks_[first+j]=scratch_[j];
  memory_.note_copy(patterns_.size()+sizeof(row));return true;
 }
 bool initialize_impl(const graph& source,const dag_fitch_chart& chart,native_grammar_port port,
  uint64_t& roots,uint64_t& imported,uint64_t began,error& err) noexcept {
  if(!descriptors(source,chart,began,err))return false;
  if(!reserve(scratch_,patterns_.size(),stage::selection,began,err)||
     !charge(patterns_.size(),stage::selection,began,err)||!scratch_.resize(patterns_.size(),err))return false;
  if(port.parent>=source.nodes.size()||port.clade==none)
   return fail(err,errc::invalid_graph,port.parent,"Current response invalid port");
  const auto& parent=source.nodes[port.parent];uint64_t end{};
  if(!checked_add(parent.outgoing_begin,parent.outgoing_count,end)||end>source.outgoing.size())
   return fail(err,errc::invalid_graph,port.parent,"Current response outgoing range contradiction");
  for(uint64_t at=parent.outgoing_begin;at<end;++at){
   if(!charge(1,stage::selection,began,err))return false;const auto edge_id=source.outgoing[at];
   if(edge_id>=source.edges.size())return fail(err,errc::invalid_graph,edge_id,"Current response edge index contradiction");
   const auto& edge=source.edges[edge_id];if(edge.clade!=port.clade)continue;
   if(edge.parent!=port.parent||edge.child>=source.nodes.size())
    return fail(err,errc::invalid_graph,edge_id,"Current response port edge contradiction");
   ++roots;dag_fitch_chart_node_metrics node{};
   if(!charge(1,stage::selection,began,err)||!chart.inspect_node(edge.child,node,err))return false;
   if(node.source_node!=edge.child||node.is_ua)return fail(err,errc::invalid_graph,edge.child,"Current response child identity contradiction");
   if(!node.frontier_complete||!node.frontier_rows||node.frontier_rows>response_novelty::max_rows)
    return fail(err,errc::resource_limit,edge.child,"Current response complete bounded child frontier unavailable");
   for(uint64_t r=0;r<node.frontier_rows;++r){
    if(!charge(1,stage::selection,began,err))return false;dag_fitch_chart_frontier_row value{};
    if(!chart.inspect_frontier(edge.child,r,value,err))return false;
    if(value.source_node!=edge.child||value.ordinal!=r||value.baseline==none)
     return fail(err,errc::invalid_graph,r,"Current response frontier identity/cost contradiction");
    if(!chart_masks(chart,edge.child,r,began,err))return false;uint64_t hash{},index{};
    if(!locate(hash,index,stage::selection,began,err))return false;
    if(index==none){if(!append(hash,value.baseline,index,began,err))return false;}
    else {if(!charge(1,stage::selection,began,err))return false;rows_[index].baseline=smaller(rows_[index].baseline,value.baseline);memory_.note_copy(sizeof(uint64_t));}
    ++imported;
   }
  }
  return (roots&&!rows_.empty())||fail(err,errc::invalid_graph,port.parent,"Current response actual port function is empty");
 }
 bool compare_impl(const copied_function& function,stage phase,current_response_result& result,uint64_t began,error& err) noexcept {
  if(!function.complete||!function.exact||function.baselines.size()>copy_rows_cap)
   return fail(err,errc::resource_limit,function.baselines.size(),"Current response complete bounded trial function unavailable");
  uint64_t cells{};
  if(function.baselines.empty()||!checked_mul(function.baselines.size(),patterns_.size(),cells)||cells!=function.masks.size())
   return fail(err,errc::invalid_graph,function.baselines.size(),"Current response trial mask plane contradiction");
  if(!available_)return fail(err,errc::resource_limit,used_.response_work,"Current response frame is unknown");
  result.rows=function.baselines.size();
  for(uint64_t r=0;r<function.baselines.size();++r){
   if(!charge(1,phase,began,err))return false;const auto baseline=function.baselines[r];
   if(baseline==none)return fail(err,errc::invalid_graph,r,"Current response trial cost unavailable");
   if(!charge(uint64_t(patterns_.size())*2,phase,began,err))return false;
   const auto first=r*patterns_.size();
   for(size_t j=0;j<patterns_.size();++j){const auto mask=function.masks[first+j];
    if(mask<1||mask>15)return fail(err,errc::invalid_graph,first+j,"Current response trial mask contradiction");scratch_[j]=mask;}
   memory_.note_copy(patterns_.size());uint64_t hash{},index{};
   if(!locate(hash,index,phase,began,err))return false;
   if(index==none)++result.new_masks;
   else if(baseline<rows_[index].baseline){++result.cheaper;
    if(!checked_add(result.saving,rows_[index].baseline-baseline,result.saving)||result.saving==none)
     return fail(err,errc::unsupported,r,"Current response optional aggregate saving overflow");
   }else if(baseline==rows_[index].baseline)++result.equal;else ++result.dominated;
  }return true;
 }
 public:
 current_response_frame(memory_budget& memory,const buffer<dag_fitch_chart_pattern_descriptor>& patterns,
  arm_budget& budget,current_usage& used) noexcept:
  memory_{memory},patterns_{patterns},budget_{budget},used_{used},rows_{memory},masks_{memory},scratch_{memory}{}
 bool initialize(const graph& source,const dag_fitch_chart& chart,native_grammar_port port,uint64_t epoch,report_file& out,error& err) noexcept {
  selection_timer timer{budget_,true};const auto began=clock_ns(),before=used_.response_work,copy_before=memory_.tracked_copy_bytes();
  uint64_t roots{},imported{};error problem{};bool complete=false;used_.response_attempted=true;
  if(attempted_)fail(problem,errc::invalid_graph,epoch,"Current response frame initialized twice");
  else {attempted_=true;epoch_=epoch;complete=initialize_impl(source,chart,port,roots,imported,began,problem);}
  available_=complete;if(!complete)used_.response_incomplete=true;
  {json_row row{out.stream,out.okay,"continuation_response_frame"};row.u("epoch",epoch);row.u("parent",port.parent);row.u("clade",port.clade);
   row.u("roots",roots);row.u("imported_rows",imported);row.u("union_rows",complete?rows_.size():none);row.u("patterns",patterns_.size());
   row.u("work",used_.response_work-before);row.u("lifetime_work",used_.response_work);row.u("copy_bytes",copy_delta(copy_before,memory_.tracked_copy_bytes()));
   row.u("ns",clock_ns()-began);row.u("error",uint64_t(problem.code));row.b("complete",complete);row.b("unknown",!complete);}
  if(!complete&&!optional(problem)){err=problem;return false;}err={};return true;
 }
 bool compare(const copied_function& function,uint64_t epoch,uint64_t raw,const char* phase_name,current_response_result& result,
  report_file& out,error& err) noexcept {
  const bool refresh=phase_name&&!strcmp(phase_name,"refresh"),scan=phase_name&&!strcmp(phase_name,"scan");
  selection_timer timer{budget_,true};const auto began=clock_ns(),before=used_.response_work,copy_before=memory_.tracked_copy_bytes();
  error problem{};result={};result.rows=function.baselines.size();
  if(!attempted_||epoch!=epoch_)fail(problem,errc::invalid_graph,epoch,"Current response comparison belongs to a different frame");
  else if(!refresh&&!scan)fail(problem,errc::invalid_graph,raw,"Current response invalid comparison phase");
  else result.complete=compare_impl(function,stage::selection,result,began,problem);
  result.unknown=!result.complete;result.useful=result.complete&&(result.new_masks||result.cheaper);
  if(!result.complete){used_.response_incomplete=true;
   if(!checked_add(used_.response_unknown,1,used_.response_unknown))return fail(err,errc::overflow,epoch,"Current response unknown counter overflow");
   result.new_masks=result.cheaper=result.equal=result.dominated=result.saving=none;
  }
  {json_row row{out.stream,out.okay,"continuation_trial_response"};row.s("stage",refresh?"refresh":"scan");row.u("epoch",epoch);row.u("raw_recipe",raw);
   row.u("rows",result.rows);row.u("new_masks",result.new_masks);row.u("cheaper",result.cheaper);row.u("equal",result.equal);row.u("dominated",result.dominated);row.u("cheaper_saving",result.saving);
   row.u("work",used_.response_work-before);row.u("lifetime_work",used_.response_work);row.u("copy_bytes",copy_delta(copy_before,memory_.tracked_copy_bytes()));
   row.u("ns",clock_ns()-began);row.u("error",uint64_t(problem.code));row.b("complete",result.complete);row.b("unknown",result.unknown);row.b("useful",result.useful);}
  if(!result.complete&&!optional(problem)){err=problem;return false;}err={};return true;
 }
};
void current_response_fields(json_row& row,const policy& p,bool strict,const current_response_result& response) noexcept {
 const bool measured=p.value_policy==value_policy_mode::response&&!strict;
 const bool complete=measured&&response.complete,useful=complete&&response.useful;
 row.s("value_policy",p.value_policy==value_policy_mode::response?"response":"price");
 row.s("response_class",strict?"strict":!measured?"price":useful?"useful":complete?"represented":"unknown");
 row.b("response_complete",complete);row.b("response_useful",useful);row.b("complement",measured&&!useful);
 row.u("response_new_masks",complete?response.new_masks:none);row.u("response_cheaper",complete?response.cheaper:none);
 row.u("response_cheaper_saving",complete?response.saving:none);
}
// Complete descriptors only: no graph, chart, preparation or numeric-row loan.
struct current_pool_descriptor {
 native_grammar_patch_request request{};native_grammar_port port{};current_response_result response{};
 uint64_t generation{},nodes{},edges{},plan{},probe{},root{},carrier{},raw{},value{none};
};
bool current_prefer(uint64_t value,const current_response_result& metric,uint64_t ordinal,
 uint64_t old_value,const current_response_result& old_metric,uint64_t old_ordinal,uint64_t baseline,const policy& p) noexcept {
 const bool strict=value<baseline,old_strict=old_value<baseline;
 if(strict!=old_strict)return strict;
 if(!strict&&p.value_policy==value_policy_mode::response&&metric.useful!=old_metric.useful)return metric.useful;
 if(value!=old_value)return value<old_value;
 if(!strict&&p.value_policy==value_policy_mode::response&&metric.useful){
  const auto count=metric.new_masks+metric.cheaper,old_count=old_metric.new_masks+old_metric.cheaper;
  if(count!=old_count)return count>old_count;if(metric.saving!=old_metric.saving)return metric.saving>old_metric.saving;
 }return ordinal<old_ordinal;
}
bool current_same_request(const native_grammar_patch_request& a,const native_grammar_patch_request& b) noexcept {
 if(a.parent!=b.parent||a.clade!=b.clade||a.root!=b.root||a.nested_edge!=b.nested_edge||a.reassociation!=b.reassociation||
    a.kind!=b.kind||a.second_nested_edge!=b.second_nested_edge||a.topology!=b.topology)return false;
 for(unsigned i=0;i<3;++i)if(a.donors[i].parent!=b.donors[i].parent||a.donors[i].clade!=b.donors[i].clade)return false;
 return true;
}
void current_pool_fields(json_row& row,const current_pool_descriptor& entry,uint64_t epoch,uint64_t ordinal,const policy& p,uint64_t baseline) noexcept {
 row.s("arm","current_mixed");row.u("epoch",epoch);row.u("current_generation",entry.generation);row.u("ordinal",ordinal);
 row.u("probe",entry.probe);row.u("source_root",entry.root);row.u("carrier",entry.carrier);row.u("raw_recipe",entry.raw);
 request_fields(row,entry.request);row.u("exact_value",entry.value);row.b("strict",entry.value<baseline);
 current_response_fields(row,p,entry.value<baseline,entry.response);
 const bool measured=p.value_policy==value_policy_mode::response&&entry.value>=baseline&&entry.response.complete;
 row.u("response_rows",measured?entry.response.rows:none);row.u("response_equal",measured?entry.response.equal:none);row.u("response_dominated",measured?entry.response.dominated:none);
}

bool current_add(uint64_t& value,uint64_t count,error& err) noexcept {
 return checked_add(value,count,value)||fail(err,errc::overflow,value,"continuation cumulative counter overflow");
}
void current_release(graph& value) noexcept {value.~graph();::new(static_cast<void*>(&value))graph{};}
bool current_copy_edges(const buffer<uint64_t>& from,buffer<uint64_t>& into,roles& memory,ledger& work,error& err) noexcept {
 if(!work.debit(from.size(),err)||!into.resize(from.size(),err))return false;
 for(size_t i=0;i<from.size();++i)into[i]=from[i];memory.metadata.note_copy(uint64_t(from.size())*sizeof(uint64_t));return true;
}
struct current_geometry_price {
 const graph* source{};uint64_t value{},generation{};bool complete_function{},exact_h{},actual_support{},exact_root{};
};
// Literal Source-member topology/leaf observations, never an assigned score.
bool current_tree(const graph& source,const graph& observations,const buffer<uint64_t>& edges,const current_geometry_price& price,
 graph& output,roles& memory,ledger& work,const policy& p,uint64_t began,uint64_t epoch,uint64_t revision,report_file& out,error& err) noexcept {
 const auto started=clock_ns(),before=work.spent;
 if(price.source!=&source||!price.complete_function||!price.exact_h||!price.actual_support||!price.exact_root)return fail(err,errc::invalid_graph,epoch,"geometry lacks actual support/price authority");
 if(soft_stop(began,p.common)||!work.remaining())return fail(err,errc::resource_limit,epoch,"continuation geometry horizon");
 native_grammar_tree_report emitted{};native_grammar_tree_limits limits{};limits.max_work=smaller(p.call_work,work.remaining());
 const bool built=emit_native_grammar_tree(source,edges.data(),edges.size(),output,loading(memory.assigned),memory.query,limits,emitted,err);
 if(!work.debit(emitted.work,err)||!built||!emitted.completed)return false;
 {tree_sampler sampler;sampling_validation_metrics member{};if(!sampler.initialize(source,loading(memory.query),err)||!sampler.verify(output,loading(memory.query),err,&member))return false;}
 if(!check_native_observations(observations,output,memory.query,err))return false;
 uint64_t literal{},ua{};if(!native_tree_records(output,literal,ua,err))return false;
 json_row row{out.stream,out.okay,"continuation_geometry"};row.u("epoch",epoch);row.u("geometry_revision",revision);row.u("priced_total",price.value);row.u("total",none);row.u("actual_ua",none);row.u("literal_total",literal);row.u("literal_ua",ua);row.b("literal_available",true);row.u("emission_work",emitted.work);row.u("assignment_work",0);row.u("work",work.spent-before);row.u("ns",clock_ns()-started);row.b("raw_geometry",true);row.b("source_member_verified",true);row.b("observations_verified",true);row.b("reference_verified",true);row.b("price_complete",true);row.b("assigned",false);row.b("whole_verified",false);row.s("authority","complete_function_H_support");return true;
}
struct current_geometry_cache {
 native_context_witness owner;native_context_witness_report report{};const graph* graph_value{};memory_budget* provider{};uint64_t revision{none};bool attempted{},ready{},failed{};
};
void current_witness_retire(current_geometry_cache& cache,current_usage& used,uint64_t epoch,uint64_t generation,report_file& out) noexcept {
 if(!cache.attempted)return;const auto started=clock_ns();cache.owner.reset();
 json_row row{out.stream,out.okay,"continuation_witness_preparation"};row.s("phase","retire");row.u("epoch",epoch);row.u("current_generation",generation);row.u("geometry_revision",cache.revision);row.u("prepare_calls",used.witness_prepare_calls);row.u("work",0);row.u("native_work",0);row.u("copy_bytes",0);row.u("ns",clock_ns()-started);row.u("leaves",cache.report.leaves);row.u("columns",cache.report.columns);row.u("classes",cache.report.classes);row.b("attempted",false);row.b("prepared",false);row.b("reused",false);row.b("failed_no_retry",cache.failed);row.b("retired",true);
 cache.graph_value=nullptr;cache.provider=nullptr;cache.revision=none;cache.attempted=false;cache.ready=false;cache.failed=false;
}
bool current_witness_prepare(const graph& geometry,uint64_t revision,current_geometry_cache& cache,current_usage& used,roles& memory,
 ledger& work,const policy& p,uint64_t began,uint64_t epoch,uint64_t generation,report_file& out,error& err) noexcept {
 if(soft_stop(began,p.common)||!work.remaining())return fail(err,errc::resource_limit,epoch,"geometry preparation horizon/WORK admission");
 const auto started=clock_ns(),before=work.spent,copy_before=memory.witness_preparation.tracked_copy_bytes();if(!work.debit(1,err))return false;
 const bool reused=cache.attempted;bool okay{},called{};uint64_t native_work{};
 if(reused){if(cache.graph_value!=&geometry||cache.provider!=geometry.memory||cache.revision!=revision)return fail(err,errc::invalid_graph,epoch,"geometry preparation replaced without retirement");
  if(cache.failed)fail(err,errc::resource_limit,epoch,"failed geometry preparation is not retried");
  else if(!cache.ready||!cache.owner.usable()||!cache.owner.is_for(geometry))fail(err,errc::invalid_graph,epoch,"geometry preparation lost actual identity");
  else{okay=true;++used.witness_prepare_reuses;}
 }else{
  cache.attempted=true;cache.graph_value=&geometry;cache.provider=geometry.memory;cache.revision=revision;
  if(!work.remaining())fail(err,errc::resource_limit,epoch,"no remaining geometry preparation work");
  else{called=true;++used.witness_prepare_calls;okay=cache.owner.initialize(geometry,memory.witness_preparation,memory.query,{.max_nodes=source_nodes,.max_classes=1000000,.max_work=work.remaining()},cache.report,err);native_work=cache.report.work;if(!work.debit(native_work,err))return false;}
  cache.ready=okay&&cache.report.prepared;cache.failed=!cache.ready;okay=cache.ready;
 }
 const auto copied=memory.witness_preparation.tracked_copy_bytes();
 {json_row row{out.stream,out.okay,"continuation_witness_preparation"};row.s("phase",reused?"reuse":"prepare");row.u("epoch",epoch);row.u("current_generation",generation);row.u("geometry_revision",revision);row.u("prepare_calls",used.witness_prepare_calls);row.u("work",work.spent-before);row.u("native_work",native_work);row.u("copy_bytes",copy_before==none||copied==none||copied<copy_before?none:copied-copy_before);row.u("ns",clock_ns()-started);row.u("leaves",cache.report.leaves);row.u("columns",cache.report.columns);row.u("classes",cache.report.classes);row.b("attempted",called);row.b("prepared",okay);row.b("reused",reused&&okay);row.b("failed_no_retry",cache.failed);row.b("retired",false);}
 return okay?true:err.code!=errc::none?false:fail(err,errc::resource_limit,epoch,"geometry preparation incomplete");
}
struct current_edge_order {ledger& work;error& err;};
bool current_compare_edges(void* raw,uint64_t a,uint64_t b,int& order) noexcept {
 auto& state=*static_cast<current_edge_order*>(raw);if(!state.work.debit(1,state.err))return false;order=a<b?-1:a>b?1:0;return true;
}
bool current_geometry_edges(const buffer<uint64_t>& support,const buffer<uint64_t>& old,bool mapped,uint64_t old_hash,
 buffer<uint64_t>& sorted,uint64_t& hash,bool& equal,roles& memory,ledger& work,error& err) noexcept {
 if(!current_copy_edges(support,sorted,memory,work,err))return false;current_edge_order context{work,err};
 if(!ogi::fallible_sort_u64(sorted.data(),sorted.size(),current_compare_edges,&context))return false;
 hash=1469598103934665603ULL;if(!work.debit(sorted.size(),err))return false;for(const auto edge:sorted){hash^=edge;hash*=1099511628211ULL;}
 equal=mapped&&old_hash==hash&&old.size()==sorted.size();
 if(equal)for(size_t i=0;i<old.size();++i){if(!work.debit(1,err))return false;if(old[i]!=sorted[i]){equal=false;break;}}
 return true;
}
bool current_patterns(const dag_fitch_chart& chart,const buffer<dag_fitch_chart_pattern_descriptor>& patterns,
 roles& memory,ledger& work,error& err) noexcept {
 for(size_t at=0;at<patterns.size();){dag_fitch_chart_pattern_descriptor cells[64]{};size_t copied{};const auto count=size_t(smaller(64,patterns.size()-at));
  if(!work.debit(count,err)||!chart.copy_patterns(at,cells,count,copied,err)||copied!=count)return false;memory.metadata.note_copy(uint64_t(count)*sizeof(*cells));
  for(size_t j=0;j<count;++j){const auto& a=cells[j];const auto& b=patterns[at+j];if(a.pattern!=b.pattern||a.representative_site!=b.representative_site||a.weight!=b.weight||a.reference!=b.reference)return fail(err,errc::invalid_graph,at+j,"continuation Current pattern frame changed");}at+=count;
 }return true;
}
bool current_close(native_grammar_profile_bank& bank,native_grammar_outside& outside,current_usage& used,
 uint64_t epoch,native_grammar_port port,const native_grammar_profile_bank_report& fallback,bool function_complete,bool support_copied,arm_budget& budget,report_file& out,error& err) noexcept {
 native_grammar_profile_bank_report report=fallback;error inspection{};auto snapshot=report;const bool available=bank.inspect(snapshot,inspection);if(available)report=snapshot;
 const auto before=report.work;if(available)final_bank_event(bank,"current_mixed",out,&report);
 const bool paid=report.work>=before&&budget.pay(report.work-before,stage::actual,err);
 const bool counted=current_add(used.states,report.states,err)&&current_add(used.products,report.products,err)&&current_add(used.choices,report.choices,err);
 bank.reset();outside.reset();
 json_row row{out.stream,out.okay,"continuation_frame_close"};row.u("epoch",epoch);row.u("parent",port.parent);row.u("clade",port.clade);row.u("work",report.work);row.u("states",report.states);row.u("products",report.products);row.u("choices",report.choices);row.u("attempts",report.attempts);row.b("bank_retired",true);row.b("outside_retired",true);row.b("function_complete",function_complete);row.b("support_copied",support_copied);if(report.work<before)return fail(err,errc::invalid_graph,epoch,"continuation drain WORK decreased");return paid&&counted;
}
bool current_pool(const graph& current,native_grammar_patch_preparation& prep,const port_plan& plan,
 const uint64_t* seeds,size_t count,uint64_t epoch,bool cheap,const policy& p,roles& memory,arm_budget& budget,
 buffer<native_grammar_patch_request>& pool,report_file& out,error& err) noexcept {
 const bool owns_timer=!budget.selection_began;if(owns_timer)budget.begin_selection();
 struct pool_timer{arm_budget& budget;bool owned;~pool_timer(){if(owned)budget.end_selection();}} timed{budget,owns_timer};
 buffer<native_grammar_patch_request> joins{memory.metadata},fragments{memory.metadata};
 const auto catalogue=[&](bool fragment) noexcept {
  if(!budget.live(stage::selection,budget.began,err))return false;native_grammar_patch_catalogue_report report{};
  const auto limits=catalogue_limits(p,fragment?96:100);
  const bool okay=fragment?prep.catalogue_fragments(current,seeds,count,memory.metadata,memory.query,limits,fragments,report,err,{},smaller(budget.p.call_work,budget.available(stage::selection))):
   prep.catalogue_donors(current,seeds,count,memory.metadata,memory.query,limits,joins,report,err,{},smaller(budget.p.call_work,budget.available(stage::selection)));
  if(!budget.pay(report.work,stage::selection,err))return false;
  policy actual=p;actual.donor_operator=fragment?donor_operator_mode::fragment:donor_operator_mode::join;
  catalogue_event(report,okay&&report.completed,"current_mixed",cheap?"cheap":"scan",epoch,actual,out,err);
  return okay&&report.completed?true:err.code!=errc::none?false:fail(err,errc::resource_limit,epoch,"continuation mixed catalogue incomplete");
 };
 if(!count)return true;if(!catalogue(false)||!catalogue(true))return false;
 const uint64_t sizes[]{smaller(60,plan.raw_count),joins.size(),fragments.size()};uint64_t positions[3]{};
 const unsigned order[3]{p.donor_operator==donor_operator_mode::fragment?2u:1u,0u,p.donor_operator==donor_operator_mode::fragment?1u:2u};
 for(uint64_t turn=0;pool.size()<256;++turn){bool any=false;
  for(const auto op:order){if(positions[op]>=sizes[op])continue;any=true;const auto ordinal=positions[op]++;
   if(!budget.live(stage::selection,budget.began,err)||!budget.pay(1,stage::selection,err))return false;
   const auto request=op==0?plan.raw[ordinal]:op==1?joins[ordinal]:fragments[ordinal];if(!pool.push(request,err))return false;memory.metadata.note_copy(sizeof(request));
   json_row row{out.stream,out.okay,"continuation_request"};row.u("epoch",epoch);row.u("raw_recipe",pool.size()-1);row.u("operator_ordinal",ordinal);row.s("stage",cheap?"cheap":"scan");request_fields(row,request);
  }if(!any)break;
 }return true;
}
bool current_roots(const graph& current,native_grammar_patch_preparation& prep,uint64_t epoch,roles& memory,
 arm_budget& budget,buffer<native_grammar_patch_request>& roots,report_file& out,error& err) noexcept {
 if(!budget.live(stage::actual,budget.began,err))return false;native_grammar_patch_catalogue_report report{};
 const bool okay=prep.catalogue_roots(current,memory.metadata,memory.query,catalogue_limits(budget.p,32),roots,report,err,{},smaller(budget.p.call_work,budget.available()));
 if(!budget.pay(report.work,stage::actual,err))return false;catalogue_event(report,okay&&report.completed,"current_mixed","roots",epoch,budget.p,out,err);
 return okay&&report.completed?true:err.code!=errc::none?false:fail(err,errc::resource_limit,epoch,"continuation roots incomplete");
}
bool current_gate(const graph& current,native_grammar_patch_preparation& prep,const port_plan& plan,uint64_t epoch,
 const policy& p,roles& memory,arm_budget& budget,buffer<native_grammar_patch_request>& roots,bool& changed,report_file& out,error& err) noexcept {
 if(!current_roots(current,prep,epoch,memory,budget,roots,out,err))return false;
 uint64_t seeds[4]{};const auto count=smaller(4,roots.size());for(uint64_t i=0;i<count;++i)seeds[i]=roots[i].root;
 buffer<native_grammar_patch_request> pool{memory.metadata};if(!current_pool(current,prep,plan,seeds,size_t(count),epoch,true,p,memory,budget,pool,out,err))return false;
 for(uint64_t raw=0;raw<pool.size()&&raw<32;++raw){if(!budget.live(stage::actual,budget.began,err))return false;native_grammar_patch_preflight_report report{};
  const bool okay=prep.preflight(current,pool[raw],memory.query,report,err,{},smaller(budget.p.call_work,budget.available()));if(!budget.pay(report.work,stage::actual,err))return false;
  {json_row row{out.stream,out.okay,"continuation_cheap_description"};row.u("epoch",epoch);row.u("raw_recipe",raw);request_fields(row,pool[raw]);row.s("decision",decision_name(report.decision));row.u("work",report.work);row.b("complete",okay&&report.completed);row.b("source_constructed",false);}
  if(!okay||!report.completed)return err.code!=errc::none?false:fail(err,errc::resource_limit,raw,"continuation cheap description incomplete");
  if(report.decision==native_grammar_patch_decision::changed){changed=true;break;}
 }return true;
}
bool current_select(const graph& current,const dag_fitch_chart& chart,native_grammar_outside& outside,
 native_grammar_patch_preparation& prep,native_grammar_profile_bank& bank,const port_plan& plan,
 const buffer<native_grammar_patch_request>& roots,const buffer<dag_fitch_chart_pattern_descriptor>& patterns,uint64_t epoch,
 const policy& p,roles& memory,arm_budget& budget,arm_result& result,uint64_t& selected,native_grammar_patch_request& request,
 copied_function& best,bool& prefix_complete,current_response_frame& responses,current_usage& usage,current_response_result& best_response,report_file& out,error& err) noexcept {
 budget.begin_selection();struct selected_timer{arm_budget& budget;~selected_timer(){budget.end_selection();}} timed{budget};
 selected=none;prefix_complete=true;struct seed {uint64_t root{},q{};} beam[4]{};uint64_t count{};
 for(uint64_t raw=0;raw<roots.size();++raw){copied_function value{memory.metadata};native_grammar_patch_decision decision{};
  const bool okay=evaluate(current,current,chart,outside,prep,bank,roots[raw],raw,epoch,"current_mixed",stage::seed,patterns,memory,budget,result,value,true,decision,out,err,true);
  const bool complete=okay&&decision==native_grammar_patch_decision::represented&&value.exact;
  {json_row row{out.stream,out.okay,"directed_seed_value"};row.s("arm","current_mixed");row.u("round",epoch);row.u("raw_recipe",raw);request_fields(row,roots[raw]);row.u("current_before",result.value);row.u("exact_value",complete?value.value:none);row.b("complete",complete);row.b("exact",complete);row.b("unknown",!complete);row.b("represented",decision==native_grammar_patch_decision::represented);row.b("existing_root_invariant_ok",complete&&value.value>=result.value);}
  if(!okay||!complete)return err.code!=errc::none?false:fail(err,errc::resource_limit,raw,"continuation exact seed unavailable");
  if(value.value<result.value)return fail(err,errc::invalid_graph,roots[raw].root,"continuation attached root improves certified Current");
  if(!budget.pay(4,stage::selection,err))return false;
  if(count==4&&(value.value>beam[3].q||(value.value==beam[3].q&&roots[raw].root>=beam[3].root)))continue;
  auto at=count==4?3:count++;beam[at]={roots[raw].root,value.value};while(at&&(beam[at].q<beam[at-1].q||(beam[at].q==beam[at-1].q&&beam[at].root<beam[at-1].root))){auto prior=beam[at-1];beam[at-1]=beam[at];beam[at]=prior;--at;}
 }
 if(!count)return true;uint64_t seeds[4]{};for(uint64_t i=0;i<count;++i){seeds[i]=beam[i].root;json_row row{out.stream,out.okay,"directed_seed_choice"};row.s("arm","current_mixed");row.u("round",epoch);row.u("ordinal",i);row.u("root",beam[i].root);row.u("exact_value",beam[i].q);row.u("identity_anchor",beam[0].root);}
 buffer<native_grammar_patch_request> pool{memory.metadata};if(!current_pool(current,prep,plan,seeds,size_t(count),epoch,false,p,memory,budget,pool,out,err))return false;
 for(uint64_t raw=0;raw<pool.size();++raw){copied_function value{memory.metadata};native_grammar_patch_decision decision{};
  if(!evaluate(current,current,chart,outside,prep,bank,pool[raw],raw,epoch,"current_mixed",stage::selection,patterns,memory,budget,result,value,true,decision,out,err)){prefix_complete=false;return false;}
  if(decision!=native_grammar_patch_decision::changed)continue;
  const bool strict=value.value<result.value;current_response_result metric{};
  if(p.value_policy==value_policy_mode::response&&!strict&&!responses.compare(value,epoch,raw,"scan",metric,out,err))return false;
  if(!strict&&(result.exploratory>=2||(p.value_policy==value_policy_mode::response&&!metric.useful&&usage.complement_used>=1)))continue;
  const bool better=selected==none||current_prefer(value.value,metric,raw,best.value,best_response,selected,result.value,p);
  if(better){selected=raw;request=pool[raw];best=static_cast<copied_function&&>(value);best_response=metric;}

 }return true;
}
bool current_actual(const graph& current,graph& candidate,memory_budget& provider,native_grammar_patch_preparation& prep,
 native_grammar_profile_bank& bank,native_grammar_outside& outside,const native_grammar_patch_request& request,
 const copied_function& refreshed,uint64_t raw,uint64_t proposal,const buffer<dag_fitch_chart_pattern_descriptor>& patterns,
 const policy& p,roles& memory,arm_budget& budget,arm_result& result,buffer<uint64_t>& support,report_file& out,error& err) noexcept {
 const auto began=clock_ns();if(!budget.live(stage::actual,began,err))return false;native_grammar_patch_report patch{};++result.prepared_calls;
 const bool built=prep.build(current,request,candidate,loading(provider),memory.query,patch,err,{},smaller(budget.p.call_work,budget.available()));
 result.prepared_clones+=candidate.finalized&&candidate.nodes.size()!=0;if(!budget.pay(patch.work,stage::actual,err))return false;patch_event(out,"prepared",none,proposal,patch,patch.work,err);
 if(!built||!patch.completed)return false;
 if(!patch.changed||!patch.single_port||!patch.prefix_preserved||!patch.observations_preserved||!patch.canonical_keys_unique)return fail(err,errc::invalid_graph,raw,"continuation refreshed/actual structural mismatch");
 {
  if(!budget.live(stage::actual,began,err))return false;graph cold;native_grammar_patch_report reference{};native_grammar_patch_limits limits{};
  limits.max_work=smaller(budget.p.call_work,budget.available());limits.allow_region_local_union=p.root_union==root_union_mode::local;++result.cold_calls;
  const bool copied=patch_native_grammar(current,request,cold,loading(memory.raw),memory.query,limits,reference,err);result.cold_clones+=cold.finalized&&cold.nodes.size()!=0;
  if(!budget.pay(reference.work,stage::actual,err))return false;patch_event(out,"cold",none,proposal,reference,reference.work,err);if(!copied||!reference.completed)return false;
  if(!reference.changed)return fail(err,errc::invalid_graph,raw,"continuation cold classification mismatch");
  ledger graphs{budget.available(),0};const bool equal=compare_patch_graphs(cold,reference.root,candidate,patch.root,proposal,memory,graphs,out,err,p.call_work);if(!budget.pay(graphs.spent,stage::actual,err)||!equal)return false;
  if(!budget.live(stage::actual,began,err))return false;cold_local local{memory};ledger charting{budget.available(),0};
  const bool priced=prepare_cold_local(cold,reference.root,proposal,patterns,p,memory,charting,local,out,err);if(!budget.pay(charting.spent,stage::actual,err)||!priced)return false;
  native_grammar_profile_bank_report profiles{};if(!bank.inspect(profiles,err))return false;const auto before=profiles.work;
  if(!budget.live(stage::actual,began,err))return false;const bool prepared=bank.prepare_pending(current,candidate,prep,memory.query,profiles,err,{},smaller(budget.p.call_work,budget.available()));
  if(profiles.work<before||!budget.pay(profiles.work-before,stage::actual,err))return false;
  if(!prepared||!profiles.complete)return err.code!=errc::none?false:fail(err,errc::resource_limit,raw,"continuation actual function incomplete");
  ledger compared{budget.available(),0};const bool same=compare_profiles(local,bank,profiles.pending_rows,proposal,patterns,budget.began,p,compared,out,err);if(!budget.pay(compared.spent,stage::actual,err)||!same)return false;
 }
 uint64_t actual_row{};if(!compare_preview(refreshed,bank,proposal,raw,"current_mixed",patterns,memory.metadata,budget,actual_row,out,err))return false;
 // Every accepted endpoint supplies a geometry member; BEST is retained separately.
 return collect_support(candidate,outside,bank,refreshed,actual_row,patch,memory,budget,support,out,err);
}
struct current_epoch_result {bool committed{},capped{},chart_reset{},old_retired{},numeric_closed{};};
bool current_bootstrap(const graph& source,const graph& witness,graph& baseline,dag_fitch_chart& chart,
 dag_fitch_chart_metrics& metrics,buffer<dag_fitch_chart_pattern_descriptor>& patterns,buffer<uint64_t>& incumbent,
 const policy& p,roles& memory,ledger& work,uint64_t began,report_file& out,error& err) noexcept {
 const auto bootstrap_began=clock_ns(),before=work.spent;if(soft_stop(began,p.common)||!work.remaining())return fail(err,errc::resource_limit,before,"continuation entry horizon");
 if(!check_native_observations(source,witness,memory.query,err))return false;
 uint64_t bound{},nodes{};if(!checked_add(witness.nodes.size(),witness.edges.size(),nodes)||!checked_mul(nodes,source.reference_sequence.size,bound)||!checked_mul(bound,4,bound))return fail(err,errc::overflow,0,"continuation baseline cells overflow");
 if(bound>work.remaining())return fail(err,errc::resource_limit,bound,"continuation baseline cells exceed global WORK");
 const auto assignment_began=clock_ns();tree_fitch fitch;fitch_metrics generated{};fitch_validation_metrics checked{};auto options=assignment();options.max_node_site_work=work.remaining();
 const bool initialized=fitch.initialize(witness,loading(memory.query),err);
 const bool assigned=initialized&&fitch.reassign(baseline,loading(memory.baseline),options,generated,err);
 const bool verified=assigned&&fitch.verify(baseline,loading(memory.verification),options,err,&checked);const auto cause=err;
 uint64_t cells{};if(!checked_add(generated.node_site_cells,generated.edge_site_cells,cells)||!checked_add(cells,checked.node_site_cells,cells)||!checked_add(cells,checked.edge_site_cells,cells))return fail(err,errc::overflow,0,"continuation bootstrap cells overflow");
 if(!work.debit(cells,err))return false;err=cause;if(!verified||!check_native_observations(source,baseline,memory.query,err))return false;
 uint64_t total{},ua{};if(!native_tree_records(baseline,total,ua,err)||total!=p.common.expected_score||total!=generated.score||total!=checked.score||ua!=generated.ua_score||ua!=checked.ua_score)return err.code!=errc::none?false:fail(err,errc::invalid_graph,total,"continuation entry W differs from registered frontier");
 if(soft_stop(began,p.common)||!work.remaining())return fail(err,errc::resource_limit,work.spent,"continuation bootstrap deadline");
 const auto assignment_ns=clock_ns()-assignment_began,chart_began=clock_ns();auto limits=chart_limits(smaller(p.common.chart_work,work.remaining()));
 const bool charted=chart.initialize(source,source,memory.repair_chart,memory.query,limits,metrics,err)&&metrics.initialized&&chart.solve(memory.query,metrics,err,{},work.remaining());
 if(!work.debit(metrics.work,err))return false;chart_report(out,"continuation_initial",none,metrics,0,metrics.work);
 if(!charted||!metrics.completed||!metrics.optimal||!metrics.pattern_descriptors_ready)return err.code!=errc::none?false:fail(err,errc::resource_limit,metrics.work,"continuation initial chart incomplete");
 if(metrics.best_score>total)return fail(err,errc::invalid_graph,metrics.best_score,"continuation exact Source minimum exceeds verified member W");
 const auto chart_ns=clock_ns()-chart_began,support_began=clock_ns();uint64_t copy_work=metrics.patterns;if(!work.debit(copy_work,err)||metrics.patterns>__SIZE_MAX__||!patterns.resize(size_t(metrics.patterns),err))return false;size_t copied{};
 if(!chart.copy_patterns(0,patterns.data(),patterns.size(),copied,err)||copied!=patterns.size())return false;memory.metadata.note_copy(uint64_t(patterns.size())*sizeof(dag_fitch_chart_pattern_descriptor));
 {
  graph tree;buffer<uint64_t> nodes_map{memory.metadata},edges_map{memory.metadata};dag_fitch_chart_witness_metrics receipt{};
  const bool emitted=chart.materialize_source_witness(tree,loading(memory.raw),memory.query,receipt,err,&nodes_map,&edges_map,{},smaller(p.call_work,work.remaining()));
  if(!work.debit(receipt.work,err))return false;if(!emitted||!receipt.completed)return false;
  if(!work.debit(edges_map.size(),err))return false;for(const auto edge:edges_map)if(edge>=source.edges.size())return fail(err,errc::invalid_graph,edge,"continuation bootstrap support invalid");
  copy_work+=edges_map.size();incumbent=static_cast<buffer<uint64_t>&&>(edges_map);
 }
 if(!chart.inspect(metrics,err))return false;
 json_row row{out.stream,out.okay,"continuation_bootstrap"};row.u("work",work.spent-before);row.u("ns",clock_ns()-bootstrap_began);row.u("assignment_ns",assignment_ns);row.u("chart_ns",chart_ns);row.u("support_ns",clock_ns()-support_began);row.u("assignment_work",cells);row.u("chart_work",metrics.work);row.u("copy_work",copy_work);row.u("initial_value",metrics.best_score);row.u("witness_value",total);row.u("bootstrap_span_gain",total-metrics.best_score);row.b("complete",true);row.b("patterns_complete",true);row.b("incumbent_support_copied",true);return true;
}
bool run_current(const graph& source,const graph& witness,const policy& captured,roles& memory,extra_roles& extra,uint64_t began,report_file& out,error& err) noexcept {
 policy p=captured;uint64_t cap{};if(!checked_add(p.screen_work,p.pair_work,cap)||!finite(cap)||!checked_mul(p.common.scan_ns,2,p.common.scan_ns)||!finite(p.common.scan_ns))return fail(err,errc::overflow,0,"continuation global limits overflow");
 ledger work{cap,0};current_usage used{};arm_result result{};result.initial=p.common.expected_score;result.value=result.initial;
 const auto commit_cap=smaller(p.common.bank,p.max_ports),state_cap=p.max_ports*1000000,choice_cap=p.max_ports*4000000;
 {json_row row{out.stream,out.okay,"continuation_policy"};row.s("mode","current");row.s("arm","current_mixed");row.s("operator_order",p.donor_operator==donor_operator_mode::fragment?"fragment,four,join":"join,four,fragment");row.u("work_cap",cap);row.u("soft_ns",p.common.scan_ns);row.u("attempt_cap",directed_attempt_cap);row.u("probe_cap",p.port_probes);row.u("promotion_cap",p.max_ports);row.u("commit_cap",commit_cap);row.u("exploratory_cap",2);row.u("state_cap",state_cap);row.u("product_cap",state_cap);row.u("choice_cap",choice_cap);row.u("four_requests",60);row.u("join_requests",100);row.u("fragment_requests",96);row.u("publication_reserve",p.publication_reserve_work);row.u("call_work",p.call_work);row.u("selection_work",p.selection_work_explicit?smaller(p.selection_work,cap):cap);row.u("selection_soft_ns",p.selection_time_explicit?smaller(p.selection_ns,p.common.scan_ns):p.common.scan_ns);row.u("refresh_work",p.refresh_work_explicit?smaller(p.refresh_work,cap):cap);row.b("selection_work_explicit",p.selection_work_explicit);row.b("selection_time_explicit",p.selection_time_explicit);row.b("refresh_work_explicit",p.refresh_work_explicit);row.b("no_refill",true);row.b("global_closure_claim",false);row.s("value_policy",p.value_policy==value_policy_mode::response?"response":"price");row.s("neutral_pooling",p.neutral_pooling==neutral_pooling_mode::ports?"ports":"eager");row.u("neutral_pool_cap",2);row.s("geometry_mode","topology");row.s("matching_mode","direct");row.u("response_work_cap",response_novelty::max_work);row.u("response_owner_bytes",extra.novelty.limit());row.u("complement_cap",1);}
 graph first,second,baseline,geometry_tree;graph* slots[]{&first,&second};memory_budget* providers[]{&memory.candidate0,&memory.candidate1};unsigned slot{};
 const graph* current=&source;const graph* geometry=&baseline;dag_fitch_chart chart;dag_fitch_chart_metrics charted{};
 buffer<dag_fitch_chart_pattern_descriptor> patterns{memory.metadata};buffer<uint64_t> incumbent{memory.metadata},geometry_support{memory.metadata};current_geometry_cache witness_cache;
 uint64_t geometry_revision{},geometry_hash{},geometry_price{};bool geometry_mapped=false;native_grammar_port previous{none,none};
 uint64_t attained=result.initial;bool entry_ready=false,stop_all=false;const char* stop="bounded_schedule_complete";
 const bool bootstrapped=current_bootstrap(source,witness,baseline,chart,charted,patterns,incumbent,p,memory,work,began,out,err);
 if(!bootstrapped){if(err.code!=errc::resource_limit&&err.code!=errc::unsupported)return false;out.problem("continuation_bootstrap_cap",err);err={};result.capped=true;stop="bootstrap_cap";}else{entry_ready=true;result.initial=charted.best_score;result.value=result.initial;}
 for(uint64_t epoch=0;entry_ready&&!stop_all&&epoch<p.max_ports&&result.adoptions<commit_cap;++epoch){
  if(soft_stop(began,p.common)||work.remaining()<=p.publication_reserve_work||used.probes>=p.port_probes||used.promotions>=p.max_ports){result.capped=true;stop="global_capacity";break;}
  const auto opportunities=p.max_ports-epoch,epoch_before=work.spent;
  const auto slice=(work.remaining()-p.publication_reserve_work)/opportunities,probes=(p.port_probes-used.probes+opportunities-1)/opportunities;
  if(!slice||!probes){result.capped=true;stop="epoch_share_empty";break;}
  arm_budget budget{p,work,began};budget.ceiling=work.spent+slice;budget.planning_reserve=smaller(600000000,slice/3);
  budget.selection.limit=p.selection_work_explicit?(p.selection_work>used.selection_work?p.selection_work-used.selection_work:0):work.remaining();
  budget.refresh.limit=p.refresh_work_explicit?(p.refresh_work>used.refresh_work?p.refresh_work-used.refresh_work:0):work.remaining();budget.enforce_refresh=true;
  budget.selection_ns=used.selection_ns;budget.enforce_selection_time=p.selection_time_explicit;budget.selection_time_limit=p.selection_ns;
  const auto selection_before=used.selection_work,refresh_before=used.refresh_work,selection_ns_before=used.selection_ns;++used.epochs;current_epoch_result disposition{};
  {json_row row{out.stream,out.okay,"continuation_epoch_begin"};row.u("epoch",epoch);row.u("current_generation",result.adoptions);row.u("current_nodes",current->nodes.size());row.u("current_edges",current->edges.size());row.u("current_value",result.value);row.u("attained_value",attained);row.u("work_before",work.spent);row.u("work_ceiling",budget.ceiling);row.u("probe_share",probes);row.u("promotions_remaining",p.max_ports-used.promotions);row.b("fresh_frame",true);}
  native_grammar_patch_preparation prep;native_grammar_patch_preparation_report preparation{};bool prepared=false,init_attempted=false;
  native_grammar_profile_bank bank;native_grammar_profile_bank_report bank_lifetime{};native_grammar_outside outside;native_grammar_port active{none,none};bool numeric_live=false;
  uint64_t selected=none;native_grammar_patch_request selected_request{};copied_function selected_function{memory.metadata};current_response_result selected_response{};buffer<uint64_t> attained_support{memory.metadata};
  const bool pooling=p.neutral_pooling==neutral_pooling_mode::ports&&p.max_ports-used.promotions>=3;
  buffer<current_pool_descriptor> descriptors{memory.metadata};uint64_t considered{},pool_frames{},chosen=none,pool_before{},pool_promotions_before{};bool collection_complete=false,pool_strict=false,pool_started=false,pool_selected=false;
  const bool executed=[&]() noexcept {
   if(!chart.inspect(charted,err)||!charted.completed||!charted.optimal||charted.best_score!=result.value)return fail(err,errc::invalid_graph,epoch,"continuation retained chart not exact Current");
   ledger frame{budget.available(),0};const bool same_frame=current_patterns(chart,patterns,memory,frame,err);
   if(!budget.pay(frame.spent,stage::actual,err)||!same_frame)return false;
   const auto allowance=smaller(budget.available(),p.common.discovery_work>used.discovery?p.common.discovery_work-used.discovery:0);
   if(!allowance)return fail(err,errc::resource_limit,epoch,"continuation lifetime discovery cap");
   ledger discovery{allowance,0};buffer<port_plan> plans{memory.metadata};uint64_t examined{},matched{},direct_calls{};bool truncated{};
   const bool prepared_geometry=current_witness_prepare(*geometry,geometry_revision,witness_cache,used,memory,discovery,p,began,epoch,result.adoptions,out,err);
   const bool catalogued=prepared_geometry&&current_ports(*current,*geometry,witness_cache.owner,chart,p,memory,discovery,began,epoch,geometry_revision,probes,plans,examined,matched,direct_calls,truncated,out,err);
   if(!work.debit(discovery.spent,err)||!current_add(used.discovery,discovery.spent,err)||!current_add(used.probes,matched,err)||!current_add(used.direct_matches,direct_calls,err))return false;if(!catalogued)return false;
   uint64_t deferred=none;if(plans.size()>1)for(size_t i=0;i<plans.size();++i)if(plans[i].port.parent==previous.parent&&plans[i].port.clade==previous.clade){deferred=i;break;}
   const auto first_probe=used.probes-plans.size();
   for(uint64_t turn=0;turn<plans.size()+uint64_t(pooling);++turn){
    const bool refreshing=pooling&&(pool_frames==2||pool_strict||turn==plans.size());uint64_t index{};
    if(refreshing){
     collection_complete=true;if(descriptors.empty())break;chosen=0;
     budget.begin_selection();bool ranked=budget.live(stage::selection,budget.selection_began,err);
     for(uint64_t i=1;ranked&&i<descriptors.size();++i){if(!budget.pay(1,stage::selection,err)){ranked=false;break;}const auto& a=descriptors[i];const auto& b=descriptors[chosen];
      if(current_prefer(a.value,a.response,i,b.value,b.response,chosen,result.value,p))chosen=i;
     }
     budget.end_selection();if(!ranked)return false;
     const auto& entry=descriptors[chosen];if(entry.generation!=result.adoptions||entry.nodes!=current->nodes.size()||entry.edges!=current->edges.size()||entry.plan>=plans.size())return fail(err,errc::invalid_graph,epoch,"continuation pool Current identity changed before refresh");
     index=entry.plan;if(!current_add(used.pool_selected,1,err))return false;pool_selected=true;
     {json_row row{out.stream,out.okay,"continuation_pool_selection"};current_pool_fields(row,entry,epoch,chosen,p,result.value);row.u("considered",considered);row.u("retained",descriptors.size());row.u("selected_ordinal",chosen);row.b("collection_complete",true);row.b("history_complete",true);row.b("refresh_required",true);row.b("fresh",false);}
    }else{if(turn==plans.size())break;index=deferred==none?turn:turn+1==plans.size()?deferred:turn>=deferred?turn+1:turn;}
    const auto& plan=plans[index];active=plan.port;
    if(pooling&&!pool_started){pool_started=true;pool_before=work.spent;pool_promotions_before=used.promotions;
     budget.begin_selection();const bool allocated=budget.live(stage::selection,budget.selection_began,err)&&budget.pay(2*sizeof(current_pool_descriptor),stage::selection,err)&&descriptors.reserve(2,err);budget.end_selection();if(!allocated)return false;
    }
    const auto port_before=work.spent,attempts_before=preparation.attempts;bool changed=false,promoted=false,complete=false;
    {json_row row{out.stream,out.okay,"continuation_port_begin"};row.u("epoch",epoch);row.u("frame",turn);row.s("pool_phase",pooling?(refreshing?"refresh":"collect"):"eager");row.u("probe",first_probe+index);row.u("parent",active.parent);row.u("clade",active.clade);row.u("root",plan.root);row.u("carrier",plan.carrier);row.u("leaves",plan.leaves);row.u("work",0);row.u("attempts",0);row.b("matched",true);row.b("cheap_changed",false);row.b("promoted",false);row.b("complete",false);row.b("unknown",false);}
    const bool port_ok=[&]() noexcept {
     if(!budget.live(stage::actual,began,err))return false;
     if(used.attempts>=directed_attempt_cap)return fail(err,errc::resource_limit,epoch,"continuation global preparation attempt cap");
     const auto before=preparation.work;
     if(!init_attempted){init_attempted=true;prepared=prep.initialize(*current,active.parent,active.clade,extra.preparation,memory.query,{source_nodes,source_edges,budget.available(),directed_attempt_cap-used.attempts,p.root_union==root_union_mode::local},preparation,err);}
     else{if(!prepared)return fail(err,errc::resource_limit,epoch,"continuation failed initialization cannot retry");prep.discard();prepared=prep.rebind_port(*current,active.parent,active.clade,memory.query,preparation,err,{},smaller(budget.p.call_work,budget.available()));}
     if(preparation.work<before||!budget.pay(preparation.work-before,stage::actual,err))return false;preparation_event(out,before?"current_rebind":"current_initialize",first_probe+index,preparation,preparation.work-before);if(!prepared)return false;
     buffer<native_grammar_patch_request> roots{memory.metadata};
     if(!refreshing){if(!current_gate(*current,prep,plan,epoch,p,memory,budget,roots,changed,out,err))return false;
      if(!changed){prep.discard();complete=true;return true;}}
     else{const auto& entry=descriptors[chosen];
      if(entry.port.parent!=active.parent||entry.port.clade!=active.clade||entry.root!=plan.root||entry.carrier!=plan.carrier||entry.probe!=first_probe+index||
         entry.request.parent!=active.parent||entry.request.clade!=active.clade)
       return fail(err,errc::invalid_graph,epoch,"continuation selected pool port identity changed");
     }
     if(used.promotions>=p.max_ports)return fail(err,errc::resource_limit,epoch,"continuation lifetime promotion cap");
     ++used.promotions;promoted=true;previous=active;
     bank_lifetime={};
     native_grammar_outside_report context{};native_grammar_outside_limits exterior{};exterior.max_work=smaller(p.common.outside_work,budget.available());exterior.max_rows=4096;exterior.max_context_edges=1000000;
     const bool outside_ok=outside.initialize(*current,*current,chart,active,memory.outside,memory.query,exterior,context,err);numeric_live=true;
     if(!budget.pay(context.work,stage::actual,err))return false;
     {json_row row{out.stream,out.okay,"arm_outside"};row.s("arm","current_mixed");row.u("work",context.work);row.u("rows",context.target_rows);row.u("ns",context.total_ns);row.b("complete",outside_ok&&context.completed);}
     if(!outside_ok||!context.completed||!context.initialized||!context.target_rows)return err.code!=errc::none?false:fail(err,errc::resource_limit,epoch,"continuation Current exterior incomplete");
     if(used.states>=state_cap||used.products>=state_cap||used.choices>=choice_cap)return fail(err,errc::resource_limit,epoch,"continuation lifetime numerical capacity exhausted");
     native_grammar_profile_bank_limits limits{};limits.max_work=budget.available();limits.max_states=(state_cap-used.states)/opportunities;limits.max_products=(state_cap-used.products)/opportunities;limits.max_choices=(choice_cap-used.choices)/opportunities;
     if(!limits.max_states||!limits.max_products||!limits.max_choices)return fail(err,errc::resource_limit,epoch,"continuation global numerical capacity exhausted");
     const bool numeric=bank.initialize(*current,*current,chart,active,extra.profiles,memory.query,limits,bank_lifetime,err);if(!budget.pay(bank_lifetime.work,stage::actual,err))return false;
     if(!numeric||!bank_lifetime.initialized)return err.code!=errc::none?false:fail(err,errc::resource_limit,epoch,"continuation Current bank unavailable");
     current_response_frame responses{extra.novelty,patterns,budget,used};
     if(p.value_policy==value_policy_mode::response&&!responses.initialize(*current,chart,active,epoch,out,err))return false;
     bool prefix_complete=true;
     if(!refreshing){
      if(!current_select(*current,chart,outside,prep,bank,plan,roots,patterns,epoch,p,memory,budget,result,selected,selected_request,selected_function,prefix_complete,responses,used,selected_response,out,err))return false;
      if(pooling){
       ++pool_frames;++considered;if(!current_add(used.pool_considered,1,err))return false;
       if(selected!=none){
        current_pool_descriptor entry{};entry.request=selected_request;entry.port=active;entry.response=selected_response;entry.generation=result.adoptions;
        entry.nodes=current->nodes.size();entry.edges=current->edges.size();entry.plan=index;entry.probe=first_probe+index;entry.root=plan.root;entry.carrier=plan.carrier;entry.raw=selected;entry.value=selected_function.value;
        budget.begin_selection();const bool charged=budget.live(stage::selection,budget.selection_began,err)&&budget.pay(sizeof(entry),stage::selection,err);
        const bool stored=charged&&descriptors.push(entry,err);budget.end_selection();if(!stored)return false;memory.metadata.note_copy(sizeof(entry));
        if(!current_add(used.pool_retained,1,err))return false;pool_strict=entry.value<result.value;
        {json_row row{out.stream,out.okay,"continuation_pool_candidate"};current_pool_fields(row,entry,epoch,descriptors.size()-1,p,result.value);row.b("retained",true);row.b("complete",true);row.b("exact",true);row.b("unknown",false);}
       }
       // Retain no copied numeric matrix or trial across drain/rebind.
       selected_function=copied_function{memory.metadata};selected=none;selected_response={};complete=prefix_complete;return true;
      }
      if(selected==none){complete=prefix_complete;return true;}
     }else{const auto& entry=descriptors[chosen];selected=entry.raw;selected_request=entry.request;selected_function.value=entry.value;selected_response=entry.response;}
     {json_row row{out.stream,out.okay,"admission_choice"};row.s("arm","current_mixed");row.u("round",epoch);row.u("proposal",result.adoptions);row.u("raw_recipe",selected);row.u("current_before",result.value);row.u("ranked_exact_value",selected_function.value);row.b("strict",selected_function.value<result.value);row.b("exploratory",selected_function.value>=result.value);row.b("ranking_complete_prefix",prefix_complete);row.b("refresh_required",true);row.b("global_ranking_claim",false);current_response_fields(row,p,selected_function.value<result.value,selected_response);}
     selected_function=copied_function{memory.metadata};native_grammar_patch_decision decision{};
     const bool refreshed=evaluate(*current,*current,chart,outside,prep,bank,selected_request,selected,epoch,"current_mixed",stage::refresh,patterns,memory,budget,result,selected_function,true,decision,out,err);
     changed=decision==native_grammar_patch_decision::changed;
     if(refreshing){const auto& entry=descriptors[chosen];const auto view=prep.trial_view();
      if(refreshed&&changed&&(!view.complete||view.current!=current||view.base!=current||view.current_nodes!=entry.nodes||view.current_edges!=entry.edges||
         view.parent!=active.parent||view.clade!=active.clade||!current_same_request(view.request,entry.request)||!current_same_request(selected_request,entry.request)))
       return fail(err,errc::invalid_graph,selected,"continuation fresh pool full recipe/Current binding mismatch");
      if(refreshed&&selected_function.exact&&selected_function.value!=entry.value)return fail(err,errc::invalid_graph,selected,"continuation pool price changed within immutable Current");
     }
     if(!refreshed){if(refreshing){auto entry=descriptors[chosen];entry.value=none;entry.response={};json_row row{out.stream,out.okay,"continuation_pool_refresh"};current_pool_fields(row,entry,epoch,chosen,p,result.value);row.b("changed",changed);row.b("complete",false);row.b("unknown",true);row.b("fresh",true);}return false;}
     if(decision!=native_grammar_patch_decision::changed||!selected_function.exact){
      if(!refreshing)return fail(err,errc::invalid_graph,selected,"continuation fresh selected trial changed meaning");
      json_row row{out.stream,out.okay,"continuation_pool_refresh"};auto entry=descriptors[chosen];entry.value=none;entry.response={};current_pool_fields(row,entry,epoch,chosen,p,result.value);row.b("changed",false);row.b("complete",false);row.b("unknown",false);row.b("fresh",true);selected=none;complete=true;return true;
     }
     if(p.value_policy==value_policy_mode::response&&selected_function.value>=result.value){
      selected_response={};if(!responses.compare(selected_function,epoch,selected,"refresh",selected_response,out,err))return false;
     }
     if(refreshing){auto entry=descriptors[chosen];entry.value=selected_function.value;entry.response=selected_response;
      json_row row{out.stream,out.okay,"continuation_pool_refresh"};current_pool_fields(row,entry,epoch,chosen,p,result.value);row.b("changed",true);row.b("complete",true);row.b("unknown",false);row.b("fresh",true);}
     if(p.value_policy==value_policy_mode::response&&selected_function.value>=result.value&&!selected_response.useful&&used.complement_used>=1){selected=none;complete=true;result.capped|=selected_response.unknown;return true;}
     if(selected_function.value>=result.value&&result.exploratory>=2)return fail(err,errc::invalid_graph,selected,"continuation exploration cap changed during immutable epoch");
     if(!current_actual(*current,*slots[slot],*providers[slot],prep,bank,outside,selected_request,selected_function,selected,result.adoptions,patterns,p,memory,budget,result,attained_support,out,err))return false;
     complete=true;return true;
    }();
    error inspected{};auto updated=preparation;if(prepared&&prep.inspect(updated,inspected))preparation=updated;
    {json_row row{out.stream,out.okay,"continuation_port_end"};row.u("epoch",epoch);row.u("frame",turn);row.s("pool_phase",pooling?(refreshing?"refresh":"collect"):"eager");row.u("probe",first_probe+index);row.u("parent",active.parent);row.u("clade",active.clade);row.u("root",plan.root);row.u("carrier",plan.carrier);row.u("leaves",plan.leaves);row.u("work",work.spent-port_before);row.u("attempts",preparation.attempts-attempts_before);row.b("matched",true);row.b("cheap_changed",changed);row.b("promoted",promoted);row.b("complete",port_ok&&complete);row.b("unknown",!port_ok);}
    if(!port_ok)return false;
    if(pooling&&!refreshing&&promoted){
     const bool closed=current_close(bank,outside,used,epoch,active,bank_lifetime,complete,false,budget,out,err);numeric_live=false;disposition.numeric_closed=true;if(!closed)return false;
     continue;
    }
    if(promoted)break;
   }
   if(pooling)collection_complete=true;
   return true;
  }();
  auto phase_error=err;
  if(numeric_live){const bool closed=current_close(bank,outside,used,epoch,active,bank_lifetime,executed&&selected_function.exact,executed&&!attained_support.empty(),budget,out,err);disposition.numeric_closed=true;numeric_live=false;if(!closed&&phase_error.code==errc::none)phase_error=err;}
  if(pooling){const auto retained=descriptors.size();descriptors=buffer<current_pool_descriptor>{memory.metadata};
   json_row row{out.stream,out.okay,"continuation_pool_end"};row.s("arm","current_mixed");row.u("epoch",epoch);row.u("current_generation",result.adoptions);row.u("considered",considered);row.u("retained",retained);row.u("selected",pool_selected?1:0);row.b("collection_complete",collection_complete);row.u("work",pool_started?work.spent-pool_before:0);row.u("promotions",pool_started?used.promotions-pool_promotions_before:0);row.b("descriptors_retired",true);}
  err=phase_error;
  bool accepted=false;
  if(executed&&err.code==errc::none&&selected!=none&&!attained_support.empty()){
   const auto before=result.value,prediction=smaller(before,selected_function.value),repair_before=charted.work,repair_began=clock_ns();
   bool extended=false,solved=false,chart_adopted=false;
   if(budget.live(stage::actual,began,err)){
    dag_fitch_chart_extension_limits extension{};extension.max_work=smaller(budget.p.call_work,budget.available());
    extended=chart.extend_source(*slots[slot],memory.query,extension,charted,err,{},budget.available());chart_adopted=charted.extension.adopted;
    if(charted.work<repair_before||!budget.pay(charted.work-repair_before,stage::actual,err))return false;
    if(extended){if(!chart_adopted)return fail(err,errc::invalid_graph,epoch,"continuation repair did not bind candidate");const auto solve_before=charted.work;
     solved=chart.solve(memory.query,charted,err,{},budget.available());if(charted.work<solve_before||!budget.pay(charted.work-solve_before,stage::actual,err))return false;}
   }
   const bool exact=extended&&solved&&charted.completed&&charted.optimal;
   {json_row row{out.stream,out.okay,"continuation_repair"};row.u("epoch",epoch);row.u("proposal",result.adoptions);row.u("raw_recipe",selected);row.u("before",before);row.u("predicted",prediction);row.u("exact_value",exact?charted.best_score:none);row.u("work",charted.work-repair_before);row.u("ns",clock_ns()-repair_began);row.b("chart_adopted",chart_adopted);row.b("complete",exact);row.b("optimal",exact);row.b("equal",exact&&charted.best_score==prediction);}
   {json_row row{out.stream,out.okay,"admission_comparison"};row.s("arm","current_mixed");row.u("proposal",result.adoptions);row.u("raw_recipe",selected);row.u("current_before",before);row.u("joined_exact",selected_function.value);row.u("predicted_union",prediction);row.u("repaired_root",exact?charted.best_score:none);row.u("work",charted.work-repair_before);row.b("repair_exact",exact);row.b("equal",exact&&charted.best_score==prediction);row.b("private_chart_adopted",chart_adopted);row.b("source_adopted",false);}
   if(exact){
    if(charted.best_score!=prediction)return fail(err,errc::invalid_graph,epoch,"continuation fresh exterior prediction disagrees with repaired root");
    if(selected_function.value<before&&(attained_support.size()>budget.available()||!current_copy_edges(attained_support,incumbent,memory,work,err))){if(err.code==errc::none)fail(err,errc::resource_limit,epoch,"continuation incumbent copy exceeds epoch share");chart.reset();disposition.chart_reset=true;result.chart_matches=false;}
    else if(!prep.adopt(*slots[slot],err))return false;
    else{
     accepted=true;disposition.committed=true;const auto proposal=result.adoptions;const bool strict=selected_function.value<before;
     current=slots[slot];result.value=prediction;attained=selected_function.value;++result.adoptions;if(strict)++result.strict;else{++result.exploratory;if(p.value_policy==value_policy_mode::response&&!selected_response.useful)++used.complement_used;}
     {json_row row{out.stream,out.okay,"continuation_commit"};row.u("epoch",epoch);row.u("proposal",proposal);row.u("raw_recipe",selected);row.u("current_generation",result.adoptions);row.u("before",before);row.u("candidate_value",selected_function.value);row.u("after",prediction);row.u("attained_value",attained);request_fields(row,selected_request);row.b("strict",strict);row.b("exploratory",!strict);row.b("prep_adopted",true);row.b("source_committed",true);row.b("borrowers_retired",true);current_response_fields(row,p,strict,selected_response);}
     {json_row row{out.stream,out.okay,"admission_commit"};row.s("arm","current_mixed");row.u("proposal",proposal);row.u("raw_recipe",selected);row.u("current_best",result.value);row.u("nodes",current->nodes.size());row.u("edges",current->edges.size());row.b("strict",strict);row.b("exploratory",!strict);row.b("source_adopted",true);}
    }
   }else{
    if(chart_adopted){chart.reset();disposition.chart_reset=true;result.chart_matches=false;}
    if(err.code==errc::none)fail(err,errc::resource_limit,epoch,"continuation exact private repair incomplete");
   }
  }
  // Close the logical preparation before freeing its immutable epoch Base.
  const auto saved_error=err;error inspection{};auto final_preparation=preparation;
  if(init_attempted){if(prep.inspect(final_preparation,inspection))preparation=final_preparation;preparation_event(out,"current_final",epoch,preparation,0);}
  if(!current_add(used.attempts,preparation.attempts,err))return false;
  prep.reset();err=saved_error;
  if(accepted){
   const auto old_slot=slot^1u;
   // The first Base is Source0; subsequent Bases occupy the opposite slot.
   if(slots[old_slot]!=current&&slots[old_slot]->nodes.size()){current_release(*slots[old_slot]);disposition.old_retired=true;}
   slot^=1u;
   if(result.adoptions<commit_cap&&epoch+1<p.max_ports){
    const auto geometry_began=clock_ns();ledger geometry_work{budget.available(),0};buffer<uint64_t> sorted{memory.metadata};uint64_t hash{};bool same{};
    bool fresh=current_geometry_edges(attained_support,geometry_support,geometry_mapped,geometry_hash,sorted,hash,same,memory,geometry_work,err);
    if(fresh&&same){
     if(geometry_price!=attained){fresh=false;fail(err,errc::invalid_graph,epoch,"same literal geometry changed complete attained price");}
     if(fresh){++used.geometry_reuses;
     json_row row{out.stream,out.okay,"continuation_geometry_reuse"};row.u("epoch",epoch);row.u("current_generation",result.adoptions);row.u("geometry_revision",geometry_revision);row.u("edges",sorted.size());row.u("work",geometry_work.spent);row.u("ns",clock_ns()-geometry_began);row.u("priced_total",attained);row.b("same_support",true);row.b("price_equal",true);row.b("literal_prefix_preserved",true);row.b("kept_object",true);row.b("prep_retained",witness_cache.ready);}
    }else if(fresh){
     current_witness_retire(witness_cache,used,epoch,result.adoptions,out);current_release(geometry_tree);geometry=&baseline;++geometry_revision;
     const current_geometry_price price{current,attained,result.adoptions,true,true,true,true};
     fresh=current_tree(*current,source,attained_support,price,geometry_tree,memory,geometry_work,p,began,epoch,geometry_revision,out,err);
     if(fresh){++used.geometry_builds;geometry=&geometry_tree;geometry_support=static_cast<buffer<uint64_t>&&>(sorted);geometry_mapped=true;geometry_hash=hash;geometry_price=attained;}
    }
    if(!work.debit(geometry_work.spent,err))return false;
    if(!fresh){disposition.capped=true;stop_all=true;if(err.code==errc::none)fail(err,errc::resource_limit,epoch,"continuation topology geometry incomplete");}
   }
  }else{current_release(*slots[slot]);}
  if(!executed||err.code!=errc::none||disposition.chart_reset){
   if(err.code!=errc::none&&err.code!=errc::resource_limit&&err.code!=errc::unsupported)return false;
   if(err.code!=errc::none)out.problem("continuation_epoch_cap",err);err={};disposition.capped=true;result.capped=true;
   stop=disposition.chart_reset?"repair_incomplete":"epoch_capacity";
   // Initialization failure is never retried against the same Current owner.
   if(!prepared||witness_cache.failed||disposition.chart_reset||soft_stop(began,p.common))stop_all=true;
  }
  if(!current_add(used.selection_work,budget.selection.spent,err)||!current_add(used.refresh_work,budget.refresh.spent,err))return false;
  if(budget.timer_overflow)return fail(err,errc::overflow,epoch,"continuation selection timer overflow");used.selection_ns=budget.selection_ns;
  if((p.selection_work_explicit&&used.selection_work>=p.selection_work)||(p.refresh_work_explicit&&used.refresh_work>=p.refresh_work)||(p.selection_time_explicit&&used.selection_ns>=p.selection_ns)){stop_all=true;disposition.capped=true;stop="phase_capacity";}
  if(disposition.capped)result.capped=true;
  {json_row row{out.stream,out.okay,"continuation_epoch_end"};row.u("epoch",epoch);row.u("work",work.spent-epoch_before);row.u("global_work",work.spent);row.u("selection_work",used.selection_work-selection_before);row.u("refresh_work",used.refresh_work-refresh_before);row.u("selection_ns",used.selection_ns-selection_ns_before);row.u("attempts",used.attempts);row.u("promotions",used.promotions);row.u("commits",result.adoptions);row.b("committed",disposition.committed);row.b("capped",disposition.capped);row.b("chart_reset",disposition.chart_reset);row.b("old_source_retired",disposition.old_retired);}
 }
 // Retire every preparation borrower BEFORE geometry/ASSIGNED is reused.
 current_witness_retire(witness_cache,used,used.epochs?used.epochs-1:0,result.adoptions,out);current_release(geometry_tree);
 policy published=p;char prefix[4096]{};
 if(p.common.output_prefix){const auto length=snprintf(prefix,sizeof(prefix),"%s.current_mixed",p.common.output_prefix);if(length<0||size_t(length)>=sizeof(prefix))return fail(err,errc::overflow,0,"continuation output prefix too long");published.common.output_prefix=prefix;}
 if(entry_ready&&!incumbent.empty()&&!soft_stop(began,p.common)&&work.remaining()){
  ledger publication{work.remaining(),0};error refusal{};const auto publication_began=clock_ns();uint64_t planned_nodes{},planned_work{};
  if(!checked_mul(incumbent.size(),2,planned_nodes)||!checked_add(planned_nodes,1,planned_nodes)||!checked_mul(planned_nodes,source.reference_sequence.size,planned_work)||!checked_mul(planned_work,4,planned_work))return fail(err,errc::overflow,0,"continuation publication plan overflow");
  result.publication=witness_from_edges(*current,source,incumbent,result.value,memory,publication,published.common,out,refusal,p.call_work);
  if(!work.debit(publication.spent,err))return false;
  {json_row row{out.stream,out.okay,"continuation_publication"};row.u("work",publication.spent);row.u("ns",clock_ns()-publication_began);row.u("planned_work",planned_work);row.u("error",uint64_t(refusal.code));row.b("complete",result.publication);row.b("capped",!result.publication&&(refusal.code==errc::resource_limit||refusal.code==errc::unsupported));}
  if(!result.publication){if(refusal.code!=errc::resource_limit&&refusal.code!=errc::unsupported){err=refusal;return false;}out.problem("continuation_publication_cap",refusal);result.capped=true;stop="publication_cap";}
 }else{result.capped=true;if(entry_ready)stop=soft_stop(began,p.common)?"publication_deadline":"publication_capacity";}
 if(entry_ready&&!save_family(*current,memory,published.common,out,err))return false;
 {json_row row{out.stream,out.okay,"continuation_summary"};row.u("epochs",used.epochs);row.u("probes",used.probes);row.u("promotions",used.promotions);row.u("commits",result.adoptions);row.u("strict",result.strict);row.u("exploratory",result.exploratory);row.u("attempts",used.attempts);row.u("states",used.states);row.u("products",used.products);row.u("choices",used.choices);row.u("work",work.spent);row.u("work_cap",work.limit);row.u("all_in_ns",clock_ns()-began);row.u("initial_value",result.initial);row.u("witness_value",p.common.expected_score);row.u("source_initial_value",entry_ready?result.initial:none);row.u("bootstrap_span_gain",entry_ready?p.common.expected_score-result.initial:0);row.u("new_edit_gain",entry_ready?result.initial-result.value:0);row.u("selection_work_spent",used.selection_work);row.u("refresh_work_spent",used.refresh_work);row.u("selection_ns",used.selection_ns);row.u("final_value",result.value);row.u("prepared_build_calls",result.prepared_calls);row.u("cold_build_calls",result.cold_calls);row.u("prepared_clone_outputs",result.prepared_clones);row.u("cold_clone_outputs",result.cold_clones);row.u("descriptions",result.descriptions);row.u("complete_trials",result.complete_trials);row.u("unknown_trials",result.unknown_trials);row.u("discovery_work",used.discovery);row.u("geometry_builds",used.geometry_builds);row.u("geometry_reuses",used.geometry_reuses);row.u("witness_prepare_calls",used.witness_prepare_calls);row.u("witness_prepare_reuses",used.witness_prepare_reuses);row.u("direct_matches",used.direct_matches);row.s("neutral_pooling",p.neutral_pooling==neutral_pooling_mode::ports?"ports":"eager");row.u("neutral_pool_cap",2);row.u("pool_considered",used.pool_considered);row.u("pool_retained",used.pool_retained);row.u("pool_selected",used.pool_selected);row.u("response_work",used.response_work);row.u("response_unknown",used.response_unknown);row.u("complement_used",used.complement_used);row.b("response_complete",p.value_policy==value_policy_mode::response&&used.response_attempted&&!used.response_incomplete);row.s("stop",stop);row.b("complete",entry_ready&&!result.capped&&result.publication);row.b("capped",result.capped);row.b("publication_verified",result.publication);row.b("final_chart_exact",entry_ready&&result.chart_matches);row.b("global_search_exhausted",false);}
 return true;
}
