#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/anchored_retained_session.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/save_native.hpp>
#include "larch3_science_fixture.hpp"
#include <errno.h>
#include <sys/stat.h>

using namespace ogi_phylo;
namespace {
struct configuration {
  const char* input{}; const char* prefix{};
  storage_backend storage{storage_backend::chain}; uint32_t workers{1};
  uint64_t sample_seed{1979}, sample_id{12}, search_seed{2718}, roots[4]{};
  bool prepare{}, roots_given{};
};
bool number(const char* value,uint64_t& n) {
  if(!value||!*value)return false;n=0;
  for(;*value;++value){if(*value<'0'||*value>'9'||n>(__UINT64_MAX__-uint64_t(*value-'0'))/10)return false;n=n*10+uint64_t(*value-'0');}return true;
}
bool roots(const char* value,uint64_t* result) {
  for(unsigned i=0;i<4;++i){uint64_t n{};unsigned digits{};
    while(*value&&*value!=','){if(*value<'0'||*value>'9'||n>(__UINT64_MAX__-uint64_t(*value-'0'))/10)return false;n=n*10+uint64_t(*value++-'0');++digits;}
    if(!digits||!n)return false;result[i]=n;if(i<3){if(*value++!=',')return false;}else if(*value)return false;
  }return true;
}
bool parse(int argc,char** argv,configuration& c) {
  for(int i=1;i<argc;++i){const auto* key=argv[i];
    if(!strcmp(key,"--prepare-roots")){c.prepare=true;continue;}
    if(i+1==argc)return false;const auto* value=argv[++i];uint64_t n{};
    if(!strcmp(key,"--input")){if(c.input)return false;c.input=value;}
    else if(!strcmp(key,"--export-prefix")){if(c.prefix||!*value)return false;c.prefix=value;}
    else if(!strcmp(key,"--storage")){if(!strcmp(value,"chain"))c.storage=storage_backend::chain;else if(!strcmp(value,"cdra"))c.storage=storage_backend::cdra;else return false;}
    else if(!strcmp(key,"--roots")){if(c.roots_given||!roots(value,c.roots))return false;c.roots_given=true;}
    else if(!number(value,n))return false;
    else if(!strcmp(key,"--workers")){if(n!=1&&n!=4)return false;c.workers=uint32_t(n);}
    else if(!strcmp(key,"--sample-seed"))c.sample_seed=n;
    else if(!strcmp(key,"--sample-id"))c.sample_id=n;
    else if(!strcmp(key,"--spr-seed"))c.search_seed=n;
    else return false;
  }return c.input&&!(c.prepare&&c.roots_given)&&(c.prepare||c.roots_given)&&(c.prepare||c.prefix);
}
void integer(const char* key,uint64_t value){printf("%s\t%llu\n",key,(unsigned long long)value);}
void seconds(const char* key,uint64_t ns){printf("%s_seconds\t%.9f\n",key,double(ns)/1e9);}
void value(const char* key,const char* text){printf("%s\t%s\n",key,text);}
byte_view text(const char* source){return {reinterpret_cast<const uint8_t*>(source),strlen(source),0};}
bool command(larch3::command_frontend& f,larch3::workspace& w,uint32_t workers,const char* source,error& err) {
  larch3::dispatch_result result{};
  if(!f.begin(text(source),err)||f.refine(workers,err)!=larch3::parse_status::ready||!f.dispatch(w,nullptr,result,err))return false;
  if(result.committed_commands!=1)return fail(err,errc::invalid_graph,0,"scientific command did not commit exactly once");
  if(!f.dispatch(w,nullptr,result,err)||result.committed_commands!=1)return fail(err,errc::invalid_graph,0,"scientific command replay changed its prefix");
  return true;
}
bool quote(const char* path,char* destination,size_t capacity,error& err) {
  size_t at{};for(;*path;++path){const auto c=*path;if(c=='"'||c=='\\'){if(at+2>=capacity)return fail(err,errc::resource_limit,0,"command path too long");destination[at++]='\\';}
    if(c=='\n'||c=='\r'||at+1>=capacity)return fail(err,errc::unsupported,0,"unsupported or overlong command path");destination[at++]=c;}
  destination[at]=0;return true;
}
bool path(char* result,size_t size,const char* prefix,const char* suffix,error& err) {
  const auto n=snprintf(result,size,"%s.%s",prefix,suffix);return (n>=0&&size_t(n)<size)||fail(err,errc::resource_limit,0,"scientific export path too long");
}
bool equal_files(const char* first,const char* second,error& err) {
  auto* a=fopen(first,"rb");auto* b=fopen(second,"rb");bool same=a&&b;uint8_t x[65536]{},y[65536]{};
  while(same){const auto n=fread(x,1,sizeof(x),a),m=fread(y,1,sizeof(y),b);if(n!=m||memcmp(x,y,n)){same=false;break;}if(n<sizeof(x)){same=!ferror(a)&&!ferror(b);break;}}
  if(a&&fclose(a))same=false;if(b&&fclose(b))same=false;return same||fail(err,errc::invalid_graph,0,"exact scientific export bytes differ");
}
// Field-wise, streaming source observation. Unlike save_native this includes
// labels/aliases/annotations/source IDs, adjacency and every sparse genome.
// It contains no pointer, padding, timing or allocator-private genome ID.
bool source_state(const graph& g,const char* name,error& err,bool compare=false) {
  FILE* out=fopen(name,compare?"rb":"wx");if(!out)return fail(err,errc::io,0,"cannot open exclusive source observation");bool okay=true;
  auto n=[&](uint64_t v){uint8_t bytes[8]{},actual[8]{};for(unsigned i=0;i<8;++i)bytes[i]=uint8_t(v>>(i*8));if(okay)okay=compare?(fread(actual,1,8,out)==8&&!memcmp(bytes,actual,8)):fwrite(bytes,1,8,out)==8;};
  auto ref=[&](text_ref r){n(r.offset);n(r.size);};
  n(0x314554415453334cULL);n(g.root);n(uint64_t(g.format));n(g.finalized);ref(g.reference_id);ref(g.reference_sequence);ref(g.newick);
  n(g.nodes.size());n(g.edges.size());n(g.mutations.size());n(g.alleles.size());n(g.strings.size());n(g.samples.size());n(g.annotations.size());
  for(uint64_t i=0;i<g.nodes.size();++i){const auto& x=g.nodes[i];n(uint64_t(x.source_id));n(uint64_t(x.kind));ref(x.label);ref(x.compat_sample);n(x.compat_sample_present);
    n(x.samples_begin);n(x.sample_count);n(x.annotations_begin);n(x.annotation_count);n(x.outgoing_begin);n(x.outgoing_count);n(x.incoming_begin);n(x.incoming_count);
    n(x.genome.count);auto cursor=g.genome_storage.begin(x.genome);genome_entry entry{};uint64_t count{};
    while(g.genome_storage.next(cursor,entry)){n(uint64_t(int64_t(entry.position)));n(uint64_t(int64_t(entry.base)));++count;}
    if(count!=x.genome.count)okay=false;
  }
  for(uint64_t i=0;i<g.edges.size();++i){const auto& x=g.edges[i];uint32_t bits{};memcpy(&bits,&x.weight,4);n(uint64_t(x.source_id));n(x.parent);n(x.child);n(x.clade);n(x.mutation_begin);n(x.mutation_count);n(bits);}
  for(uint64_t i=0;i<g.mutations.size();++i){const auto& x=g.mutations[i];n(uint64_t(int64_t(x.position)));n(uint64_t(int64_t(x.parent)));n(uint64_t(int64_t(x.reference)));n(x.has_reference);n(x.alleles_begin);n(x.allele_count);ref(x.chromosome);}
  for(uint64_t i=0;i<g.alleles.size();++i)n(uint64_t(int64_t(g.alleles[i])));
  for(uint64_t i=0;i<g.strings.size();++i)if(okay)okay=compare?fgetc(out)==g.strings[i]:fputc(g.strings[i],out)!=EOF;
  for(uint64_t i=0;i<g.samples.size();++i)ref(g.samples[i]);for(uint64_t i=0;i<g.annotations.size();++i)ref(g.annotations[i]);
  n(g.outgoing.size());for(uint64_t i=0;i<g.outgoing.size();++i)n(g.outgoing[i]);
  n(g.incoming.size());for(uint64_t i=0;i<g.incoming.size();++i)n(g.incoming[i]);
  n(g.topological.size());for(uint64_t i=0;i<g.topological.size();++i)n(g.topological[i]);
  if(compare&&(fgetc(out)!=EOF||ferror(out)))okay=false;
  if(fclose(out))okay=false;return okay||fail(err,compare?errc::invalid_graph:errc::io,0,"exact normalized source observation differs or failed");
}
bool same_working(const working_tree& a,const working_tree& b) {
  if(a.node_slots()!=b.node_slots()||a.edge_slots()!=b.edge_slots()||a.live_node_count()!=b.live_node_count()||a.live_edge_count()!=b.live_edge_count()||a.trial_pending()||b.trial_pending())return false;
  for(uint64_t i=0;i<a.node_slots();++i){const auto& x=a.node_at(i);const auto& y=b.node_at(i);
    if(x.source_node!=y.source_node||x.parent_edge!=y.parent_edge||x.first_child!=y.first_child||x.last_child!=y.last_child||x.child_count!=y.child_count||x.kind!=y.kind||x.active!=y.active)return false;
    auto ac=a.source()->genome_storage.begin(x.genome),bc=b.source()->genome_storage.begin(y.genome);
    for(;;){genome_entry ae{},be{};const auto ah=a.source()->genome_storage.next(ac,ae),bh=b.source()->genome_storage.next(bc,be);
      if(ah!=bh)return false;if(!ah)break;if(ae.position!=be.position||ae.base!=be.base)return false;}}
  for(uint64_t i=0;i<a.edge_slots();++i){const auto& x=a.edge_at(i);const auto& y=b.edge_at(i);
    if(x.parent!=y.parent||x.child!=y.child||x.previous!=y.previous||x.next!=y.next||x.active!=y.active||larch3_test::float_bits(x.weight)!=larch3_test::float_bits(y.weight))return false;}
  return true;
}
bool same_boundary(const anchored_retained_session& a,const anchored_retained_session& b,bool publication) {
  if(!larch3_test::same_session(a,b))return false;
  for(unsigned i=0;i<4;++i){if(!a.working(i)||!b.working(i)||!same_working(*a.working(i),*b.working(i)))return false;
    if(publication&&(!larch3_test::same_graph(*a.projection(i),*b.projection(i))||!larch3_test::same_graph(*a.output(i),*b.output(i))))return false;}
  return true;
}
bool save(const graph& g,const configuration& c,const char* suffix,memory_budget& memory,error& err) {
  char name[8192]{};return path(name,sizeof(name),c.prefix,suffix,err)&&save_native(g,name,memory,err);
}
bool saved_equal(const configuration& c,const char* a,const char* b,error& err) {
  char x[8192]{},y[8192]{};return path(x,sizeof(x),c.prefix,a,err)&&path(y,sizeof(y),c.prefix,b,err)&&equal_files(x,y,err);
}
bool root_geometry(const graph& sample,uint64_t* roots,bool choose,memory_budget& memory,const larch3::workspace_options& options,error& err) {
  anchored_source atlas{};load_options lo{.memory=&memory,.storage=options.storage,.workers=options.workers};
  if(!atlas.initialize(sample,1,lo,err))return false;
  if(choose){size_t found{};for(uint64_t n=0;n<sample.nodes.size()&&found<4;++n)
    if(n!=sample.root&&atlas.subtree_leaves(n)>=32&&atlas.subtree_leaves(n)<=2048&&atlas.subtree_nodes(n)+1<=4096)roots[found++]=n;
    if(found!=4)return fail(err,errc::unsupported,found,"fewer than four eligible sampled-runtime clades");}
  uint64_t begin[4]{},end[4]{},unique_roots{};
  for(unsigned i=0;i<4;++i){anchor_handle a{};if(!atlas.prepare_anchor(roots[i],a,err))return false;begin[i]=a.preorder_begin();end[i]=a.preorder_end();
    if(atlas.subtree_nodes(roots[i])+1>options.max_search_nodes||atlas.subtree_leaves(roots[i])>options.max_search_leaves||atlas.subtree_leaves(roots[i])<4)
      return fail(err,errc::unsupported,roots[i],"prepared sampled root violates local useful-search bounds");
    bool unique=true;for(unsigned k=0;k<i;++k)unique=unique&&roots[k]!=roots[i];unique_roots+=unique;
    char key[96]{};snprintf(key,sizeof(key),"root_%u_nodes",i);integer(key,atlas.subtree_nodes(roots[i])+1);
    snprintf(key,sizeof(key),"root_%u_leaves",i);integer(key,atlas.subtree_leaves(roots[i]));
    snprintf(key,sizeof(key),"root_%u_preorder_begin",i);integer(key,begin[i]);snprintf(key,sizeof(key),"root_%u_preorder_end",i);integer(key,end[i]);
  }
  uint64_t covered{},leaves{};for(uint64_t rank=0;rank<sample.nodes.size();++rank){const auto node=atlas.preorder_node(rank);if(node>=sample.nodes.size())break;
    if(sample.nodes[node].kind==node_kind::leaf){++leaves;bool inside{};for(unsigned i=0;i<4;++i)inside=inside||(rank>=begin[i]&&rank<end[i]);covered+=inside;}}
  integer("unique_roots",unique_roots);integer("unique_covered_leaves",covered);integer("sampled_leaves",leaves);
  printf("roots\t%llu,%llu,%llu,%llu\n",(unsigned long long)roots[0],(unsigned long long)roots[1],(unsigned long long)roots[2],(unsigned long long)roots[3]);return true;
}
bool journal(const anchored_retained_session& session,const configuration& c,error& err) {
  char name[8192]{};if(!path(name,sizeof(name),c.prefix,"trials.tsv",err))return false;FILE* out=fopen(name,"wx");if(!out)return fail(err,errc::io,0,"cannot exclusively create science journal");
  bool okay=fprintf(out,"wave\tid\ttrial\tstate_before\tstate_after\tattempts\tinvalid\tincumbent\tincumbent_ua\tcandidate\tcandidate_ua\taccepted\tsrc\tdst\told_parent\told_destination_parent\tnew_parent\tbridge_child\tsuppressed\tremoved_count\tnew_count\tremoved0\tremoved1\tremoved2\tremoved3\tnew0\tnew1\tnew2\tnew3\tnode_slots\tedge_slots\tcandidate_nodes\tcandidate_edges\tretained_nodes\tretained_edges\n")>=0;
  size_t jobs{},count{};const auto* records=session.job_journal(jobs);const auto* trials=session.trials(count);
  for(size_t j=0;j<jobs;++j)for(uint64_t i=0;i<records[j].completed_trials;++i){const auto& t=trials[records[j].trial_begin+i];const auto& m=t.move;
    const uint64_t values[]{records[j].wave,records[j].trajectory_id,i,t.state_before,t.state_after,t.attempts,t.invalid_proposals,t.incumbent_score,t.incumbent_ua_score,t.candidate_score,t.candidate_ua_score,uint64_t(t.accepted),m.src,m.dst,m.old_parent,m.old_destination_parent,m.new_parent,m.bridge_child,uint64_t(m.suppressed),m.removed_count,m.new_count,m.removed_edges[0],m.removed_edges[1],m.removed_edges[2],m.removed_edges[3],m.new_edges[0],m.new_edges[1],m.new_edges[2],m.new_edges[3],t.node_slots,t.edge_slots,t.candidate_nodes,t.candidate_edges,t.retained_nodes,t.retained_edges};
    for(size_t k=0;k<sizeof(values)/sizeof(values[0]);++k)if(fprintf(out,k?"\t%llu":"%llu",(unsigned long long)values[k])<0)okay=false;if(fputc('\n',out)==EOF)okay=false;
  }if(fclose(out))okay=false;
  if(!okay)return fail(err,errc::io,0,"science trial journal write failed");
  if(!path(name,sizeof(name),c.prefix,"jobs.tsv",err))return false;out=fopen(name,"wx");if(!out)return fail(err,errc::io,0,"cannot exclusively create job journal");
  okay=fprintf(out,"wave\tid\troot\tinitial_rng\tfinal_rng\toriginal_score\tprior_score\tprior_ua\tinitial_score\tinitial_ua\tfinal_score\tfinal_ua\ttrials\tqueries\taccepted\tties\tworse\texhausted\tpublication_requested\tpublication_phase\tcommitted\n")>=0;
  for(size_t j=0;j<jobs;++j){const auto& x=records[j];const uint64_t fields[]{x.wave,x.trajectory_id,x.source_node,x.initial_rng_state,x.final_rng_state,x.original_score,x.prior_score,x.prior_ua_score,x.initial.score,x.initial.ua_score,x.final_score,x.final_ua_score,x.completed_trials,x.query_count,x.accepted,x.ties,x.worse,x.exhausted,uint64_t(x.publication_requested),uint64_t(x.publication_phase),uint64_t(x.committed)};
    for(size_t k=0;k<sizeof(fields)/sizeof(fields[0]);++k)if(fprintf(out,k?"\t%llu":"%llu",(unsigned long long)fields[k])<0)okay=false;if(fputc('\n',out)==EOF)okay=false;}
  if(fclose(out))okay=false;return okay||fail(err,errc::io,0,"science job journal write failed");
}
int run(configuration c) {
  error err{};auto failed=[&]{fprintf(stderr,"larch3_science: %s (code %u, offset %llu)\n",err.message,unsigned(err.code),(unsigned long long)err.offset);return 1;};
  const auto started=clock_ns();memory_budget main_memory{uint64_t{4}<<30},direct_sample_memory{uint64_t{4}<<30},direct_controller{uint64_t{128}<<20},direct_output_memory{uint64_t{2}<<30},proof_memory{uint64_t{256}<<20};
  larch3::workspace_options options{.storage=c.storage,.workers=c.workers};
  larch3::workspace w{main_memory,options};larch3::command_frontend frontend{main_memory};char source[16384]{},quoted[8192]{};
  if(!quote(c.input,quoted,sizeof(quoted),err))return failed();snprintf(source,sizeof(source),"load(source, \"%s\");",quoted);
  auto before=clock_ns();if(!command(frontend,w,c.workers,source,err))return failed();const auto load_ns=clock_ns()-before;
  larch3::object_handle source_handle{},sample_handle{};if(!w.lookup("source",source_handle,err))return failed();const auto* original=w.graph_view(source_handle,err);if(!original)return failed();
  integer("source_nodes",original->nodes.size());integer("source_edges",original->edges.size());uint64_t source_leaves{};for(uint64_t n=0;n<original->nodes.size();++n)source_leaves+=original->nodes[n].kind==node_kind::leaf;integer("source_leaves",source_leaves);
  uint64_t verification_ns{};char initial[8192]{};
  if(!c.prepare){before=clock_ns();if(!path(initial,sizeof(initial),c.prefix,"source-before.state",err)||!source_state(*original,initial,err))return failed();verification_ns+=clock_ns()-before;}
  snprintf(source,sizeof(source),"sample(tree, source, %llu, %llu);",(unsigned long long)c.sample_seed,(unsigned long long)c.sample_id);
  before=clock_ns();if(!command(frontend,w,c.workers,source,err))return failed();const auto sample_ns=clock_ns()-before;
  if(!w.lookup("tree",sample_handle,err))return failed();const auto* sampled=w.graph_view(sample_handle,err);if(!sampled)return failed();
  integer("sampled_nodes",sampled->nodes.size());integer("sampled_edges",sampled->edges.size());
  before=clock_ns();if(!root_geometry(*sampled,c.roots,c.prepare&&!c.roots_given,proof_memory,options,err))return failed();verification_ns+=clock_ns()-before;
  value("schema","ogi-phylo-larch3-science-v1");value("mode",c.prepare?"prepare":"paired-direct");value("storage",c.storage==storage_backend::chain?"chain":"cdra");integer("workers",c.workers);
  integer("sample_seed",c.sample_seed);integer("sample_id",c.sample_id);integer("spr_seed",c.search_seed);seconds("resident_load",load_ns);seconds("resident_sample",sample_ns);
  if(c.prepare){integer("load_count",w.load_count());value("root_selection","first-four-distinct-runtime-clades-32..2048-leaves-at-most4096-nodes");value("preparation","pass");return 0;}
  graph direct_sample{},direct_output{};tree_sampler sampler{};sampling_metrics sampling{};
  load_options direct_graphs{.memory=&direct_sample_memory,.storage=c.storage,.workers=c.workers};
  before=clock_ns();if(!sampler.initialize(*original,direct_graphs,err)||!sampler.sample(c.sample_seed,c.sample_id,direct_sample,direct_graphs,sampling,err)||!sampler.verify(direct_sample,direct_graphs,err))return failed();const auto direct_sample_ns=clock_ns()-before;
  before=clock_ns();if(!larch3_test::same_graph(*sampled,direct_sample))return fail(err,errc::invalid_graph,0,"resident sample records/payload differ from direct sampler"),failed();
  if(!save(*sampled,c,"sample.pb",proof_memory,err)||!save(direct_sample,c,"direct-sample.pb",proof_memory,err)||!saved_equal(c,"sample.pb","direct-sample.pb",err))return failed();verification_ns+=clock_ns()-before;
  snprintf(source,sizeof(source),"begin(search, tree, %llu, %llu, %llu, %llu, 2, 4, %llu);",(unsigned long long)c.roots[0],(unsigned long long)c.roots[1],(unsigned long long)c.roots[2],(unsigned long long)c.roots[3],(unsigned long long)c.search_seed);
  before=clock_ns();if(!command(frontend,w,c.workers,source,err))return failed();const auto begin_ns=clock_ns()-before;
  larch3::run_handle run_handle{};if(!w.lookup_run("search",run_handle,err))return failed();
  anchored_retained_session direct{};anchored_retained_session_options control{.graphs={.memory=&direct_controller,.storage=c.storage,.workers=c.workers},
    .algorithm={.tile_sites=options.tile_sites,.max_active_sites=options.max_active_sites,.max_node_site_work=options.max_node_site_work},
    .batch={.memory=&direct_controller,.workers=c.workers,.aggregate_owned_bytes=options.aggregate_bytes},.roots=c.roots,.root_count=4,.waves=2,.width=4,.groups=1,.trajectory_start=12,.event_start=0,.generation=sample_handle.generation,
    .operation={.trials=4,.seed=c.search_seed,.attempts=options.attempts},.max_nodes=options.max_search_nodes,.max_leaves=options.max_search_leaves,
    .seed_bytes=options.seed_bytes,.working_bytes=options.working_bytes,.score_bytes=options.score_bytes,.merge_bytes=options.merge_bytes};
  before=clock_ns();if(!direct.initialize(direct_sample,control,err))return failed();const auto direct_begin_ns=clock_ns()-before;
  before=clock_ns();const auto* resident=w.search_view(run_handle,err);if(!resident||!same_boundary(*resident,direct,false))return fail(err,errc::invalid_graph,0,"resident begin differs from direct session"),failed();verification_ns+=clock_ns()-before;
  uint64_t resident_waves{},direct_waves{},inspect_ns{};
  for(unsigned wave=0;wave<2;++wave){before=clock_ns();if(!command(frontend,w,c.workers,"advance(search);",err))return failed();const auto wave_ns=clock_ns()-before;resident_waves+=wave_ns;
    char key[64]{};snprintf(key,sizeof(key),"resident_wave_%u",wave);seconds(key,wave_ns);
    before=clock_ns();if(!direct.run_wave(err))return failed();direct_waves+=clock_ns()-before;
    before=clock_ns();resident=w.search_view(run_handle,err);if(!resident||!same_boundary(*resident,direct,true))return fail(err,errc::invalid_graph,wave,"resident wave records/trials/RNG/payload differ from direct APIs"),failed();
    for(unsigned slot=0;slot<4;++slot){char suffix[96]{};snprintf(suffix,sizeof(suffix),"wave-%u-slot-%u-working.pb",wave,slot);if(!save(*resident->projection(slot),c,suffix,proof_memory,err))return failed();snprintf(suffix,sizeof(suffix),"wave-%u-slot-%u-assigned.pb",wave,slot);if(!save(*resident->output(slot),c,suffix,proof_memory,err))return failed();}
    verification_ns+=clock_ns()-before;
    before=clock_ns();if(!command(frontend,w,c.workers,"inspect(search);",err))return failed();inspect_ns+=clock_ns()-before;
  }
  const auto observed=resident->metrics();const auto merge_occurrences=resident->merge_observations().graphs_added;
  if(observed.completed_waves!=2||observed.completed_trials!=32||observed.query_count!=40||observed.exhausted||observed.committed!=8||merge_occurrences!=9)
    return fail(err,errc::invalid_graph,observed.exhausted,"frozen recipe did not complete32 trials/40 queries/eight publications/nine occurrences without exhaustion"),failed();
  before=clock_ns();if(!journal(*resident,c,err))return failed();verification_ns+=clock_ns()-before;
  before=clock_ns();if(!command(frontend,w,c.workers,"finish(result, search);",err))return failed();const auto finish_ns=clock_ns()-before;
  load_options output_options{.memory=&direct_output_memory,.storage=c.storage,.workers=c.workers};before=clock_ns();if(!direct.snapshot_merged(direct_output,output_options,err))return failed();const auto direct_finish_ns=clock_ns()-before;
  larch3::object_handle result_handle{};if(!w.lookup("result",result_handle,err))return failed();const auto* result=w.graph_view(result_handle,err);if(!result)return failed();
  before=clock_ns();if(!larch3_test::same_graph(*result,direct_output))return fail(err,errc::invalid_graph,0,"resident independently owned final records/payload differ from direct output"),failed();
  if(!save(*result,c,"final.pb",proof_memory,err)||!save(direct_output,c,"direct-final.pb",proof_memory,err)||!saved_equal(c,"final.pb","direct-final.pb",err)||
     !source_state(*original,initial,err,true))return failed();verification_ns+=clock_ns()-before;
  if(w.load_count()!=1||w.graph_view(source_handle,err)!=original||w.graph_view(sample_handle,err)!=sampled)return fail(err,errc::invalid_graph,0,"resident source ownership/load count changed"),failed();
  larch3::run_stats status{};if(!w.inspect(run_handle,status,err)||status.phase!=larch3::run_phase::finalized)return failed();
  integer("load_count",w.load_count());integer("completed_waves",observed.completed_waves);integer("completed_trials",observed.completed_trials);integer("queries",observed.query_count);integer("publications",observed.committed);integer("merger_occurrences",merge_occurrences);integer("exhausted",observed.exhausted);
  integer("accepted",observed.accepted);integer("ties",observed.ties);integer("worse",observed.worse);integer("final_nodes",result->nodes.size());integer("final_edges",result->edges.size());
  integer("workspace_owned_live_bytes",w.owned_bytes());integer("workspace_reserved_bytes",w.reserved_bytes());integer("main_budget_current_bytes",main_memory.current());integer("main_budget_peak_bytes",main_memory.peak());integer("main_budget_allocations",main_memory.allocation_count());integer("main_budget_tracked_copy_bytes",main_memory.tracked_copy_bytes());
  integer("session_owned_live_bytes",observed.owned_live_bytes);integer("session_owned_peak_upper_bound_bytes",observed.owned_peak_upper_bound_bytes);integer("session_tracked_copy_bytes",observed.tracked_copy_bytes);integer("session_allocation_count",observed.allocation_count);integer("session_retained_virtual_bytes",observed.retained_virtual_bytes);
  integer("direct_sample_owned_bytes",direct_sample_memory.current());integer("direct_controller_owned_bytes",direct_controller.current());integer("direct_output_owned_bytes",direct_output_memory.current());integer("proof_owned_peak_bytes",proof_memory.peak());
  value("exact_sample_records_payload","pass");value("exact_search_records_trials_rng","pass");value("exact_publication_graphs","pass");value("exact_final_records_payload_bytes","pass");value("exact_source_immutability","pass");value("source_loaded_once","pass");
  seconds("resident_begin",begin_ns);seconds("resident_inspect",inspect_ns);seconds("resident_finish",finish_ns);seconds("resident_pipeline",load_ns+sample_ns+begin_ns+resident_waves+inspect_ns+finish_ns);
  seconds("direct_sample",direct_sample_ns);seconds("direct_begin",direct_begin_ns);seconds("direct_waves",direct_waves);seconds("direct_finish",direct_finish_ns);seconds("verification_export",verification_ns);seconds("paired_before_cleanup",clock_ns()-started);
  value("measurement_scope","paired child includes independently owned direct sample/session/output and exact verification/export; resident_pipeline times frontend/dispatch/replay checks with null command output, excludes controls, proof, rendering, destruction");
  const auto retiring=clock_ns();direct.~anchored_retained_session();::new(static_cast<void*>(&direct))anchored_retained_session{};
  direct_output.~graph();::new(static_cast<void*>(&direct_output))graph{};direct_sample.~graph();::new(static_cast<void*>(&direct_sample))graph{};
  frontend.~command_frontend();::new(static_cast<void*>(&frontend))larch3::command_frontend{main_memory};w.clear();
  if(main_memory.current()||direct_sample_memory.current()||direct_controller.current()||direct_output_memory.current()||proof_memory.current())return fail(err,errc::invalid_graph,0,"scientific owners retain budget charges after cleanup"),failed();
  value("zero_owned_after_cleanup","pass");seconds("cleanup",clock_ns()-retiring);seconds("paired_total",clock_ns()-started);return 0;
}
}
int main(int argc,char** argv){configuration c{};if(!parse(argc,argv,c)){fprintf(stderr,"usage: ogi_phylo_larch3_science --input NATIVE.pb --storage chain|cdra --workers1|4 [--sample-seed N --sample-id N --spr-seed N] --prepare-roots | --roots R0,R1,R2,R3 --export-prefix PATH\n");return 2;}return run(c);}
