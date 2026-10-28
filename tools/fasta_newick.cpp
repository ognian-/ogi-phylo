#include <ogi_phylo/fasta_newick.hpp>
#include <ogi_phylo/fitch.hpp>
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace {
struct configuration {
  const char* fasta{};
  const char* newick{};
  const char* reference{};
  const char* output{};
  uint64_t source_bytes{uint64_t{512}<<20},score_bytes{uint64_t{128}<<20};
  uint64_t output_bytes{uint64_t{512}<<20},writer_bytes{uint64_t{128}<<10};
  uint64_t max_record_bytes{uint64_t{64}<<20},max_nodes{100000000},max_edges{400000000};
  storage_backend storage{storage_backend::chain};
  uint32_t workers{1};
  input_limits input{};
  fitch_options fitch{};
};
void usage(FILE* output) noexcept {
  fputs("usage: ogi_phylo_fasta_newick --fasta PATH --newick PATH --reference PATH --output PATH [options]\n"
    "  --source-bytes N     loader/owned source budget (default 512 MiB)\n"
    "  --score-bytes N      Fitch initialization/exact verification scratch (128 MiB)\n"
    "  --output-bytes N     assigned graph plus generation scratch (512 MiB)\n"
    "  --writer-bytes N     exclusive native-PB writer scratch (128 KiB)\n"
    "  --storage chain|cdra --workers 1|4\n"
    "  --max-input-bytes N  EACH encoded/decoded input cap (default 1 TiB)\n"
    "  --max-spool-bytes N  EACH temporary input spool cap (default 1 TiB)\n"
    "  --max-record-bytes N EACH FASTA record/raw reference/Newick cap (64 MiB)\n"
    "  --max-nodes N --max-edges N\n"
    "  --tile-sites N --max-active-sites N --max-node-site-work N\n"
    "FASTA and decoded Newick leaf names must match exactly, with no missing/extra records.\n"
    "All sequences require equal nonzero reference width and concrete A/C/G/T; N/IUPAC/gaps reject.\n"
    "Reference is one-record FASTA or raw sequence. At most one input may be stdin ('-').\n"
    "Internal Newick labels are retained in owned source/assigned graphs; branch lengths are not objective weights.\n"
    "The native PB output projects primary samples/reference/edge payloads, omitting internal labels and original Newick spelling.\n"
    "Output is exclusively created; a write/close failure may leave a new partial file.\n",output);
}
bool number(const char* text, uint64_t& value) noexcept {
  if (!text || !*text) return false;
  value=0;
  for (;*text;++text) {
    if (*text<'0' || *text>'9' || value>(__UINT64_MAX__-uint64_t(*text-'0'))/10) return false;
    value=value*10+uint64_t(*text-'0');
  }
  return true;
}
bool arguments(int argc, char** argv, configuration& result) noexcept {
  for (int i=1;i<argc;++i) {
    const auto* key=argv[i];
    if (i+1==argc) return false;
    const auto* value=argv[++i];
    const char** path{};
    if (!strcmp(key,"--fasta")) path=&result.fasta;
    else if (!strcmp(key,"--newick")) path=&result.newick;
    else if (!strcmp(key,"--reference")) path=&result.reference;
    else if (!strcmp(key,"--output")) path=&result.output;
    if (path) {if (*path || !*value) return false; *path=value; continue;}
    if (!strcmp(key,"--storage")) {
      if (!strcmp(value,"chain")) result.storage=storage_backend::chain;
      else if (!strcmp(value,"cdra")) result.storage=storage_backend::cdra;
      else return false;
      continue;
    }
    uint64_t parsed{}; if (!number(value,parsed)) return false;
    if (!strcmp(key,"--source-bytes")) result.source_bytes=parsed;
    else if (!strcmp(key,"--score-bytes")) result.score_bytes=parsed;
    else if (!strcmp(key,"--output-bytes")) result.output_bytes=parsed;
    else if (!strcmp(key,"--writer-bytes")) result.writer_bytes=parsed;
    else if (!strcmp(key,"--max-input-bytes")) result.input.max_input_bytes=parsed;
    else if (!strcmp(key,"--max-spool-bytes")) result.input.max_spool_bytes=parsed;
    else if (!strcmp(key,"--max-record-bytes")) result.max_record_bytes=parsed;
    else if (!strcmp(key,"--max-nodes")) result.max_nodes=parsed;
    else if (!strcmp(key,"--max-edges")) result.max_edges=parsed;
    else if (!strcmp(key,"--tile-sites")) result.fitch.tile_sites=parsed;
    else if (!strcmp(key,"--max-active-sites")) result.fitch.max_active_sites=parsed;
    else if (!strcmp(key,"--max-node-site-work")) result.fitch.max_node_site_work=parsed;
    else if (!strcmp(key,"--workers") && (parsed==1 || parsed==4)) result.workers=uint32_t(parsed);
    else return false;
  }
  if (!result.fasta || !result.newick || !result.reference || !result.output || !strcmp(result.output,"-")) return false;
  return unsigned(!strcmp(result.fasta,"-"))+unsigned(!strcmp(result.newick,"-"))+unsigned(!strcmp(result.reference,"-"))<=1;
}
void integer(const char* key, uint64_t value) noexcept {
  printf("%s\t%llu\n",key,static_cast<unsigned long long>(value));
}
bool convert(const configuration& config, memory_budget& source_memory, memory_budget& score_memory,
             memory_budget& output_memory, memory_budget& writer_memory, error& err, const char*& stage) noexcept {
  graph assigned{}; fasta_newick_metrics loaded{}; fitch_metrics assignment{}; fitch_validation_metrics verified{};
  input_metrics input[3]{};
  {
    graph source{};
    load_options source_options{.memory=&source_memory,.storage=config.storage,.workers=config.workers,
      .max_record_bytes=config.max_record_bytes,.max_nodes=config.max_nodes,.max_edges=config.max_edges};
    {
      input_source fasta{},newick{},reference{};
      stage="alignment input";
      if (!fasta.open(config.fasta,config.input,source_memory,err)) return false;
      stage="Newick input";
      if (!newick.open(config.newick,config.input,source_memory,err)) return false;
      stage="reference input";
      if (!reference.open(config.reference,config.input,source_memory,err)) return false;
      input[0]=fasta.metrics(); input[1]=newick.metrics(); input[2]=reference.metrics();
      stage="FASTA/Newick loading";
      if (!load_fasta_newick(fasta.view(),newick.view(),reference.view(),source_options,source,err,loaded)) return false;
    } // Input mappings/spools have died before scientific assignment.
    tree_fitch owner{};
    load_options score_options=source_options; score_options.memory=&score_memory;
    load_options output_options=source_options; output_options.memory=&output_memory;
    stage="Fitch initialization";
    if (!owner.initialize(source,score_options,err)) return false;
    stage="Fitch assignment";
    if (!owner.reassign(assigned,output_options,config.fitch,assignment,err)) return false;
    stage="Fitch verification";
    if (!owner.verify(assigned,score_options,config.fitch,err,&verified)) return false;
  } // Source, its labels/reference and the Fitch owner die before publication.
  native_save_metrics saved{};
  stage="output publication";
  if (!save_native(assigned,config.output,writer_memory,err,saved)) return false;
  integer("records",loaded.records); integer("leaves",loaded.leaves); integer("sites",loaded.sites);
  integer("source_nodes",loaded.nodes); integer("source_edges",loaded.edges); integer("source_mutations",loaded.mutations);
  integer("loader_workspace_bytes",loaded.workspace_bytes);
  integer("assignment_score",assignment.score); integer("assignment_ua_score",assignment.ua_score);
  integer("assigned_mutations",assignment.mutations); integer("verified_score",verified.score);
  integer("output_bytes",saved.bytes_written);
  integer("source_peak_bytes",source_memory.peak()); integer("score_peak_bytes",score_memory.peak());
  integer("output_peak_bytes",output_memory.peak()); integer("writer_peak_bytes",writer_memory.peak());
  constexpr const char* names[]{"fasta","newick","reference"};
  for (unsigned i=0;i<3;++i) {
    printf("%s_source_bytes\t%llu\n",names[i],static_cast<unsigned long long>(input[i].source_bytes));
    printf("%s_decoded_bytes\t%llu\n",names[i],static_cast<unsigned long long>(input[i].decoded_bytes));
    printf("%s_compressed\t%u\n",names[i],unsigned(input[i].compressed));
  }
  stage="conversion response";
  return fflush(stdout)==0 || fail(err,errc::io,0,"conversion response write failed after output publication");
}
}  // namespace

int main(int argc, char** argv) {
  if (argc==2 && (!strcmp(argv[1],"--help") || !strcmp(argv[1],"-h"))) {usage(stdout);return 0;}
  configuration config{};
  if (!arguments(argc,argv,config)) {usage(stderr);return 2;}
  memory_budget source{config.source_bytes},score{config.score_bytes},output{config.output_bytes},writer{config.writer_bytes};
  error err{};
  const char* stage="conversion";
  const auto converted=convert(config,source,score,output,writer,err,stage);
  if (!converted) fprintf(stderr,"fasta-newick: %s: %s (code %u, offset %llu); any newly created output may be partial\n",
    stage,err.message,unsigned(err.code),static_cast<unsigned long long>(err.offset));
  if (source.current() || score.current() || output.current() || writer.current()) {
    fputs("fasta-newick: owned storage did not drain\n",stderr);return 1;
  }
  return converted?0:1;
}
