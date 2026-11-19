// Native chart-guided context restart search; one core engine, bounded final outputs.
#include <ogi_phylo/dag_witness_tension.hpp>
#include <ogi_phylo/native_context_search.hpp>
#include <ogi_phylo/dag_fitch_chart.hpp>
#include <ogi_phylo/fitch.hpp>
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi/io/stdio_row.hpp>
#include <ogi/sort.hpp>
#include <stdio.h>
#include <string.h>
using namespace ogi_phylo;
namespace {
constexpr uint64_t none=__UINT64_MAX__,work_cap=600000000000ULL;
constexpr uint64_t max_nodes=100000,max_edges=400000,map_work_cap=10000000;
bool output_ok=true;
#define BEGIN(tag,label) ogi::io::stdio_row row{stdout};bool wrote=row.begin(tag,label)
#define U(name,value) wrote=row.u64(name,uint64_t(value))&&wrote
#define F(value) U(#value,value)
#define END() output_ok=(row.finish()&&wrote)&&output_ok
struct roles {
  memory_budget source,chart,scratch,raw,baseline,maps,tension,context,query,output,canonical,writer,verification;
  explicit roles(uint64_t limit) noexcept:source{limit},chart{limit},scratch{limit},raw{limit},baseline{limit},maps{limit},
    tension{limit},context{limit},query{limit},output{limit},canonical{limit},writer{limit},verification{limit}{}
};
bool number(const char* text,uint64_t& value) noexcept {
  value=0;if(!text||!*text)return false;
  for(;*text;++text)if(*text<'0'||*text>'9'||!checked_mul(value,10,value)||!checked_add(value,uint64_t(*text-'0'),value))return false;
  return true;
}
bool path(char (&out)[4096],const char* prefix,const char* suffix,error& err) noexcept {
  const auto n=snprintf(out,sizeof(out),"%s%s",prefix,suffix);
  return (n>=0&&size_t(n)<sizeof(out))||fail(err,errc::overflow,0,"context output path too long");
}
load_options native(memory_budget& memory) noexcept {
  return {.memory=&memory,.storage=storage_backend::chain,.workers=1,.max_nodes=max_nodes,.max_edges=max_edges};
}
fitch_options algorithm() noexcept {
  return {.tile_sites=16,.max_active_sites=1000000,.max_node_site_work=1000000000,
    .genome_access=fitch_genome_access::stream_bulk,.emission=fitch_emission::transition_journal,.max_journal_entries=10000000,
    .trial_scoring=fitch_trial_scoring::sparse,.source_removal_reuse=true,.direct_sparse_build=true,.numeric_source_removal=true,
    .numeric_source_records=4000000,.numeric_source_bytes=uint64_t{256}<<20,.numeric_source_work=work_cap};
}
void budget(const char* label,const memory_budget& memory) noexcept {
  BEGIN("budget",label);U("limit",memory.limit());U("current",memory.current());U("peak",memory.peak());
  U("scratch_peak",memory.scratch_peak());U("allocations",memory.allocation_count());U("copies",memory.tracked_copy_bytes());END();
}
bool text_valid(const graph& g,text_ref x) noexcept {return x.offset<=g.strings.size()&&x.size<=g.strings.size()-x.offset;}
int compare(const graph& a,text_ref x,const graph& b,text_ref y) noexcept {
  const auto count=x.size<y.size?x.size:y.size;
  for(uint64_t i=0;i<count;++i){const auto u=a.strings[x.offset+i],v=b.strings[y.offset+i];if(u!=v)return u<v?-1:1;}
  return x.size<y.size?-1:x.size>y.size?1:0;
}
text_ref primary(const graph& g,const node& n) noexcept {
  if(n.compat_sample_present&&n.compat_sample.size)return n.compat_sample;
  return n.sample_count&&n.samples_begin<g.samples.size()?g.samples[n.samples_begin]:text_ref{};
}
bool records(const graph& g,uint64_t& total,uint64_t& ua,error& err) noexcept {
  total=ua=0;
  for(const auto& edge:g.edges)if(!checked_add(total,edge.mutation_count,total)||
      (edge.parent==g.root&&!checked_add(ua,edge.mutation_count,ua)))return fail(err,errc::overflow,0,"record total overflows");
  return true;
}
bool observations(const graph& a,const graph& b,memory_budget& scratch,error& err) noexcept {
  if(!text_valid(a,a.reference_sequence)||!text_valid(b,b.reference_sequence)||compare(a,a.reference_sequence,b,b.reference_sequence)||
     !text_valid(a,a.reference_id)||!text_valid(b,b.reference_id)||compare(a,a.reference_id,b,b.reference_id))
    return fail(err,errc::invalid_graph,0,"reference identity/sequence changed");
  buffer<uint64_t> x{scratch,true},y{scratch,true};
  const auto collect=[&](const graph& g,buffer<uint64_t>& ids) noexcept {
    for(uint64_t i=0;i<g.nodes.size();++i)if(g.nodes[i].kind==node_kind::leaf){const auto name=primary(g,g.nodes[i]);
      if(!name.size||!text_valid(g,name))return fail(err,errc::invalid_graph,i,"leaf primary identity absent");
      if(!ids.push(i,err))return false;}
    ogi::heap_sort_in_place(ids.begin(),ids.end(),[&](uint64_t p,uint64_t q){return compare(g,primary(g,g.nodes[p]),g,primary(g,g.nodes[q]))<0;});
    for(size_t i=1;i<ids.size();++i)if(!compare(g,primary(g,g.nodes[ids[i-1]]),g,primary(g,g.nodes[ids[i]])))
      return fail(err,errc::unsupported,i,"duplicate leaf primary identity");
    return true;
  };
  if(!collect(a,x)||!collect(b,y))return false;
  if(x.size()!=y.size())return fail(err,errc::invalid_graph,0,"leaf universe changed");
  for(size_t i=0;i<x.size();++i){const auto& p=a.nodes[x[i]];const auto& q=b.nodes[y[i]];int order{};
    if(compare(a,primary(a,p),b,primary(b,q))||!a.genome_storage.compare(p.genome,b.genome_storage,q.genome,order,err)||order)
      return err.code!=errc::none?false:fail(err,errc::invalid_graph,i,"named original leaf genome changed");}
  BEGIN("observations","exact");U("equal",1);U("leaves",x.size());END();return true;
}
struct node_pair {uint64_t raw{},fresh{};};
bool compose_map(const graph& raw,const graph& fresh,const buffer<uint64_t>& raw_to_chart,
    memory_budget& memory,buffer<uint64_t>& fresh_to_raw,buffer<uint64_t>& fresh_to_chart,uint64_t& paid,error& err) noexcept {
  paid=0;
  const auto spend=[&](uint64_t amount=1) noexcept {
    if(amount>map_work_cap-paid)return fail(err,errc::resource_limit,paid,"explicit node-map proof WORK exhausted");
    paid+=amount;return true;
  };
  if(!raw.finalized||!fresh.finalized||raw.nodes.size()!=fresh.nodes.size()||raw.edges.size()!=fresh.edges.size()||
     raw_to_chart.size()!=raw.nodes.size()||raw.root>=raw.nodes.size()||fresh.root>=fresh.nodes.size()||
     raw.nodes[raw.root].outgoing_count!=1||fresh.nodes[fresh.root].outgoing_count!=1)
    return fail(err,errc::invalid_graph,0,"node-map proof requires equal complete ordinary TREE extents");
  buffer<uint64_t> raw_to_fresh{memory,true};buffer<node_pair> queue{memory,true};
  if(!spend(3*raw.nodes.size())||!raw_to_fresh.resize(raw.nodes.size(),err)||!fresh_to_raw.resize(fresh.nodes.size(),err)||
     !fresh_to_chart.resize(fresh.nodes.size(),err))return false;
  for(auto& id:raw_to_fresh)id=none;
  for(auto& id:fresh_to_raw)id=none;
  const auto add=[&](uint64_t old_id,uint64_t new_id) noexcept {
    if(!spend())return false;
    if(old_id>=raw.nodes.size()||new_id>=fresh.nodes.size()||raw_to_fresh[size_t(old_id)]!=none||fresh_to_raw[size_t(new_id)]!=none)
      return fail(err,errc::invalid_graph,old_id,"node-map proof is not a TREE bijection");
    raw_to_fresh[size_t(old_id)]=new_id;fresh_to_raw[size_t(new_id)]=old_id;
    fresh_to_chart[size_t(new_id)]=raw_to_chart[size_t(old_id)];return queue.push({old_id,new_id},err);
  };
  if(!add(raw.root,fresh.root))return false;
  for(size_t at=0;at<queue.size();++at){
    if(!spend())return false;
    const auto pair=queue[at];const auto& a=raw.nodes[pair.raw];const auto& b=fresh.nodes[pair.fresh];
    if(a.kind!=b.kind||a.outgoing_count!=b.outgoing_count||a.outgoing_begin>raw.outgoing.size()||a.outgoing_count>raw.outgoing.size()-a.outgoing_begin||
       b.outgoing_begin>fresh.outgoing.size()||b.outgoing_count>fresh.outgoing.size()-b.outgoing_begin)
      return fail(err,errc::invalid_graph,pair.raw,"node-map proof kind/ordered-child extent differs");
    if(a.kind==node_kind::leaf){const auto x=primary(raw,a),y=primary(fresh,b);int order{};
      if(!text_valid(raw,x)||!text_valid(fresh,y)||!x.size||!spend(x.size+y.size)||compare(raw,x,fresh,y)||
         !raw.genome_storage.compare(a.genome,fresh.genome_storage,b.genome,order,err)||order)
        return err.code!=errc::none?false:fail(err,errc::invalid_graph,pair.raw,"node-map proof named leaf differs");}
    for(uint64_t j=0;j<a.outgoing_count;++j){
      if(!spend())return false;
      const auto ae=raw.outgoing[a.outgoing_begin+j],be=fresh.outgoing[b.outgoing_begin+j];
      if(ae>=raw.edges.size()||be>=fresh.edges.size())return fail(err,errc::invalid_graph,pair.raw,"node-map proof edge is outside TREE");
      const auto& x=raw.edges[ae];const auto& y=fresh.edges[be];uint32_t wx{},wy{};
      memcpy(&wx,&x.weight,sizeof(wx));memcpy(&wy,&y.weight,sizeof(wy));
      if(x.parent!=pair.raw||y.parent!=pair.fresh||x.clade!=y.clade||wx!=wy||!add(x.child,y.child))
        return err.code!=errc::none?false:fail(err,errc::invalid_graph,pair.raw,"node-map proof ordered branch differs");
    }
  }
  return queue.size()==raw.nodes.size()||fail(err,errc::invalid_graph,queue.size(),"node-map proof does not cover every node");
}
bool save(const graph& g,const char* prefix,const char* suffix,memory_budget& writer,error& err) noexcept {
  char name[4096]{};if(!path(name,prefix,suffix,err))return false;
  native_save_metrics metrics{};const bool okay=save_native(g,name,writer,err,metrics);
  BEGIN("save",suffix);U("completed",okay);F(metrics.nodes);F(metrics.edges);F(metrics.mutations);F(metrics.bytes_written);F(metrics.total_ns);END();return okay;
}
struct cli_options {
  uint64_t rank{none},target{none},top{8},seed{3907},min_leaves{4},max_leaves{512};
  uint64_t small_starts{8},large_starts{5},full_sweeps{20},inc_phases{12},sample_destinations{40};
  uint64_t max_work{work_cap},max_trials{10000000},scan_ns{120000000000ULL},role_bytes{uint64_t{512}<<20},aggregate_bytes{uint64_t{16}<<30};
  native_context_engine engine{native_context_engine::automatic};bool tension_only{},selection_set{};
};
void usage(FILE* out) noexcept {
  fputs("usage: larch3-context-search INPUT PREFIX [options]\n"
    "  --top N                 first N positive-tau proper clades (default 8; max 64)\n"
    "  --rank N                one zero-based rank in that same eligible tau order\n"
    "  --target N              one explicit current witness runtime node (tau may be zero)\n"
    "  --tension-only          chart/verify/tension without context descent\n"
    "  --engine auto|full|incremental (auto: full through 50 leaves)\n"
    "  --min-leaves N          eligible target leaf minimum (default 4)\n"
    "  --max-leaves N          eligible target leaf maximum (default 512)\n"
    "  --seed N                explicit base random seed (default 3907)\n"
    "  --small-starts N        total full-engine starts, identity included (default 8)\n"
    "  --large-starts N        total incremental-engine starts, identity included (default 5)\n"
    "  --full-sweeps N         complete steepest rSPR sweep cap per start (default 20)\n"
    "  --inc-phases N          NNI/sampled-SPR phase cap per start (default 12)\n"
    "  --sample-destinations N sampled legal destinations per source (default 40)\n"
    "  --max-work N            finite cap for each chart/tension/target operation\n"
    "  --max-trials N          finite context candidate cap per target (default 10000000)\n"
    "  --scan-seconds N        soft scan time cap per target (default 120; 0 disables)\n"
    "  --memory-bytes N        EACH owned role limit (default 512 MiB; 13 roles)\n"
    "  --aggregate-bytes N     conservative role-limit sum cap (default 16 GiB)\n"
    "Outputs are exclusive files under PREFIX. Contexts share one fixed witness,\n"
    "may overlap, and receive separately declared budgets. Individual endpoints\n"
    "do not establish merged-family or global optimality.\n",out);
}
bool parse(int argc,char** argv,cli_options& out) noexcept {
  if(argc<3)return false;
  for(int i=3;i<argc;++i){
    const auto* arg=argv[i];if(!strcmp(arg,"--tension-only")){out.tension_only=true;continue;}
    if(i+1==argc)return false;
    if(!strcmp(arg,"--engine")){
      const auto* value=argv[++i];
      if(!strcmp(value,"auto"))out.engine=native_context_engine::automatic;
      else if(!strcmp(value,"full"))out.engine=native_context_engine::full;
      else if(!strcmp(value,"incremental"))out.engine=native_context_engine::incremental;
      else return false;
      continue;
    }
    uint64_t value{};if(!number(argv[++i],value))return false;
    if(!strcmp(arg,"--rank")||!strcmp(arg,"--target")||!strcmp(arg,"--top")){
      if(out.selection_set)return false;
      out.selection_set=true;
      if(value==none)return false;
      if(!strcmp(arg,"--rank"))out.rank=value;
      else if(!strcmp(arg,"--target"))out.target=value;
      else out.top=value;
    }else if(!strcmp(arg,"--seed"))out.seed=value;
    else if(!strcmp(arg,"--min-leaves"))out.min_leaves=value;
    else if(!strcmp(arg,"--max-leaves"))out.max_leaves=value;
    else if(!strcmp(arg,"--small-starts"))out.small_starts=value;
    else if(!strcmp(arg,"--large-starts"))out.large_starts=value;
    else if(!strcmp(arg,"--full-sweeps"))out.full_sweeps=value;
    else if(!strcmp(arg,"--inc-phases"))out.inc_phases=value;
    else if(!strcmp(arg,"--sample-destinations"))out.sample_destinations=value;
    else if(!strcmp(arg,"--max-work"))out.max_work=value;
    else if(!strcmp(arg,"--max-trials"))out.max_trials=value;
    else if(!strcmp(arg,"--scan-seconds")){if(!checked_mul(value,1000000000,out.scan_ns))return false;}
    else if(!strcmp(arg,"--memory-bytes"))out.role_bytes=value;
    else if(!strcmp(arg,"--aggregate-bytes"))out.aggregate_bytes=value;
    else return false;
  }
  const auto finite=[](uint64_t n) noexcept{return n&&n!=none;};uint64_t reserved{};
  return finite(out.top)&&out.top<=64&&finite(out.min_leaves)&&out.min_leaves<=out.max_leaves&&out.max_leaves<=max_nodes&&
    finite(out.small_starts)&&out.small_starts<=native_context_max_starts&&finite(out.large_starts)&&out.large_starts<=native_context_max_starts&&
    finite(out.full_sweeps)&&out.full_sweeps<=100000&&finite(out.inc_phases)&&out.inc_phases<=100000&&
    finite(out.sample_destinations)&&out.sample_destinations<=100000&&finite(out.max_work)&&finite(out.max_trials)&&
    finite(out.role_bytes)&&finite(out.aggregate_bytes)&&checked_mul(13,out.role_bytes,reserved)&&reserved<=out.aggregate_bytes;
}
struct table_file {
  FILE* stream{};
  ~table_file(){if(stream)fclose(stream);}
  bool open(const char* prefix,const char* suffix,error& err) noexcept {
    char name[4096]{};if(!path(name,prefix,suffix,err))return false;
    stream=fopen(name,"wx");return stream||fail(err,errc::io,0,"cannot exclusively create context table");
  }
  bool finish(error& err) noexcept {
    if(!stream)return fail(err,errc::io,0,"context table was not open");
    const bool okay=!ferror(stream);const auto closed=fclose(stream);stream=nullptr;
    return (okay&&!closed)||fail(err,errc::io,0,"context table write/close failed");
  }
};
bool map_table(const char* prefix,const buffer<uint64_t>& raw,const buffer<uint64_t>& source,error& err) noexcept {
  table_file file;if(!file.open(prefix,".source-map.tsv",err))return false;
  bool okay=fputs("witness_runtime\traw_runtime\tgrammar_source\n",file.stream)>=0;
  for(size_t i=0;okay&&i<source.size();++i)okay=fprintf(file.stream,"%llu\t%llu\t%llu\n",
    (unsigned long long)i,(unsigned long long)raw[i],(unsigned long long)source[i])>=0;
  if(!okay)return fail(err,errc::io,0,"context source map write failed");
  return file.finish(err);
}
bool target_leaf_table(const graph& witness,uint64_t root,const char* prefix,memory_budget& memory,error& err) noexcept {
  table_file file;if(!file.open(prefix,".leaves.tsv",err))return false;
  if(fputs("witness_leaf_runtime\tprimary_name_hex\n",file.stream)<0)return fail(err,errc::io,0,"target leaf table header failed");
  buffer<uint64_t> pending{memory,true};uint64_t work{};
  if(root>=witness.nodes.size()||!pending.push(root,err))return err.code!=errc::none?false:fail(err,errc::invalid_graph,root,"target leaf root absent");
  while(!pending.empty()){
    if(++work>map_work_cap)return fail(err,errc::resource_limit,work,"target leaf table WORK exhausted");
    const auto id=pending[pending.size()-1];pending.pop();const auto& node=witness.nodes[id];
    if(node.kind==node_kind::leaf){const auto name=primary(witness,node);
      if(!name.size||!text_valid(witness,name)||name.size>(map_work_cap-work)/2)
        return fail(err,errc::resource_limit,id,"target name absent or exceeds table WORK");
      work+=2*name.size;if(fprintf(file.stream,"%llu\t",(unsigned long long)id)<0)return fail(err,errc::io,id,"target leaf ID write failed");
      constexpr char digits[]="0123456789abcdef";
      for(uint64_t i=0;i<name.size;++i){const auto c=static_cast<unsigned char>(witness.strings[name.offset+i]);
        if(fputc(digits[c>>4],file.stream)==EOF||fputc(digits[c&15],file.stream)==EOF)return fail(err,errc::io,id,"target name hex write failed");}
      if(fputc('\n',file.stream)==EOF)return fail(err,errc::io,id,"target leaf row write failed");
    }else{
      if(node.outgoing_begin>witness.outgoing.size()||node.outgoing_count>witness.outgoing.size()-node.outgoing_begin)
        return fail(err,errc::invalid_graph,id,"target leaf adjacency is outside graph");
      for(uint64_t at=0;at<node.outgoing_count;++at){
        const auto edge=witness.outgoing[node.outgoing_begin+at];
        if(edge>=witness.edges.size()||witness.edges[edge].child>=witness.nodes.size()||
           pending.size()>=witness.nodes.size()||!pending.push(witness.edges[edge].child,err))
          return err.code!=errc::none?false:fail(err,errc::invalid_graph,id,"target leaf traversal differs");
      }
    }
  }
  return file.finish(err);
}
bool tension_table(const char* prefix,const buffer<dag_witness_tension_row>& rows,error& err) noexcept {
  table_file file;if(!file.open(prefix,".tension.tsv",err))return false;
  bool okay=fputs("preorder\twitness_runtime\tgrammar_source\tparent_witness\tsubtree_nodes\tsubtree_leaves\ttau\tproper\tis_ua\tis_leaf\tis_tree_root\tcomplete\n",file.stream)>=0;
  for(size_t i=0;okay&&i<rows.size();++i){const auto& r=rows[i];
    okay=fprintf(file.stream,"%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%u\t%u\t%u\t%u\t%u\n",
      (unsigned long long)r.preorder,(unsigned long long)r.witness_node,(unsigned long long)r.source_node,
      (unsigned long long)r.parent_witness,(unsigned long long)r.subtree_nodes,(unsigned long long)r.subtree_leaves,
      (unsigned long long)r.tau,unsigned(r.proper),unsigned(r.is_ua),unsigned(r.is_leaf),unsigned(r.is_tree_root),unsigned(r.complete))>=0;
  }
  if(!okay)return fail(err,errc::io,0,"tension table write failed");
  return file.finish(err);
}
bool rank_targets(const buffer<dag_witness_tension_row>& rows,const cli_options& options,
    buffer<uint64_t>& ranked,buffer<uint64_t>& selected,error& err) noexcept {
  for(size_t i=0;i<rows.size();++i){const auto& r=rows[i];
    if(!r.complete)return fail(err,errc::invalid_graph,i,"partial tension row cannot steer search");
    if(r.proper&&r.subtree_leaves>=options.min_leaves&&r.subtree_leaves<=options.max_leaves&&r.tau&&!ranked.push(i,err))return false;
  }
  ogi::heap_sort_in_place(ranked.begin(),ranked.end(),[&](uint64_t a,uint64_t b){
    const auto& x=rows[size_t(a)];const auto& y=rows[size_t(b)];
    if(x.tau!=y.tau)return x.tau>y.tau;
    if(x.preorder!=y.preorder)return x.preorder<y.preorder;
    return x.witness_node<y.witness_node;
  });
  if(options.target!=none){
    for(size_t i=0;i<rows.size();++i){const auto& r=rows[i];
      if(r.witness_node==options.target&&r.proper&&r.subtree_leaves>=options.min_leaves&&r.subtree_leaves<=options.max_leaves)
        return selected.push(i,err);
    }
    return fail(err,errc::invalid_graph,options.target,"explicit context target is not a proper eligible witness clade");
  }
  if(options.rank!=none){
    if(options.rank>=ranked.size())return fail(err,errc::unsupported,options.rank,"requested positive-tau rank is unavailable");
    return selected.push(ranked[size_t(options.rank)],err);
  }
  const auto count=options.top<ranked.size()?options.top:uint64_t(ranked.size());
  for(uint64_t i=0;i<count;++i)if(!selected.push(ranked[size_t(i)],err))return false;
  return true;
}
bool selection_table(const char* prefix,const buffer<dag_witness_tension_row>& rows,
    const buffer<uint64_t>& ranked,const buffer<uint64_t>& selected,error& err) noexcept {
  table_file file;if(!file.open(prefix,".selected.tsv",err))return false;
  bool okay=fputs("ordinal\teligible_rank\twitness_runtime\tgrammar_source\tsubtree_leaves\ttau\n",file.stream)>=0;
  for(size_t i=0;okay&&i<selected.size();++i){const auto id=selected[i];const auto& r=rows[size_t(id)];uint64_t rank=none;
    for(size_t j=0;j<ranked.size();++j)if(ranked[j]==id){rank=j;break;}
    okay=fprintf(file.stream,"%llu\t%llu\t%llu\t%llu\t%llu\t%llu\n",(unsigned long long)i,(unsigned long long)rank,
      (unsigned long long)r.witness_node,(unsigned long long)r.source_node,(unsigned long long)r.subtree_leaves,(unsigned long long)r.tau)>=0;
  }
  if(!okay)return fail(err,errc::io,0,"context selection table write failed");
  return file.finish(err);
}
void chart_report(const dag_fitch_chart_metrics& p) noexcept {
  BEGIN("chart","actual");F(p.status);F(p.stop);F(p.phase);F(p.initialized);F(p.completed);F(p.optimal);F(p.witness_available);
  F(p.nodes);F(p.edges);F(p.leaves);F(p.sites);F(p.patterns);F(p.work);F(p.combinations);F(p.states);F(p.best_score);
  F(p.lower_bound_available);F(p.lower_bound);F(p.relaxed_lower_bound);F(p.relaxation_complete);F(p.owner_current_bytes);F(p.owner_peak_bytes);
  U("bound_scope_current_native_grammar",1);U("unrestricted_lower_bound_claim",0);END();
}
void tension_report(const dag_witness_tension_metrics& p) noexcept {
  BEGIN("tension","actual");F(p.stop);F(p.attempted);F(p.initialized);F(p.completed);F(p.cancelled);F(p.telescoping_verified);F(p.witness_total_verified);
  F(p.source_nodes);F(p.source_edges);F(p.witness_nodes);F(p.witness_edges);F(p.leaves);F(p.sites);F(p.patterns);F(p.patterns_completed);
  F(p.work);F(p.preparation_work);F(p.initial_dp_work);F(p.clamp_work);F(p.output_work);F(p.clamps);F(p.pattern_clamps);F(p.ancestor_updates);F(p.rows);
  F(p.initial_lower_bound);F(p.final_clamped_total);F(p.checked_witness_total);F(p.tau_sum);F(p.scratch_payload_bytes);F(p.copy_bytes);F(p.total_ns);F(p.validation_ns);
  U("bound_scope_current_native_grammar",1);U("unrestricted_lower_bound_claim",0);END();
}
void context_report(uint64_t ordinal,const native_context_report& p) noexcept {
  BEGIN("context","actual");U("ordinal",ordinal);F(p.engine);F(p.stop);F(p.attempted);F(p.prepared);F(p.completed);F(p.published);F(p.improved);F(p.cancelled);F(p.whole_verified);
  F(p.target);F(p.target_leaves);F(p.target_nodes);F(p.classes);F(p.active_patterns);F(p.pattern_words);F(p.requested_starts);F(p.started);F(p.distinct_starts);F(p.completed_starts);
  F(p.initial_score);F(p.score);F(p.ua_score);F(p.trials);F(p.accepted);F(p.nni_accepted);F(p.spr_accepted);F(p.root_changes);F(p.work);F(p.preparation_work);F(p.search_work);
  F(p.baseline_constant);F(p.copy_bytes);F(p.cache_hits);F(p.publication_work);F(p.stop_error.code);F(p.stop_error.offset);
  F(p.prepare_ns);F(p.search_ns);F(p.publication_ns);F(p.total_ns);
  F(p.assignment.score);F(p.assignment.ua_score);F(p.verification.score);F(p.verification.ua_score);END();
}
struct event_table {
  table_file file;bool okay{true};uint64_t events{};
  bool open(const char* prefix,error& err) noexcept {
    if(!file.open(prefix,".events.tsv",err))return false;
    okay=fputs("kind\tstart\tstep\tgenerator_seed\troot\tscore\tprevious_score\tbest_score\tcut\ttarget\troot_changed\n",file.stream)>=0;
    return okay||fail(err,errc::io,0,"context event header failed");
  }
  static void receive(void* context,const native_context_event& e) noexcept {
    auto& self=*static_cast<event_table*>(context);++self.events;
    if(self.okay)self.okay=fprintf(self.file.stream,"%u\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%u\n",unsigned(e.kind),
      (unsigned long long)e.start,(unsigned long long)e.step,(unsigned long long)e.generator_seed,(unsigned long long)e.root,
      (unsigned long long)e.score,(unsigned long long)e.previous_score,(unsigned long long)e.best_score,
      (unsigned long long)e.cut,(unsigned long long)e.target,unsigned(e.root_changed))>=0;
    if(e.kind!=native_context_event_kind::accepted){
      self.okay=(fflush(self.file.stream)==0)&&self.okay;
      (void)fprintf(stderr,"context_progress kind=%u start=%llu step=%llu score=%llu best=%llu\n",unsigned(e.kind),
        (unsigned long long)e.start,(unsigned long long)e.step,(unsigned long long)e.score,(unsigned long long)e.best_score);
      (void)fflush(stderr);
    }
  }
  bool finish(error& err) noexcept {
    if(!okay)return fail(err,errc::io,events,"context event table write failed");
    return file.finish(err);
  }
};
bool start_table(const char* prefix,const native_context_report& report,error& err) noexcept {
  table_file file;if(!file.open(prefix,".starts.tsv",err))return false;
  bool okay=fputs("start\tseed\tinitial_score\tfinal_score\trounds\ttrials\taccepted\tnni_accepted\tspr_accepted\tstop\tstarted\tduplicate\tcompleted\tcomplete_neighborhood\tsampled_no_gain\n",file.stream)>=0;
  for(uint64_t i=0;okay&&i<report.requested_starts&&i<native_context_max_starts;++i){const auto& r=report.starts[i];
    okay=fprintf(file.stream,"%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%u\t%u\t%u\t%u\t%u\t%u\n",
      (unsigned long long)i,(unsigned long long)r.seed,(unsigned long long)r.initial_score,(unsigned long long)r.final_score,
      (unsigned long long)r.rounds,(unsigned long long)r.trials,(unsigned long long)r.accepted,(unsigned long long)r.nni_accepted,
      (unsigned long long)r.spr_accepted,unsigned(r.stop),unsigned(r.started),unsigned(r.duplicate),unsigned(r.completed),unsigned(r.complete_neighborhood),unsigned(r.sampled_no_gain))>=0;
  }
  if(!okay)return fail(err,errc::io,0,"context start table write failed");
  return file.finish(err);
}
bool run_target(const graph& baseline,const dag_witness_tension_row& selected,uint64_t ordinal,const char* prefix,
    const cli_options& options,roles& memory,uint64_t baseline_total,uint64_t& best,error& err) noexcept {
  char target_prefix[4096]{};const auto written=snprintf(target_prefix,sizeof(target_prefix),"%s.target-%03llu",prefix,(unsigned long long)ordinal);
  if(written<0||size_t(written)>=sizeof(target_prefix))return fail(err,errc::overflow,ordinal,"context target prefix too long");
  if(!target_leaf_table(baseline,selected.witness_node,target_prefix,memory.query,err))return false;
  auto engine=options.engine;if(engine==native_context_engine::automatic)engine=selected.subtree_leaves<=50?native_context_engine::full:native_context_engine::incremental;
  const bool full=engine==native_context_engine::full;
  native_context_limits limits{};limits.engine=engine;limits.starts=full?options.small_starts:options.large_starts;
  limits.rounds=full?options.full_sweeps:options.inc_phases;limits.seed=options.seed;limits.sampled_targets=options.sample_destinations;
  limits.max_target_leaves=options.max_leaves;limits.max_nodes=max_nodes;limits.max_classes=1000000;
  limits.max_work=options.max_work;limits.max_trials=options.max_trials;limits.max_scan_ns=options.scan_ns;limits.max_publication_work=options.max_work;
  event_table trace;if(!trace.open(target_prefix,err))return false;
  limits.observer=&event_table::receive;limits.observer_context=&trace;
  {BEGIN("context","policy");U("ordinal",ordinal);F(selected.witness_node);F(selected.source_node);F(selected.preorder);F(selected.subtree_leaves);F(selected.tau);
    F(limits.engine);F(limits.starts);F(limits.rounds);F(limits.seed);F(limits.sampled_targets);F(limits.max_target_leaves);F(limits.max_nodes);F(limits.max_classes);
    F(limits.max_work);F(limits.max_trials);F(limits.max_accepts);F(limits.max_nni_steps);F(limits.max_scan_ns);F(limits.max_publication_work);
    U("fixed_original_witness_exterior",1);U("independent_target_budget",1);U("overlap_permitted",1);U("whole_tree_per_candidate",0);END();}
  graph endpoint,canonical;native_context_report report{};
  const bool okay=search_native_context(baseline,selected.witness_node,memory.context,memory.query,endpoint,native(memory.output),limits,report,err);
  const auto native_error=err;context_report(ordinal,report);error trace_error{};const bool traced=trace.finish(trace_error);
  if(!start_table(target_prefix,report,err))return false;
  if(!okay){err=native_error;return false;}
  if(!traced){err=trace_error;return false;}
  if(!report.published||!report.whole_verified||report.cancelled||report.target!=selected.witness_node||report.target_leaves!=selected.subtree_leaves||
     report.engine!=limits.engine||report.requested_starts!=limits.starts||report.initial_score!=baseline_total||report.initial_score<report.score||
     report.trials>limits.max_trials||report.accepted>limits.max_accepts||report.work>limits.max_work||
     report.publication_work>limits.max_publication_work)
    return fail(err,errc::invalid_graph,ordinal,"context published result differs from declared target/caps");
  uint64_t raw_total{},raw_ua{},total{},ua{};
  if(!records(endpoint,raw_total,raw_ua,err)||!observations(baseline,endpoint,memory.verification,err))return false;
  tree_fitch final_check;fitch_metrics assigned{};fitch_validation_metrics verified{};
  if(!final_check.initialize(endpoint,native(memory.verification),err)||
     !final_check.reassign(canonical,native(memory.canonical),algorithm(),assigned,err)||
     !final_check.verify(canonical,native(memory.verification),algorithm(),err,&verified)||
     !observations(baseline,canonical,memory.verification,err)||!records(canonical,total,ua,err))return false;
  if(total!=report.score||ua!=report.ua_score||total!=assigned.score||ua!=assigned.ua_score||total!=verified.score||ua!=verified.ua_score||
     raw_total!=total||raw_ua!=ua||canonical.nodes.size()!=endpoint.nodes.size()||canonical.edges.size()!=endpoint.edges.size())
    return fail(err,errc::invalid_graph,ordinal,"context endpoint and independent whole-Fitch totals differ");
  for(uint64_t e=0;e<endpoint.edges.size();++e){const auto& a=endpoint.edges[e];const auto& b=canonical.edges[e];
    if(a.parent!=b.parent||a.child!=b.child||a.clade!=b.clade||memcmp(&a.weight,&b.weight,sizeof(float)))
      return fail(err,errc::invalid_graph,e,"whole-Fitch assignment changed endpoint topology/weight");
  }
  if(total<best)best=total;
  {BEGIN("endpoint","verified");U("ordinal",ordinal);U("target",selected.witness_node);U("total",total);U("actual_ua",ua);U("verified",1);
    U("nodes",canonical.nodes.size());U("edges",canonical.edges.size());F(assigned.total_ns);F(verified.total_ns);U("best_total",best);
    U("global_optimum_claim",0);U("composed_gain_claim",0);END();}
  return save(canonical,target_prefix,".endpoint.pb",memory.writer,err);
}
bool execute(const char* input,const char* prefix,const cli_options& options,roles& memory,error& err) noexcept {
  graph source,raw,baseline;buffer<uint64_t> raw_to_source{memory.raw},fresh_to_raw{memory.maps},fresh_to_source{memory.maps};
  {input_source file;const input_limits limits{.max_input_bytes=uint64_t{8}<<30,.max_spool_bytes=uint64_t{8}<<30};
    if(!file.open(input,limits,memory.source,err)||!load_native(file.view(),native(memory.source),source,err)||
       !finalize_graph(source,native(memory.source),err))return false;
    BEGIN("input","actual");F(file.metrics().source_bytes);F(file.metrics().mapped_bytes);U("nodes",source.nodes.size());U("edges",source.edges.size());END();}
  dag_fitch_chart chart;dag_fitch_chart_metrics charted{};
  const dag_fitch_chart_limits chart_limits{.max_work=options.max_work,.max_combinations=1000000,.max_states=1000000,.max_patterns=1000000,.max_nodes=max_nodes,.max_edges=max_edges};
  {BEGIN("chart","policy");F(chart_limits.max_work);F(chart_limits.max_combinations);F(chart_limits.max_states);F(chart_limits.max_patterns);F(chart_limits.max_nodes);F(chart_limits.max_edges);END();}
  if(!chart.initialize(source,source,memory.chart,memory.scratch,chart_limits,charted,err))return false;
  if(!charted.initialized)return fail(err,errc::resource_limit,0,"native chart initialization did not complete");
  if(!chart.solve(memory.scratch,charted,err))return false;
  chart_report(charted);
  if(!charted.completed||!charted.optimal||!charted.witness_available||!charted.relaxation_complete)
    return fail(err,errc::resource_limit,0,"context steering requires complete exact chart and relaxed coverage");
  dag_fitch_chart_witness_metrics emitted{};
  if(!chart.materialize_source_witness(raw,native(memory.raw),memory.scratch,emitted,err,&raw_to_source))return false;
  {BEGIN("chart","emission");F(emitted.completed);F(emitted.nodes);F(emitted.edges);F(emitted.work);F(emitted.validation_ns);END();}
  {tree_sampler sampler;sampling_validation_metrics checked{};
    if(!sampler.initialize(source,native(memory.scratch),err)||!sampler.verify(raw,native(memory.scratch),err,&checked))return false;
    BEGIN("embedding","verified");U("verified",1);F(checked.total_ns);END();}
  tree_fitch assignment;fitch_metrics assigned{};fitch_validation_metrics verified{};
  if(!assignment.initialize(raw,native(memory.scratch),err)||!assignment.reassign(baseline,native(memory.baseline),algorithm(),assigned,err)||
     !assignment.verify(baseline,native(memory.verification),algorithm(),err,&verified))return false;
  uint64_t total{},ua{},map_work{};
  if(!records(baseline,total,ua,err)||total!=assigned.score||ua!=assigned.ua_score||total!=verified.score||ua!=verified.ua_score||total!=charted.best_score)
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"chart witness and fresh whole-Fitch scores differ");
  if(!observations(source,baseline,memory.verification,err)||
     !compose_map(raw,baseline,raw_to_source,memory.maps,fresh_to_raw,fresh_to_source,map_work,err))return false;
  {BEGIN("baseline","verified");U("total",total);U("actual_ua",ua);U("nodes",baseline.nodes.size());U("edges",baseline.edges.size());
    U("explicit_node_map_proven",1);U("map_work",map_work);U("map_work_cap",map_work_cap);F(assigned.total_ns);F(verified.total_ns);END();}
  buffer<dag_witness_tension_row> rows{memory.tension};dag_witness_tension_metrics tension{};
  const dag_witness_tension_limits tension_limits{.max_work=options.max_work,.max_source_nodes=max_nodes,.max_source_edges=max_edges,
    .max_witness_nodes=max_nodes,.max_patterns=1000000,.max_rows=max_nodes};
  if(!compute_dag_witness_tension(chart,source,source,baseline,fresh_to_source.data(),fresh_to_source.size(),total,
       memory.query,tension_limits,rows,tension,err)){
    tension_report(tension);return false;
  }
  tension_report(tension);
  if(!tension.completed||!tension.telescoping_verified||!tension.witness_total_verified||tension.final_clamped_total!=total||
     tension.initial_lower_bound!=charted.relaxed_lower_bound||tension.initial_lower_bound>total||tension.tau_sum!=total-tension.initial_lower_bound)
    return fail(err,errc::invalid_graph,0,"native tension does not close the checked chart witness gap");
  chart.reset();
  if(!map_table(prefix,fresh_to_raw,fresh_to_source,err)||!tension_table(prefix,rows,err)||!save(baseline,prefix,".baseline.pb",memory.writer,err))return false;
  buffer<uint64_t> ranked{memory.maps},selected{memory.maps};
  if(!rank_targets(rows,options,ranked,selected,err)||!selection_table(prefix,rows,ranked,selected,err))return false;
  {BEGIN("selection","policy");F(options.top);F(options.rank);F(options.target);F(options.min_leaves);F(options.max_leaves);F(options.tension_only);
    U("eligible_positive_tau",ranked.size());U("selected",selected.size());U("rank_by_tau",1);U("overlap_permitted",1);U("disjoint_filter",0);END();}
  if(!output_ok||fflush(stdout))return fail(err,errc::io,0,"context preparation report flush failed");
  uint64_t best=total;
  if(!options.tension_only)for(size_t i=0;i<selected.size();++i){
    if(!run_target(baseline,rows[size_t(selected[i])],i,prefix,options,memory,total,best,err))return false;
    if(memory.context.current()||memory.query.current()||memory.output.current()||memory.canonical.current()||memory.verification.current())
      return fail(err,errc::invalid_graph,i,"context target operation did not retire its private roles");
    if(!output_ok||fflush(stdout))return fail(err,errc::io,i,"context target report flush failed");
  }
  {BEGIN("batch","result");U("completed",1);U("tension_only",options.tension_only);U("selected",selected.size());U("baseline_total",total);U("baseline_actual_ua",ua);
    U("best_total",best);U("strict_improvement",best<total);U("contexts_share_fixed_witness",1);U("merged_family_solved",0);U("global_optimum_claim",0);END();}
  return true;
}
} // namespace
int main(int argc,char** argv) {
  if(argc==2&&!strcmp(argv[1],"--help")){usage(stdout);return ferror(stdout)?1:0;}
  cli_options options{};if(!parse(argc,argv,options)){usage(stderr);return 2;}
  roles memory{options.role_bytes};error err{};const auto before=clock_ns();
  const bool okay=execute(argv[1],argv[2],options,memory,err);
  memory_budget* budgets[]{&memory.source,&memory.chart,&memory.scratch,&memory.raw,&memory.baseline,&memory.maps,&memory.tension,
    &memory.context,&memory.query,&memory.output,&memory.canonical,&memory.writer,&memory.verification};
  const char* labels[]{"source","chart","scratch","raw","baseline","maps","tension","context","query","output","canonical","writer","verification"};
  bool retired=true;for(size_t i=0;i<sizeof(budgets)/sizeof(*budgets);++i){budget(labels[i],*budgets[i]);retired=retired&&!budgets[i]->current();}
  {BEGIN("run","result");U("completed",okay&&retired);U("error",err.code);U("offset",err.offset);U("retired",retired);U("wall_ns",clock_ns()-before);
    F(options.role_bytes);F(options.aggregate_bytes);U("reserved_role_limits",13*options.role_bytes);U("output_ok",output_ok);END();}
  if(fflush(stdout)||!output_ok){fputs("larch3-context-search: report output failed; created prefix files may remain\n",stderr);return 1;}
  if(!okay||!retired){fprintf(stderr,"larch3-context-search: code=%u offset=%llu message=%s retired=%u\n",unsigned(err.code),
      (unsigned long long)err.offset,err.message,unsigned(retired));return 1;}
  return 0;
}
