// Bounded fixture exporter for the public caller's separate smoke qualification.
// No caller implementation or new production CPP is used as an oracle.
#include "fixtures.hpp"
#include <ogi_phylo/fitch.hpp>
#include <ogi_phylo/save_native.hpp>
#include <sys/stat.h>
#include <errno.h>
#include <stdio.h>

int main(int argc,char** argv){
 using namespace grammar_port_test;
 if(argc!=2){fprintf(stderr,"usage: %s NEW_DIRECTORY\n",argv[0]);return 2;}
 char source_path[4096]{},witness_path[4096]{};
 const int a=snprintf(source_path,sizeof source_path,"%s/SOURCE.pb",argv[1]);
 const int b=snprintf(witness_path,sizeof witness_path,"%s/WITNESS.pb",argv[1]);
 if(!argv[1][0]||a<0||b<0||size_t(a)>=sizeof source_path||size_t(b)>=sizeof witness_path){fputs("fixture export: path too long or empty\n",stderr);return 2;}
 if(mkdir(argv[1],0700)!=0){fprintf(stderr,"fixture export: exclusive mkdir failed errno=%d\n",errno);return 2;}
 stage="grammar-port-caller-smoke-fixture-export";
 const auto f=coherent_outside();const auto truth=exhaustive(f);
 NC_CHECK(truth.count==4&&truth.minimum==7&&truth.independent_site_minimum==6);
 harness h{f};auto& err=h.err;const auto before=fingerprint(h.source);
 dag_fitch_chart_metrics chart{};GP_CALL(h.inside.inspect(chart,err));NC_CHECK(chart.completed&&chart.optimal&&chart.best_score==7);
 memory_budget selected_memory{32*mib},witness_memory{32*mib},verify_memory{32*mib},writer{mib};
 graph selected,witness;dag_fitch_chart_witness_metrics emitted{};
 GP_CALL(h.inside.materialize_source_witness(selected,options(selected_memory),h.scratch,emitted,err));
 NC_CHECK(emitted.completed&&!h.scratch.current());exact_leaf_observations(f,selected,err);
 const auto concrete=exhaustive(graph_fixture(f,selected));NC_CHECK(concrete.count==1&&concrete.minimum==7);
 tree_fitch scorer;GP_CALL(scorer.initialize(selected,options(selected_memory),err));fitch_metrics assigned{};
 GP_CALL(scorer.reassign(witness,options(witness_memory),{},assigned,err));NC_CHECK(assigned.score==7);
 fitch_validation_metrics checked{};GP_CALL(scorer.verify(witness,options(verify_memory),{},err,&checked));
 NC_CHECK(checked.score==7&&checked.ua_score==assigned.ua_score&&!verify_memory.current());exact_leaf_observations(f,witness,err);
 GP_CALL(validate_semantics(witness,options(verify_memory),err));NC_CHECK(!verify_memory.current()&&fingerprint(h.source)==before);
 native_save_metrics source_saved{},witness_saved{};
 GP_CALL(save_native(h.source,source_path,writer,err,source_saved));NC_CHECK(!writer.current()&&source_saved.bytes_written>0);
 GP_CALL(save_native(witness,witness_path,writer,err,witness_saved));NC_CHECK(!writer.current()&&witness_saved.bytes_written>0&&fingerprint(h.source)==before);
 printf("{\"complete\":true,\"leaves\":8,\"sites\":2,\"source_optimum\":7,\"witness_score\":7,\"witness_ua\":%llu}\n",static_cast<unsigned long long>(assigned.ua_score));
 return 0;
}
