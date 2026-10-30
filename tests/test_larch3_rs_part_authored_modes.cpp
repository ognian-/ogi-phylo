#include "rs_part_three_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/rs_part_family.hpp>
#include <ogi_phylo/save_native.hpp>
#include <unistd.h>
using namespace ogi_phylo;
namespace {
namespace f=rs_part_three_test;namespace l=larch3;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
constexpr const char* commands[]{"rs_part_joint3","rs_part_bnb3","rs_part_bnb_cached3","rs_part_bnb_cached_early3"};
[[noreturn]] void failed(const char* s,int line){fprintf(stderr,"authored three donor modes:%d %s\n",line,s);abort();}
#define CHECK(v) do{if(!(v))failed(#v,__LINE__);}while(false)
struct truth{f::objective score[12]{};unsigned classes{},selected{};};
truth literal_truth(const f::data& d){truth out{};unsigned representative[f::capacity]{},weight[f::capacity]{};
  for(unsigned site=0;site<d.sites;++site){unsigned at{};for(;at<out.classes;++at){const auto prior=representative[at];
      bool same=d.reference[site]==d.reference[prior];for(unsigned leaf=0;leaf<9;++leaf)same=same&&d.masks[leaf][site]==d.masks[leaf][prior];if(same)break;}
    if(at==out.classes)representative[out.classes++]=site;++weight[at];}
  // Independent four-state Sankoff on every literal complete tree/class.
  // Reuse only fixture topology/observations and its polynomial inside helper;
  // never call its exponential internal-assignment endpoint enumerator.
  uint64_t best=none;for(unsigned a=0;a<4;++a)for(unsigned b=0;b<3;++b){const auto tree=f::display(a,b);auto& score=out.score[3*a+b];
    for(unsigned c=0;c<out.classes;++c){const auto site=representative[c];uint64_t costs[4]{},minimum=none;
      f::inside(tree,tree.root,d,site,costs);for(auto cost:costs)if(cost<minimum)minimum=cost;
      const auto ua=uint64_t(costs[d.reference[site]]!=minimum);score.total+=(minimum+ua)*weight[c];score.ua+=ua*weight[c];}
    if(score.total<best){best=score.total;out.selected=3*a+b;}}
  return out;
}
void topology(const rs_fold& fold,uint64_t id,const f::tree& expected,int at){const auto* node=fold.node(id);
  CHECK(node&&node->clade.count==unsigned(__builtin_popcountll(f::members(expected,at))));const auto& want=expected.nodes[unsigned(at)];
  if(want.leaf>=0){CHECK(node->logical_leaf==unsigned(want.leaf)&&!node->partition_count);return;}
  CHECK(node->logical_leaf==none&&node->partition_count==1);const auto* part=fold.partition(node->partitions_begin);CHECK(part&&part->slot_count==2);
  for(unsigned side=0;side<2;++side){const auto* slot=fold.slot(part->slots_begin+side);CHECK(slot&&slot->alternative_count==1);
    topology(fold,fold.alternative(slot->alternatives_begin),expected,side?want.right:want.left);}
}
void observations(const rs_fold& fold,const f::data& d,const truth& t){error err{};
  CHECK(fold.observations().leaf_count()==9&&fold.observations().site_count()==d.sites&&fold.observations().class_count()==t.classes);
  const auto identity=fold.observations().reference_identity();CHECK(identity.size==strlen(d.identity)&&!memcmp(identity.data,d.identity,identity.size));
  for(unsigned leaf=0;leaf<9;++leaf){char name[64]{};const auto size=snprintf(name,sizeof name,"three-donor-complete-original-leaf-%c",'a'+int(leaf));
    CHECK(size>0&&fold.name(leaf).size==unsigned(size)&&!memcmp(fold.name(leaf).data,name,size_t(size)));
    for(unsigned c=0;c<d.sites;++c){uint8_t mask{};CHECK(fold.mask(leaf,c+1,mask,err)&&mask==d.masks[leaf][c]);}}
}
void verify(const rs_fold& fold,const f::data& d,const truth& t){observations(fold,d,t);topology(fold,fold.root(),f::display(t.selected/3,t.selected%3),16);}
void initialize(rs_fold& fold,memory_budget& memory,const f::data& d,unsigned left,unsigned right,bool donor){
  memory_budget raw{16*mib};graph input{};rs_fold_metrics report{};error err{};
  CHECK(f::fixture(input,{.memory=&raw},err,f::display(left,right,donor),d,left%2)&&
    fold.initialize(input,{.memory=&memory},rs_normalization::input_order_left_comb,{},report,err));
}
void native_explicit_widths(const f::data& d,const truth& t){memory_budget am{16*mib},bm{16*mib},cm{16*mib},dm{16*mib},fm{16*mib},query{16*mib};
  {rs_fold a{},b{},c{},donor{};initialize(a,am,d,0,0,false);initialize(b,bm,d,1,1,true);initialize(c,cm,d,2,0,true);initialize(donor,dm,d,3,2,true);
    const rs_fold* sources[]{&b,&c,&donor};rs_part_family family{};rs_part_family_metrics built{};error err{};
    CHECK(family.initialize(a,14,sources,3,fm,query,{},built,err)&&built.slot_options[0]==4&&built.slot_options[1]==3&&built.derivations==12&&!query.current());
    const unsigned widths[]{1,5,t.classes};for(auto width:widths)for(unsigned mode=0;mode<4;++mode){
      memory_budget output{16*mib};rs_part_joint_limits limits{};limits.kernel.tile_classes=width;limits.bnb=mode>0;limits.cache_right=mode>1;limits.bound_early_cut=mode>2;
      {rs_fold winner{};rs_part_joint_metrics r{};CHECK(family.optimize(winner,{.memory=&output},query,limits,r,err));
        CHECK(r.completed&&r.optimal&&r.verified&&r.max_tile_classes==width&&r.selected_derivation==t.selected&&
          r.score==t.score[t.selected].total&&r.ua_score==t.score[t.selected].ua&&r.baseline_total==t.score[0].total&&
          r.candidates_scored+r.covered_derivations==12&&r.identity_verifications==1&&r.final_display.verification.completed);
        CHECK(r.bnb==limits.bnb&&r.cache_requested==limits.cache_right&&r.bound_early_cut_requested==limits.bound_early_cut);
        verify(winner,d,t);CHECK(!query.current());
      }CHECK(!output.current());
    }
  }CHECK(!am.current()&&!bm.current()&&!cm.current()&&!dm.current()&&!fm.current()&&!query.current());
}
byte_view text(const char* source){return {reinterpret_cast<const uint8_t*>(source),strlen(source)};}
l::rs_fold_handle load(l::workspace& w,const char* name,const char* path){error err{};l::object_handle raw{};l::rs_fold_handle fold{};l::resident_rs_fold_report r{};
  CHECK(w.load("raw",path,raw,err)&&w.create_rs_fold(name,raw,rs_normalization::input_order_left_comb,{},fold,r,err)&&w.drop_graph(raw,err));return fold;}
void empty(l::workspace& w){error err{};l::workspace_snapshot state{};CHECK(w.list_objects(state,err)&&!state.fold_count&&!state.private_owned_bytes&&!state.private_reserved_bytes);}
void authored(const char* const* paths,const char* checkpoint,const f::data& d,const truth& t,unsigned mode,unsigned width){
  memory_budget memory{64*mib},parse{16*mib};
  {auto opts=larch3_test::options(mode%2?storage_backend::cdra:storage_backend::chain,mode%2?4:1);opts.tile_sites=width;
    l::workspace w{memory,opts};error err{};const auto carrier=load(w,"carrier",paths[0]);
    const l::rs_fold_handle sources[]{load(w,"s0",paths[1]),load(w,"s1",paths[2]),load(w,"s2",paths[3])};
    l::command_frontend front{parse};char command[256]{};snprintf(command,sizeof command,"const leaves=(1+2)*2+1;%s(winner,carrier,leaves,s0,s1,",commands[mode]);
    CHECK(front.begin(text(command),err)&&front.refine(4,err)==l::parse_status::need_input&&w.object_count()==4);
    const auto partial=front.metrics();CHECK(front.refine(4,err)==l::parse_status::need_input&&front.metrics().source_bytes==partial.source_bytes&&w.object_count()==4);
    CHECK(front.append(text("s2);"),err)&&front.refine(4,err)==l::parse_status::ready&&w.object_count()==4&&!w.inspection_count());
    const auto refined=front.metrics();CHECK(front.refine(4,err)==l::parse_status::ready&&front.metrics().rule_runs==refined.rule_runs&&w.object_count()==4);
    FILE* output=tmpfile();CHECK(output);l::dispatch_result dispatched{};
    CHECK(front.dispatch(w,output,dispatched,err)&&dispatched.committed_commands==1&&w.object_count()==5&&!fflush(output));const auto bytes=ftell(output);
    CHECK(bytes>0&&front.refine(4,err)==l::parse_status::ready&&front.dispatch(w,output,dispatched,err)&&
      dispatched.committed_commands==1&&ftell(output)==bytes&&w.object_count()==5);
    CHECK(!fseek(output,0,SEEK_SET));char response[16384]{};CHECK(fread(response,1,sizeof response-1,output)>0&&!fclose(output));
    char tag[96]{};snprintf(tag,sizeof tag,"%s winner status=complete ",commands[mode]);CHECK(strstr(response,tag));
    CHECK(strstr(response," source_count=3")&&strstr(response," left_options=4 ")&&strstr(response," right_options=3 ")&&strstr(response," derivations=12 "));
    snprintf(tag,sizeof tag," tile_classes=%u ",width<16?width:16);CHECK(strstr(response,tag));
    snprintf(tag,sizeof tag," bnb=%u ",unsigned(mode>0));CHECK(strstr(response,tag));
    snprintf(tag,sizeof tag," cache_requested=%u ",unsigned(mode>1));CHECK(strstr(response,tag));
    CHECK(bool(strstr(response," bound_early_cut_requested=1 "))==(mode==3));
    l::rs_fold_handle winner{};CHECK(w.lookup_rs_fold("winner",winner,err));const auto* view=w.rs_fold_view(winner,err);CHECK(view);verify(*view,d,t);
    // Complete syntax must fail before even the preceding help can dispatch.
    CHECK(front.begin(text("help;rs_part_bnb3(out,carrier,7,s0,s1);"),err)&&front.refine(4,err)==l::parse_status::invalid);
    CHECK(!front.dispatch(w,nullptr,dispatched,err)&&!dispatched.committed_commands&&w.object_count()==5);
    const auto* retained=&view->observations();CHECK(w.drop_rs_fold(carrier,err));for(auto source:sources)CHECK(w.drop_rs_fold(source,err));
    CHECK(w.object_count()==1&& &w.rs_fold_view(winner,err)->observations()==retained);verify(*w.rs_fold_view(winner,err),d,t);
    l::resident_rs_score_report scored{};CHECK(w.rs_score(winner,{},scored,err)&&scored.scoring.score==t.score[t.selected].total&&scored.scoring.ua_score==t.score[t.selected].ua);
    l::resident_rs_checkpoint_report cp{};CHECK(w.rs_checkpoint(winner,checkpoint,{},cp,err)&&cp.checkpoint.completed&&cp.checkpoint.verified&&cp.checkpoint.published);
    CHECK(w.drop_rs_fold(winner,err));empty(w);
  }CHECK(!memory.current()&&!parse.current());
  memory_budget fresh_memory{64*mib};{l::workspace fresh{fresh_memory,larch3_test::options(storage_backend::cdra,4)};
    const auto winner=load(fresh,"fresh",checkpoint);error err{};const auto* view=fresh.rs_fold_view(winner,err);CHECK(view);verify(*view,d,t);
    l::resident_rs_score_report scored{};CHECK(fresh.rs_score(winner,{},scored,err)&&scored.scoring.score==t.score[t.selected].total&&scored.scoring.ua_score==t.score[t.selected].ua);
    CHECK(fresh.drop_rs_fold(winner,err));empty(fresh);
  }CHECK(!fresh_memory.current()&&!unlink(checkpoint));
}
}
int main(){const auto data=f::observations();const auto truth=literal_truth(data);CHECK(truth.classes==26&&truth.score[truth.selected].total<truth.score[0].total);
  native_explicit_widths(data,truth);
  char carrier[]="/tmp/ogi-authored-carrier-XXXXXX",s0[]="/tmp/ogi-authored-s0-XXXXXX",s1[]="/tmp/ogi-authored-s1-XXXXXX",s2[]="/tmp/ogi-authored-s2-XXXXXX",checkpoint[]="/tmp/ogi-authored-checkpoint-XXXXXX";
  char* paths[]{carrier,s0,s1,s2,checkpoint};for(auto path:paths){const auto fd=mkstemp(path);CHECK(fd>=0&&!close(fd)&&!unlink(path));}
  const unsigned left[]{0,1,2,3},right[]{0,1,0,2};for(unsigned i=0;i<4;++i){memory_budget raw{16*mib};graph input{};error err{};
    CHECK(f::fixture(input,{.memory=&raw},err,f::display(left[i],right[i],i!=0),data,i%2)&&save_native(input,paths[i],raw,err));}
  for(unsigned mode=0;mode<4;++mode){authored(paths,checkpoint,data,truth,mode,1);authored(paths,checkpoint,data,truth,mode,26);}
  for(unsigned i=0;i<4;++i)CHECK(!unlink(paths[i]));
  puts("four authored three-donor policies: literal all-class Sankoff, native width26, incremental once-only dispatch and source-free checkpoints checked");}
