#include "rs_part_bank_continuation_fixture.hpp"
#include <unistd.h>

namespace {
namespace q=rs_part_bank_continuation_test;
namespace t=rs_sampled_round_test;
namespace l=ogi_phylo::larch3;
using namespace ogi_phylo;
constexpr uint64_t none=t::none,mib=t::mib;
#define CHECK(x) CONTINUE_CHECK(x)
struct blob {
  uint8_t* data{};size_t size{};blob()=default;~blob(){free(data);}
  blob(const blob&)=delete;blob& operator=(const blob&)=delete;
  blob(blob&& from) noexcept:data{from.data},size{from.size}{from.data=nullptr;from.size=0;}
};
blob bytes(const char* path) {
  FILE* file=fopen(path,"rb");CHECK(file&&!fseek(file,0,SEEK_END));const auto length=ftell(file);
  CHECK(length>0&&!fseek(file,0,SEEK_SET));blob out{};out.size=size_t(length);out.data=static_cast<uint8_t*>(malloc(out.size+1));
  CHECK(out.data&&fread(out.data,1,out.size,file)==out.size&&!fclose(file));return out;
}
void write(const char* path,const blob& input,size_t size) {
  CHECK(size<=input.size+1);FILE* file=fopen(path,"wb");CHECK(file&&fwrite(input.data,1,size,file)==size&&!fclose(file));
}
uint64_t integer(const blob& input,size_t offset) {
  CHECK(offset<=input.size&&input.size-offset>=8);uint64_t out{};
  for(unsigned i=0;i<8;++i)out|=uint64_t(input.data[offset+i])<<(8*i);return out;
}
void integer(blob& input,size_t offset,uint64_t value) {
  CHECK(offset<=input.size&&input.size-offset>=8);for(unsigned i=0;i<8;++i)input.data[offset+i]=uint8_t(value>>(8*i));
}
bool same(l::rs_fold_handle a,l::rs_fold_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
bool same(l::rs_part_bank_handle a,l::rs_part_bank_handle b){return a.owner==b.owner&&a.generation==b.generation;}
l::rs_part_bank_stats inspect(l::workspace& workspace,l::rs_part_bank_handle bank) {
  error err{};l::rs_part_bank_stats stats{};CHECK(workspace.inspect_rs_part_bank(bank,stats,err));return stats;
}
void stable(const l::rs_part_bank_stats& before,const l::rs_part_bank_stats& after) {
  CHECK(same(before.handle,after.handle)&&before.version==after.version&&before.anchor_cut==after.anchor_cut&&
    before.donor_count==after.donor_count&&before.family.derivations==after.family.derivations&&
    before.family.seed_score==after.family.seed_score&&before.family.seed_ua_score==after.family.seed_ua_score&&
    before.cursor_available==after.cursor_available&&before.next_rng_state==after.next_rng_state&&
    before.lineage_rounds==after.lineage_rounds&&before.owned_bytes==after.owned_bytes&&before.reserved_bytes==after.reserved_bytes);
}
q::bank initial(bool empty=false) {
  q::bank out{};
  if(!empty){out.carrier=q::from_tree(t::three_loci());out.anchor=uint64_t{63}<<6;return out;}
  auto tree=t::start(8);const auto a=t::join(tree,0,1),b=t::join(tree,2,3);auto root=t::join(tree,a,b);
  for(unsigned leaf=4;leaf<8;++leaf)root=t::join(tree,root,int(leaf));tree.root=root;
  out.carrier=q::from_tree(tree);out.anchor=15;return out;
}
l::rs_part_bank_handle begin(l::workspace& workspace,l::rs_fold_handle source,const q::bank& model,
    l::rs_part_bank_mode mode,uint64_t cap=64) {
  error err{};const auto* view=workspace.rs_fold_view(source,err);CHECK(view);q::same_ids(t::read(*view),model.carrier);
  char name[48]{};t::leaf_name(model.anchor==15?0:6,name);rs_part_family_limits limits{};limits.max_sources=cap;
  l::rs_part_bank_handle bank{};l::resident_rs_part_bank_report report{};
  CHECK(workspace.begin_rs_part_bank("bank",source,{t::text(name),t::population(model.anchor)},limits,mode,bank,report,err));
  q::cursor_equal(inspect(workspace,bank),model);return bank;
}
void verify(l::workspace& workspace,l::rs_fold_handle output,const t::data& data,const t::literal& expected,
    const t::objective& value) {
  error err{};const auto* source=workspace.rs_fold_view(output,err);CHECK(source);q::same_ids(t::read(*source),expected);
  t::observations(*source,data,expected.leaves);const auto independent=t::score(expected,data);
  CHECK(independent.total==value.total&&independent.ua==value.ua);l::resident_rs_score_report report{};
  CHECK(workspace.rs_score(output,{},report,err)&&report.scoring.completed&&report.scoring.score==value.total&&report.scoring.ua_score==value.ua);
}
uint64_t advance(l::workspace& workspace,l::rs_part_bank_handle bank,const q::round& model,const t::data& data,
    const char* name,l::rs_fold_handle& result,bool bnb=true) {
  error err{};l::resident_rs_part_bank_round_report report{};rs_part_joint_limits limits{};limits.bnb=bnb;limits.kernel.tile_classes=2;
  const bool done=model.continued?workspace.create_rs_part_bank_round(name,bank,2,limits,result,report,err):
    workspace.create_rs_part_bank_round(name,bank,model.initial_rng_state,2,limits,result,report,err);
  CHECK(done&&report.status==rs_status::complete&&report.completed&&report.published&&!report.cancelled);
  q::trace(report,model);q::cursor_equal(inspect(workspace,bank),model.after);verify(workspace,result,data,model.winner,model.best);
  CHECK(report.work==report.seed_work+report.proposal_work+report.enrichment_work+report.probe_work+report.rebase_work+report.final_work+report.control_work);
  return report.work;
}
void save(l::workspace& workspace,l::rs_part_bank_handle bank,const char* path,bool continuation,uint64_t version) {
  error err{};l::resident_rs_part_bank_checkpoint_report report{};
  CHECK(continuation?workspace.checkpoint_rs_part_bank(bank,path,l::rs_part_bank_checkpoint_policy::continuation,{},report,err):
    workspace.checkpoint_rs_part_bank(bank,path,{},report,err));
  CHECK(report.completed&&report.published&&report.wire_version==version&&report.continuation_saved==continuation&&
    !report.query.current_bytes&&!report.writer.current_bytes);
}
l::rs_part_bank_handle restore(l::workspace& workspace,const char* path,bool cursor,uint64_t version) {
  error err{};l::rs_part_bank_handle bank{};l::resident_rs_part_bank_restore_report report{};
  CHECK(workspace.restore_rs_part_bank("restored",path,{},bank,report,err)&&report.completed&&report.published&&
    report.wire_version==version&&report.continuation_restored==cursor);return bank;
}
void denied(l::workspace& workspace,l::rs_part_bank_handle bank,uint64_t draws,rs_part_joint_limits limits,
    errc code,rs_status status,bool cancelled=false,const char* destination="denied",bool prework=false) {
  const auto before=inspect(workspace,bank);const auto inventory=t::snapshot(workspace);error err{};
  const l::rs_fold_handle sentinel{71,73,nullptr};auto result=sentinel;l::resident_rs_part_bank_round_report report{};
  CHECK(!workspace.create_rs_part_bank_round(destination,bank,draws,limits,result,report,err)&&
    err.code==code&&report.status==status&&report.continued&&report.cancelled==cancelled&&same(result,sentinel)&&
    report.seed==before.next_rng_state&&report.initial_rng_state==before.next_rng_state&&
    !report.completed&&!report.published&&!report.enriched&&!report.adopted&&!report.context_rebuilt);
  if(prework)CHECK(!report.work&&!report.seed_verification.completed&&!report.proposals_completed&&!report.rng_draws);
  stable(before,inspect(workspace,bank));const auto after=t::snapshot(workspace);
  CHECK(after.graph_count==inventory.graph_count&&after.fold_count==inventory.fold_count&&
    after.private_owned_bytes==inventory.private_owned_bytes&&after.private_reserved_bytes==inventory.private_reserved_bytes);
}
uint64_t persistence(const char* path,const char* saved,const char* legacy,const char* owned,const t::data& data,
    storage_backend backend,l::rs_part_bank_mode mode,bool bnb) {
  t::stage="strict adoption then exact current-form resident versus format3 fresh continuation";
  const auto base=initial();const auto first=q::advance(base,data,t::increment);
  CHECK(first.adopted&&first.baseline.total==4&&first.best.total==2&&first.after.donor_count==3);
  const auto second=q::advance(first.after,data,first.final_rng_state,true);uint64_t work{};
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=t::load(workspace,"source",path);
    const auto bank=begin(workspace,source,base,mode);l::rs_fold_handle a{},b{};
    advance(workspace,bank,first,data,"first",a,bnb);save(workspace,bank,saved,true,3);
    save(workspace,bank,legacy,false,mode==l::rs_part_bank_mode::strict?1:2);
    const auto wire=bytes(saved);CHECK(integer(wire,8)==3&&integer(wire,144)==1&&
      integer(wire,152)==first.final_rng_state&&integer(wire,160)==1&&
      integer(wire,168)==uint64_t(mode==l::rs_part_bank_mode::partitioned)&&integer(wire,176)==1&&integer(wire,184)==4);
    CHECK(workspace.drop_rs_fold(source,err)&&workspace.drop_rs_fold(a,err));
    work=advance(workspace,bank,second,data,"continued",b,bnb);CHECK(workspace.retire_rs_part_bank(bank,err));
    verify(workspace,b,data,second.winner,second.best);l::resident_rs_checkpoint_report checkpoint{};
    CHECK(workspace.rs_checkpoint(b,owned,{},checkpoint,err)&&checkpoint.checkpoint.completed&&checkpoint.checkpoint.verified);
    CHECK(workspace.drop_rs_fold(b,err));t::empty(workspace);
  }CHECK(!memory.current());
  {
    l::workspace workspace{memory,t::options(backend)};error err{};const auto bank=restore(workspace,saved,true,3);
    q::cursor_equal(inspect(workspace,bank),first.after);l::rs_fold_handle b{};
    advance(workspace,bank,second,data,"fresh",b,bnb);CHECK(workspace.retire_rs_part_bank(bank,err));
    verify(workspace,b,data,second.winner,second.best);CHECK(workspace.drop_rs_fold(b,err));t::empty(workspace);
    auto family_only=first.after;family_only.cursor_available=false;family_only.next_rng_state=family_only.lineage_rounds=0;
    const auto old=restore(workspace,legacy,false,mode==l::rs_part_bank_mode::strict?1:2);q::cursor_equal(inspect(workspace,old),family_only);
    denied(workspace,old,2,{},errc::unsupported,rs_status::unsupported,false,"unavailable",true);
    const auto reset=q::advance(family_only,data,first.final_rng_state);l::rs_fold_handle recovered{};
    advance(workspace,old,reset,data,"explicit_recovery",recovered,bnb);CHECK(inspect(workspace,old).lineage_rounds==1);
    CHECK(workspace.retire_rs_part_bank(old,err)&&workspace.drop_rs_fold(recovered,err));t::empty(workspace);
    const auto reloaded=t::load(workspace,"owned",owned);verify(workspace,reloaded,data,second.winner,second.best);
    CHECK(workspace.drop_rs_fold(reloaded,err));t::empty(workspace);
  }CHECK(!memory.current()&&!unlink(saved)&&!unlink(legacy)&&!unlink(owned));return work;
}
void empty_stream(const char* path,const char* before_path,const char* after_path,const char* saved,
    const t::data& data,l::rs_part_bank_mode mode) {
  t::stage="zero-state available cursor, no eligible proposals, and byte-exact legacy family-only output";
  const auto base=initial(true);const auto first=q::advance(base,data,0),next=q::advance(first.after,data,0,true);
  CHECK(first.no_eligible&&!first.proposal_count&&!first.rng_draws&&first.after.cursor_available&&!first.after.next_rng_state);
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options()};error err{};const auto source=t::load(workspace,"source",path);
    const auto bank=begin(workspace,source,base,mode);save(workspace,bank,before_path,false,mode==l::rs_part_bank_mode::strict?1:2);
    denied(workspace,bank,2,{},errc::unsupported,rs_status::unsupported,false,"missing",true);
    l::resident_rs_part_bank_checkpoint_report denied_save{};
    CHECK(!workspace.checkpoint_rs_part_bank(bank,saved,l::rs_part_bank_checkpoint_policy::continuation,{},denied_save,err)&&
      err.code==errc::unsupported&&!denied_save.temp_created&&!denied_save.published&&!denied_save.continuation_saved&&access(saved,F_OK));
    l::rs_fold_handle a{},b{};advance(workspace,bank,first,data,"first",a);advance(workspace,bank,next,data,"next",b);
    save(workspace,bank,after_path,false,mode==l::rs_part_bank_mode::strict?1:2);save(workspace,bank,saved,true,3);
    const auto before=bytes(before_path),after=bytes(after_path);CHECK(before.size==after.size&&!memcmp(before.data,after.data,before.size));
    CHECK(workspace.drop_rs_fold(source,err)&&workspace.drop_rs_fold(a,err)&&workspace.retire_rs_part_bank(bank,err));
    verify(workspace,b,data,next.winner,next.best);CHECK(workspace.drop_rs_fold(b,err));t::empty(workspace);
    const auto restored=restore(workspace,saved,true,3);q::cursor_equal(inspect(workspace,restored),next.after);
    CHECK(workspace.retire_rs_part_bank(restored,err));t::empty(workspace);
  }CHECK(!memory.current()&&!unlink(before_path)&&!unlink(after_path)&&!unlink(saved));
}
void sampled_cursor(const char* path,const t::data& data,storage_backend backend) {
  t::stage="successful sampled round installs AFTER-selection cursor without resampling its bank anchor";
  const auto base=initial();const auto first=q::advance(base,data,t::increment),second=q::advance(first.after,data,first.final_rng_state,true);
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=t::load(workspace,"source",path);
    l::rs_part_bank_handle bank{};l::rs_fold_handle a{},b{};l::resident_rs_sampled_round_report report{};
    CHECK(workspace.create_rs_sampled_round("sampled","bank",source,t::rejection_seed,2,6,6,{},bank,a,report,err)&&
      report.completed&&report.published&&report.selection.selected_ordinal==1&&report.selection.rng_draws==2&&
      report.selection.final_rng_state==t::increment);q::trace(report.round,first);q::cursor_equal(inspect(workspace,bank),first.after);
    advance(workspace,bank,second,data,"next",b);CHECK(workspace.drop_rs_fold(source,err)&&workspace.drop_rs_fold(a,err)&&
      workspace.retire_rs_part_bank(bank,err));verify(workspace,b,data,second.winner,second.best);
    CHECK(workspace.drop_rs_fold(b,err));t::empty(workspace);
  }CHECK(!memory.current());
}
uint64_t duplicate_seed(const q::bank& base,const t::data& data) {
  for(uint64_t seed=0;seed<4096;++seed) {
    const auto first=q::advance(base,data,seed),second=q::advance(first.after,data,first.final_rng_state,true);
    if(first.retained==2&&!second.retained&&second.duplicates==2)return seed;
  }CHECK(false);return 0;
}
void duplicates_add_reset(const char* path,const char* donor_path,const t::data& data,storage_backend backend) {
  t::stage="successful duplicates advance lineage, explicit seed resets it, nonround add preserves it";
  const auto base=initial();const auto seed=duplicate_seed(base,data);const auto first=q::advance(base,data,seed);
  const auto second=q::advance(first.after,data,first.final_rng_state,true),reset=q::advance(second.after,data,seed);
  CHECK(!first.adopted&&!second.adopted&&!second.retained&&second.duplicates==2&&second.after.lineage_rounds==2&&reset.after.lineage_rounds==1);
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=t::load(workspace,"source",path);
    const auto bank=begin(workspace,source,base,l::rs_part_bank_mode::partitioned);l::rs_fold_handle a{},b{},c{};
    advance(workspace,bank,first,data,"first",a);advance(workspace,bank,second,data,"duplicate",b);
    advance(workspace,bank,reset,data,"reset",c);auto state=reset.after;const auto old=inspect(workspace,bank);
    const auto cut=t::find(state.carrier,state.anchor);const auto pairs=t::legal(state.carrier,state.carrier.left[cut]);bool found{};
    t::literal donor{};for(unsigned i=0;i<pairs.count;++i) {
      auto candidate=state;if(q::add(candidate,t::move(state.carrier,pairs.values[i]))) {
        donor=candidate.donors[candidate.donor_count-1];state=candidate;found=true;break;
      }
    }CHECK(found);t::write_fixture(donor_path,q::raw_tree(donor),data);const auto extra=t::load(workspace,"extra",donor_path);
    l::resident_rs_part_bank_report added{};CHECK(workspace.add_rs_part_bank(bank,extra,{},added,err)&&added.completed&&added.changed);
    q::cursor_equal(inspect(workspace,bank),state);CHECK(inspect(workspace,bank).next_rng_state==old.next_rng_state&&
      inspect(workspace,bank).lineage_rounds==old.lineage_rounds);
    char name[48]{};t::leaf_name(0,name);l::resident_rs_part_bank_pair_add_report pair{};
    CHECK(workspace.add_rs_part_bank_pair(bank,extra,{t::text(name),6},{},pair,err)&&pair.primary.completed);
    q::cursor_equal(inspect(workspace,bank),state);
    CHECK(workspace.drop_rs_fold(source,err)&&workspace.drop_rs_fold(extra,err)&&workspace.drop_rs_fold(a,err)&&
      workspace.drop_rs_fold(b,err)&&workspace.drop_rs_fold(c,err)&&workspace.retire_rs_part_bank(bank,err));t::empty(workspace);
  }CHECK(!memory.current()&&!unlink(donor_path));
}
void failures(const char* path,uint64_t work,const t::data& data,storage_backend backend) {
  t::stage="failed continued prefixes preserve committed cursor, lineage, complete family and destination";
  const auto base=initial();const auto first=q::advance(base,data,t::increment);
  for(unsigned mode=0;mode<7;++mode) {
    memory_budget memory{64*mib};{
      auto options=t::options(backend);if(mode==6)options.aggregate_bytes=320*mib;
      l::workspace workspace{memory,options};error err{};const auto source=t::load(workspace,"source",path);
      const auto bank=begin(workspace,source,base,l::rs_part_bank_mode::partitioned,mode==4?3:64);
      l::rs_fold_handle a{};advance(workspace,bank,first,data,"first",a);rs_part_joint_limits limits{};limits.bnb=true;limits.kernel.tile_classes=2;
      ogi::stop_source stop{};if(mode==0)limits.kernel.work.max_work=0;
      if(mode==1){CHECK(work);limits.kernel.work.max_work=work-1;}
      if(mode==2)limits.kernel.max_classes=1;
      if(mode==3){CHECK(stop.request_stop());limits.kernel.cancellation=stop.get_token();}
      denied(workspace,bank,mode==5?64:2,limits,errc::resource_limit,rs_status::incomplete,mode==3);
      if(!mode) {
        denied(workspace,bank,0,{},errc::malformed,rs_status::invalid);
        denied(workspace,bank,65,{},errc::malformed,rs_status::invalid);
        denied(workspace,bank,2,{},errc::invalid_graph,rs_status::invalid,false,"first");
      }
      CHECK(workspace.drop_rs_fold(source,err)&&workspace.retire_rs_part_bank(bank,err));verify(workspace,a,data,first.winner,first.best);
      CHECK(workspace.drop_rs_fold(a,err));t::empty(workspace);
    }CHECK(!memory.current());
  }
}
void corruption_and_overflow(const char* path,const char* saved,const char* altered,const t::data& data,storage_backend backend) {
  t::stage="independent format3 corruption, valid MAX lineage, and explicit reset without private setter";
  const auto base=initial();const auto first=q::advance(base,data,t::increment);memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=t::load(workspace,"source",path);
    const auto bank=begin(workspace,source,base,l::rs_part_bank_mode::partitioned);l::rs_fold_handle a{};
    advance(workspace,bank,first,data,"first",a);save(workspace,bank,saved,true,3);
    CHECK(workspace.drop_rs_fold(source,err)&&workspace.drop_rs_fold(a,err)&&workspace.retire_rs_part_bank(bank,err));t::empty(workspace);
    const errc errors[]{errc::unsupported,errc::unsupported,errc::malformed,errc::unsupported,errc::resource_limit,
      errc::malformed,errc::malformed,errc::malformed,errc::malformed,errc::malformed};
    for(unsigned mode=0;mode<10;++mode) {
      auto corrupt=bytes(saved);auto length=corrupt.size;
      if(mode==0)integer(corrupt,8,4);if(mode==1)integer(corrupt,144,2);if(mode==2)integer(corrupt,160,0);
      if(mode==3)integer(corrupt,168,2);if(mode==4)integer(corrupt,176,0);if(mode==5)integer(corrupt,192,0);
      if(mode==6)integer(corrupt,224,1);if(mode==7)length=160;if(mode==8)--length;
      if(mode==9){corrupt.data[corrupt.size]=0;++length;}write(altered,corrupt,length);
      const l::rs_part_bank_handle sentinel{71,nullptr};auto denied_bank=sentinel;l::resident_rs_part_bank_restore_report report{};
      CHECK(!workspace.restore_rs_part_bank("broken",altered,{},denied_bank,report,err)&&err.code==errors[mode]&&
        !report.completed&&!report.published&&!report.continuation_restored&&same(denied_bank,sentinel));t::empty(workspace);
      CHECK(!unlink(altered));
    }
    auto extreme=bytes(saved);integer(extreme,160,none);write(altered,extreme,extreme.size);
    const auto restored=restore(workspace,altered,true,3);auto maximum=first.after;maximum.lineage_rounds=none;
    q::cursor_equal(inspect(workspace,restored),maximum);
    denied(workspace,restored,2,{},errc::overflow,rs_status::invalid,false,"overflow",true);
    const auto reset=q::advance(maximum,data,t::increment);l::rs_fold_handle recovered{};
    advance(workspace,restored,reset,data,"reset",recovered);CHECK(inspect(workspace,restored).lineage_rounds==1);
    CHECK(workspace.retire_rs_part_bank(restored,err));verify(workspace,recovered,data,reset.winner,reset.best);
    CHECK(workspace.drop_rs_fold(recovered,err));t::empty(workspace);
  }CHECK(!memory.current()&&!unlink(saved)&&!unlink(altered));
}
} // namespace

