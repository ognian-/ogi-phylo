#include "fixture.hpp"
#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/larch3_frontend.hpp>
#include <ogi_phylo/larch3_rs_refinement.hpp>
#include <sys/stat.h>
namespace t=app388;using namespace ogi_phylo;using namespace ogi_phylo::larch3;
namespace {
bool handle_equal(object_handle a,object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
struct budget_values {uint64_t value[7]{};};
budget_values observe(const memory_budget& m){return {{m.limit(),m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()}};}
void same(const budget_values& a,const budget_values& b){for(unsigned n=0;n<7;++n)A388(a.value[n]==b.value[n]);}
bool exact_name(const graph& g,text_ref name,unsigned rank){char expected[48]{};t::leaf_name(rank,expected);const auto size=::strlen(expected);if(name.size!=size||name.offset>g.plan.strings||name.size>g.plan.strings-name.offset)return false;for(unsigned n=0;n<size;++n)if(g.strings[name.offset+n]!=uint8_t(expected[n]))return false;return true;}
void exact_samples(const graph& g,const t::model& data){
 bool ranks[t::max_leaves]{};uint64_t names{};
 for(uint64_t n=0;n<g.plan.nodes;++n){const auto& node=g.nodes[n];
  if(node.kind!=node_kind::leaf)continue;
  const auto count=node.sample_count?node.sample_count:uint64_t(node.compat_sample_present);
  A388(count&&names<=data.leaves&&count<=data.leaves-names);
  if(node.sample_count)A388(node.samples_begin<=g.plan.samples&&node.sample_count<=g.plan.samples-node.samples_begin);
  for(uint64_t a=0;a<count;++a){const auto name=node.sample_count?g.samples[node.samples_begin+a]:node.compat_sample;
   unsigned rank{};while(rank<data.leaves&&!exact_name(g,name,rank))++rank;
   A388(rank<data.leaves&&!ranks[rank]);
   for(unsigned p=0;p<data.sites;++p)A388(t::base_at(g,node.genome,p,data.reference[p])==data.leaf(rank,p));
   ranks[rank]=true;++names;
  }
 }
 A388(names==data.leaves);for(unsigned n=0;n<data.leaves;++n)A388(ranks[n]);
}
void exact_sparse(const graph& g,uint64_t node,const t::model& data,const uint8_t (&expected)[16]){
 const auto handle=g.nodes[node].genome;auto cursor=g.genome_storage.begin(handle);genome_entry entry{};uint64_t count{};
 for(unsigned p=0;p<data.sites;++p)if(expected[p]!=data.reference[p]){A388(g.genome_storage.next(cursor,entry)&&entry.position==int32_t(p+1)&&entry.base==expected[p]);++count;}
 A388(!g.genome_storage.next(cursor,entry)&&handle.count==count);
}
void assigned(const graph& g,const t::model& data){
 t::observations(g,data);const auto model=t::from_graph(g,data);const auto truth=t::score(model);A388(model.node[model.ua].degree==1);
 exact_samples(g,data);uint8_t selected[t::max_nodes][16]{};A388(data.sites<=16);for(unsigned p=0;p<data.sites;++p)selected[model.ua][p]=data.boundary[p];
 for(unsigned p=0;p<data.sites;++p){uint64_t costs[t::max_nodes][4]{};bool ready[t::max_nodes]{};t::row(model,model.node[model.ua].child[0],p,costs,ready);
  const auto check=[&](auto&& self,int at,uint8_t parent)->void{const auto& n=model.node[unsigned(at)];uint64_t minimum=t::infinity;for(unsigned s=0;s<4;++s)if(costs[unsigned(at)][s]<minimum)minimum=costs[unsigned(at)][s];uint8_t expected=4;for(unsigned s=0;s<4;++s)if(costs[unsigned(at)][s]==minimum){if(expected==4)expected=uint8_t(s);if(s==parent)expected=parent;}A388(expected<4&&t::base_at(g,g.nodes[unsigned(at)].genome,p,data.reference[p])==expected);selected[unsigned(at)][p]=expected;for(unsigned c=0;c<n.degree;++c)self(self,n.child[c],expected);};
  check(check,model.node[model.ua].child[0],data.boundary[p]);
 }
 for(unsigned n=0;n<model.count;++n)exact_sparse(g,n,data,selected[n]);
 A388(truth.total<t::infinity);
}
struct capture {
 const t::model* data{};object_handle source{},result{};uint64_t baseline{},seen{},score{},ua{},bytes{},owned_current{};t::model endpoint{};
 memory_budget writer{64*t::mib};char path[1024]{};
 static void published(void* user,const spr_whole_publication& event)noexcept{
  auto& self=*static_cast<capture*>(user);A388(event.whole&&event.whole->memory&&self.data&&!self.seen);A388(handle_equal(event.source,self.source)&&event.result.owner==self.source.owner&&!handle_equal(event.result,event.source));const auto before=observe(*event.whole->memory);A388(event.whole->memory!=&self.writer);assigned(*event.whole,*self.data);const auto truth=t::score(t::from_graph(*event.whole,*self.data));A388(truth.total==event.score&&truth.ua==event.ua_score&&truth.total<self.baseline);error e{};native_save_metrics saved{};A388(save_native(*event.whole,self.path,self.writer,e,saved));A388(!self.writer.current());same(before,observe(*event.whole->memory));struct stat st{};A388(!::stat(self.path,&st)&&S_ISREG(st.st_mode)&&st.st_size>0);self.bytes=uint64_t(st.st_size);self.owned_current=before.value[1];self.endpoint=t::from_graph(*event.whole,*self.data);self.score=event.score;self.ua=event.ua_score;self.result=event.result;++self.seen;
  ::printf("App389 actual_owned_publication ordinal=%llu TOTAL=%llu UA=%llu bytes=%llu owner_current=%llu writer_peak=%llu writer_allocations=%llu writer_copies=%llu\n",(unsigned long long)self.seen,(unsigned long long)self.score,(unsigned long long)self.ua,(unsigned long long)self.bytes,(unsigned long long)self.owned_current,(unsigned long long)self.writer.peak(),(unsigned long long)self.writer.allocation_count(),(unsigned long long)self.writer.tracked_copy_bytes());
 }
};
void export_input(const char* path,const t::model& data){memory_budget memory{64*t::mib};{graph g{};t::build_graph(g,memory,data);native_save_metrics m{};error e{};A388(save_native(g,path,memory,e,m));}A388(!memory.current());}
struct rooted_identity {uint64_t clade{};unsigned degree{};};
unsigned identity(const t::model& model,rooted_identity (&rows)[t::max_nodes]){
 unsigned count{};for(unsigned n=0;n<model.count;++n)if(n!=model.ua&&model.node[n].active){A388(count<t::max_nodes);rows[count++]={t::members(model,int(n)),model.node[n].degree};}
 for(unsigned n=0;n<count;++n){unsigned best=n;for(unsigned q=n+1;q<count;++q)if(rows[q].clade<rows[best].clade||(rows[q].clade==rows[best].clade&&rows[q].degree<rows[best].degree))best=q;const auto old=rows[n];rows[n]=rows[best];rows[best]=old;}
 return count;
}
void write_receipt(const char* path,uint64_t score,uint64_t ua,uint64_t bytes,const t::model& endpoint){
 rooted_identity rows[t::max_nodes]{};const auto count=identity(endpoint,rows);FILE* f=::fopen(path,"wx");A388(f&&::fprintf(f,"App389OriginalOwned2 %llu %llu %llu %u\n",(unsigned long long)score,(unsigned long long)ua,(unsigned long long)bytes,count)>0);
 for(unsigned n=0;n<count;++n)A388(::fprintf(f,"%llu %u\n",(unsigned long long)rows[n].clade,rows[n].degree)>0);A388(!::fclose(f));
}
workspace_options options(capture& sink,unsigned route,ogi::stop_token stop={}){
 workspace_options o{};o.workers=route==2?4:1;o.controller_bytes=32*t::mib;o.seed_bytes=32*t::mib;
 o.working_bytes=64*t::mib;o.score_bytes=64*t::mib;o.output_bytes=64*t::mib;o.aggregate_bytes=uint64_t{2}<<30;
 o.tile_sites=2;o.max_active_sites=t::max_sites;o.max_node_site_work=4000000;
 o.radius_scoring=working_fitch_scoring::affected_ancestors;o.spr_source_removal_reuse=route!=5;
 o.spr_direct_sparse_build=true;o.spr_publications={capture::published,&sink};o.cancellation=stop;
 if(route==1){o.spr_numeric_source_removal=true;o.spr_numeric_source_records=2000000;o.spr_numeric_source_bytes=128*t::mib;o.spr_numeric_source_work=2000000000;}
 if(route==2){o.spr_numeric_source_removal=true;o.spr_numeric_source_records=300000;o.spr_numeric_source_bytes=48*t::mib;o.spr_numeric_source_work=300000000;
  o.emission=fitch_emission::transition_journal;o.fitch_generate_lanes=2;o.fitch_verify_lanes=2;}
 return o;
}
spr_checkpoint_options operation(unsigned route){
 spr_checkpoint_options o{};o.radius=100;o.pair_cap=t::journal_capacity;o.packet_pairs=16;o.max_completed_packets=t::journal_capacity;o.max_commits=3;
 o.trial_scoring=route==6?fitch_trial_scoring::dense_control:fitch_trial_scoring::sparse;
 o.source_removal_reuse=route!=5;o.direct_sparse_build=route!=3;
 o.numeric_source_removal=route==0||route==2||route==3;
 if(route==2){o.numeric_source_records=600000;o.numeric_source_bytes=24*t::mib;o.numeric_source_work=600000000;}
 return o;
}
void numeric_zero(const working_fitch_index_metrics& m){
 A388(!m.numeric_source_builds&&!m.numeric_source_completed&&!m.numeric_source_hits&&!m.numeric_source_work);
 A388(!m.numeric_source_node_site_cells&&!m.numeric_source_edge_site_cells&&!m.numeric_source_lookups&&!m.numeric_source_rows);
 A388(!m.numeric_source_record_writes&&!m.numeric_source_peak_records&&!m.numeric_source_map_initializations&&!m.numeric_source_copy_bytes&&!m.numeric_source_payload_bytes&&!m.numeric_source_workspace_bytes&&!m.numeric_source_prepare_ns);
}
void effective(const resident_spr_checkpoint_report& m,unsigned route){
 const auto call=operation(route);A388(m.operation.trial_scoring==call.trial_scoring&&m.operation.source_removal_reuse==call.source_removal_reuse&&m.operation.direct_sparse_build==call.direct_sparse_build);
 A388(m.operation.numeric_source_removal==(route<4));
 if(route==1)A388(m.operation.numeric_source_records==2000000&&m.operation.numeric_source_bytes==128*t::mib&&m.operation.numeric_source_work==2000000000);
 else if(route==2)A388(m.operation.numeric_source_records==300000&&m.operation.numeric_source_bytes==24*t::mib&&m.operation.numeric_source_work==300000000);
 else if(route==0||route==3)A388(m.operation.numeric_source_records==call.numeric_source_records&&m.operation.numeric_source_bytes==call.numeric_source_bytes&&m.operation.numeric_source_work==call.numeric_source_work);
 const auto& sum=m.retained.sparse_queries;
 if(route<4){A388(sum.numeric_source_builds&&sum.numeric_source_completed&&sum.numeric_source_hits&&sum.numeric_source_work);
  A388(sum.numeric_source_workspace_bytes>=sum.numeric_source_payload_bytes&&sum.numeric_source_peak_records);
  A388(m.retained.committed_moves>1&&m.retained.cohort.promotions_completed&&m.retained.cohort.cache_promotions);
 }else {numeric_zero(sum);numeric_zero(m.scan.scan.index);}
}
struct checkpoint_truth {t::model endpoint{};t::objective objective{};uint64_t numeric_work{};};
checkpoint_truth positive(const char* directory,unsigned route){
 const auto data=t::small(2);char input[1024]{},receipt[1024]{},tag[64]{};
 A388(::snprintf(tag,sizeof tag,"App389-input-route%u.pb",route)>0);t::path(input,directory,tag);export_input(input,data);
 capture observed{};observed.data=&data;observed.baseline=t::score(data).total;
 A388(::snprintf(tag,sizeof tag,"App389-owned-route%u.pb",route)>0);t::path(observed.path,directory,tag);
 checkpoint_truth truth{};memory_budget memory{256*t::mib};
 {workspace w{memory,options(observed,route)};error e{};object_handle source{};A388(w.load("source389",input,source,e));observed.source=source;
  const auto* original=w.graph_view(source,e);A388(original);t::observations(*original,data);workspace_snapshot before{};A388(w.list_objects(before,e));
  object_handle result=source;resident_spr_checkpoint_report report{};const bool ok=w.spr_checkpoint("owned389",source,operation(route),result,report,e);
  A388(ok&&report.published&&report.improved&&report.verified&&observed.seen==1&&handle_equal(result,observed.result)&&handle_equal(report.result,result)&&!handle_equal(result,source));
  A388(report.score==observed.score&&report.ua_score==observed.ua&&report.score<report.baseline_score&&report.baseline_score==observed.baseline);effective(report,route);
  workspace_snapshot after{};A388(w.list_objects(after,e)&&after.graph_count==before.graph_count+1&&after.private_owned_bytes==before.private_owned_bytes+observed.owned_current);
  const auto* whole=w.graph_view(result,e);A388(whole);assigned(*whole,data);A388(w.drop_graph(source,e));whole=w.graph_view(result,e);A388(whole);assigned(*whole,data);
  truth.endpoint=t::from_graph(*whole,data);truth.objective=t::score(truth.endpoint);truth.numeric_work=report.retained.sparse_queries.numeric_source_work;
  A388(truth.objective.total==observed.score&&truth.objective.ua==observed.ua);t::same_topology(truth.endpoint,observed.endpoint);
  A388(w.drop_graph(result,e));workspace_snapshot empty{};A388(w.list_objects(empty,e)&&!empty.graph_count&&!empty.private_owned_bytes&&!empty.private_reserved_bytes);
  ::printf("App389 whole route=%u private_commits=%llu publications=%llu numeric_builds=%llu numeric_ready=%llu numeric_hits=%llu numeric_work=%llu numeric_payload_peak=%llu numeric_envelope_peak=%llu TOTAL=%llu UA=%llu\n",route,(unsigned long long)report.retained.committed_moves,(unsigned long long)observed.seen,(unsigned long long)report.retained.sparse_queries.numeric_source_builds,(unsigned long long)report.retained.sparse_queries.numeric_source_completed,(unsigned long long)report.retained.sparse_queries.numeric_source_hits,(unsigned long long)truth.numeric_work,(unsigned long long)report.retained.sparse_queries.numeric_source_payload_bytes,(unsigned long long)report.retained.sparse_queries.numeric_source_workspace_bytes,(unsigned long long)truth.objective.total,(unsigned long long)truth.objective.ua);
 }A388(!memory.current()&&!observed.writer.current());
 A388(::snprintf(tag,sizeof tag,"App389-owned-route%u.txt",route)>0);t::path(receipt,directory,tag);write_receipt(receipt,observed.score,observed.ua,observed.bytes,observed.endpoint);return truth;
}
void no_publication(const char* directory,unsigned kind,uint64_t complete_numeric_work){
 auto data=t::small(2);if(!kind)for(unsigned l=0;l<data.leaves;++l)for(unsigned p=0;p<data.sites;++p)data.state[l][p]=data.reference[p];
 char input[1024]{},tag[80]{};A388(::snprintf(tag,sizeof tag,"App389-refusal-input%u.pb",kind)>0);t::path(input,directory,tag);export_input(input,data);
 capture observed{};observed.data=&data;observed.baseline=t::score(data).total;
 A388(::snprintf(tag,sizeof tag,"App389-refusal-output%u.pb",kind)>0);t::path(observed.path,directory,tag);
 ogi::stop_source stop{};auto settings=options(observed,0,stop.get_token());auto call=operation(0);
 if(kind==2)call.numeric_source_records=1;
 if(kind==3)call.numeric_source_bytes=1;
 if(kind==4)call.numeric_source_work=1;
 if(kind==5)settings.score_bytes=1;
 if(kind==6)settings.spr_source_removal_reuse=false;
 if(kind==7)call.trial_scoring=fitch_trial_scoring::dense_control;
 if(kind==8)call.numeric_source_records=0;
 if(kind==9)call.numeric_source_work=UINT64_MAX;
 if(kind==10){A388(complete_numeric_work>1);call.numeric_source_work=complete_numeric_work-1;}
 memory_budget memory{256*t::mib};
 {workspace w{memory,settings};error e{};object_handle source{};A388(w.load("source389",input,source,e));observed.source=source;
  workspace_snapshot before{};A388(w.list_objects(before,e));if(kind==1)stop.request_stop();
  object_handle result=source;resident_spr_checkpoint_report report{};const auto ok=w.spr_checkpoint("refused389",source,call,result,report,e);const auto failure=e;
  A388(!observed.seen&&!report.published&&handle_equal(result,source));
  if(!kind)A388(ok&&!report.improved&&report.baseline_score==0);else A388(!ok);
  if(kind>=2&&kind<=5)A388(failure.code==errc::resource_limit&&failure.message&&*failure.message);
  if(kind>=6&&kind<=9)A388(failure.code==errc::invalid_graph);
  if(kind==10){A388(failure.code==errc::resource_limit&&report.retained.committed_moves>0);
   A388(report.retained.sparse_queries.numeric_source_work&&report.retained.sparse_queries.numeric_source_work<=call.numeric_source_work);
   A388(report.retained.cohort.promotions_completed);}
  workspace_snapshot after{};A388(w.list_objects(after,e)&&after.graph_count==before.graph_count&&after.private_owned_bytes==before.private_owned_bytes&&after.private_reserved_bytes==before.private_reserved_bytes);
  const auto* original=w.graph_view(source,e);A388(original);t::observations(*original,data);t::same_topology(data,t::from_graph(*original,data));A388(w.drop_graph(source,e));
  ::printf("App389 no-publication kind=%u outcome=%u error=%u private_commits=%llu numeric_paid=%llu numeric_ready=%llu actual_whole_publications=%llu\n",kind,unsigned(ok),unsigned(failure.code),(unsigned long long)report.retained.committed_moves,(unsigned long long)report.retained.sparse_queries.numeric_source_work,(unsigned long long)report.retained.sparse_queries.numeric_source_completed,(unsigned long long)observed.seen);
 }A388(!memory.current()&&!observed.writer.current());struct stat st{};A388(::stat(observed.path,&st)!=0);
}
void fresh(const char* directory){
 const auto data=t::small(2);
 for(unsigned route=0;route<8;++route){char file[1024]{},receipt[1024]{},tag[64]{};
  A388(::snprintf(tag,sizeof tag,"App389-owned-route%u.pb",route)>0);t::path(file,directory,tag);
  A388(::snprintf(tag,sizeof tag,"App389-owned-route%u.txt",route)>0);t::path(receipt,directory,tag);
  FILE* f=::fopen(receipt,"r");A388(f);char magic[64]{};unsigned long long expected{},ua{},bytes{};unsigned expected_count{};rooted_identity expected_rows[t::max_nodes]{};
  A388(::fscanf(f,"%63s %llu %llu %llu %u",magic,&expected,&ua,&bytes,&expected_count)==5&&!::strcmp(magic,"App389OriginalOwned2")&&expected_count&&expected_count<t::max_nodes);
  for(unsigned n=0;n<expected_count;++n){unsigned long long clade{};A388(::fscanf(f,"%llu %u",&clade,&expected_rows[n].degree)==2&&clade&&clade<(uint64_t{1}<<data.leaves)&&expected_rows[n].degree<=t::max_degree);expected_rows[n].clade=clade;}
  char extra{};A388(::fscanf(f," %c",&extra)==EOF&&!::ferror(f)&&!::fclose(f));
  struct stat st{};A388(!::stat(file,&st)&&uint64_t(st.st_size)==bytes);capture unused{};memory_budget memory{256*t::mib};
  {workspace w{memory,options(unused,4)};error e{};object_handle owner{};A388(w.load("fresh389",file,owner,e));const auto* whole=w.graph_view(owner,e);A388(whole);
   assigned(*whole,data);const auto endpoint=t::from_graph(*whole,data);const auto truth=t::score(endpoint);A388(truth.total==expected&&truth.ua==ua&&truth.total<t::score(data).total&&!unused.seen);
   rooted_identity actual_rows[t::max_nodes]{};A388(identity(endpoint,actual_rows)==expected_count);for(unsigned n=0;n<expected_count;++n)A388(actual_rows[n].clade==expected_rows[n].clade&&actual_rows[n].degree==expected_rows[n].degree);
   A388(w.drop_graph(owner,e));
  }A388(!memory.current());
 }
 ::puts("App389 new process: normal owned PB reload, literal names/ref/leaves/all internal assignments/TOTAL/UA; no numerical authority resumed");
}
struct script_result {bool ready{},accepted{};uint64_t commits{};errc problem{errc::none};char response[65536]{};};
script_result script(workspace& w,capture& observed,const char* text){
 script_result result{};memory_budget grammar{16*t::mib};
 {command_frontend front{grammar};error e{};const byte_view input{reinterpret_cast<const uint8_t*>(text),::strlen(text),0};
  if(front.begin(input,e)&&front.refine(1,e)==parse_status::ready){result.ready=true;FILE* output=::tmpfile();A388(output);dispatch_result dispatched{};
   result.accepted=front.dispatch(w,output,dispatched,e);result.commits=dispatched.committed_commands;result.problem=e.code;A388(!::fflush(output));const auto position=::ftello(output);
   A388(position>=0&&uint64_t(position)<sizeof result.response);A388(!::fseeko(output,0,SEEK_SET));A388(::fread(result.response,1,size_t(position),output)==size_t(position));A388(!::fseeko(output,position,SEEK_SET));
   const auto seen=observed.seen;workspace_snapshot before{};A388(w.list_objects(before,e));dispatch_result replay{};if(result.accepted)A388(front.refine(1,e)==parse_status::ready);
   const auto again=front.dispatch(w,output,replay,e);A388(again==result.accepted&&replay.committed_commands==result.commits&&::ftello(output)==position&&observed.seen==seen);
   workspace_snapshot after{};A388(w.list_objects(after,e)&&before.graph_count==after.graph_count&&before.private_owned_bytes==after.private_owned_bytes&&before.private_reserved_bytes==after.private_reserved_bytes);A388(!::fclose(output));
  }else result.problem=e.code;
 }A388(!grammar.current());return result;
}
bool identifier(char ch){return (ch>='a'&&ch<='z')||(ch>='A'&&ch<='Z')||(ch>='0'&&ch<='9')||ch=='_';}
uint64_t field(const char* text,const char* key){
 const auto length=::strlen(key);const char* at=text;
 while((at=::strstr(at,key))){if((at!=text&&identifier(at[-1]))||identifier(at[length])){++at;continue;}
  const char* value=at+length;while(*value==' '||*value=='\t'||*value=='='||*value==':')++value;
  A388(*value>='0'&&*value<='9');uint64_t out{};while(*value>='0'&&*value<='9'){uint64_t next{};A388(checked_mul(out,uint64_t{10},next)&&checked_add(next,uint64_t(*value-'0'),out));++value;}return out;
 }A388(false);return 0;
}
void authored(const char* directory){
 const auto data=t::small(2);char input[1024]{},receipt[1024]{};t::path(input,directory,"App389-authored-input.pb");export_input(input,data);
 capture observed{};observed.data=&data;observed.baseline=t::score(data).total;t::path(observed.path,directory,"App389-owned-route7.pb");memory_budget memory{256*t::mib};
 {workspace w{memory,options(observed,1)};error e{};object_handle source{};A388(w.load("source389",input,source,e));observed.source=source;workspace_snapshot before{};A388(w.list_objects(before,e));
  const char* refused[]{"spr_checkpoint(refused389,source389,100,1024,16,1024,17);","spr_checkpoint(refused389,source389,100,1024,16,1024,0,0,1);"};
  for(const auto* text:refused){const auto r=script(w,observed,text);A388(!r.accepted&&!r.commits&&!observed.seen);workspace_snapshot after{};A388(w.list_objects(after,e)&&after.graph_count==before.graph_count&&after.private_owned_bytes==before.private_owned_bytes&&after.private_reserved_bytes==before.private_reserved_bytes);}
  const auto result=script(w,observed,"spr_checkpoint(authored389,source389,scan(100,1024,16,1024),retain(3,0));");
  A388(result.ready&&result.accepted&&result.commits==1&&observed.seen==1);
  A388(field(result.response,"numeric_source_removal")==1&&field(result.response,"numeric_source_records_limit")==2000000&&field(result.response,"numeric_source_bytes_limit")==128*t::mib&&field(result.response,"numeric_source_work_limit")==2000000000);
  A388(field(result.response,"retained_numeric_source_builds")&&field(result.response,"retained_numeric_source_completed")&&field(result.response,"retained_numeric_source_hits")&&field(result.response,"retained_numeric_source_work"));
  const char* names[]{"numeric_source_builds","numeric_source_completed","numeric_source_hits","numeric_source_work","numeric_source_node_site_cells","numeric_source_edge_site_cells","numeric_source_lookups","numeric_source_rows","numeric_source_record_writes","numeric_source_peak_records","numeric_source_map_initializations","numeric_source_copy_bytes","numeric_source_payload_bytes","numeric_source_workspace_bytes","numeric_source_prepare_ns"};
  for(const auto* name:names){(void)field(result.response,name);char key[96]{};A388(::snprintf(key,sizeof key,"retained_%s",name)>0);(void)field(result.response,key);}
  object_handle whole{};A388(w.lookup("authored389",whole,e)&&handle_equal(whole,observed.result));const auto* output=w.graph_view(whole,e);A388(output);assigned(*output,data);
  A388(w.drop_graph(source,e));output=w.graph_view(whole,e);A388(output);assigned(*output,data);A388(w.drop_graph(whole,e));
 }A388(!memory.current()&&!observed.writer.current());t::path(receipt,directory,"App389-owned-route7.txt");write_receipt(receipt,observed.score,observed.ua,observed.bytes,observed.endpoint);
}
uint64_t number(const char* text){A388(text&&*text);uint64_t value{};for(const char* p=text;*p;++p){A388(*p>='0'&&*p<='9');uint64_t next{};A388(checked_mul(value,uint64_t{10},next)&&checked_add(next,uint64_t(*p-'0'),value));}return value;}
void verify_external_capture(const char* file,uint64_t total,uint64_t ua){
 const auto data=t::small(2);capture unused{};memory_budget memory{256*t::mib};
 {workspace w{memory,options(unused,4)};error e{};object_handle handle{};A388(w.load("external_capture389",file,handle,e));const auto* whole=w.graph_view(handle,e);A388(whole);assigned(*whole,data);const auto truth=t::score(t::from_graph(*whole,data));A388(truth.total==total&&truth.ua==ua&&truth.total<t::score(data).total&&!unused.seen);A388(w.drop_graph(handle,e));}
 A388(!memory.current());::printf("App389 independent external synthetic owned capture verified TOTAL=%llu UA=%llu\n",(unsigned long long)total,(unsigned long long)ua);
}
} // namespace
int main(int argc,char** argv){
 A388(argc==2||argc==3||argc==5);
 if(argc==5){A388(!::strcmp(argv[1],"verify"));t::phase="App389 independent external synthetic owned capture";verify_external_capture(argv[2],number(argv[3]),number(argv[4]));return 0;}
 if(argc==3){A388(!::strcmp(argv[2],"fresh"));t::phase="App389 normal separate-process owned reload";fresh(argv[1]);return 0;}
 checkpoint_truth expected{};
 for(unsigned route=0;route<7;++route){t::phase="App389 call/process/min numeric policy and structural/dense whole controls";const auto current=positive(argv[1],route);if(!route)expected=current;else {A388(current.objective.total==expected.objective.total&&current.objective.ua==expected.objective.ua);t::same_topology(expected.endpoint,current.endpoint);}}
 for(unsigned kind=0;kind<=10;++kind){t::phase="App389 zero/cancel/limits/no fallback/no whole on failed preparation";no_publication(argv[1],kind,expected.numeric_work);}
 t::phase="App389 process-only numeric authored route/accounting/replay";authored(argv[1]);
 ::puts("App389 Original workspace PASS: actual verified owned0/1, numerical forests never whole publications");
}
