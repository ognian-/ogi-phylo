// Native chart-guided context restart search; one core engine, bounded final outputs.
#include "../src/native_context_checked.hpp"
#include <ogi_phylo/dag_witness_tension.hpp>
#include <ogi_phylo/native_context_search.hpp>
#include <ogi_phylo/dag_fitch_chart.hpp>
#include <ogi_phylo/context_target_plan.hpp>
#include <ogi_phylo/native_grammar_literal.hpp>
#include <ogi_phylo/native_witness.hpp>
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
bool observations(const graph& a,const graph& b,memory_budget& scratch,error& err) noexcept {
  if(!check_native_observations(a,b,scratch,err))return false;
  uint64_t leaves{};for(const auto& n:b.nodes)leaves+=n.kind==node_kind::leaf;
  BEGIN("observations","exact");U("equal",1);U("leaves",leaves);END();return true;
}
bool save(const graph& g,const char* prefix,const char* suffix,memory_budget& writer,error& err,uint64_t* bytes=nullptr) noexcept {
  char name[4096]{};if(!path(name,prefix,suffix,err))return false;
  native_save_metrics metrics{};const bool okay=save_native(g,name,writer,err,metrics);
  if(bytes)*bytes=metrics.bytes_written;
  BEGIN("save",suffix);U("completed",okay);F(metrics.nodes);F(metrics.edges);F(metrics.mutations);F(metrics.bytes_written);F(metrics.total_ns);END();return okay;
}
struct cli_options {
  uint64_t rank{none},target{none},top{8},seed{3907},min_leaves{4},max_leaves{512};
  uint64_t auto_min_leaves{32},auto_max_leaves{96},auto_hot_carriers{8},auto_targets{8},auto_coverage_targets{4},plan_work{100000000};
  uint64_t retain{3},retain_regret{8},retain_bytes{uint64_t{32}<<20},retain_work{10000000};
  uint64_t small_starts{8},large_starts{5},full_sweeps{20},inc_phases{12},sample_destinations{40};
  uint64_t max_work{work_cap},max_trials{10000000},scan_ns{120000000000ULL},role_bytes{uint64_t{512}<<20},aggregate_bytes{uint64_t{16}<<30};
  const char* witness{};
  native_context_engine engine{native_context_engine::automatic};bool tension_only{},price_only{},selection_set{},seed_basis{},geometry_plan{};
};
void usage(FILE* out) noexcept {
  fputs("usage: larch3-context-search INPUT PREFIX [options]\n"
    "  default selection: hot carriers -> affordable descendant contexts\n"
    "  --auto-min-leaves N     automatic target band minimum (default 32)\n"
    "  --auto-max-leaves N     automatic target band maximum (default 96)\n"
    "  --auto-targets N        automatic target cap (default 8; max 64)\n"
    "  --auto-hot-carriers N   positive-tau carrier cap (default 8; max 64)\n"
    "  --auto-coverage-targets N maximal descendant coverage slots (default 4)\n"
    "  --plan-work N           automatic planner work cap (default 100000000)\n"
    "  --top N                 tau-only control: first N positive-tau clades (max 64)\n"
    "  --rank N                one zero-based rank in that same eligible tau order\n"
    "  --target N              one explicit current witness runtime node (tau may be zero)\n"
    "  --basis exact|seed      exact family optimum or coherent seed UB (default exact)\n"
    "  --witness FILE          search an attained member TREE on the exact family basis\n"
    "  --geometry-plan        select by witness clade size and coverage, without tension; no --rank/--top\n"
    "  --price-only            bounded initialization/structural price; no solve/search\n"
    "  --tension-only          verify and plan without context descent\n"
    "  --retain N              outcomes including primary (default 3; range 1..16)\n"
    "  --retain-regret N       whole-score allowance above current best (default 8)\n"
    "  --retain-bytes N        local retention byte cap (default 32 MiB)\n"
    "  --retain-work N         local retention work cap (default 10000000)\n"
    "  --engine auto|full|incremental (auto: full through 50 leaves)\n"
    "  --min-leaves N          eligible target leaf minimum (default 4)\n"
    "  --max-leaves N          eligible target leaf maximum (default 512)\n"
    "  --seed N                explicit base random seed (default 3907)\n"
    "  --small-starts N        total full-engine starts, identity included (default 8)\n"
    "  --large-starts N        total incremental-engine starts, identity included (default 5)\n"
    "  --full-sweeps N         complete steepest rSPR sweep cap per start (default 20)\n"
    "  --inc-phases N          NNI/sampled-SPR phase cap per start (default 12)\n"
    "  --sample-destinations N sampled legal destinations per source (default 40)\n"
    "  --max-work N            finite cap per chart, tension, shared preparation,\n"
    "                          geometry boundary batch, or target operation\n"
    "  --max-trials N          finite context candidate cap per target (default 10000000)\n"
    "  --scan-seconds N        soft scan time cap per target (default 120; 0 disables)\n"
    "  --memory-bytes N        EACH owned role limit (default 512 MiB; 13 roles)\n"
    "  --aggregate-bytes N     role limits + retention cap (default 16 GiB)\n"
    "Outputs are exclusive files under PREFIX. Contexts share one fixed witness,\n"
    "may overlap, and receive separately declared budgets. Individual endpoints\n"
    "do not establish merged-family or global optimality.\n",out);
}
bool parse(int argc,char** argv,cli_options& out) noexcept {
  if(argc<3)return false;
  for(int i=3;i<argc;++i){
    const auto* arg=argv[i];if(!strcmp(arg,"--tension-only")){out.tension_only=true;continue;}
    if(!strcmp(arg,"--price-only")){out.price_only=true;continue;}
    if(!strcmp(arg,"--geometry-plan")){out.geometry_plan=true;continue;}
    if(i+1==argc)return false;
    if(!strcmp(arg,"--witness")){
      if(out.witness||!*argv[i+1])return false;
      out.witness=argv[++i];continue;
    }
    if(!strcmp(arg,"--basis")){
      const auto* value=argv[++i];
      if(!strcmp(value,"exact"))out.seed_basis=false;
      else if(!strcmp(value,"seed"))out.seed_basis=true;
      else return false;
      continue;
    }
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
    else if(!strcmp(arg,"--auto-min-leaves"))out.auto_min_leaves=value;
    else if(!strcmp(arg,"--auto-max-leaves"))out.auto_max_leaves=value;
    else if(!strcmp(arg,"--auto-targets"))out.auto_targets=value;
    else if(!strcmp(arg,"--auto-hot-carriers"))out.auto_hot_carriers=value;
    else if(!strcmp(arg,"--auto-coverage-targets"))out.auto_coverage_targets=value;
    else if(!strcmp(arg,"--plan-work"))out.plan_work=value;
    else if(!strcmp(arg,"--retain"))out.retain=value;
    else if(!strcmp(arg,"--retain-regret"))out.retain_regret=value;
    else if(!strcmp(arg,"--retain-bytes"))out.retain_bytes=value;
    else if(!strcmp(arg,"--retain-work"))out.retain_work=value;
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
  return (!out.witness||(!out.seed_basis&&!out.price_only))&&
    (!out.geometry_plan||(!out.price_only&&(!out.selection_set||out.target!=none)))&&
    finite(out.top)&&out.top<=64&&finite(out.min_leaves)&&out.min_leaves<=out.max_leaves&&out.max_leaves<=max_nodes&&
    finite(out.auto_min_leaves)&&out.auto_min_leaves<=out.auto_max_leaves&&out.auto_max_leaves<=max_nodes&&
    finite(out.auto_targets)&&out.auto_targets<=64&&finite(out.auto_hot_carriers)&&out.auto_hot_carriers<=64&&
    out.auto_coverage_targets<=out.auto_targets&&finite(out.plan_work)&&out.retain&&out.retain<=native_context_max_outcomes&&out.retain_regret!=none&&
    finite(out.retain_bytes)&&finite(out.retain_work)&&
    finite(out.small_starts)&&out.small_starts<=native_context_max_starts&&finite(out.large_starts)&&out.large_starts<=native_context_max_starts&&
    finite(out.full_sweeps)&&out.full_sweeps<=100000&&finite(out.inc_phases)&&out.inc_phases<=100000&&
    finite(out.sample_destinations)&&out.sample_destinations<=100000&&finite(out.max_work)&&finite(out.max_trials)&&
    finite(out.role_bytes)&&finite(out.aggregate_bytes)&&checked_mul(13,out.role_bytes,reserved)&&
    checked_add(reserved,out.retain_bytes,reserved)&&reserved<=out.aggregate_bytes;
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
    if(node.kind==node_kind::leaf){const auto name=node.compat_sample_present&&node.compat_sample.size?node.compat_sample:
        node.sample_count&&node.samples_begin<witness.samples.size()?witness.samples[node.samples_begin]:text_ref{};
      if(!name.size||(name.offset>witness.strings.size()||name.size>witness.strings.size()-name.offset)||name.size>(map_work_cap-work)/2)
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
bool geometry_targets(const graph& witness,const buffer<uint64_t>& source_map,const cli_options& options,
    memory_budget& query,buffer<dag_witness_tension_row>& rows,buffer<uint64_t>& selected,
    buffer<context_target>& planned,uint64_t& work,error& err) noexcept {
  const auto count=witness.nodes.size();
  if(!count||count>max_nodes||witness.root>=count||witness.topological.size()!=count||
     witness.edges.size()!=count-1||witness.incoming.size()!=count-1||source_map.size()!=count||
     witness.nodes[witness.root].outgoing_count!=1)
    return fail(err,errc::invalid_graph,0,"geometry planner needs an ordinary witness TREE below UA");
  const auto take=[&](uint64_t amount) noexcept {
    if(amount>options.plan_work-work)return fail(err,errc::resource_limit,work,"geometry planner WORK exhausted");
    work+=amount;return true;
  };
  if(!take(count)||!rows.resize(count,err))return false;
  // The freshly verified TREE is finalized in parent-before-child order.
  // Accumulate subtree size into each parent without evaluating any patterns.
  for(size_t at=count;at;--at){
    if(!take(1))return false;
    const auto id=witness.topological[at-1];
    if(id>=count||rows[size_t(id)].complete)
      return fail(err,errc::invalid_graph,id,"geometry planner witness order differs");
    auto& row=rows[size_t(id)];const auto& node=witness.nodes[id];
    row.witness_node=id;row.source_node=source_map[size_t(id)];
    row.is_ua=id==witness.root;row.is_leaf=node.kind==node_kind::leaf;
    ++row.subtree_nodes;row.subtree_leaves+=uint64_t(row.is_leaf);row.complete=true;
    if(row.is_ua)continue;
    if(!take(1))return false;
    if(node.incoming_count!=1||node.incoming_begin>=witness.incoming.size())
      return fail(err,errc::invalid_graph,id,"geometry planner TREE node needs one parent");
    const auto edge_id=witness.incoming[node.incoming_begin];
    if(edge_id>=witness.edges.size())return fail(err,errc::invalid_graph,edge_id,"geometry planner incoming edge is invalid");
    const auto& edge=witness.edges[edge_id];
    if(edge.child!=id||edge.parent>=count||rows[size_t(edge.parent)].complete)
      return fail(err,errc::invalid_graph,id,"geometry planner TREE parent disagrees with order");
    row.parent_witness=edge.parent;row.is_tree_root=edge.parent==witness.root;
    row.proper=!row.is_tree_root&&!row.is_leaf;
    auto& parent=rows[size_t(edge.parent)];
    parent.subtree_nodes+=row.subtree_nodes;parent.subtree_leaves+=row.subtree_leaves;
  }
  if(rows[size_t(witness.root)].subtree_nodes!=count)
    return fail(err,errc::invalid_graph,witness.root,"geometry planner TREE is disconnected");
  if(options.target!=none){
    if(!take(1))return false;
    if(options.target<count){
      const auto& row=rows[size_t(options.target)];
      if(row.proper&&row.subtree_leaves>=options.min_leaves&&row.subtree_leaves<=options.max_leaves)
        return selected.push(options.target,err);
    }
    return fail(err,errc::invalid_graph,options.target,"explicit context target is not a proper eligible witness clade");
  }
  buffer<uint8_t> chosen{query,true};
  if(!take(count)||!chosen.resize(count,err))return false;
  const auto select=[&](bool coverage,uint64_t limit) noexcept {
    while(selected.size()<limit){
      if(!take(count))return false;
      uint64_t best=none;
      for(size_t i=0;i<count;++i){
        const auto& row=rows[i];
        if(chosen[i]||!row.proper||row.subtree_leaves<options.auto_min_leaves||row.subtree_leaves>options.auto_max_leaves)continue;
        const auto& parent=rows[size_t(row.parent_witness)];
        if(coverage&&parent.proper&&parent.subtree_leaves<=options.auto_max_leaves)continue;
        if(best==none||row.subtree_leaves>rows[size_t(best)].subtree_leaves)best=i;
      }
      if(best==none)break;
      const auto& row=rows[size_t(best)];chosen[size_t(best)]=1;
      if(!take(1)||!selected.push(best,err)||!planned.push({.tension_row=best,.witness_node=best,
          .carrier_row=none,.carrier_witness=none,.subtree_nodes=row.subtree_nodes,.subtree_leaves=row.subtree_leaves,
          .estimated_structural_work=row.subtree_nodes*row.subtree_leaves,
          .origin=coverage?context_target_origin::coverage:context_target_origin::exploration},err))return false;
    }
    return true;
  };
  return select(true,options.auto_coverage_targets)&&select(false,options.auto_targets);
}
bool selection_table(const char* prefix,const buffer<dag_witness_tension_row>& rows,
    const buffer<uint64_t>& ranked,const buffer<uint64_t>& selected,const buffer<context_target>& planned,bool geometry,error& err) noexcept {
  table_file file;if(!file.open(prefix,".selected.tsv",err))return false;
  bool okay=fputs("ordinal\teligible_rank\twitness_runtime\tgrammar_source\tsubtree_leaves\ttau\tautomatic\tcarrier_row\tcarrier_witness\tinherited_pressure\tdescendant_distance\testimated_structural_work\testimate_saturated\torigin\n",file.stream)>=0;
  for(size_t i=0;okay&&i<selected.size();++i){const auto id=selected[i];const auto& r=rows[size_t(id)];uint64_t rank=none;
    for(size_t j=0;j<ranked.size();++j)if(ranked[j]==id){rank=j;break;}
    const auto* p=i<planned.size()?&planned[i]:nullptr;
    okay=fprintf(file.stream,"%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%u\t%llu\t%llu\t%llu\t%llu\t%llu\t%u\t%u\n",
      (unsigned long long)i,(unsigned long long)rank,(unsigned long long)r.witness_node,(unsigned long long)r.source_node,
      (unsigned long long)r.subtree_leaves,(unsigned long long)(geometry?none:r.tau),unsigned(p!=nullptr),
      (unsigned long long)(p?p->carrier_row:none),(unsigned long long)(p?p->carrier_witness:none),
      (unsigned long long)(p?p->inherited_pressure:0),(unsigned long long)(p?p->descendant_distance:0),
      (unsigned long long)(p?p->estimated_structural_work:0),unsigned(p&&p->estimate_saturated),unsigned(p?p->origin:context_target_origin::coverage))>=0;
  }
  if(!okay)return fail(err,errc::io,0,"context selection table write failed");
  return file.finish(err);
}
void chart_report(const dag_fitch_chart_metrics& p) noexcept {
  BEGIN("chart","actual");F(p.status);F(p.stop);F(p.phase);F(p.initialized);F(p.completed);F(p.optimal);F(p.witness_available);
  F(p.nodes);F(p.edges);F(p.leaves);F(p.sites);F(p.patterns);F(p.work);F(p.combinations);F(p.states);F(p.best_score);
  F(p.lower_bound_available);F(p.lower_bound);F(p.relaxed_lower_bound);F(p.relaxation_complete);F(p.owner_current_bytes);F(p.owner_peak_bytes);
  F(p.preparation_work);F(p.search_work);F(p.materialization_work);F(p.copy_bytes);F(p.validation_ns);F(p.seed_work);F(p.bound_work);F(p.frontier_work);
  U("family_optimum_available",p.completed&&p.optimal);U("seed_upper_bound_available",p.witness_available);
  U("bound_scope_current_native_grammar",1);U("unrestricted_lower_bound_claim",0);END();
}
void price_report(const dag_fitch_chart_metrics& p,uint64_t preparation_ns) noexcept {
  BEGIN("price","prepared");F(p.initialized);F(p.pattern_descriptors_ready);F(p.structural_metadata_ready);
  F(p.nodes);F(p.edges);F(p.leaves);F(p.sites);F(p.patterns);F(p.source_child_groups);F(p.source_alternative_groups);
  F(p.max_group_alternatives);F(p.max_node_child_groups);F(p.pattern_payload_bytes);F(p.sparse_pattern_payload_bytes);
  F(p.seed_mask_payload_upper_available);F(p.seed_mask_payload_upper);F(p.relaxed_plane_payload_available);F(p.relaxed_plane_payload_bytes);
  F(p.preparation_work);F(p.work);F(p.copy_bytes);F(p.owner_current_bytes);F(p.owner_peak_bytes);F(p.validation_ns);
  U("frontier_width_prediction_available",0);U("whole_owner_peak_prediction_available",0);U("payload_estimate_excludes_growth_and_indexes",1);
  U("observed_states",p.states);U("observed_combinations",p.combinations);U("source_current",p.initialized);U("preparation_ns",preparation_ns);END();
}
void planner_report(const context_target_report& p) noexcept {
  BEGIN("planner","actual");F(p.stop);F(p.attempted);F(p.completed);F(p.cancelled);F(p.truncated);
  F(p.rows);F(p.eligible_rows);F(p.hot_carriers_available);F(p.hot_carriers_selected);F(p.hot_carriers_omitted);
  F(p.coverage_candidates);F(p.exploration_candidates);F(p.candidate_rows);F(p.selected);F(p.coverage_selected);F(p.exploration_selected);
  F(p.zero_tau_selected);F(p.represented_carriers);F(p.overlapping_pairs);F(p.unselected_candidates);F(p.unselected_frontier);
  F(p.work);F(p.validation_work);F(p.carrier_work);F(p.expansion_work);F(p.selection_work);F(p.output_work);
  F(p.scratch_payload_bytes);F(p.output_payload_bytes);F(p.scratch_copy_bytes);F(p.output_row_bytes);F(p.total_ns);
  U("estimated_work_is_pruning_bound",0);U("disjoint_leaf_coverage_claim",0);END();
}
void tension_report(const dag_witness_tension_metrics& p) noexcept {
  BEGIN("tension","actual");F(p.stop);F(p.attempted);F(p.initialized);F(p.completed);F(p.cancelled);F(p.telescoping_verified);F(p.witness_total_verified);
  F(p.source_nodes);F(p.source_edges);F(p.witness_nodes);F(p.witness_edges);F(p.leaves);F(p.sites);F(p.patterns);F(p.patterns_completed);
  F(p.work);F(p.preparation_work);F(p.initial_dp_work);F(p.clamp_work);F(p.output_work);F(p.clamps);F(p.pattern_clamps);F(p.ancestor_updates);F(p.rows);
  F(p.initial_lower_bound);F(p.final_clamped_total);F(p.checked_witness_total);F(p.tau_sum);F(p.scratch_payload_bytes);F(p.copy_bytes);F(p.total_ns);F(p.validation_ns);
  F(p.pattern_basis_relaxation_checked);
  U("bound_scope_current_native_grammar",1);U("unrestricted_lower_bound_claim",0);END();
}
void context_report(uint64_t ordinal,const native_context_report& p) noexcept {
  {BEGIN("context","actual");U("ordinal",ordinal);F(p.engine);F(p.stop);F(p.attempted);F(p.prepared);F(p.completed);F(p.published);F(p.improved);F(p.cancelled);F(p.whole_verified);
  if(p.reused_whole_observations||p.reused_outside){F(p.reused_whole_observations);F(p.reused_outside);}
  F(p.target);F(p.target_leaves);F(p.target_nodes);F(p.classes);F(p.active_patterns);F(p.pattern_words);F(p.requested_starts);F(p.started);F(p.distinct_starts);F(p.completed_starts);
  F(p.initial_score);F(p.score);F(p.ua_score);F(p.trials);F(p.accepted);F(p.nni_accepted);F(p.spr_accepted);F(p.root_changes);F(p.work);F(p.preparation_work);F(p.search_work);
  F(p.baseline_constant);F(p.copy_bytes);F(p.cache_hits);F(p.publication_work);F(p.stop_error.code);F(p.stop_error.offset);
  F(p.prepare_ns);F(p.search_ns);F(p.publication_ns);F(p.total_ns);
  F(p.assignment.score);F(p.assignment.ua_score);F(p.verification.score);F(p.verification.ua_score);END();}
  const auto& o=p.outcomes;
  BEGIN("retention","actual");U("ordinal",ordinal);F(o.enabled);F(o.refused);F(o.candidates);F(o.admitted);F(o.duplicates);F(o.regret_rejected);
  F(o.capacity_rejected);F(o.retired);F(o.retained);F(o.published);F(o.sink_calls);F(o.work);F(o.copy_bytes);F(o.peak_bytes);
  F(o.retired_bytes);F(o.retention_ns);F(o.publication_work);F(o.publication_ns);F(o.sink_ns);F(o.retention_error.code);F(o.retention_error.offset);
  F(o.publication_error.code);F(o.publication_error.offset);F(o.sink_error.code);F(o.sink_error.offset);
  U("primary_preserved",p.published&&p.whole_verified);END();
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
bool verify_endpoint(const graph& baseline,const graph& endpoint,uint64_t expected_total,uint64_t expected_ua,
    bool reuse_native,graph& canonical,roles& memory,fitch_metrics& assigned,fitch_validation_metrics& verified,error& err) noexcept {
  uint64_t raw_total{},raw_ua{},total{},ua{};
  if(!native_tree_records(endpoint,raw_total,raw_ua,err)||!observations(baseline,endpoint,memory.verification,err))return false;
  if(reuse_native)
    return (raw_total==expected_total&&raw_ua==expected_ua)||
      fail(err,errc::invalid_graph,raw_total,"native context publication differs from its literal TOTAL/UA");
  tree_fitch final_check;
  if(!final_check.initialize(endpoint,native(memory.verification),err)||
     !final_check.reassign(canonical,native(memory.canonical),algorithm(),assigned,err)||
     !final_check.verify(canonical,native(memory.verification),algorithm(),err,&verified)||
     !observations(baseline,canonical,memory.verification,err)||!native_tree_records(canonical,total,ua,err))return false;
  if(total!=expected_total||ua!=expected_ua||total!=assigned.score||ua!=assigned.ua_score||total!=verified.score||ua!=verified.ua_score||
     raw_total!=total||raw_ua!=ua||canonical.nodes.size()!=endpoint.nodes.size()||canonical.edges.size()!=endpoint.edges.size())
    return fail(err,errc::invalid_graph,0,"context endpoint and independent whole-Fitch totals differ");
  for(uint64_t e=0;e<endpoint.edges.size();++e){const auto& a=endpoint.edges[e];const auto& b=canonical.edges[e];
    if(a.parent!=b.parent||a.child!=b.child||a.clade!=b.clade||memcmp(&a.weight,&b.weight,sizeof(float)))
      return fail(err,errc::invalid_graph,e,"whole-Fitch assignment changed endpoint topology/weight");
  }
  return true;
}
struct batch_outputs {
  uint64_t primary_best{},exploratory_best{none},primary_outputs{},exploratory_outputs{},bytes{},native_publications_reused{};
  bool account(bool primary_output,uint64_t score,uint64_t written,bool reuse_native,error& err) noexcept {
    auto& count=primary_output?primary_outputs:exploratory_outputs;
    auto& best=primary_output?primary_best:exploratory_best;
    if(score<best)best=score;
    return (checked_add(count,1,count)&&checked_add(bytes,written,bytes)&&
      checked_add(native_publications_reused,reuse_native,native_publications_reused))||
      fail(err,errc::overflow,0,"context output accounting overflows");
  }
};
struct outcome_files {
  const graph& baseline;roles& memory;batch_outputs& outputs;const char* prefix;uint64_t ordinal,max_count;
  bool reuse_native{};
  table_file file;uint64_t received{};error failure{};
  bool open(error& err) noexcept {
    if(!file.open(prefix,".outcomes.tsv",err))return false;
    return fputs("index\tprimary\texploratory\ttotal\tactual_ua\tstart\tstep\tseed\torigin\tstop\tcompleted\tcomplete_neighborhood\tsampled_no_gain\tseparation\tcore_publication_work\tcore_publication_ns\tcaller_assignment_ns\tcaller_verification_ns\tbytes\twhole_verified\n",file.stream)>=0||
      fail(err,errc::io,0,"context outcome header failed");
  }
  bool append(uint64_t index,bool primary_output,uint64_t total,uint64_t ua,uint64_t start,uint64_t step,uint64_t seed,
      native_context_event_kind origin,native_context_stop stop,bool completed,bool complete_neighborhood,bool sampled_no_gain,
      uint64_t separation,uint64_t pubwork,uint64_t pubns,const fitch_metrics& assigned,const fitch_validation_metrics& verified,
      uint64_t bytes,error& err) noexcept {
    return fprintf(file.stream,"%llu\t%u\t%u\t%llu\t%llu\t%llu\t%llu\t%llu\t%u\t%u\t%u\t%u\t%u\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t1\n",
      (unsigned long long)index,unsigned(primary_output),unsigned(!primary_output),(unsigned long long)total,(unsigned long long)ua,
      (unsigned long long)start,(unsigned long long)step,(unsigned long long)seed,unsigned(origin),unsigned(stop),unsigned(completed),
      unsigned(complete_neighborhood),unsigned(sampled_no_gain),(unsigned long long)separation,(unsigned long long)pubwork,
      (unsigned long long)pubns,(unsigned long long)assigned.total_ns,(unsigned long long)verified.total_ns,(unsigned long long)bytes)>=0||
      fail(err,errc::io,index,"context outcome row failed");
  }
  bool receive_graph(const graph& graph,const native_context_outcome& outcome,error& err) noexcept {
    if(!outcome.index||outcome.index>=max_count||outcome.index<=received||outcome.score!=outcome.assignment.score||
       outcome.ua_score!=outcome.assignment.ua_score||outcome.score!=outcome.verification.score||outcome.ua_score!=outcome.verification.ua_score)
      return fail(err,errc::invalid_graph,outcome.index,"retained outcome descriptor is not a distinct whole-verified slot");
    ogi_phylo::graph canonical;fitch_metrics assigned{};fitch_validation_metrics verified{};
    // The core calls this sink with its canonical output only after whole
    // assignment and verification. Reuse those bytes synchronously.
    if(!verify_endpoint(baseline,graph,outcome.score,outcome.ua_score,reuse_native,canonical,memory,assigned,verified,err))return false;
    const auto& publication=reuse_native?graph:canonical;
    char suffix[64]{};const auto n=snprintf(suffix,sizeof(suffix),".outcome-%03llu.pb",(unsigned long long)outcome.index);
    if(n<0||size_t(n)>=sizeof(suffix))return fail(err,errc::overflow,outcome.index,"retained outcome suffix too long");
    uint64_t bytes{};
    if(!save(publication,prefix,suffix,memory.writer,err,&bytes)||!outputs.account(false,outcome.score,bytes,reuse_native,err)||
       !append(outcome.index,false,outcome.score,outcome.ua_score,outcome.start,outcome.step,outcome.generator_seed,outcome.origin,
         outcome.stop,outcome.completed,outcome.complete_neighborhood,outcome.sampled_no_gain,outcome.separation,outcome.publication_work,
         outcome.publication_ns,assigned,verified,bytes,err))return false;
    received=outcome.index;
    BEGIN("outcome","verified");U("ordinal",ordinal);F(outcome.index);F(outcome.score);F(outcome.ua_score);F(outcome.start);F(outcome.step);
    F(outcome.generator_seed);F(outcome.origin);F(outcome.stop);F(outcome.completed);F(outcome.complete_neighborhood);F(outcome.sampled_no_gain);
    F(outcome.separation);F(outcome.publication_work);F(outcome.publication_ns);F(outcome.copy_bytes);F(assigned.total_ns);F(verified.total_ns);
    if(reuse_native){U("native_publication_reused",1);U("caller_literal_checks",1);U("caller_observation_checks",1);
      U("caller_assignment_work",assigned.node_site_cells);U("caller_verification_work",verified.node_site_cells);}
    U("primary",0);U("exploratory",1);U("whole_verified",1);U("bytes",bytes);END();return true;
  }
  static bool receive(void* context,const graph& graph,const native_context_outcome& outcome,error& err) noexcept {
    auto& self=*static_cast<outcome_files*>(context);
    if(self.receive_graph(graph,outcome,err))return true;
    self.failure=err;return false;
  }
};
bool run_target(const graph& baseline,const dag_witness_tension_row& selected,uint64_t ordinal,const char* prefix,
    const cli_options& options,roles& memory,uint64_t baseline_total,batch_outputs& outputs,error& err,
    const native_context_boundary* boundary=nullptr,uint64_t carrier=none) noexcept {
  char target_prefix[4096]{};const auto written=snprintf(target_prefix,sizeof(target_prefix),"%s.target-%03llu",prefix,(unsigned long long)ordinal);
  if(written<0||size_t(written)>=sizeof(target_prefix))return fail(err,errc::overflow,ordinal,"context target prefix too long");
  if(!target_leaf_table(baseline,selected.witness_node,target_prefix,memory.query,err))return false;
  auto engine=options.engine;if(engine==native_context_engine::automatic)engine=selected.subtree_leaves<=50?native_context_engine::full:native_context_engine::incremental;
  const bool full=engine==native_context_engine::full;
  native_context_limits limits{};limits.engine=engine;limits.starts=full?options.small_starts:options.large_starts;
  limits.rounds=full?options.full_sweeps:options.inc_phases;limits.seed=options.seed;limits.sampled_targets=options.sample_destinations;
  limits.max_target_leaves=options.selection_set?options.max_leaves:options.auto_max_leaves;limits.max_nodes=max_nodes;limits.max_classes=1000000;
  limits.max_work=options.max_work;limits.max_trials=options.max_trials;limits.max_scan_ns=options.scan_ns;limits.max_publication_work=options.max_work;
  limits.outcomes={.max_count=options.retain,.max_regret=options.retain_regret,.max_bytes=options.retain_bytes,
    .max_work=options.retain_work,.max_publication_work=options.max_work};
  const bool reuse_native=boundary!=nullptr;
  outcome_files outcomes{baseline,memory,outputs,target_prefix,ordinal,options.retain,reuse_native};
  if(!outcomes.open(err))return false;
  limits.outcome_sink=&outcome_files::receive;limits.outcome_context=&outcomes;
  event_table trace;if(!trace.open(target_prefix,err))return false;
  limits.observer=&event_table::receive;limits.observer_context=&trace;
  {BEGIN("context","policy");U("ordinal",ordinal);F(selected.witness_node);F(selected.source_node);F(selected.preorder);F(selected.subtree_leaves);F(selected.tau);
    if(boundary)U("boundary_carrier",carrier);
    F(limits.engine);F(limits.starts);F(limits.rounds);F(limits.seed);F(limits.sampled_targets);F(limits.max_target_leaves);F(limits.max_nodes);F(limits.max_classes);
    F(limits.max_work);F(limits.max_trials);F(limits.max_accepts);F(limits.max_nni_steps);F(limits.max_scan_ns);F(limits.max_publication_work);
    F(limits.outcomes.max_count);F(limits.outcomes.max_regret);F(limits.outcomes.max_bytes);F(limits.outcomes.max_work);F(limits.outcomes.max_publication_work);
    U("fixed_original_witness_exterior",1);U("independent_target_budget",1);U("overlap_permitted",1);U("whole_tree_per_candidate",0);END();}
  graph endpoint,canonical;native_context_report report{};
  const bool okay=boundary?boundary->search(memory.context,memory.query,endpoint,native(memory.output),limits,{},report,err):
    search_native_context(baseline,selected.witness_node,memory.context,memory.query,endpoint,native(memory.output),limits,report,err);
  const bool target_matches=report.target==(boundary?carrier:selected.witness_node);
  if(boundary&&target_matches)report.target=selected.witness_node;
  const auto native_error=err;context_report(ordinal,report);error trace_error{};const bool traced=trace.finish(trace_error);
  if(!start_table(target_prefix,report,err))return false;
  if(!okay){err=native_error;return false;}
  if(!traced){err=trace_error;return false;}
  if(!report.published||!report.whole_verified||report.cancelled||!target_matches||report.target_leaves!=selected.subtree_leaves||
     report.engine!=limits.engine||report.requested_starts!=limits.starts||report.initial_score!=baseline_total||report.initial_score<report.score||
     report.trials>limits.max_trials||report.accepted>limits.max_accepts||report.work>limits.max_work||
     report.publication_work>limits.max_publication_work)
    return fail(err,errc::invalid_graph,ordinal,"context published result differs from declared target/caps");
  if(reuse_native&&(report.score!=report.assignment.score||report.ua_score!=report.assignment.ua_score||
     report.score!=report.verification.score||report.ua_score!=report.verification.ua_score))
    return fail(err,errc::invalid_graph,ordinal,"native context publication and whole-Fitch verification differ");
  fitch_metrics assigned{};fitch_validation_metrics verified{};
  if(!verify_endpoint(baseline,endpoint,report.score,report.ua_score,reuse_native,canonical,memory,assigned,verified,err))return false;
  const auto& publication=reuse_native?endpoint:canonical;
  uint64_t bytes{};if(!save(publication,target_prefix,".endpoint.pb",memory.writer,err,&bytes)||
    !outputs.account(true,report.score,bytes,reuse_native,err))return false;
  {BEGIN("endpoint","verified");U("ordinal",ordinal);U("target",selected.witness_node);U("total",report.score);U("actual_ua",report.ua_score);U("verified",1);
    U("nodes",publication.nodes.size());U("edges",publication.edges.size());F(assigned.total_ns);F(verified.total_ns);U("best_total",outputs.primary_best);
    if(reuse_native){U("native_publication_reused",1);U("caller_literal_checks",1);U("caller_observation_checks",1);
      U("caller_assignment_work",assigned.node_site_cells);U("caller_verification_work",verified.node_site_cells);}
    U("primary",1);U("exploratory",0);U("bytes",bytes);
    U("global_optimum_claim",0);U("composed_gain_claim",0);END();}
  if(!outcomes.append(0,true,report.score,report.ua_score,none,none,none,native_context_event_kind::finished,report.stop,report.completed,false,false,
       0,report.publication_work,report.publication_ns,assigned,verified,bytes,err)||!outcomes.file.finish(err))return false;
  if(outcomes.failure.code!=errc::none){err=outcomes.failure;return false;}
  return true;
}
bool target_retired(roles& memory,size_t ordinal,error& err) noexcept {
  if(memory.context.current()||memory.query.current()||memory.output.current()||memory.canonical.current()||memory.verification.current())
    return fail(err,errc::invalid_graph,ordinal,"context target operation did not retire its private roles");
  return (output_ok&&fflush(stdout)==0)||fail(err,errc::io,ordinal,"context target report flush failed");
}
bool run_geometry_targets(const graph& baseline,const buffer<uint64_t>& fresh_to_raw,
    const buffer<dag_witness_tension_row>& rows,const buffer<uint64_t>& selected,const char* prefix,
    const cli_options& options,roles& memory,uint64_t total,batch_outputs& outputs,
    native_context_detail::checked_context_session& checked,error& err) noexcept {
  if(selected.empty())return true;
  const bool shared_ready=checked.prepare_shared(err);
  {const auto& p=checked.receipt().observations;
    BEGIN("context_shared","actual");F(p.attempted);F(p.prepared);F(p.cancelled);F(p.nodes);F(p.leaves);F(p.columns);F(p.classes);
    F(p.work);F(p.observation_work);F(p.join_work);F(p.index_work);F(p.prepare_ns);END();}
  if(!shared_ready)return false;
  const auto* shared=checked.shared();
  const auto* original=checked.original();
  if(!shared||!original||!shared->is_for(*original))
    return fail(err,errc::invalid_graph,0,"geometry context needs the checked original witness");
  const native_context_boundary_limits limits{.max_nodes=max_nodes,
    .max_target_leaves=options.selection_set?options.max_leaves:options.auto_max_leaves,
    .max_classes=1000000,.max_work=options.max_work};
  constexpr size_t batch_capacity=8;
  for(size_t first=0;first<selected.size();first+=batch_capacity){
    const auto remaining=selected.size()-first;
    const auto count=remaining<batch_capacity?remaining:batch_capacity;
    {
      // The exact chart has retired. Its provider now owns only this batch;
      // the checked observations and each local search use distinct roles.
      native_context_boundary boundaries[batch_capacity];
      native_context_boundary* views[batch_capacity]{};
      native_context_boundary_report carriers_prepared[batch_capacity]{};
      uint64_t carriers[batch_capacity]{};
      for(size_t i=0;i<count;++i){
        const auto id=rows[size_t(selected[first+i])].witness_node;
        if(id>=fresh_to_raw.size()||fresh_to_raw[size_t(id)]>=original->nodes.size())
          return fail(err,errc::invalid_graph,id,"geometry target has no checked original witness carrier");
        carriers[i]=fresh_to_raw[size_t(id)];views[i]=&boundaries[i];
      }
      native_context_boundary_batch_report p{};
      const bool ready=native_context_detail::checked_context_access::initialize_batch(*shared,carriers,views,count,
        memory.chart,memory.scratch,limits,native_context_preparation_mode::active,{},carriers_prepared,p,err);
      {BEGIN("context_batch","actual");U("first_ordinal",first);U("work_cap",limits.max_work);U("active_requested",1);
        F(p.requested);F(p.prepared);F(p.attempted);F(p.completed);F(p.cancelled);F(p.work);F(p.admission_work);F(p.classification_work);
        F(p.shared_dp_work);F(p.processed_classes);F(p.original_classes);F(p.original_sites);F(p.active_classes);F(p.active_sites);
        F(p.inactive_classes);F(p.inactive_sites);F(p.inactive_total);F(p.active_statistics_available);F(p.projected);F(p.full_fallback);F(p.prepare_ns);END();}
      if(!ready)return false;
      if(!p.completed||p.prepared!=count||(!p.projected&&!p.full_fallback))
        return fail(err,errc::invalid_graph,first,"geometry batch lacks completed projection or full fallback");
      if(!output_ok||fflush(stdout))return fail(err,errc::io,first,"context batch report flush failed");
      for(size_t i=0;i<count;++i){
        const auto ordinal=first+i;
        const auto& row=rows[size_t(selected[ordinal])];
        const auto& prepared=carriers_prepared[i];
        if(!prepared.prepared||prepared.target!=carriers[i]||prepared.target_leaves!=row.subtree_leaves||prepared.identity_total!=total)
          return fail(err,errc::invalid_graph,ordinal,"geometry boundary differs from the checked witness target");
        if(!run_target(baseline,row,ordinal,prefix,options,memory,total,outputs,err,&boundaries[i],carriers[i])||
           !target_retired(memory,ordinal,err))return false;
      }
    }
    if(memory.chart.current())return fail(err,errc::invalid_graph,first,"geometry context batch did not retire");
  }
  return true;
}
bool load_graph(const char* input,memory_budget& memory,graph& result,const char* label,error& err) noexcept {
  input_source file;const input_limits limits{.max_input_bytes=uint64_t{8}<<30,.max_spool_bytes=uint64_t{8}<<30};
  if(!file.open(input,limits,memory,err)||!load_native(file.view(),native(memory),result,err)||
     !finalize_graph(result,native(memory),err))return false;
  BEGIN("input",label);F(file.metrics().source_bytes);F(file.metrics().mapped_bytes);
  U("nodes",result.nodes.size());U("edges",result.edges.size());END();return true;
}
bool map_pinned_witness(const graph& source,const graph& witness,uint64_t work_limit,roles& memory,
    buffer<uint64_t>& raw_to_source,error& err) noexcept {
  native_grammar_literal_preparation prepared;
  const native_grammar_literal_limits limits{.max_source_nodes=max_nodes,.max_source_edges=max_edges,
    .max_literal_nodes=max_nodes,.max_literal_edges=max_edges,.max_work=work_limit};
  native_grammar_literal_preparation_report preparation{};
  native_grammar_literal_witness_map map{memory.maps};native_grammar_literal_witness_report receipt{};
  if(!prepared.initialize(source,memory.context,memory.query,limits,preparation,err)||
     !prepared.capture_witness(source,witness,map,memory.query,receipt,err,{},work_limit))return false;
  if(!receipt.completed||!receipt.member||!receipt.maps_ready||!receipt.observations_verified||!map.usable()||
     map.node_count()!=witness.nodes.size())
    return fail(err,errc::invalid_graph,0,"supplied TREE is not a coherent member of the exact Source");
  if(!raw_to_source.resize(map.node_count(),err))return false;
  for(size_t i=0;i<map.node_count();++i)raw_to_source[i]=map.nodes()[i];
  BEGIN("embedding","verified");U("verified",1);U("pinned_witness",1);
  U("preparation_work",preparation.work);U("mapping_work",receipt.work);F(receipt.total_ns);END();return true;
}
bool execute(const char* input,const char* prefix,const cli_options& options,roles& memory,error& err) noexcept {
  graph source,raw,reassigned;buffer<uint64_t> raw_to_source{memory.raw},fresh_to_raw{memory.maps},fresh_to_source{memory.maps};
  native_context_detail::checked_context_session checked_context;
  if(!load_graph(input,memory.source,source,"actual",err))return false;
  dag_fitch_chart chart;dag_fitch_chart_metrics charted{};
  const dag_fitch_chart_limits chart_limits{.max_work=options.max_work,.max_combinations=1000000,.max_states=1000000,.max_patterns=1000000,.max_nodes=max_nodes,.max_edges=max_edges};
  {BEGIN("chart","policy");F(chart_limits.max_work);F(chart_limits.max_combinations);F(chart_limits.max_states);F(chart_limits.max_patterns);F(chart_limits.max_nodes);F(chart_limits.max_edges);END();}
  {BEGIN("basis","policy");U("seed_only",options.seed_basis);U("exact",!options.seed_basis);U("price_only",options.price_only);END();}
  const auto preparation_begin=clock_ns();
  const bool initialized=chart.initialize(source,source,memory.chart,memory.scratch,chart_limits,charted,err);
  price_report(charted,clock_ns()-preparation_begin);
  if(!initialized){chart_report(charted);return false;}
  if(!charted.initialized){chart_report(charted);return fail(err,errc::resource_limit,0,"native chart initialization did not complete");}
  if(options.price_only){
    chart_report(charted);
    BEGIN("batch","result");U("completed",1);U("price_only",1);U("chart_solve_requested",0);U("tension_requested",0);U("search_requested",0);
    U("family_optimum_available",0);U("frontier_prediction_available",0);END();return true;
  }
  const auto basis_begin=clock_ns();
  const bool basis=options.seed_basis?chart.seed_witness(memory.scratch,charted,err):chart.solve(memory.scratch,charted,err);
  {BEGIN("basis","actual");U("seed_only",options.seed_basis);U("succeeded",basis);U("wall_ns",clock_ns()-basis_begin);
    U("family_optimum_available",charted.completed&&charted.optimal);U("whole_witness_upper_bound_available",charted.witness_available);END();}
  chart_report(charted);
  if(!basis)return false;
  if(!charted.pattern_descriptors_ready||!chart.is_pattern_basis_for(source,source)||!charted.witness_available||
     (!options.seed_basis&&(!charted.completed||!charted.optimal||!charted.relaxation_complete)))
    return fail(err,errc::resource_limit,0,"requested chart basis did not produce its declared coherent witness scope");
  if(options.witness){
    if(!load_graph(options.witness,memory.raw,raw,"pinned_witness",err)||
       !map_pinned_witness(source,raw,options.max_work,memory,raw_to_source,err))return false;
  }else{
    dag_fitch_chart_witness_metrics emitted{};
    if(!chart.materialize_source_witness(raw,native(memory.raw),memory.scratch,emitted,err,&raw_to_source))return false;
    {BEGIN("chart","emission");F(emitted.completed);F(emitted.nodes);F(emitted.edges);F(emitted.work);F(emitted.validation_ns);END();}
    tree_sampler sampler;sampling_validation_metrics checked{};
    if(!sampler.initialize(source,native(memory.scratch),err)||!sampler.verify(raw,native(memory.scratch),err,&checked))return false;
    BEGIN("embedding","verified");U("verified",1);F(checked.total_ns);END();}
  tree_fitch assignment;fitch_metrics assigned{};fitch_validation_metrics verified{};
  if(options.geometry_plan){
    const native_context_witness_limits limits{.max_nodes=max_nodes,.max_classes=1000000,.max_work=options.max_work};
    if(!checked_context.initialize_baseline(raw,native(memory.baseline),native(memory.scratch),algorithm(),memory.tension,limits,err))return false;
    assigned=checked_context.receipt().assignment;verified=checked_context.receipt().verification;
  }else if(!assignment.initialize(raw,native(memory.scratch),err)||
     !assignment.reassign(reassigned,native(memory.baseline),algorithm(),assigned,err)||
     !assignment.verify(reassigned,native(memory.verification),algorithm(),err,&verified))return false;
  const auto& baseline=options.geometry_plan?*checked_context.canonical():reassigned;
  uint64_t total{},ua{},map_work{};
  if(!native_tree_records(baseline,total,ua,err)||total!=assigned.score||ua!=assigned.ua_score||total!=verified.score||ua!=verified.ua_score||total!=charted.best_score)
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"chart witness and fresh whole-Fitch scores differ");
  if(options.witness){
    uint64_t raw_total{},raw_ua{};
    if(!native_tree_records(raw,raw_total,raw_ua,err)||raw_total!=total)
      return err.code!=errc::none?false:fail(err,errc::invalid_graph,raw_total,"supplied TREE does not attain the exact total");
  }
  if(!observations(source,baseline,memory.verification,err)||
     !compose_native_witness_map(raw,baseline,raw_to_source,memory.maps,fresh_to_raw,fresh_to_source,map_work_cap,map_work,err))return false;
  {BEGIN("baseline","verified");U("total",total);U("actual_ua",ua);U("nodes",baseline.nodes.size());U("edges",baseline.edges.size());
    U("explicit_node_map_proven",1);U("pinned_witness",options.witness!=nullptr);U("map_work",map_work);U("map_work_cap",map_work_cap);
    F(assigned.total_ns);F(verified.total_ns);END();}
  buffer<dag_witness_tension_row> rows{memory.tension};
  if(options.geometry_plan){
    BEGIN("tension","skipped");U("geometry_plan",1);U("attempted",0);U("tau_available",0);END();
  }else{
    dag_witness_tension_metrics tension{};
    const dag_witness_tension_limits tension_limits{.max_work=options.max_work,.max_source_nodes=max_nodes,.max_source_edges=max_edges,
      .max_witness_nodes=max_nodes,.max_patterns=1000000,.max_rows=max_nodes};
    if(!compute_dag_witness_tension(chart,source,source,baseline,fresh_to_source.data(),fresh_to_source.size(),total,
         memory.query,tension_limits,rows,tension,err)){
      tension_report(tension);return false;
    }
    tension_report(tension);
    if(!tension.completed||!tension.telescoping_verified||!tension.witness_total_verified||tension.final_clamped_total!=total||
       (charted.relaxation_complete&&tension.initial_lower_bound!=charted.relaxed_lower_bound)||
       tension.initial_lower_bound>total||tension.tau_sum!=total-tension.initial_lower_bound)
      return fail(err,errc::invalid_graph,0,"native tension does not close the checked chart witness gap");
  }
  if(!chart.inspect(charted,err))return false;
  chart_report(charted);
  chart.reset();
  if(!map_table(prefix,fresh_to_raw,fresh_to_source,err)||(!options.geometry_plan&&!tension_table(prefix,rows,err))||
     !save(baseline,prefix,".baseline.pb",memory.writer,err))return false;
  buffer<uint64_t> ranked{memory.maps},selected{memory.maps};buffer<context_target> planned{memory.maps};
  if(options.geometry_plan){
    uint64_t work{};
    const bool okay=geometry_targets(baseline,fresh_to_source,options,memory.query,rows,selected,planned,work,err);
    {BEGIN("geometry","actual");U("completed",okay);F(work);U("work_cap",options.plan_work);U("witness_nodes",baseline.nodes.size());
      U("selected",selected.size());U("tau_available",0);END();}
    if(!okay)return false;
  }
  else if(options.selection_set){if(!rank_targets(rows,options,ranked,selected,err))return false;}
  else {
    const context_target_limits plan_limits{.min_leaves=options.auto_min_leaves,.max_leaves=options.auto_max_leaves,
      .max_hot_carriers=options.auto_hot_carriers,.max_targets=options.auto_targets,.coverage_targets=options.auto_coverage_targets,
      .max_witness_nodes=max_nodes,.max_work=options.plan_work};
    {BEGIN("planner","policy");F(plan_limits.min_leaves);F(plan_limits.max_leaves);F(plan_limits.max_hot_carriers);F(plan_limits.max_targets);
      F(plan_limits.coverage_targets);F(plan_limits.max_witness_nodes);F(plan_limits.max_work);END();}
    context_target_report plan{};
    const bool okay=plan_context_targets(baseline,rows.data(),rows.size(),memory.query,plan_limits,planned,plan,err);
    planner_report(plan);if(!okay)return false;
    if(!plan.completed||plan.selected!=planned.size())return fail(err,errc::resource_limit,0,"automatic context plan did not complete");
    for(const auto& target:planned){
      if(target.tension_row>=rows.size()||rows[size_t(target.tension_row)].witness_node!=target.witness_node)
        return fail(err,errc::invalid_graph,target.tension_row,"automatic context plan names a different tension generation");
      if(!selected.push(target.tension_row,err))return false;
    }
  }
  if(!selection_table(prefix,rows,ranked,selected,planned,options.geometry_plan,err))return false;
  {BEGIN("selection","policy");F(options.top);F(options.rank);F(options.target);F(options.min_leaves);F(options.max_leaves);F(options.tension_only);
    U("automatic",!options.selection_set);U("eligible_positive_tau",ranked.size());U("selected",selected.size());U("rank_by_tau",options.selection_set&&options.target==none);
    if(options.geometry_plan){U("geometry_plan",1);U("tau_available",0);}
    U("overlap_permitted",1);U("disjoint_filter",0);END();}
  if(!output_ok||fflush(stdout))return fail(err,errc::io,0,"context preparation report flush failed");
  batch_outputs outputs{.primary_best=total};
  if(!options.tension_only){
    if(options.geometry_plan){
      if(!run_geometry_targets(baseline,fresh_to_raw,rows,selected,prefix,options,memory,total,outputs,checked_context,err))return false;
    }else for(size_t i=0;i<selected.size();++i){
      if(!run_target(baseline,rows[size_t(selected[i])],i,prefix,options,memory,total,outputs,err)||
         !target_retired(memory,i,err))return false;
    }
  }
  {BEGIN("batch","result");U("completed",1);U("tension_only",options.tension_only);U("selected",selected.size());U("baseline_total",total);U("baseline_actual_ua",ua);
    U("best_total",outputs.primary_best);U("strict_improvement",outputs.primary_best<total);U("primary_context_gain",total-outputs.primary_best);
    U("exploratory_best_available",outputs.exploratory_outputs!=0);U("exploratory_best_total",outputs.exploratory_best);
    U("primary_outputs",outputs.primary_outputs);U("exploratory_outputs",outputs.exploratory_outputs);
    if(options.geometry_plan)F(outputs.native_publications_reused);
    U("published_bytes",outputs.bytes);U("seed_basis",options.seed_basis);U("baseline_is_exact_family_optimum",charted.completed&&charted.optimal);
    U("contexts_share_fixed_witness",1);U("merged_family_solved",0);U("additional_chart_gain_available",0);U("global_optimum_claim",0);END();}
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
    F(options.role_bytes);F(options.aggregate_bytes);U("reserved_role_limits",13*options.role_bytes);U("reserved_retention_limit",options.retain_bytes);
    U("reserved_total_limits",13*options.role_bytes+options.retain_bytes);U("output_ok",output_ok);END();}
  if(fflush(stdout)||!output_ok){fputs("larch3-context-search: report output failed; created prefix files may remain\n",stderr);return 1;}
  if(!okay||!retired){fprintf(stderr,"larch3-context-search: code=%u offset=%llu message=%s retired=%u\n",unsigned(err.code),
      (unsigned long long)err.offset,err.message,unsigned(retired));return 1;}
  return 0;
}
