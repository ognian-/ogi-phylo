// Campaign32 grouped trajectory runner, with opt-in Campaign33 publication
// checkpoints. Stride1 preserves the original all-wave execution and proofs.
#include <ogi_phylo/anchored_retained_session.hpp>
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <ogi/io/buffered_fd_sink.hpp>
#include <stdio.h>
#include <sys/resource.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

using namespace ogi_phylo;
namespace {
constexpr size_t width=4;
constexpr uint64_t groups=4,waves=4,total_waves=groups*waves,trajectory_count=groups*width;
constexpr uint64_t start_id=12,proof_bytes=uint64_t{128}<<20;
struct configuration {
  const char* input{};const char* prefix{};uint64_t roots[trajectory_count]{};bool roots_given{};
  anchored_working_initialization initialization{anchored_working_initialization::borrowed};
  working_fitch_leaf_access leaf_access{working_fitch_leaf_access::stream};
  storage_backend storage{storage_backend::chain};genome_mode genomes{genome_mode::shared};
  retained_spr_options operation{};fitch_options algorithm{};uint32_t workers{1};uint64_t generation{1};
  uint64_t publication_stride{1};
  uint64_t source_bytes{uint64_t{2}<<30},controller_bytes{uint64_t{256}<<20};
  uint64_t seed_bytes{uint64_t{128}<<20},working_bytes{uint64_t{128}<<20},score_bytes{uint64_t{128}<<20};
  uint64_t merge_bytes{uint64_t{2}<<30},output_bytes{uint64_t{2}<<30},aggregate_bytes{uint64_t{10}<<30};
  uint64_t source_max_nodes{1000000},source_max_leaves{600000},max_nodes{4096},max_leaves{2048};
};
void usage(FILE* out) {
  fprintf(out,"usage: ogi_phylo_anchored_retained_groups --roots N,...,N (16 roots) [options] NATIVE.pb\n"
    "  Four groups of four trajectories; four waves each, at most four live working owners.\n"
    "  --initialization owned|borrowed --leaf-access point|stream (default stream)\n"
    "  --storage chain|cdra --genomes shared|copied --workers N (1 or4)\n"
    "  --trials N (1..64; default8) --spr-seed N (2718) --attempts N (1000) --generation N (1)\n"
    "  --publication-stride N (1..4; default1; final wave always publishes;4 is final-only)\n"
    "  --source-bytes N --controller-bytes N --seed-bytes N --working-bytes N --score-bytes N\n"
    "  --merge-bytes N --output-bytes N --aggregate-bytes N\n"
    "  --source-max-nodes N (1000000) --source-max-leaves N (600000)\n"
    "  --max-nodes N (4096) --max-leaves N (2048) --tile-sites N (16)\n"
    "  --max-active-sites N (1000000) --max-node-site-work N (1000000000)\n"
    "  --save-prefix PATH (179 artifacts at stride1,83 at stride4; actual publications only;\n"
    "                      exclusive creation, separate128MiB budget, export wall excluded)\n");
}
bool number(const char* text,uint64_t& out) {
  if(!text||!*text)return false;out=0;
  for(;*text;++text){if(*text<'0'||*text>'9'||out>(__UINT64_MAX__-uint64_t(*text-'0'))/10)return false;out=out*10+uint64_t(*text-'0');}return true;
}
bool roots(const char* text,uint64_t* result) {
  for(size_t i=0;i<trajectory_count;++i){uint64_t n{};size_t digits{};
    while(*text&&*text!=','){if(*text<'0'||*text>'9'||n>(__UINT64_MAX__-uint64_t(*text-'0'))/10)return false;n=n*10+uint64_t(*text++-'0');++digits;}
    if(!digits||!n)return false;result[i]=n;if(i+1<trajectory_count){if(*text++!=',')return false;}else if(*text)return false;
  }return true;
}
bool parse(int argc,char** argv,configuration& c) {
  for(int i=1;i<argc;++i){const char* key=argv[i];if(*key!='-'){if(c.input)return false;c.input=key;continue;}
    if(i+1>=argc)return false;const char* value=argv[++i];
    if(!strcmp(key,"--roots")){if(c.roots_given||!roots(value,c.roots))return false;c.roots_given=true;}
    else if(!strcmp(key,"--initialization")){if(!strcmp(value,"owned"))c.initialization=anchored_working_initialization::owned;else if(!strcmp(value,"borrowed"))c.initialization=anchored_working_initialization::borrowed;else return false;}
    else if(!strcmp(key,"--leaf-access")){if(!strcmp(value,"point"))c.leaf_access=working_fitch_leaf_access::point;else if(!strcmp(value,"stream"))c.leaf_access=working_fitch_leaf_access::stream;else return false;}
    else if(!strcmp(key,"--storage")){if(!strcmp(value,"chain"))c.storage=storage_backend::chain;else if(!strcmp(value,"cdra"))c.storage=storage_backend::cdra;else return false;}
    else if(!strcmp(key,"--genomes")){if(!strcmp(value,"shared"))c.genomes=genome_mode::shared;else if(!strcmp(value,"copied"))c.genomes=genome_mode::copied;else return false;}
    else if(!strcmp(key,"--save-prefix")){if(c.prefix||!*value)return false;c.prefix=value;}
    else {uint64_t n{};if(!number(value,n))return false;
      if(!strcmp(key,"--workers")){if(n!=1&&n!=4)return false;c.workers=uint32_t(n);}
      else if(!strcmp(key,"--trials"))c.operation.trials=n;
      else if(!strcmp(key,"--spr-seed"))c.operation.seed=n;
      else if(!strcmp(key,"--attempts"))c.operation.attempts=n;
      else if(!strcmp(key,"--generation"))c.generation=n;
      else if(!strcmp(key,"--publication-stride")){if(!n||n>waves)return false;c.publication_stride=n;}
      else if(!strcmp(key,"--waves")){if(n!=waves)return false;}
      else if(!strcmp(key,"--source-bytes"))c.source_bytes=n;
      else if(!strcmp(key,"--controller-bytes"))c.controller_bytes=n;
      else if(!strcmp(key,"--seed-bytes"))c.seed_bytes=n;
      else if(!strcmp(key,"--working-bytes"))c.working_bytes=n;
      else if(!strcmp(key,"--score-bytes"))c.score_bytes=n;
      else if(!strcmp(key,"--merge-bytes"))c.merge_bytes=n;
      else if(!strcmp(key,"--output-bytes"))c.output_bytes=n;
      else if(!strcmp(key,"--aggregate-bytes"))c.aggregate_bytes=n;
      else if(!strcmp(key,"--source-max-nodes"))c.source_max_nodes=n;
      else if(!strcmp(key,"--source-max-leaves"))c.source_max_leaves=n;
      else if(!strcmp(key,"--max-nodes"))c.max_nodes=n;
      else if(!strcmp(key,"--max-leaves"))c.max_leaves=n;
      else if(!strcmp(key,"--tile-sites"))c.algorithm.tile_sites=n;
      else if(!strcmp(key,"--max-active-sites"))c.algorithm.max_active_sites=n;
      else if(!strcmp(key,"--max-node-site-work"))c.algorithm.max_node_site_work=n;
      else return false;
    }
  }
  return c.input&&c.roots_given&&c.generation&&c.operation.trials&&c.operation.trials<=64&&c.operation.attempts&&
    c.source_bytes&&c.controller_bytes&&c.seed_bytes&&c.working_bytes&&c.score_bytes&&c.merge_bytes&&c.output_bytes&&c.aggregate_bytes&&
    c.source_max_nodes&&c.source_max_nodes<=1000000&&c.source_max_leaves&&c.source_max_leaves<=600000&&
    c.max_nodes&&c.max_nodes<=4096&&c.max_leaves&&c.max_leaves<=2048&&c.algorithm.tile_sites;
}
struct printer {
  char prefix[160]{};
  void integer(const char* key,uint64_t value) const {printf("%s%s\t%llu\n",prefix,key,(unsigned long long)value);}
  void seconds(const char* key,uint64_t ns) const {printf("%s%s_seconds\t%.9f\n",prefix,key,double(ns)/1e9);}
  void text(const char* key,const char* value) const {printf("%s%s\t%s\n",prefix,key,value);}
  void query(const retained_spr_query& q) const {
    integer("score",q.score);integer("ua_score",q.ua_score);integer("allocation_delta",q.allocation_delta);integer("tracked_copy_delta_bytes",q.copy_delta);
#define QUERY(name) integer(#name,q.direct.name)
    QUERY(nodes);QUERY(edges);QUERY(leaves);QUERY(active_sites);QUERY(tiles);QUERY(dp_passes);QUERY(node_site_cells);QUERY(edge_site_cells);QUERY(leaf_lookups);QUERY(workspace_bytes);
    QUERY(leaf_point_lookups);QUERY(leaf_cursor_initializations);QUERY(leaf_cursor_advances);QUERY(leaf_cursor_entries);QUERY(leaf_cursor_record_bytes);QUERY(leaf_cursor_capacity);QUERY(leaf_cursor_workspace_bytes);
#undef QUERY
#define GENOME(name) integer("genome_" #name,q.direct.genome.name);integer("leaf_projection_genome_" #name,q.direct.leaf_projection_genome.name)
    GENOME(branch_visits);GENOME(leaf_visits);GENOME(shared_subtrees_skipped);GENOME(shared_entries_skipped);
#undef GENOME
    seconds("snapshot",q.snapshot_ns);seconds("verification",q.verification_ns);seconds("initialize",q.initialize_ns);seconds("score",q.score_ns);seconds("total",q.total_ns);
    seconds("topology",q.direct.topology_ns);seconds("discovery",q.direct.discovery_ns);seconds("direct_dp",q.direct.score_ns);
    seconds("leaf_projection",q.direct.leaf_projection_ns);seconds("internal_dp",q.direct.internal_dp_ns);
#define VERIFY(name) integer("verification_" #name,q.validation.name)
    VERIFY(nodes);VERIFY(edges);VERIFY(leaves);VERIFY(active_sites);VERIFY(score);VERIFY(ua_score);VERIFY(tiles);VERIFY(node_site_cells);VERIFY(edge_site_cells);VERIFY(workspace_bytes);
#undef VERIFY
#define GEOMETRY(name) integer(#name,q.name)
    GEOMETRY(projection_planned_bytes);GEOMETRY(projection_reserved_bytes);GEOMETRY(projection_index_bytes);GEOMETRY(projection_virtual_bytes);
    GEOMETRY(output_planned_bytes);GEOMETRY(output_reserved_bytes);GEOMETRY(output_index_bytes);GEOMETRY(output_virtual_bytes);
#undef GEOMETRY
  }
};
const char* status_name(sampling_job_status status) {
  switch(status){case sampling_job_status::pending:return "pending";case sampling_job_status::running:return "running";
    case sampling_job_status::succeeded:return "succeeded";case sampling_job_status::failed:return "failed";case sampling_job_status::cancelled:return "cancelled";}
  return "invalid";
}
const char* publication_name(anchored_retained_publication_phase phase) {
  switch(phase){case anchored_retained_publication_phase::not_requested:return "not-requested";
    case anchored_retained_publication_phase::pending:return "pending";
    case anchored_retained_publication_phase::succeeded:return "succeeded";
    case anchored_retained_publication_phase::failed:return "failed";
    case anchored_retained_publication_phase::cancelled:return "cancelled";}
  return "invalid";
}
void budget(const printer& p,const char* name,const anchored_budget_observation& m) {
  char key[96]{};auto field=[&](const char* suffix,uint64_t n){snprintf(key,sizeof(key),"%s_%s",name,suffix);p.integer(key,n);};
  field("limit_bytes",m.limit);field("owned_live_bytes",m.current);field("owned_peak_bytes",m.peak);field("scratch_peak_bytes",m.scratch_peak);
  field("allocation_count",m.allocations);field("tracked_copy_bytes",m.copies);
}
anchored_budget_observation observe(const memory_budget& m){return {m.limit(),m.current(),m.peak(),m.scratch_peak(),m.allocation_count(),m.tracked_copy_bytes()};}
void geometry(const printer& p,const char* name,const graph& g) {
  char key[96]{};auto field=[&](const char* suffix,uint64_t n){snprintf(key,sizeof(key),"%s_%s",name,suffix);p.integer(key,n);};
  field("planned_bytes",g.metrics.planned_bytes);field("reserved_bytes",g.metrics.reserved_bytes);field("metadata_bytes",g.metrics.metadata_bytes);
  field("index_bytes",g.genome_storage.index_bytes());field("virtual_bytes",g.metrics.virtual_bytes);
}
bool path(buffer<char>& out,const char* prefix,uint64_t id,const char* suffix,error& err,uint64_t wave=__UINT64_MAX__) {
  uint64_t n{};if(!checked_add(strlen(prefix),strlen(suffix)+80,n)||n>__SIZE_MAX__)return fail(err,errc::overflow,0,"retained session proof path overflow");
  if(!out.resize(size_t(n),err))return false;
  if(wave==__UINT64_MAX__)snprintf(out.data(),out.size(),"%s.%llu.%s",prefix,(unsigned long long)id,suffix);
  else snprintf(out.data(),out.size(),"%s.wave-%llu.%llu.%s",prefix,(unsigned long long)wave,(unsigned long long)id,suffix);return true;
}
bool global_path(buffer<char>& out,const char* prefix,const char* suffix,error& err) {
  uint64_t n{};if(!checked_add(strlen(prefix),strlen(suffix)+2,n)||n>__SIZE_MAX__)return fail(err,errc::overflow,0,"retained session proof path overflow");
  if(!out.resize(size_t(n),err))return false;snprintf(out.data(),out.size(),"%s.%s",prefix,suffix);return true;
}
class map_writer {
  int fd_{-1};buffer<uint8_t> data_;ogi::io::buffered_fd_sink sink_{};error& problem_;
 public:
  map_writer(memory_budget& memory,error& err):data_{memory,true},problem_{err}{}
  ~map_writer(){if(fd_>=0)close(fd_);}
  bool open(const char* name){if(!data_.resize(65536,problem_))return false;fd_=::open(name,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0666);if(fd_<0)return fail(problem_,errc::io,0,"cannot exclusively create retained anchor map");return !sink_.bind(fd_,{data_.data(),data_.size()})||fail(problem_,errc::io,0,"retained anchor map write failed");}
  bool flush(){return !sink_.flush()||fail(problem_,errc::io,0,"retained anchor map write failed");}
  bool byte(uint8_t n){return !sink_.byte(n)||fail(problem_,errc::io,0,"retained anchor map write failed");}
  bool number(uint64_t n){for(unsigned shift=0;shift<64;shift+=8)if(!byte(uint8_t(n>>shift)))return false;return true;}
  bool finish(){if(!flush())return false;const auto fd=fd_;fd_=-1;return !close(fd)||fail(problem_,errc::io,0,"retained anchor map close failed");}
};
bool save_map(const anchored_source& atlas,const anchor_handle& a,uint64_t id,const char* name,memory_budget& memory,error& err) {
  map_writer out{memory,err};if(!out.open(name))return false;const uint8_t magic[]{'O','G','I','A','M','A','P','1'};for(auto c:magic)if(!out.byte(c))return false;
  const auto& g=*atlas.source();const auto n=a.preorder_end()-a.preorder_begin()+1;
  const uint64_t fields[]{id,a.generation(),g.nodes.size(),g.edges.size(),a.source_node(),a.source_parent(),a.source_edge(),a.preorder_begin(),a.preorder_end(),n,n-1};
  for(auto x:fields)if(!out.number(x))return false;if(!out.number(a.source_parent()))return false;
  for(uint64_t rank=a.preorder_begin();rank<a.preorder_end();++rank)if(!out.number(atlas.preorder_node(rank)))return false;
  for(uint64_t rank=a.preorder_begin();rank<a.preorder_end();++rank){const auto& node=g.nodes[atlas.preorder_node(rank)];if(!out.number(g.incoming[node.incoming_begin]))return false;}
  return out.finish();
}
bool save_boundary(const anchored_source& atlas,const anchor_handle& anchor,const char* name,error& err) {
  FILE* file=fopen(name,"wx");if(!file)return fail(err,errc::io,0,"cannot exclusively create retained boundary");
  bool ok=fprintf(file,"position\tbase\n")>=0;const auto boundary=atlas.boundary(anchor);auto cursor=boundary.storage->begin(boundary.genome);genome_entry entry{};
  while(ok&&boundary.storage->next(cursor,entry))ok=fprintf(file,"%d\t%d\n",entry.position,entry.base)>=0;
  if(fclose(file))ok=false;return ok||fail(err,errc::io,0,"retained boundary write failed");
}
struct export_timer {
  uint64_t& elapsed;uint64_t started{clock_ns()};
  ~export_timer(){elapsed+=clock_ns()-started;}
};
struct exports {
  memory_budget memory{proof_bytes};const configuration& config;FILE* trials{};FILE* wave_log{};uint64_t elapsed{};
  explicit exports(const configuration& c):config{c}{}
  ~exports(){if(trials)fclose(trials);if(wave_log)fclose(wave_log);}
  bool initialize(const anchored_retained_session& session,error& err) {
    if(!config.prefix)return true;export_timer measured{elapsed};buffer<char> name{memory,true};size_t count{};const auto* anchors=session.anchors(count);const auto& atlas=*session.atlas();
    for(size_t i=0;i<count;++i){const auto id=start_id+i;
      if(!path(name,config.prefix,id,"anchor.map",err)||!save_map(atlas,anchors[i],id,name.data(),memory,err)||
         !path(name,config.prefix,id,"boundary.tsv",err)||!save_boundary(atlas,anchors[i],name.data(),err))return false;
      graph initial{};anchored_extraction_metrics observed{};load_options options{.memory=&memory,.storage=config.storage,.genomes=config.genomes,
        .max_nodes=config.max_nodes,.max_edges=config.max_nodes*4,.root_boundary=atlas.boundary(anchors[i])};
      if(!atlas.extract(anchors[i],initial,options,observed,err)||!atlas.verify(anchors[i],initial,options,err)||
         !path(name,config.prefix,id,"initial.pb",err)||!save_native_with_external_boundary(initial,atlas.boundary(anchors[i]),name.data(),memory,err))return false;
    }
    if(!global_path(name,config.prefix,"trials.tsv",err))return false;trials=fopen(name.data(),"wx");if(!trials)return fail(err,errc::io,0,"cannot exclusively create session trials");
    if(fprintf(trials,"wave\tid\ttrial\tstate_before\tstate_after\tattempts\tinvalid_proposals\tincumbent_score\tincumbent_ua_score\tcandidate_score\tcandidate_ua_score\taccepted\tsrc\tdst\told_parent\told_destination_parent\tnew_parent\tbridge_child\tsuppressed\tremoved_count\tnew_count\tremoved_edge_0\tremoved_edge_1\tremoved_edge_2\tremoved_edge_3\tnew_edge_0\tnew_edge_1\tnew_edge_2\tnew_edge_3\tnode_slots\tedge_slots\tcandidate_nodes\tcandidate_edges\tretained_nodes\tretained_edges\tgroup\ttrajectory_wave\tphysical_slot\n")<0)return fail(err,errc::io,0,"session trials header failed");
    if(!global_path(name,config.prefix,"waves.tsv",err))return false;wave_log=fopen(name.data(),"wx");if(!wave_log)return fail(err,errc::io,0,"cannot exclusively create session waves");
    if(fprintf(wave_log,"wave\tgeneration\tfirst_trajectory\ttrajectory_count\tvalid_trials\tquery_count\taccepted\tties\tworse\tmerge_graphs_before\tmerge_graphs_after\tgroup\ttrajectory_wave\n")<0)return fail(err,errc::io,0,"session waves header failed");
    return true;
  }
  bool wave(const anchored_retained_session& session,uint64_t ordinal,error& err) {
    if(!config.prefix)return true;export_timer measured{elapsed};buffer<char> name{memory,true};size_t jobs{},logs{},wave_count{};
    const auto* records=session.job_journal(jobs);const auto* entries=session.trials(logs);const auto* waves=session.wave_journal(wave_count);
    if(ordinal>=wave_count||jobs<(ordinal+1)*width)return fail(err,errc::invalid_graph,ordinal,"session proof wave unavailable");
    uint64_t accepted{},ties{},worse{};
    for(size_t i=0;i<width;++i){const auto& record=records[ordinal*width+i];const auto id=record.trajectory_id;
      if(record.publication_requested&&record.publication_phase==anchored_retained_publication_phase::succeeded){
        const auto* anchor=session.active_anchor(i);const auto* atlas=session.atlas();
        if(!anchor||!atlas)return fail(err,errc::invalid_graph,i,"grouped proof active anchor unavailable");
        const auto boundary=atlas->boundary(*anchor);
        if(!path(name,config.prefix,id,"working.pb",err,ordinal)||!save_native_with_external_boundary(*session.projection(i),boundary,name.data(),memory,err)||
           !path(name,config.prefix,id,"fitch.pb",err,ordinal)||!save_native_with_external_boundary(*session.output(i),boundary,name.data(),memory,err))return false;
      }
      for(uint64_t k=0;k<record.completed_trials;++k){const auto& t=entries[record.trial_begin+k];const auto& m=t.move;
        const uint64_t values[]{ordinal,id,k+1,t.state_before,t.state_after,t.attempts,t.invalid_proposals,t.incumbent_score,t.incumbent_ua_score,
          t.candidate_score,t.candidate_ua_score,uint64_t(t.accepted),m.src,m.dst,m.old_parent,m.old_destination_parent,m.new_parent,m.bridge_child,
          uint64_t(m.suppressed),m.removed_count,m.new_count,m.removed_edges[0],m.removed_edges[1],m.removed_edges[2],m.removed_edges[3],
          m.new_edges[0],m.new_edges[1],m.new_edges[2],m.new_edges[3],t.node_slots,t.edge_slots,t.candidate_nodes,t.candidate_edges,t.retained_nodes,t.retained_edges,record.group,record.trajectory_wave,record.physical_slot};
        for(size_t q=0;q<sizeof(values)/sizeof(values[0]);++q)if(fprintf(trials,q?"\t%llu":"%llu",(unsigned long long)values[q])<0)return fail(err,errc::io,0,"session trial write failed");
        if(fputc('\n',trials)==EOF)return fail(err,errc::io,0,"session trial newline failed");
      }
      accepted+=record.accepted;ties+=record.ties;worse+=record.worse;
    }
    const auto& w=waves[ordinal];const uint64_t values[]{ordinal,config.generation,start_id+w.group*width,width,width*config.operation.trials,
      width*(config.operation.trials+1),accepted,ties,worse,w.merge_graphs_before,w.merge_graphs_after,w.group,w.trajectory_wave};
    for(size_t q=0;q<sizeof(values)/sizeof(values[0]);++q)if(fprintf(wave_log,q?"\t%llu":"%llu",(unsigned long long)values[q])<0)return fail(err,errc::io,0,"session wave write failed");
    if(fputc('\n',wave_log)==EOF||fflush(trials)||fflush(wave_log))return fail(err,errc::io,0,"session journals flush failed");
    return true;
  }
  bool finish(const graph& merged,error& err) {
    if(!config.prefix)return true;export_timer measured{elapsed};buffer<char> name{memory,true};
    if(!global_path(name,config.prefix,"merged.pb",err)||!save_native(merged,name.data(),memory,err))return false;
    const bool a=!fclose(trials);trials=nullptr;const bool b=!fclose(wave_log);wave_log=nullptr;
    if(!a||!b)return fail(err,errc::io,0,"session proof journal close failed");return true;
  }
};

void print_job(uint64_t epoch,const anchored_retained_session_job_record& r,const retained_spr_trial* logs) {
  printer p{};auto prefix=[&](const char* suffix){snprintf(p.prefix,sizeof(p.prefix),"epoch_%llu_wave_%llu_sample_%llu_%s",(unsigned long long)epoch,(unsigned long long)r.wave,(unsigned long long)r.trajectory_id,suffix);};
  prefix("");p.text("status",status_name(r.status));p.integer("event_id",r.id);p.integer("trajectory_id",r.trajectory_id);p.integer("wave",r.wave);
  p.integer("group",r.group);p.integer("trajectory_wave",r.trajectory_wave);p.integer("physical_slot",r.physical_slot);
  p.integer("original_score",r.original_score);p.integer("original_ua_score",r.original_ua_score);p.integer("prior_score",r.prior_score);p.integer("prior_ua_score",r.prior_ua_score);
  p.integer("anchor_generation",r.generation);p.integer("anchor_source_node",r.source_node);p.integer("anchor_source_parent",r.source_parent);p.integer("anchor_source_edge",r.source_edge);
  p.integer("anchor_preorder_begin",r.preorder_begin);p.integer("anchor_preorder_end",r.preorder_end);p.integer("generation",r.generation);p.integer("source_node",r.source_node);
  p.integer("source_parent",r.source_parent);p.integer("source_edge",r.source_edge);p.integer("preorder_begin",r.preorder_begin);p.integer("preorder_end",r.preorder_end);
  p.integer("initial_score",r.initial.score);p.integer("initial_ua_score",r.initial.ua_score);p.integer("final_score",r.final_score);p.integer("final_ua_score",r.final_ua_score);
  p.integer("completed_trials",r.completed_trials);p.integer("accepted",r.accepted);p.integer("ties",r.ties);p.integer("worse",r.worse);p.integer("query_count",r.query_count);p.integer("exhausted",r.exhausted);
  p.integer("initial_rng_state",r.initial_rng_state);p.integer("final_rng_state",r.final_rng_state);p.integer("initial_node_slots",r.initial_node_slots);p.integer("initial_edge_slots",r.initial_edge_slots);
  p.integer("node_slots",r.working.node_slots);p.integer("edge_slots",r.working.edge_slots);p.integer("retained_nodes",r.working.live_nodes);p.integer("retained_edges",r.working.live_edges);
  p.integer("allocation_delta",r.search_allocation_delta);p.integer("tracked_copy_delta_bytes",r.search_copy_delta);p.integer("trial_pending",r.trial_pending);
  p.integer("publication_eligible",r.publication_eligible);p.integer("committed",r.committed);p.integer("trial_begin",r.trial_begin);p.integer("trial_capacity",r.trial_capacity);
  p.integer("publication_requested",r.publication_requested);p.text("publication_status",publication_name(r.publication_phase));
  p.seconds("initial_score",r.search_initial_score_ns);p.seconds("trials",r.search_trials_ns);p.seconds("validation",r.search_validation_ns);
  p.seconds("total",r.total_ns);p.seconds("trajectory",r.trajectory_ns);p.seconds("publication",r.publication_ns);
  const char* phase_names[]{"seed_budget","working_budget","score_budget"};
  for(unsigned phase=0;phase<3;++phase){budget(p,phase_names[phase],r.budgets[phase]);char key[80]{};
    snprintf(key,sizeof(key),"%s_allocation_delta",phase_names[phase]);p.integer(key,r.allocation_delta[phase]);
    snprintf(key,sizeof(key),"%s_tracked_copy_delta_bytes",phase_names[phase]);p.integer(key,r.copy_delta[phase]);}
  const char* graph_names[]{"seed","projection","publication"};
  for(unsigned phase=0;phase<3;++phase){const auto& g=r.graphs[phase];char key[80]{};
    auto field=[&](const char* suffix,uint64_t n){snprintf(key,sizeof(key),"%s_%s",graph_names[phase],suffix);p.integer(key,n);};
    field("planned_bytes",g.planned_bytes);field("reserved_bytes",g.reserved_bytes);field("metadata_bytes",g.metadata_bytes);field("index_bytes",g.index_bytes);field("virtual_bytes",g.virtual_bytes);}
#define WORKING(name) p.integer("working_" #name,r.working.name)
  WORKING(attempted);WORKING(accepted);WORKING(rejected);WORKING(budget_failures);WORKING(exhausted);WORKING(initial_nodes);WORKING(initial_edges);WORKING(live_nodes);WORKING(live_edges);WORKING(node_slots);WORKING(edge_slots);
  WORKING(planned_additional_node_slots);WORKING(inventory_growths);WORKING(inventory_copied_bytes);WORKING(planned_bytes);WORKING(reserved_bytes);WORKING(metadata_bytes);WORKING(working_index_bytes);WORKING(virtual_bytes);
  WORKING(trial_started);WORKING(trial_committed);WORKING(trial_rolled_back);WORKING(snapshot_calls);WORKING(snapshot_failures);
#undef WORKING
  p.seconds("working_trial_begin",r.working.trial_begin_ns);p.seconds("working_trial_commit",r.working.trial_commit_ns);p.seconds("working_trial_rollback",r.working.trial_rollback_ns);
  prefix("initial_query_");p.query(r.initial);
  for(uint64_t k=0;k<r.completed_trials;++k){const auto& t=logs[r.trial_begin+k];const auto& m=t.move;char suffix[64]{};snprintf(suffix,sizeof(suffix),"trial_%llu_",(unsigned long long)(k+1));prefix(suffix);
#define TRIAL(name) p.integer(#name,t.name)
    TRIAL(state_before);TRIAL(state_after);TRIAL(attempts);TRIAL(invalid_proposals);TRIAL(incumbent_score);TRIAL(incumbent_ua_score);TRIAL(candidate_score);TRIAL(candidate_ua_score);TRIAL(accepted);
    TRIAL(node_slots);TRIAL(edge_slots);TRIAL(candidate_nodes);TRIAL(candidate_edges);TRIAL(retained_nodes);TRIAL(retained_edges);
#undef TRIAL
#define MOVE(name) p.integer(#name,m.name)
    MOVE(src);MOVE(dst);MOVE(old_parent);MOVE(old_destination_parent);MOVE(new_parent);MOVE(bridge_child);MOVE(suppressed);MOVE(removed_count);MOVE(new_count);
#undef MOVE
    char key[32]{};for(unsigned q=0;q<4;++q){snprintf(key,sizeof(key),"removed_edge_%u",q);p.integer(key,m.removed_edges[q]);snprintf(key,sizeof(key),"new_edge_%u",q);p.integer(key,m.new_edges[q]);}
    p.seconds("proposal",t.proposal_ns);p.seconds("decision",t.decision_ns);snprintf(suffix,sizeof(suffix),"trial_%llu_query_",(unsigned long long)(k+1));prefix(suffix);p.query(t.query);
  }
  prefix("publication_");p.integer("score",r.reassignment.score);p.integer("ua_score",r.validation.ua_score);p.integer("mutations",r.reassignment.mutations);p.integer("alleles",r.reassignment.alleles);
  p.integer("active_sites",r.reassignment.active_sites);p.integer("node_site_cells",r.reassignment.node_site_cells);p.integer("edge_site_cells",r.reassignment.edge_site_cells);p.integer("dp_passes",r.reassignment.dp_passes);
  p.integer("allocation_delta",r.publication_allocation_delta);p.integer("tracked_copy_delta_bytes",r.publication_copy_delta);
#define VERIFY(name) p.integer("verification_" #name,r.validation.name)
  VERIFY(nodes);VERIFY(edges);VERIFY(leaves);VERIFY(active_sites);VERIFY(score);VERIFY(ua_score);VERIFY(tiles);VERIFY(node_site_cells);VERIFY(edge_site_cells);VERIFY(workspace_bytes);
#undef VERIFY
  p.seconds("snapshot",r.publication_snapshot_ns);p.seconds("verification",r.publication_verification_ns);p.seconds("initialize",r.publication_initialize_ns);p.seconds("score",r.publication_score_ns);p.seconds("total",r.publication_ns);
  prefix("compact_");
#define COMPACT(name) p.integer(#name,r.compact.name)
  COMPACT(nodes);COMPACT(edges);COMPACT(mutations);COMPACT(strings);COMPACT(samples);COMPACT(annotations);COMPACT(remap_bytes);COMPACT(payload_copied_bytes);COMPACT(count_edges);COMPACT(write_edges);
#undef COMPACT
#define COMPACT_TIME(name) p.seconds(#name,r.compact.name##_ns)
  COMPACT_TIME(plan);COMPACT_TIME(count);COMPACT_TIME(emit);COMPACT_TIME(write);COMPACT_TIME(finalize);COMPACT_TIME(total);
#undef COMPACT_TIME
#define COMPACT_WORK(name) p.integer("count_work_" #name,r.compact.count_work.name);p.integer("write_work_" #name,r.compact.write_work.name)
  COMPACT_WORK(branch_visits);COMPACT_WORK(leaf_visits);COMPACT_WORK(shared_subtrees_skipped);COMPACT_WORK(shared_entries_skipped);
#undef COMPACT_WORK
}
struct totals {
  uint64_t executed_waves{},valid_trials{},queries{},accepted{},ties{},worse{},attempts{},invalid{};
  uint64_t allocations{},copies{},live{},peak{},scratch{},retained_virtual{},retained_index{},virtual_peak{},admission{};
  uint64_t acquired_planned{},acquired_reserved{},acquired_metadata{},acquired_index{},acquired_working_index{},acquired_virtual{};
  uint64_t load_ns{},initialize_ns{},source_prepare_ns{},bind_ns{},runtime_ns{},slot_ns{},group_prepare_ns{},group_retirement_ns{},wave_ns{},trajectory_ns{},publication_ns{},merge_ns{},wave_retirement_ns{};
  uint64_t initialized_trajectories{},retired_working_owners{},live_working_owners{},peak_live_working_owners{},current_group{};
  uint64_t planned_publications{},requested_publications{},skipped_publications{},committed_publications{};
  uint64_t snapshot_ns{},validation_ns{},consumer_ns{},epoch_retirement_ns{},total_ns{},accounted_ns{},residual_ns{};
  uint64_t initialization_work_ns{},extraction_work_ns{},observation_work_ns{},trajectory_work_ns{},publication_work_ns{},query_work_ns{},proposal_work_ns{},decision_work_ns{};
  uint64_t final_score{},final_ua{},original_score{},original_ua{},final_merge_graphs{},merge_graphs_sum{};
};
void maximum(uint64_t& out,uint64_t n){if(n>out)out=n;}
bool run_epoch(const configuration& c,uint64_t epoch,uint64_t prefix_waves,uint64_t reserve,exports& proof,totals& all,error& err) {
  memory_budget source_memory{c.source_bytes},controller{c.controller_bytes},output_memory{c.output_bytes};
  input_source input{};graph source{},output{};anchored_retained_session session{};const auto started=clock_ns(),exports_before=proof.elapsed;
  load_options source_options{.memory=&source_memory,.storage=c.storage,.genomes=c.genomes,.workers=1,.max_nodes=c.source_max_nodes,.max_edges=c.source_max_nodes*4};
  if(!input.open(c.input,{},source_memory,err)||!load_native(input.view(),source_options,source,err)||!finalize_graph(source,source_options,err))return false;
  const auto loaded=clock_ns();uint64_t source_leaves{};for(uint64_t n=0;n<source.nodes.size();++n)source_leaves+=source.nodes[n].kind==node_kind::leaf;
  if(source_leaves>c.source_max_leaves)return fail(err,errc::resource_limit,0,"retained session source leaf cap exceeded");
  anchored_retained_session_options options{.graphs={.memory=&controller,.storage=c.storage,.genomes=c.genomes,.max_nodes=c.source_max_nodes,.max_edges=c.source_max_nodes*4},
    .algorithm=c.algorithm,.batch={.memory=&controller,.workers=c.workers,.aggregate_owned_bytes=c.aggregate_bytes},.roots=c.roots,.root_count=trajectory_count,
    .waves=waves,.width=width,.trajectory_start=start_id,.generation=c.generation,.operation=c.operation,.initialization=c.initialization,.leaf_access=c.leaf_access,
    .seed_bytes=c.seed_bytes,.working_bytes=c.working_bytes,.score_bytes=c.score_bytes,.merge_bytes=c.merge_bytes};
  options.groups=groups;options.max_nodes=c.max_nodes;options.max_leaves=c.max_leaves;options.publication_stride=c.publication_stride;
  if(!session.initialize(source,options,err))return false;const auto initialized=clock_ns();
  if(!proof.initialize(session,err))return false;
  for(uint64_t wave=0;wave<prefix_waves;++wave){if(!session.run_wave(err))return false;
    if(!proof.wave(session,wave,err))return false;
  }
  load_options output_options{.memory=&output_memory,.storage=c.storage,.genomes=c.genomes,.max_nodes=c.source_max_nodes*4,.max_edges=c.source_max_nodes*16};
  if(!session.snapshot_merged(output,output_options,err))return false;const auto finalized=clock_ns();
  sampling_consumer_metrics consumer{};if(!consume_graph(output,consumer,err))return false;const auto completed=clock_ns();
  const auto excluded=proof.elapsed-exports_before;const auto metrics=session.metrics();const auto merge=session.merge_observations();
  const auto source_budget=observe(source_memory),controller_budget=observe(controller),output_budget=observe(output_memory);
  if(!proof.finish(output,err))return false;
  printer p{};snprintf(p.prefix,sizeof(p.prefix),"epoch_%llu_",(unsigned long long)epoch);
  p.integer("waves",prefix_waves);p.integer("planned_waves",total_waves);p.integer("waves_per_trajectory",waves);p.integer("groups",groups);p.integer("width",width);p.integer("planned_trials_per_slot",waves*c.operation.trials);
  p.integer("publication_stride",c.publication_stride);p.integer("planned_publications",metrics.planned_publications);p.integer("requested_publications",metrics.requested_publications);p.integer("skipped_publications",metrics.skipped_publications);
  p.integer("workers_requested",c.workers);p.integer("workers_used",width<c.workers?uint32_t(width):c.workers);p.integer("samples",trajectory_count);p.integer("sample_start",start_id);
  p.integer("trials_per_sample",c.operation.trials);p.integer("spr_seed",c.operation.seed);p.integer("attempts",c.operation.attempts);p.integer("generation",c.generation);
  p.integer("source_nodes",source.nodes.size());p.integer("source_edges",source.edges.size());p.integer("source_leaves",source_leaves);p.integer("source_encoded_bytes",input.metrics().source_bytes);p.integer("source_decoded_bytes",input.metrics().decoded_bytes);
  p.integer("source_preparations",1);p.integer("executor_preparations",1);p.integer("finalizations",1);p.integer("decoder_workers",1);p.integer("warmup_moves",0);
  p.integer("source_max_nodes",c.source_max_nodes);p.integer("source_max_leaves",c.source_max_leaves);p.integer("max_nodes",c.max_nodes);p.integer("max_leaves",c.max_leaves);
  p.integer("tile_sites",c.algorithm.tile_sites);p.integer("max_active_sites",c.algorithm.max_active_sites);p.integer("max_node_site_work",c.algorithm.max_node_site_work);
  p.integer("aggregate_limit_bytes",c.aggregate_bytes);p.integer("aggregate_reserved_bytes",reserve);p.integer("aggregate_admission_bytes",metrics.aggregate_admission_bytes);p.integer("batch_aggregate_reserved_bytes",metrics.aggregate_admission_bytes);
  p.integer("queue_bytes",metrics.runtime.queue_bytes);p.integer("worker_stack_bytes",metrics.runtime.stack_bytes);p.integer("frame_bytes",metrics.runtime.frame_bytes);p.integer("scope_bytes",metrics.runtime.scope_bytes);p.integer("runtime_control_bytes",metrics.runtime.control_bytes);p.integer("runtime_virtual_bytes",metrics.runtime.virtual_bytes);
  p.integer("runtime_planned_bytes",metrics.runtime.planned_bytes);p.integer("runtime_reserved_bytes",metrics.runtime.reserved_bytes);p.integer("runtime_metadata_bytes",metrics.runtime.metadata_bytes);
  p.integer("atlas_index_bytes",session.atlas()->metrics().index_bytes);budget(p,"source_budget",source_budget);budget(p,"controller_budget",controller_budget);budget(p,"merge_budget",metrics.merge_budget);budget(p,"output_budget",output_budget);
  uint64_t epoch_live=metrics.owned_live_bytes+output_budget.current,epoch_peak=metrics.owned_peak_upper_bound_bytes+output_budget.peak;
  uint64_t epoch_scratch=metrics.scratch_peak_upper_bound_bytes+output_budget.scratch_peak,epoch_allocations=metrics.allocation_count+output_budget.allocations,epoch_copies=metrics.tracked_copy_bytes+output_budget.copies;
  for(size_t i=0;i<width;++i)for(unsigned phase=0;phase<3;++phase){char name[80]{};const char* names[]{"seed","working","score"};snprintf(name,sizeof(name),"physical_slot_%llu_%s_budget",(unsigned long long)i,names[phase]);budget(p,name,session.graph_budget(i,phase));}
  size_t record_count{},log_count{},wave_count{};const auto* records=session.job_journal(record_count);const auto* logs=session.trials(log_count);const auto* journal=session.wave_journal(wave_count);
  uint64_t query_work{},proposal_work{},decision_work{},trajectory_work{},publication_work{},attempts{},invalid{},score{},ua{},original{},original_ua{},wave_work{};
  for(size_t i=0;i<record_count;++i){const auto& r=records[i];print_job(epoch,r,logs);query_work+=r.initial.total_ns;trajectory_work+=r.trajectory_ns;publication_work+=r.publication_ns;
    for(uint64_t k=0;k<r.completed_trials;++k){const auto& trial=logs[r.trial_begin+k];query_work+=trial.query.total_ns;proposal_work+=trial.proposal_ns;decision_work+=trial.decision_ns;attempts+=trial.attempts;invalid+=trial.invalid_proposals;}
    if(r.trajectory_wave+1==waves){score+=r.final_score;ua+=r.final_ua_score;original+=r.original_score;original_ua+=r.original_ua_score;}
  }
  for(size_t i=0;i<wave_count;++i){const auto& w=journal[i];printer q{};snprintf(q.prefix,sizeof(q.prefix),"epoch_%llu_wave_%llu_",(unsigned long long)epoch,(unsigned long long)i);
    q.integer("wave",w.wave);q.integer("group",w.group);q.integer("trajectory_wave",w.trajectory_wave);q.integer("generation",c.generation);q.integer("first_trajectory",start_id+w.group*width);q.integer("trajectory_count",width);q.integer("completed",w.completed);q.integer("committed",w.committed);
    q.integer("publication_requested",w.publication_requested);
    q.integer("merge_graphs_before",w.merge_graphs_before);q.integer("merge_graphs_after",w.merge_graphs_after);q.integer("aggregate_admission_bytes",w.aggregate_admission_bytes);q.integer("owned_live_bytes",w.owned_live_bytes);q.integer("retained_virtual_bytes",w.retained_virtual_bytes);
    q.integer("batch_submitted",w.search.submitted);q.integer("batch_succeeded",w.search.succeeded);q.integer("batch_failed",w.search.failed);q.integer("batch_cancelled",w.search.cancelled);
    q.integer("publication_batch_submitted",w.publication.submitted);q.integer("publication_batch_succeeded",w.publication.succeeded);q.integer("publication_batch_failed",w.publication.failed);q.integer("publication_batch_cancelled",w.publication.cancelled);
    q.seconds("group_prepare",w.group_prepare_ns);q.seconds("group_retirement",w.group_retirement_ns);q.seconds("retirement",w.retirement_ns);q.seconds("dispatch",w.dispatch_ns);q.seconds("publication",w.publication_ns);q.seconds("commit",w.commit_ns);q.seconds("total",w.total_ns);wave_work+=w.total_ns;
  }
  p.integer("current_group",metrics.current_group);p.integer("initialized_trajectories",metrics.initialized_trajectories);p.integer("retired_working_owners",metrics.retired_working_owners);p.integer("live_working_owners",metrics.live_working_owners);p.integer("peak_live_working_owners",metrics.peak_live_working_owners);
  p.integer("batch_submitted",metrics.evaluated_jobs);p.integer("batch_succeeded",metrics.succeeded);p.integer("batch_failed",metrics.failed);p.integer("batch_cancelled",metrics.cancelled);
  p.integer("accepted",metrics.accepted);p.integer("ties",metrics.ties);p.integer("worse",metrics.worse);p.integer("valid_trials",metrics.completed_trials);p.integer("query_count",metrics.query_count);
  p.integer("proposal_attempts",attempts);p.integer("invalid_proposals",invalid);p.integer("score",score);p.integer("ua_score",ua);p.integer("original_score",original);p.integer("original_ua_score",original_ua);
  p.integer("publication_eligible",metrics.publication_eligible);p.integer("committed",metrics.committed);p.integer("published_better",metrics.published_better);p.integer("published_equal",metrics.published_equal);p.integer("published_worse",metrics.published_worse);
  p.integer("owned_live_bytes",epoch_live);p.integer("owned_peak_upper_bound_bytes",epoch_peak);p.integer("scratch_peak_upper_bound_bytes",epoch_scratch);p.integer("allocation_count",epoch_allocations);p.integer("tracked_copy_bytes",epoch_copies);
  const auto retained_virtual=metrics.retained_virtual_bytes+output.metrics.virtual_bytes,retained_index=metrics.retained_index_bytes+output.genome_storage.index_bytes();
  p.integer("retained_virtual_bytes",retained_virtual);p.integer("retained_index_bytes",retained_index);p.integer("virtual_peak_upper_bound_bytes",metrics.virtual_peak_upper_bound_bytes+output.metrics.virtual_bytes);
  const auto output_planned=output.metrics.planned_bytes,output_reserved=output.metrics.reserved_bytes,output_metadata=output.metrics.metadata_bytes;
  const auto output_index=output.genome_storage.index_bytes(),output_virtual=output.metrics.virtual_bytes;
  p.integer("acquired_planned_bytes",metrics.acquired_planned_bytes+output_planned);p.integer("acquired_reserved_bytes",metrics.acquired_reserved_bytes+output_reserved);p.integer("acquired_metadata_bytes",metrics.acquired_metadata_bytes+output_metadata);p.integer("acquired_index_bytes",metrics.acquired_index_bytes+output_index);p.integer("acquired_working_index_bytes",metrics.acquired_working_index_bytes);p.integer("acquired_virtual_bytes",metrics.acquired_virtual_bytes+output_virtual);
  geometry(p,"source",source);geometry(p,"output",output);p.integer("merge_planned_bytes",merge.planned_bytes);p.integer("merge_reserved_bytes",merge.reserved_bytes);p.integer("merge_metadata_bytes",merge.metadata_bytes);p.integer("merge_index_bytes",merge.index_bytes);p.integer("merge_virtual_bytes",merge.virtual_bytes);
#define MERGE(name) p.integer("merge_" #name,merge.name)
  MERGE(graphs_added);MERGE(source_nodes);MERGE(source_edges);MERGE(duplicate_nodes);MERGE(duplicate_edges);MERGE(anchored_calls);MERGE(anchored_successes);MERGE(anchored_failures);MERGE(anchored_local_nodes);MERGE(anchored_local_edges);MERGE(anchored_outside_node_scans);MERGE(anchored_outside_edge_scans);MERGE(anchored_outside_nodes);MERGE(anchored_outside_edges);
#undef MERGE
#define CONSUMER(name) p.integer("consumer_" #name,consumer.name)
  CONSUMER(nodes);CONSUMER(edges);CONSUMER(leaves);CONSUMER(samples);CONSUMER(annotations);CONSUMER(mutations);CONSUMER(alleles);CONSUMER(text_bytes);CONSUMER(genome_entries);CONSUMER(signature);
#undef CONSUMER
  const auto retiring=clock_ns();session.~anchored_retained_session();::new(static_cast<void*>(&session))anchored_retained_session{};
  output.~graph();::new(static_cast<void*>(&output))graph{};source.~graph();::new(static_cast<void*>(&source))graph{};input.~input_source();::new(static_cast<void*>(&input))input_source{};
  const auto retirement=clock_ns()-retiring;
  if(source_memory.current()||controller.current()||output_memory.current())return fail(err,errc::invalid_graph,epoch,"retired epoch retains source/controller/output charges");
  const auto total=completed-started-excluded+retirement;
  const auto accounted=(loaded-started)+(initialized-loaded)+wave_work+metrics.final_snapshot_ns+metrics.final_validation_ns+(completed-finalized)+retirement;
  if(accounted>total)return fail(err,errc::invalid_graph,epoch,"retained session phase times exceed work wall");
  p.seconds("source_load",loaded-started);p.seconds("session_initialize",initialized-loaded);p.seconds("source_prepare",metrics.source_prepare_ns);p.seconds("merge_bind",metrics.merger_prepare_ns);p.seconds("runtime_prepare",metrics.executor_prepare_ns);p.seconds("slot_prepare",metrics.slot_prepare_ns);
  p.seconds("group_prepare",metrics.group_prepare_ns);p.seconds("group_retirement",metrics.group_retirement_ns);p.seconds("wave",wave_work);p.seconds("trajectory_batch",metrics.dispatch_ns);p.seconds("publication_batch",metrics.publication_ns);p.seconds("merge",metrics.commit_ns);p.seconds("wave_retirement",metrics.retirement_ns);
  p.seconds("snapshot",metrics.final_snapshot_ns);p.seconds("validation",metrics.final_validation_ns);p.seconds("consumer",completed-finalized);p.seconds("epoch_retirement",retirement);
  p.seconds("total",total);p.seconds("phase_accounted",accounted);p.seconds("phase_residual",total-accounted);p.seconds("export",proof.elapsed-exports_before);
  p.seconds("trajectory_work",trajectory_work);p.seconds("publication_work",publication_work);p.seconds("query_work",query_work);p.seconds("proposal_work",proposal_work);p.seconds("decision_work",decision_work);
  all.executed_waves+=prefix_waves;all.valid_trials+=metrics.completed_trials;all.queries+=metrics.query_count;all.accepted+=metrics.accepted;all.ties+=metrics.ties;all.worse+=metrics.worse;all.attempts+=attempts;all.invalid+=invalid;
  all.allocations+=epoch_allocations;all.copies+=epoch_copies;maximum(all.live,epoch_live);maximum(all.peak,epoch_peak);maximum(all.scratch,epoch_scratch);maximum(all.retained_virtual,retained_virtual);maximum(all.retained_index,retained_index);
  maximum(all.virtual_peak,metrics.virtual_peak_upper_bound_bytes+retained_virtual-metrics.retained_virtual_bytes);maximum(all.admission,metrics.aggregate_admission_bytes);
  all.acquired_planned+=metrics.acquired_planned_bytes+output_planned;all.acquired_reserved+=metrics.acquired_reserved_bytes+output_reserved;all.acquired_metadata+=metrics.acquired_metadata_bytes+output_metadata;
  all.acquired_index+=metrics.acquired_index_bytes+output_index;all.acquired_working_index+=metrics.acquired_working_index_bytes;all.acquired_virtual+=metrics.acquired_virtual_bytes+output_virtual;
  // Output geometry was printed/captured while alive and has now been retired.
  all.load_ns+=loaded-started;all.initialize_ns+=initialized-loaded;all.source_prepare_ns+=metrics.source_prepare_ns;all.bind_ns+=metrics.merger_prepare_ns;all.runtime_ns+=metrics.executor_prepare_ns;all.slot_ns+=metrics.slot_prepare_ns;
  all.group_prepare_ns+=metrics.group_prepare_ns;all.group_retirement_ns+=metrics.group_retirement_ns;
  all.current_group=metrics.current_group;all.initialized_trajectories=metrics.initialized_trajectories;all.retired_working_owners=metrics.retired_working_owners;all.live_working_owners=metrics.live_working_owners;all.peak_live_working_owners=metrics.peak_live_working_owners;
  all.planned_publications+=metrics.planned_publications;all.requested_publications+=metrics.requested_publications;all.skipped_publications+=metrics.skipped_publications;all.committed_publications+=metrics.committed;
  all.wave_ns+=wave_work;all.trajectory_ns+=metrics.dispatch_ns;all.publication_ns+=metrics.publication_ns;all.merge_ns+=metrics.commit_ns;all.wave_retirement_ns+=metrics.retirement_ns;
  all.snapshot_ns+=metrics.final_snapshot_ns;all.validation_ns+=metrics.final_validation_ns;all.consumer_ns+=completed-finalized;all.epoch_retirement_ns+=retirement;all.total_ns+=total;all.accounted_ns+=accounted;all.residual_ns+=total-accounted;
  all.trajectory_work_ns+=trajectory_work;all.publication_work_ns+=publication_work;all.query_work_ns+=query_work;all.proposal_work_ns+=proposal_work;all.decision_work_ns+=decision_work;
  all.final_score=score;all.final_ua=ua;all.original_score=original;all.original_ua=original_ua;all.final_merge_graphs=merge.graphs_added;all.merge_graphs_sum+=merge.graphs_added;return true;
}
int run(const configuration& c) {
  error err{};auto failed=[&]{fprintf(stderr,"ogi_phylo_anchored_retained_groups: %s (code %u, offset %llu)\n",err.message,unsigned(err.code),(unsigned long long)err.offset);return 1;};
  uint64_t per_slot{},private_bytes{},reserve{},proof_reserve=c.prefix?proof_bytes:0,complete{};
  if(!checked_add(c.seed_bytes,c.working_bytes,per_slot)||!checked_add(per_slot,c.score_bytes,per_slot)||!checked_mul(width,per_slot,private_bytes)||
     !checked_add(c.source_bytes,c.controller_bytes,reserve)||!checked_add(reserve,private_bytes,reserve)||!checked_add(reserve,c.merge_bytes,reserve)||!checked_add(reserve,c.output_bytes,reserve)||!checked_add(reserve,proof_reserve,complete)){
    fail(err,errc::overflow,0,"retained session complete quota overflow");return failed();}
  if(complete>c.aggregate_bytes){fail(err,errc::resource_limit,0,"retained session complete quota plus proof budget exceeded");return failed();}
  exports proof{c};totals all{};constexpr uint64_t epochs=1;
  if(!run_epoch(c,0,total_waves,reserve,proof,all,err))return failed();
  printer p{};snprintf(p.prefix,sizeof(p.prefix),"anchored_retained_groups_");
  p.text("execution","grouped-persistent");p.text("initialization",c.initialization==anchored_working_initialization::borrowed?"borrowed":"owned");p.text("leaf_access",c.leaf_access==working_fitch_leaf_access::stream?"stream":"point");
  p.text("storage",c.storage==storage_backend::chain?"chain":"cdra");p.text("genomes",c.genomes==genome_mode::shared?"shared":"copied");p.text("mode","direct");p.text("publication_policy","all-chosen-experiment");
  p.integer("publication_stride",c.publication_stride);p.integer("planned_publications",all.planned_publications);p.integer("requested_publications",all.requested_publications);p.integer("skipped_publications",all.skipped_publications);p.integer("committed_publications",all.committed_publications);
  p.integer("workers_requested",c.workers);p.integer("workers_used",width<c.workers?width:c.workers);p.integer("waves",total_waves);p.integer("waves_per_trajectory",waves);p.integer("groups",groups);p.integer("width",width);p.integer("trajectories",trajectory_count);p.integer("sample_start",start_id);p.integer("trials_per_wave",c.operation.trials);p.integer("spr_seed",c.operation.seed);p.integer("attempts",c.operation.attempts);p.integer("generation",c.generation);
  const auto useful_trials=total_waves*width*c.operation.trials,useful_queries=total_waves*width*(c.operation.trials+1);
  p.integer("useful_valid_trials",useful_trials);p.integer("useful_query_count",useful_queries);p.integer("executed_waves",all.executed_waves);p.integer("executed_valid_trials",all.valid_trials);p.integer("executed_query_count",all.queries);
  p.integer("replayed_valid_trials",all.valid_trials-useful_trials);p.integer("replayed_query_count",all.queries-useful_queries);p.integer("source_preparations",epochs);p.integer("executor_preparations",epochs);p.integer("finalizations",epochs);p.integer("epochs",epochs);
  p.integer("aggregate_reserved_bytes",reserve);p.integer("aggregate_limit_bytes",c.aggregate_bytes);p.integer("aggregate_admission_bytes",all.admission);p.integer("proof_reserved_bytes",proof_reserve);p.integer("proof_limit_bytes",proof_reserve);
  p.integer("proof_owned_peak_bytes",proof.memory.peak());p.integer("proof_scratch_peak_bytes",proof.memory.scratch_peak());p.integer("proof_allocation_count",proof.memory.allocation_count());p.integer("proof_tracked_copy_bytes",proof.memory.tracked_copy_bytes());p.integer("proof_owned_live_bytes",proof.memory.current());
  p.integer("current_group",all.current_group);p.integer("initialized_trajectories",all.initialized_trajectories);p.integer("retired_working_owners",all.retired_working_owners);p.integer("live_working_owners",all.live_working_owners);p.integer("peak_live_working_owners",all.peak_live_working_owners);
  p.integer("accepted",all.accepted);p.integer("ties",all.ties);p.integer("worse",all.worse);p.integer("proposal_attempts",all.attempts);p.integer("invalid_proposals",all.invalid);p.integer("score",all.final_score);p.integer("ua_score",all.final_ua);p.integer("original_score",all.original_score);p.integer("original_ua_score",all.original_ua);
  p.integer("allocation_count",all.allocations);p.integer("tracked_copy_bytes",all.copies);p.integer("owned_live_bytes",all.live);p.integer("owned_peak_upper_bound_bytes",all.peak);p.integer("scratch_peak_upper_bound_bytes",all.scratch);p.integer("retained_virtual_bytes",all.retained_virtual);p.integer("retained_index_bytes",all.retained_index);p.integer("virtual_peak_upper_bound_bytes",all.virtual_peak);
  p.integer("acquired_planned_bytes",all.acquired_planned);p.integer("acquired_reserved_bytes",all.acquired_reserved);p.integer("acquired_metadata_bytes",all.acquired_metadata);p.integer("acquired_index_bytes",all.acquired_index);p.integer("acquired_working_index_bytes",all.acquired_working_index);p.integer("acquired_virtual_bytes",all.acquired_virtual);
  p.integer("merge_graphs_added",all.final_merge_graphs);p.integer("merge_graphs_added_sum",all.merge_graphs_sum);
  p.seconds("source_load",all.load_ns);p.seconds("session_initialize",all.initialize_ns);p.seconds("source_prepare",all.source_prepare_ns);p.seconds("merge_bind",all.bind_ns);p.seconds("runtime_prepare",all.runtime_ns);p.seconds("slot_prepare",all.slot_ns);
  p.seconds("group_prepare",all.group_prepare_ns);p.seconds("group_retirement",all.group_retirement_ns);p.seconds("wave",all.wave_ns);p.seconds("trajectory_batch",all.trajectory_ns);p.seconds("publication_batch",all.publication_ns);p.seconds("merge",all.merge_ns);p.seconds("wave_retirement",all.wave_retirement_ns);
  p.seconds("snapshot",all.snapshot_ns);p.seconds("validation",all.validation_ns);p.seconds("consumer",all.consumer_ns);p.seconds("epoch_retirement",all.epoch_retirement_ns);p.seconds("total",all.total_ns);p.seconds("phase_accounted",all.accounted_ns);p.seconds("phase_residual",all.residual_ns);p.seconds("export",proof.elapsed);
  p.seconds("trajectory_work",all.trajectory_work_ns);p.seconds("publication_work",all.publication_work_ns);p.seconds("query_work",all.query_work_ns);p.seconds("proposal_work",all.proposal_work_ns);p.seconds("decision_work",all.decision_work_ns);
  struct rusage resource{};if(!getrusage(RUSAGE_SELF,&resource)){
    p.integer("peak_rss_kib",uint64_t(resource.ru_maxrss));p.integer("minor_faults",uint64_t(resource.ru_minflt));p.integer("major_faults",uint64_t(resource.ru_majflt));p.integer("voluntary_context_switches",uint64_t(resource.ru_nvcsw));p.integer("involuntary_context_switches",uint64_t(resource.ru_nivcsw));
    p.seconds("user",uint64_t(resource.ru_utime.tv_sec)*1000000000+uint64_t(resource.ru_utime.tv_usec)*1000);p.seconds("system",uint64_t(resource.ru_stime.tv_sec)*1000000000+uint64_t(resource.ru_stime.tv_usec)*1000);
  }
  return 0;
}
}
int main(int argc,char** argv){configuration c{};if(!parse(argc,argv,c)){usage(stderr);return 2;}return run(c);}
