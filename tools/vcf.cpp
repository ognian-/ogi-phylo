#include <ogi_phylo/vcf.hpp>
#include <ogi_phylo/fitch.hpp>
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace {
struct configuration {
  const char *input{},*vcf{},*chrom{},*output{};
  uint64_t source_bytes{uint64_t{512}<<20},overlay_bytes{uint64_t{512}<<20},score_bytes{uint64_t{128}<<20};
  uint64_t output_bytes{uint64_t{512}<<20},writer_bytes{uint64_t{128}<<10};
  uint64_t max_record_bytes{uint64_t{64}<<20},max_nodes{100000000},max_edges{400000000};
  storage_backend storage{storage_backend::chain};uint32_t workers{1};
  input_limits limits{};fitch_options algorithm{};
};
void usage(FILE* output) noexcept {
  fputs("usage: ogi_phylo_vcf --input SOURCE.pb --vcf PATH --chrom NAME --output PATH [options]\n"
    "  --source-bytes N --overlay-bytes N --output-bytes N  separate owned limits (512 MiB each)\n"
    "  --score-bytes N      Fitch initialization/verification scratch (128 MiB)\n"
    "  --writer-bytes N     exclusive native-PB writer scratch (128 KiB)\n"
    "  --storage chain|cdra --workers 1|4\n"
    "  --max-input-bytes N --max-spool-bytes N  EACH source cap (default 1 TiB)\n"
    "  --max-record-bytes N EACH VCF line/native record (64 MiB)\n"
    "  --max-nodes N --max-edges N\n"
    "  --tile-sites N --max-active-sites N --max-node-site-work N\n"
    "Requires a concrete reference-UA TREE and uniquely mapped single-identity selected leaves.\n"
    "--chrom explicitly maps one VCF contig to the source reference, independently of reference_id.\n"
    "GT may occur anywhere in FORMAT: haploid or homozygous diploid /| only; GT0 clears old variation.\n"
    "Unmentioned samples/sites remain; missing/uncertain/heterozygous calls, indels and IUPAC reject.\n"
    "QUAL/FILTER/INFO and non-GT fields are ignored; no quality filtering is implicit.\n"
    "The overlay preserves topology/labels/weight bits; existing Fitch reassigns ancestors before PB output.\n"
    "Canonical mutations omit old mutation annotations; native PB also omits internal labels/original Newick.\n"
    "Output is exclusively created; a write/close failure may leave a new partial file.\n",output);
}
bool number(const char* text,uint64_t& value) noexcept {
  if(!text||!*text)return false;
  value=0;
  for(;*text;++text){if(*text<'0'||*text>'9'||value>(__UINT64_MAX__-uint64_t(*text-'0'))/10)return false;
    value=value*10+uint64_t(*text-'0');}return true;
}
bool arguments(int argc,char** argv,configuration& config) noexcept {
  for(int i=1;i<argc;++i){const auto* key=argv[i];if(i+1==argc)return false;const auto* value=argv[++i];
    const char** path{};
    if(!strcmp(key,"--input"))path=&config.input;else if(!strcmp(key,"--vcf"))path=&config.vcf;
    else if(!strcmp(key,"--chrom"))path=&config.chrom;else if(!strcmp(key,"--output"))path=&config.output;
    if(path){if(*path||!*value)return false;*path=value;continue;}
    if(!strcmp(key,"--storage")){if(!strcmp(value,"chain"))config.storage=storage_backend::chain;
      else if(!strcmp(value,"cdra"))config.storage=storage_backend::cdra;else return false;continue;}
    uint64_t parsed{};if(!number(value,parsed))return false;
    if(!strcmp(key,"--source-bytes"))config.source_bytes=parsed;
    else if(!strcmp(key,"--overlay-bytes"))config.overlay_bytes=parsed;
    else if(!strcmp(key,"--score-bytes"))config.score_bytes=parsed;
    else if(!strcmp(key,"--output-bytes"))config.output_bytes=parsed;
    else if(!strcmp(key,"--writer-bytes"))config.writer_bytes=parsed;
    else if(!strcmp(key,"--max-input-bytes"))config.limits.max_input_bytes=parsed;
    else if(!strcmp(key,"--max-spool-bytes"))config.limits.max_spool_bytes=parsed;
    else if(!strcmp(key,"--max-record-bytes"))config.max_record_bytes=parsed;
    else if(!strcmp(key,"--max-nodes"))config.max_nodes=parsed;
    else if(!strcmp(key,"--max-edges"))config.max_edges=parsed;
    else if(!strcmp(key,"--tile-sites"))config.algorithm.tile_sites=parsed;
    else if(!strcmp(key,"--max-active-sites"))config.algorithm.max_active_sites=parsed;
    else if(!strcmp(key,"--max-node-site-work"))config.algorithm.max_node_site_work=parsed;
    else if(!strcmp(key,"--workers")&&(parsed==1||parsed==4))config.workers=uint32_t(parsed);
    else return false;}
  return config.input&&config.vcf&&config.chrom&&config.output&&strcmp(config.output,"-")&&
    unsigned(!strcmp(config.input,"-"))+unsigned(!strcmp(config.vcf,"-"))<=1;
}
void integer(const char* key,uint64_t value) noexcept {printf("%s\t%llu\n",key,static_cast<unsigned long long>(value));}
bool convert(const configuration& config,memory_budget& source_memory,memory_budget& overlay_memory,
             memory_budget& score_memory,memory_budget& output_memory,memory_budget& writer_memory,
             const char*& stage,error& err) noexcept {
  graph assigned{};vcf_metrics overlay{};fitch_metrics assignment{};fitch_validation_metrics verification{};
  input_metrics observed[2]{};
  load_options options{.memory=&source_memory,.storage=config.storage,.workers=config.workers,
    .max_record_bytes=config.max_record_bytes,.max_nodes=config.max_nodes,.max_edges=config.max_edges};
  {
    graph applied{};
    {
      graph source{};input_source input{},vcf{};
      stage="source input";if(!input.open(config.input,config.limits,source_memory,err))return false;
      stage="VCF input";if(!vcf.open(config.vcf,config.limits,source_memory,err))return false;
      observed[0]=input.metrics();observed[1]=vcf.metrics();
      stage="native source loading";if(!load_native(input.view(),options,source,err)||!finalize_graph(source,options,err))return false;
      auto output=options;output.memory=&overlay_memory;stage="VCF overlay";
      if(!apply_vcf_snps(source,vcf.view(),{reinterpret_cast<const uint8_t*>(config.chrom),strlen(config.chrom)},output,applied,err,overlay))return false;
    } // Original graph and both input owners die before assignment.
    tree_fitch owner{};auto score=options;score.memory=&score_memory;
    auto output=options;output.memory=&output_memory;
    stage="Fitch initialization";if(!owner.initialize(applied,score,err))return false;
    stage="Fitch assignment";if(!owner.reassign(assigned,output,config.algorithm,assignment,err))return false;
    stage="Fitch verification";if(!owner.verify(assigned,score,config.algorithm,err,&verification))return false;
  } // Independently owned overlay and Fitch owner die before publication.
  native_save_metrics saved{};stage="output publication";
  if(!save_native(assigned,config.output,writer_memory,err,saved))return false;
  integer("sample_columns",overlay.sample_columns);integer("records",overlay.records);integer("calls",overlay.calls);
  integer("reference_calls",overlay.reference_calls);integer("changed_calls",overlay.changed_calls);integer("changed_leaves",overlay.changed_leaves);
  integer("source_nodes",overlay.nodes);integer("source_edges",overlay.edges);integer("overlay_mutations",overlay.mutations);
  integer("overlay_workspace_bytes",overlay.workspace_bytes);integer("assignment_score",assignment.score);
  integer("assignment_ua_score",assignment.ua_score);integer("assigned_mutations",assignment.mutations);
  integer("verified_score",verification.score);integer("output_bytes",saved.bytes_written);
  integer("source_peak_bytes",source_memory.peak());integer("overlay_peak_bytes",overlay_memory.peak());
  integer("score_peak_bytes",score_memory.peak());integer("output_peak_bytes",output_memory.peak());integer("writer_peak_bytes",writer_memory.peak());
  constexpr const char* names[]{"input","vcf"};
  for(unsigned i=0;i<2;++i){printf("%s_source_bytes\t%llu\n",names[i],static_cast<unsigned long long>(observed[i].source_bytes));
    printf("%s_decoded_bytes\t%llu\n",names[i],static_cast<unsigned long long>(observed[i].decoded_bytes));
    printf("%s_compressed\t%u\n",names[i],unsigned(observed[i].compressed));}
  stage="conversion response";return fflush(stdout)==0||fail(err,errc::io,0,"VCF response write failed after publication");
}
}  // namespace

int main(int argc,char** argv) {
  if(argc==2&&(!strcmp(argv[1],"--help")||!strcmp(argv[1],"-h"))){usage(stdout);return 0;}
  configuration config{};if(!arguments(argc,argv,config)){usage(stderr);return 2;}
  memory_budget source{config.source_bytes},overlay{config.overlay_bytes},score{config.score_bytes},output{config.output_bytes},writer{config.writer_bytes};
  error err{};const char* stage="conversion";
  const auto complete=convert(config,source,overlay,score,output,writer,stage,err);
  if(!complete)fprintf(stderr,"vcf: %s: %s (code %u, offset %llu); any newly created output may be partial\n",
    stage,err.message,unsigned(err.code),static_cast<unsigned long long>(err.offset));
  if(source.current()||overlay.current()||score.current()||output.current()||writer.current()){
    fputs("vcf: owned storage did not drain\n",stderr);return 1;}
  return complete?0:1;
}
