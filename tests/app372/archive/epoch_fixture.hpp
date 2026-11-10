#pragma once
#include "archive_wire.hpp"
#include <ogi_phylo/rs_local_contributors.hpp>

namespace archive372 {
struct epoch_roles {
  memory_budget controller{64*mib},domain{64*mib},observations{64*mib},context{64*mib},owner{64*mib},scratch{64*mib},primary{64*mib},alternate{64*mib};
  rs_local_domain_budgets budgets(){return {&controller,&domain,&observations,&context,&owner,&scratch,&primary,&alternate};}
  load_options options(){return {.memory=&primary,.storage=storage_backend::chain};}
  bool empty()const{return !controller.current()&&!domain.current()&&!observations.current()&&!context.current()&&!owner.current()&&!scratch.current()&&!primary.current()&&!alternate.current();}
};
struct epoch_io {
  memory_budget writer{16*mib},raw{16*mib},fold{16*mib},io{16*mib};
  rs_checkpoint_budgets budgets(memory_budget& scratch){return {&writer,&raw,&fold,&scratch};}
  bool empty()const{return !writer.current()&&!raw.current()&&!fold.current()&&!io.current();}
};
inline rs_chart_persistence_limits epoch_persistence(){rs_chart_persistence_limits x{};x.work.max_work=work;x.max_bytes=8*mib;x.max_record_bytes=4*mib;return x;}
struct epoch_source {
  struct node {int left{-1},right{-1};};
  static constexpr unsigned leaves=204,forms=2*leaves-1;
  node tree[forms]{};unsigned next{leaves};int first{},second{},primary{},root{};
  memory_budget memory{32*mib};rs_fold fold{};
  int join(int left,int right){ARCH372(next<forms&&left>=0&&right>=0);const auto result=int(next++);tree[result]={left,right};return result;}
  int balanced(unsigned begin,unsigned count){if(count==1)return int(begin);const auto half=count/2;return join(balanced(begin,half),balanced(begin+half,count-half));}
  epoch_source(){
    first=balanced(0,101);second=balanced(101,101);primary=join(first,second);root=join(primary,join(202,203));ARCH372(next==forms);
    memory_budget raw{32*mib};graph g{};error e{};constexpr char identity[]="App372/independent-archive-epoch/all-A";
    char names[leaves][40]{};uint64_t strings=1+sizeof(identity)-1;
    for(unsigned leaf=0;leaf<leaves;++leaf){const auto n=snprintf(names[leaf],sizeof names[leaf],"archive372-leaf-%03u",leaf);ARCH372(n>0&&size_t(n)<sizeof names[leaf]);strings+=uint64_t(n);}
    const load_options options{.memory=&raw};ARCH372(g.initialize({.nodes=forms+1,.edges=forms,.strings=strings,.samples=leaves},options,e));
    g.strings[0]='A';g.reference_sequence={0,1};uint64_t at=1;g.reference_id={at,sizeof(identity)-1};
    for(unsigned i=0;i<sizeof(identity)-1;++i)g.strings[at++]=uint8_t(identity[i]);
    for(unsigned leaf=0;leaf<leaves;++leaf){const auto length=strlen(names[leaf]);g.samples[leaf]={at,length};for(size_t i=0;i<length;++i)g.strings[at++]=uint8_t(names[leaf][i]);
      g.nodes[leaf+1].samples_begin=leaf;g.nodes[leaf+1].sample_count=1;}
    uint64_t edge{};const auto emit=[&](uint64_t parent,int child,unsigned side){g.edges[edge]={.source_id=int64_t(edge),.parent=parent,.child=uint64_t(child)+1,.clade=side};++edge;};
    emit(0,root,0);for(unsigned n=leaves;n<forms;++n){emit(n+1,tree[n].left,0);emit(n+1,tree[n].right,1);}
    ARCH372(edge==forms&&at==strings&&finalize_graph(g,options,e));rs_fold_metrics built{};
    ARCH372(fold.initialize(g,{.memory=&memory},rs_normalization::input_order_left_comb,{work},built,e)&&built.prepared);
    ARCH372(fold.node_count()==forms&&fold.observations().leaf_count()==leaves);
  }
  uint64_t cut(int wanted)const{
    uint64_t found=none;
    const auto walk=[&](auto&& self,uint64_t actual,int expected)->void{
      if(expected==wanted){ARCH372(found==none);found=actual;}
      const auto* n=fold.node(actual);ARCH372(n);
      if(expected<int(leaves)){ARCH372(n->logical_leaf==unsigned(expected));return;}
      ARCH372(n->partition_count==1);const auto* p=fold.partition(n->partitions_begin);ARCH372(p&&p->slot_count==2);
      const auto* a=fold.slot(p->slots_begin);const auto* b=fold.slot(p->slots_begin+1);ARCH372(a&&b&&a->alternative_count==1&&b->alternative_count==1);
      self(self,fold.alternative(a->alternatives_begin),tree[expected].left);self(self,fold.alternative(b->alternatives_begin),tree[expected].right);
    };
    walk(walk,fold.root(),root);ARCH372(found!=none);return found;
  }
};
inline rs_locus_trajectory_limits epoch_policy(){
  rs_context_limits kernel{};kernel.work.max_work=work;kernel.max_classes=64;kernel.tile_classes=2;
  rs_locus_trajectory_limits policy{};error e{};
  ARCH372(rs_moderate_locus_policy(16,kernel,policy,e));return policy;
}
inline void zero_objective(const rs_local_domain& domain){
  error e{};rs_local_domain_metrics m{};ARCH372(domain.inspect(m,e)&&m.ready&&m.retained&&!m.score&&!m.ua&&!m.loci&&!m.starts&&!m.moves);
  const auto* f=domain.carrier_view(e);ARCH372(f&&f->observations().leaf_count()==epoch_source::leaves);
  for(unsigned leaf=0;leaf<epoch_source::leaves;++leaf){uint8_t mask{};ARCH372(f->mask(leaf,1,mask,e)&&mask==1);}
  memory_budget query{8*mib};rs_score_metrics scored{};ARCH372(f->score({work},scored,e,&query)&&scored.completed&&!scored.score&&!scored.ua_score&&!query.current());
}
inline void initialize_epoch(rs_local_domain& owner,epoch_source& source,epoch_roles& roles){
  // The 202-leaf PRIMARY is proper and is not a PLAN port. Its two literal
  // 101-leaf children are mandatory PLAN ports under the moderate band.
  const uint64_t cuts[]{source.cut(source.primary),source.cut(source.first),source.cut(source.second)};
  rs_conditional_port_spec ports[2]{{cuts[1],rs_conditional_port_role::mandatory},{cuts[2],rs_conditional_port_role::mandatory}};
  rs_local_domain_metrics m{};error e{};
  ARCH372(owner.initialize_experiment(source.fold,ports,2,{101,300},cuts[0],cuts,3,113,epoch_policy(),
    {work,17,work,23},roles.budgets(),roles.options(),m,e)&&m.ready&&m.retained);
  zero_objective(owner);
}
} // namespace archive372