int main() {
  const auto strict=t::strict_data(),neutral=t::neutral_data();char directory[]="/tmp/ogi-rs-continuation-XXXXXX";
  CHECK(mkdtemp(directory));char paths[8][180]{};
  for(unsigned i=0;i<8;++i)CHECK(snprintf(paths[i],sizeof paths[i],"%s/continuation-%u.pb",directory,i)>0);
  t::write_fixture(paths[0],t::three_loci(),strict);t::write_fixture(paths[1],t::three_loci(),neutral);
  t::write_fixture(paths[2],q::raw_tree(initial(true).carrier),strict);
  const storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
  const l::rs_part_bank_mode modes[]{l::rs_part_bank_mode::strict,l::rs_part_bank_mode::partitioned};
  for(const auto backend:backends) {
    uint64_t bounded_work{};
    for(const auto mode:modes)for(unsigned bnb=0;bnb<2;++bnb) {
      const auto work=persistence(paths[0],paths[3],paths[4],paths[5],strict,backend,mode,bool(bnb));
      if(mode==l::rs_part_bank_mode::partitioned&&bnb)bounded_work=work;
    }
    sampled_cursor(paths[0],strict,backend);duplicates_add_reset(paths[1],paths[6],neutral,backend);
    failures(paths[0],bounded_work,strict,backend);corruption_and_overflow(paths[0],paths[3],paths[4],strict,backend);
  }
  empty_stream(paths[2],paths[3],paths[4],paths[5],strict,l::rs_part_bank_mode::strict);
  empty_stream(paths[2],paths[3],paths[4],paths[5],strict,l::rs_part_bank_mode::partitioned);
  for(unsigned i=0;i<3;++i)CHECK(!unlink(paths[i]));CHECK(!rmdir(directory));
  puts("RS bank continuation: committed cursor, exact post-adoption process replay, legacy bytes, atomic censors and owned retirement hold");
}
