#include "productive_fixture.hpp"
#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/larch3_frontend.hpp>
#include <ogi_phylo/larch3_rs_refinement.hpp>
#include <sys/stat.h>
namespace t=app388;namespace d=delivery_fixture;using namespace ogi_phylo;using namespace ogi_phylo::larch3;
namespace {
bool equal(object_handle a,object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
struct budget_values {uint64_t value[7]{};};
budget_values observe(const memory_budget& m){return {{m.limit(),m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()}};}
void unchanged(const budget_values& a,const budget_values& b){for(unsigned n=0;n<7;++n)A388(a.value[n]==b.value[n]);}
struct capture {
 const t::model* data{};const d::terminal_payload* original{};object_handle source{},result[2]{};
 uint64_t count{},owned[2]{};t::model endpoint[2]{};char path[2][1024]{};memory_budget writer{64*t::mib};
 static void published(void* user,const spr_whole_publication& event)noexcept{
  auto& sink=*static_cast<capture*>(user);A388(sink.count<2&&event.whole&&event.whole->memory&&equal(event.source,sink.source)&&!equal(event.source,event.result));
  const auto before=observe(*event.whole->memory);A388(event.whole->memory!=&sink.writer);d::assigned(*event.whole,*sink.data);d::included(*sink.original,*event.whole,*sink.data);
  const auto model=d::logical_model(*event.whole,*sink.data);const auto truth=t::score(model);A388(truth.total==3&&!truth.ua&&event.score==truth.total&&event.ua_score==truth.ua);
  error e{};native_save_metrics saved{};A388(save_native(*event.whole,sink.path[sink.count],sink.writer,e,saved)&&!sink.writer.current());unchanged(before,observe(*event.whole->memory));
  struct stat st{};A388(!::stat(sink.path[sink.count],&st)&&S_ISREG(st.st_mode)&&st.st_size>0);
  sink.result[sink.count]=event.result;sink.owned[sink.count]=before.value[1];sink.endpoint[sink.count]=model;++sink.count;
 }
};
workspace_options settings(capture& sink){
 workspace_options out{};out.workers=1;out.aggregate_bytes=uint64_t{2}<<30;out.controller_bytes=32*t::mib;out.seed_bytes=32*t::mib;out.working_bytes=64*t::mib;out.score_bytes=64*t::mib;out.output_bytes=64*t::mib;
 out.tile_sites=2;out.max_active_sites=16;out.max_node_site_work=4000000;out.radius_scoring=working_fitch_scoring::affected_ancestors;
 out.spr_numeric_source_removal=true;out.spr_productive_optimizer=true;out.spr_optimizer.radius=2;out.spr_optimizer.max_passes=256;out.spr_optimizer.max_commits=128;
 out.spr_optimizer.source_batch=4;out.spr_optimizer.max_source_visits=100000;out.spr_optimizer.max_pairs=1000000;out.spr_optimizer.max_scan_ns=0;out.spr_publications={capture::published,&sink};return out;
}
void receipt(const char* path,const t::model& model){d::clade_row rows[t::max_nodes]{};const auto count=d::identity(model,rows);FILE* file=::fopen(path,"wx");A388(file&&::fprintf(file,"ProductiveFrontend1 3 0 %u\n",count)>0);for(unsigned n=0;n<count;++n)A388(::fprintf(file,"%llu %u\n",(unsigned long long)rows[n].mask,rows[n].degree)>0);A388(!::fclose(file));}
bool identifier(char value){return (value>='a'&&value<='z')||(value>='A'&&value<='Z')||(value>='0'&&value<='9')||value=='_';}
uint64_t field(const char* text,const char* key){const auto size=::strlen(key);const char* at=text;
 while((at=::strstr(at,key))){if((at!=text&&identifier(at[-1]))||identifier(at[size])){++at;continue;}const char* value=at+size;while(*value==' '||*value=='\t'||*value=='='||*value==':')++value;A388(*value>='0'&&*value<='9');uint64_t result{};while(*value>='0'&&*value<='9'){uint64_t product{};A388(checked_mul(result,uint64_t{10},product)&&checked_add(product,uint64_t(*value-'0'),result));++value;}return result;
 }A388(false);return 0;
}
void dispatch(workspace& w,capture& sink){
 memory_budget parser{16*t::mib};
 {command_frontend front{parser};error e{};const char text[]="spr_checkpoint(authored_productive,source_productive,scan(2,1000000,16,1000),retain(128,0,0));";
  A388(front.begin({reinterpret_cast<const uint8_t*>(text),sizeof text-1,0},e)&&front.refine(1,e)==parse_status::ready);FILE* output=::tmpfile();A388(output);dispatch_result first{};A388(front.dispatch(w,output,first,e)&&first.committed_commands==1&&sink.count==2);
  A388(!::fflush(output));const auto bytes=::ftello(output);char response[65536]{};A388(bytes>=0&&uint64_t(bytes)<sizeof response&&!::fseeko(output,0,SEEK_SET)&&::fread(response,1,size_t(bytes),output)==size_t(bytes)&&!::fseeko(output,bytes,SEEK_SET));
  const auto* row=::strstr(response,"spr_checkpoint authored_productive");A388(row&&(row==response||row[-1]=='\n'));
  A388(field(row,"productive")==1&&field(row,"score_known")==1&&field(row,"verified")==1&&field(row,"published")==1);
  A388(field(row,"committed_moves")>=2&&field(row,"promotions")>=field(row,"committed_moves")&&field(row,"score")==3&&field(row,"ua_score")==0);
  A388(field(row,"assigned_score")==3&&field(row,"assigned_ua_score")==0&&field(row,"verified_score")==3&&field(row,"verified_ua_score")==0);
  A388(field(row,"optimizer_stop")==uint64_t(radius_spr_optimizer_stop::full_plateau)&&field(row,"optimizer_completed")==1&&field(row,"converged")==1);
  workspace_snapshot before{};A388(w.list_objects(before,e));A388(front.refine(1,e)==parse_status::ready);dispatch_result again{};
  A388(front.dispatch(w,output,again,e)&&again.committed_commands==first.committed_commands&&::ftello(output)==bytes&&sink.count==2);workspace_snapshot after{};A388(w.list_objects(after,e)&&after.graph_count==before.graph_count&&after.private_owned_bytes==before.private_owned_bytes&&after.private_reserved_bytes==before.private_reserved_bytes);A388(!::fclose(output));
 }A388(!parser.current());
}
void positive(const char* directory){
 const auto data=d::progress_case();memory_budget builder{64*t::mib},writer{64*t::mib};d::terminal_payload original{};char input[1024]{};t::path(input,directory,"productive-frontend-input.pb");
 {graph raw{};d::raw_input(raw,builder,data,false);original=d::terminal_observations(raw,data);error e{};native_save_metrics saved{};A388(save_native(raw,input,writer,e,saved));}A388(!builder.current()&&!writer.current());
 capture sink{};sink.data=&data;sink.original=&original;t::path(sink.path[0],directory,"productive-typed-capture.pb");t::path(sink.path[1],directory,"productive-authored-capture.pb");memory_budget memory{256*t::mib};
 {workspace w{memory,settings(sink)};error e{};object_handle source{};A388(w.load("source_productive",input,source,e));sink.source=source;const auto* admitted=w.graph_view(source,e);A388(admitted);d::logical_observations(*admitted,data);d::wire_included(original,*admitted,data);const auto admitted_payload=d::terminal_observations(*admitted,data);A388(admitted_payload.count==original.count);original=admitted_payload;workspace_snapshot before{};A388(w.list_objects(before,e));
  spr_checkpoint_options operation{};operation.radius=2;operation.pair_cap=1000000;operation.packet_pairs=16;operation.max_completed_packets=1000;operation.max_commits=128;operation.max_scan_ns=0;
  object_handle typed=source;resident_spr_checkpoint_report report{};A388(w.spr_checkpoint("typed_productive",source,operation,typed,report,e));
  A388(report.published&&report.verified&&report.improved&&report.score==3&&!report.ua_score&&sink.count==1&&equal(typed,sink.result[0]));
  A388(report.optimizer.attempted&&report.optimizer.published&&report.optimizer.score_known&&report.optimizer.accepted_moves>=2&&report.optimizer.completed&&report.optimizer.converged&&report.optimizer.stop==radius_spr_optimizer_stop::full_plateau&&report.optimizer.full_passes>=2);
  workspace_snapshot typed_state{};A388(w.list_objects(typed_state,e)&&typed_state.graph_count==before.graph_count+1&&typed_state.private_owned_bytes==before.private_owned_bytes+sink.owned[0]);
  dispatch(w,sink);object_handle authored{};A388(w.lookup("authored_productive",authored,e)&&equal(authored,sink.result[1]));t::same_topology(sink.endpoint[0],sink.endpoint[1]);
  workspace_snapshot both{};A388(w.list_objects(both,e)&&both.graph_count==before.graph_count+2&&both.private_owned_bytes==before.private_owned_bytes+sink.owned[0]+sink.owned[1]);
  A388(w.drop_graph(source,e));const object_handle owners[]{typed,authored};for(const auto owner:owners){const auto* whole=w.graph_view(owner,e);A388(whole);d::assigned(*whole,data);d::included(original,*whole,data);A388(w.drop_graph(owner,e));}
  workspace_snapshot empty{};A388(w.list_objects(empty,e)&&!empty.graph_count&&!empty.private_owned_bytes&&!empty.private_reserved_bytes);
 }A388(!memory.current()&&!sink.writer.current());for(unsigned n=0;n<2;++n){char path[1024]{};t::path(path,directory,n?"productive-authored.identity":"productive-typed.identity");receipt(path,sink.endpoint[n]);}
 ::puts("Productive frontend Original: typed+authored actual repeated accepts, owned captures2, source retired, replay idempotent");
}
void fresh(const char* directory){
 const auto data=d::progress_case();memory_budget original_memory{64*t::mib},owner{64*t::mib};d::terminal_payload original{};{graph raw{};d::raw_input(raw,original_memory,data,false);original=d::terminal_observations(raw,data);}A388(!original_memory.current());
 for(unsigned n=0;n<2;++n){char path[1024]{},record[1024]{};t::path(path,directory,n?"productive-authored-capture.pb":"productive-typed-capture.pb");t::path(record,directory,n?"productive-authored.identity":"productive-typed.identity");FILE* file=::fopen(record,"r");A388(file);char tag[32]{};unsigned long long total{},ua{};unsigned count{};d::clade_row expected[t::max_nodes]{};
  A388(::fscanf(file,"%31s %llu %llu %u",tag,&total,&ua,&count)==4&&!::strcmp(tag,"ProductiveFrontend1")&&total==3&&!ua&&count&&count<t::max_nodes);for(unsigned row=0;row<count;++row){unsigned long long mask{};A388(::fscanf(file,"%llu %u",&mask,&expected[row].degree)==2&&mask&&mask<(uint64_t{1}<<data.leaves)&&expected[row].degree<=t::max_degree);expected[row].mask=mask;}char extra{};A388(::fscanf(file," %c",&extra)==EOF&&!::ferror(file)&&!::fclose(file));
  {graph whole{};d::load_owned(path,owner,whole);d::assigned(whole,data);d::wire_included(original,whole,data);const auto model=d::logical_model(whole,data);const auto truth=t::score(model);A388(truth.total==total&&truth.ua==ua);d::clade_row actual[t::max_nodes]{};A388(d::identity(model,actual)==count);for(unsigned row=0;row<count;++row)A388(actual[row].mask==expected[row].mask&&actual[row].degree==expected[row].degree);}
  A388(!owner.current());
 }
 ::puts("Productive frontend Original new process: original masks/reference/full names/raw payload and exact owned rooted identity PASS");
}
} // namespace
int main(int argc,char** argv){A388(argc==2||argc==3);if(argc==3){A388(!::strcmp(argv[2],"fresh"));t::phase="Productive frontend Original new-process reload";fresh(argv[1]);}else {t::phase="Productive typed+authored+owned Source-retirement Original";positive(argv[1]);}}
