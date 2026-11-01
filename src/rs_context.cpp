#include <ogi_phylo/rs_context.hpp>
#include "rs_fold_internal.hpp"
#include "rs_context_internal.hpp"
#include "rs_context_owner.hpp"

namespace ogi_phylo {
using namespace rs_context_detail;
namespace {
constexpr uint64_t none=__UINT64_MAX__,infinity=rs_envelope_infinity;
rs_status failure_status(const error& err) noexcept {
  return err.code==errc::resource_limit?rs_status::incomplete:err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
}
}
rs_context::~rs_context(){if(data_){auto* memory=data_->memory;data_->~state();memory->deallocate(data_);}}
bool rs_context::usable() const noexcept{return data_&&data_->ready;}
uint64_t rs_context::row_count() const noexcept{return usable()?data_->rows.size():0;}
const rs_context_row* rs_context::row(uint64_t id) const noexcept{return usable()&&id<data_->rows.size()?&data_->rows[id]:nullptr;}
const rs_fold* rs_context::carrier_view(error& err) const noexcept {
  if(!usable()){fail(err,errc::invalid_graph,0,"RS context is not ready");return nullptr;}return &data_->carrier;
}
bool rs_context::inspect(rs_context_metrics& report,error& err) const noexcept {
  if(!usable())return fail(err,errc::invalid_graph,0,"RS context is not ready");
  report=data_->metrics;return true;
}
bool rs_context::initialize(const rs_fold& carrier,uint64_t cut,memory_budget& output,memory_budget& query,
    rs_context_limits limits,rs_context_metrics& report,error& err) noexcept {
  return initialize_selected(carrier,cut,output,query,limits,report,err,nullptr,nullptr);
}
bool rs_context::initialize_selected(const rs_fold& carrier,uint64_t cut,memory_budget& output,memory_budget& query,
    rs_context_limits limits,rs_context_metrics& report,error& err,const rs_context* inside,
    rs_context_inside_reuse_metrics* reuse,const rs_context* auxiliary) noexcept {
  report={};report.cut=cut;if(reuse)*reuse={};
  if(attempted_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS context initialized twice");}
  attempted_=true;
  if(!carrier.usable()){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS context needs a ready carrier");}
  if(!carrier.fixed_storage()){report.status=rs_status::unsupported;return fail(err,errc::unsupported,0,"RS context needs a fixed carrier");}
  if(&output==&query||&output==carrier.storage_->memory_||&query==carrier.storage_->memory_||
     &output==carrier.storage_->observation_owner_->memory_||&query==carrier.storage_->observation_owner_->memory_){
    report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS context needs distinct output and private query budgets");}
  if(inside){
    if(!reuse||!inside->usable()){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS inside reuse needs a ready original context");}
    const auto& original=inside->data_->carrier;
    if(carrier.storage_->observation_owner_!=original.storage_->observation_owner_){
      report.status=rs_status::unsupported;return fail(err,errc::unsupported,0,"RS inside reuse needs the exact observation owner");
    }
    if(&query==inside->data_->memory||&output==original.storage_->memory_||&query==original.storage_->memory_||
       &output==original.storage_->observation_owner_->memory_||&query==original.storage_->observation_owner_->memory_){
      report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS inside reuse aliases original context/source budgets");
    }
  }
  const auto& observed=carrier.observations();report.classes=observed.class_count();report.sites=observed.site_count();
  report.logical_leaves=observed.leaf_count();meter work{limits,report.work,report.cancelled,err};
  uint64_t auxiliary_full=none,auxiliary_cut=none,auxiliary_early_work{};
  const bool completed=[&]() noexcept {
    if(!work.take())return false;
    if(auxiliary){
      const auto before=report.work;
      const bool valid=[&]() noexcept {
        if(!work.take())return false;
        if(!inside||!reuse||!auxiliary->usable()||auxiliary==inside)
          return fail(err,errc::invalid_graph,0,"RS auxiliary inside needs a distinct ready original context");
        const auto& original=auxiliary->data_->carrier;
        if(!original.shares_backing(inside->data_->carrier)||
           carrier.storage_->observation_owner_!=original.storage_->observation_owner_)
          return fail(err,errc::unsupported,0,"RS auxiliary inside needs the same original and observation backing");
        if(&query==auxiliary->data_->memory||&output==original.storage_->memory_||&query==original.storage_->memory_||
           &output==original.storage_->observation_owner_->memory_||&query==original.storage_->observation_owner_->memory_)
          return fail(err,errc::invalid_graph,0,"RS auxiliary inside aliases original context/source budgets");
        return true;
      }();
      auxiliary_early_work=report.work-before;
      if(reuse)reuse->binding_work=auxiliary_early_work;
      if(!valid)return false;
    }
    if(!limits.tile_classes)return fail(err,errc::invalid_graph,0,"RS context tile width must be positive");
    if(report.classes>limits.max_classes)return fail(err,errc::resource_limit,report.classes,"RS context class limit reached");
    if(cut>=carrier.node_count())return fail(err,errc::invalid_graph,cut,"RS context cut is outside the fixed carrier");
    auto* allocation=output.allocate(sizeof(state),err);if(!allocation)return false;data_=::new(allocation) state{output};
    fixed_tree tree{query};if(!prepare_tree(carrier,carrier.root(),cut,tree,work))return false;
    report.carrier_forms=tree.nodes.size();report.part_leaves=tree.members.size();
    if(inside){
      const auto before=report.work;uint64_t source_forms{};
      const bool bound=[&]() noexcept {
        if(!work.take())return false;
        const auto& original=inside->data_->carrier;
        if(cut==carrier.root()||carrier.node(cut)->logical_leaf!=none||
           inside->data_->members.size()!=tree.members.size()||inside->data_->rows.size()!=report.classes)
          return fail(err,errc::unsupported,cut,"RS inside reuse needs the same proper internal clade");
        for(size_t i=0;i<tree.members.size();++i){
          if(!work.take())return false;
          if(tree.members[i]!=inside->data_->members[i])return fail(err,errc::unsupported,cut,"RS inside reuse cut members differ");
        }
        struct nodes {uint64_t current{},original{};};buffer<nodes> pending{query,true};
        if(!pending.push({cut,inside->data_->metrics.cut},err))return false;
        query.note_copy(sizeof(nodes));
        while(!pending.empty()){
          if(!work.take())return false;
          const auto pair=pending[pending.size()-1];pending.pop();
          const auto* a=carrier.node(pair.current);const auto* b=original.node(pair.original);
          if(!a||!b)return fail(err,errc::invalid_graph,cut,"RS inside reuse source node is unavailable");
          if(!checked_add(source_forms,1,source_forms))return fail(err,errc::overflow,cut,"RS inside reuse form count overflows");
          if(a->logical_leaf!=none||b->logical_leaf!=none){
            if(a->logical_leaf!=b->logical_leaf||a->partition_count||b->partition_count)
              return fail(err,errc::unsupported,cut,"RS inside reuse ordered leaves differ");
            continue;
          }
          const auto* ap=carrier.partition(a->partitions_begin);const auto* bp=original.partition(b->partitions_begin);
          if(a->partition_count!=1||b->partition_count!=1||!ap||!bp||!ap->slot_count||ap->slot_count!=bp->slot_count)
            return fail(err,errc::unsupported,cut,"RS inside reuse ordered partition differs");
          for(uint64_t side=0;side<ap->slot_count;++side){
            if(!work.take())return false;
            const auto* as=carrier.slot(ap->slots_begin+side);const auto* bs=original.slot(bp->slots_begin+side);
            if(!as||!bs||as->alternative_count!=1||bs->alternative_count!=1)
              return fail(err,errc::unsupported,cut,"RS inside reuse ordered slots differ");
            const auto ac=carrier.alternative(as->alternatives_begin),bc=original.alternative(bs->alternatives_begin);
            if(ac>=pair.current||bc>=pair.original)return fail(err,errc::invalid_graph,cut,"RS inside reuse child order is invalid");
            if(!pending.push({ac,bc},err))return false;
            query.note_copy(sizeof(nodes));
          }
        }
        for(uint64_t c=0;c<report.classes;++c){
          if(!work.take())return false;
          const auto* cls=observed.class_info(c);const auto& row=inside->data_->rows[size_t(c)];
          if(!cls||row.class_id!=c||row.representative_site!=cls->representative_site||row.weight!=cls->weight||row.reference!=cls->reference)
            return fail(err,errc::invalid_graph,c,"RS inside reuse class layout differs");
        }
        return work.take(0);
      }();
      reuse->binding_work=report.work-before;
      if(auxiliary&&!checked_add(reuse->binding_work,auxiliary_early_work,reuse->binding_work))
        return fail(err,errc::overflow,cut,"RS auxiliary binding work overflows");
      if(!bound)return false;
      reuse->source_forms=source_forms;
      if(auxiliary){
        const auto auxiliary_before=report.work;uint64_t auxiliary_forms{};
        const bool bound_auxiliary=[&]() noexcept {
          if(!work.take())return false;
          const auto& original=auxiliary->data_->carrier;
          const auto original_cut=auxiliary->data_->metrics.cut;
          const auto* root=original.node(original_cut);
          if(!root||original_cut==original.root()||root->logical_leaf!=none||auxiliary->data_->members.empty()||
             auxiliary->data_->rows.size()!=report.classes)
            return fail(err,errc::unsupported,original_cut,"RS auxiliary inside needs a proper internal clade");
          size_t primary_member{},auxiliary_member{};
          while(primary_member<tree.members.size()&&auxiliary_member<auxiliary->data_->members.size()){
            if(!work.take())return false;
            const auto a=tree.members[primary_member],b=auxiliary->data_->members[auxiliary_member];
            if(a==b)return fail(err,errc::unsupported,cut,"RS auxiliary inside overlaps the selected clade");
            if(a<b)++primary_member;else ++auxiliary_member;
          }
          // Current form IDs may have changed during AB emission. Bind the
          // exact member set before comparing the complete ordered subtree.
          for(size_t id=0;id<tree.nodes.size();++id){
            if(!work.take())return false;
            const auto source=tree.nodes[id].source;const auto* node=carrier.node(source);
            if(!node)return fail(err,errc::invalid_graph,source,"RS auxiliary current node is unavailable");
            if(source==carrier.root()||node->logical_leaf!=none||node->clade.count!=auxiliary->data_->members.size())continue;
            auto members=carrier.begin_clade(source);uint64_t rank{};size_t member{};bool equal=true;
            while(carrier.next_clade(members,rank)){
              if(!work.take())return false;
              if(member>=auxiliary->data_->members.size()||rank!=auxiliary->data_->members[member])equal=false;
              ++member;
            }
            if(!equal||member!=auxiliary->data_->members.size())continue;
            if(auxiliary_full!=none)return fail(err,errc::invalid_graph,source,"RS auxiliary current clade is ambiguous");
            auxiliary_full=id;
          }
          if(auxiliary_full==none)return fail(err,errc::unsupported,original_cut,"RS auxiliary current clade is absent");
          struct nodes {uint64_t current{},original{};};buffer<nodes> pending{query,true};
          if(!pending.push({tree.nodes[size_t(auxiliary_full)].source,original_cut},err))return false;
          query.note_copy(sizeof(nodes));
          while(!pending.empty()){
            if(!work.take())return false;
            const auto pair=pending[pending.size()-1];pending.pop();
            const auto* a=carrier.node(pair.current);const auto* b=original.node(pair.original);
            if(!a||!b)return fail(err,errc::invalid_graph,original_cut,"RS auxiliary source node is unavailable");
            if(!checked_add(auxiliary_forms,1,auxiliary_forms))return fail(err,errc::overflow,original_cut,"RS auxiliary form count overflows");
            if(a->logical_leaf!=none||b->logical_leaf!=none){
              if(a->logical_leaf!=b->logical_leaf||a->partition_count||b->partition_count)
                return fail(err,errc::unsupported,original_cut,"RS auxiliary ordered leaves differ");
              continue;
            }
            const auto* ap=carrier.partition(a->partitions_begin);const auto* bp=original.partition(b->partitions_begin);
            if(a->partition_count!=1||b->partition_count!=1||!ap||!bp||!ap->slot_count||ap->slot_count!=bp->slot_count)
              return fail(err,errc::unsupported,original_cut,"RS auxiliary ordered partition differs");
            for(uint64_t side=0;side<ap->slot_count;++side){
              if(!work.take())return false;
              const auto* as=carrier.slot(ap->slots_begin+side);const auto* bs=original.slot(bp->slots_begin+side);
              if(!as||!bs||as->alternative_count!=1||bs->alternative_count!=1)
                return fail(err,errc::unsupported,original_cut,"RS auxiliary ordered slots differ");
              const auto ac=carrier.alternative(as->alternatives_begin),bc=original.alternative(bs->alternatives_begin);
              if(ac>=pair.current||bc>=pair.original)return fail(err,errc::invalid_graph,original_cut,"RS auxiliary child order is invalid");
              if(!pending.push({ac,bc},err))return false;
              query.note_copy(sizeof(nodes));
            }
          }
          for(uint64_t c=0;c<report.classes;++c){
            if(!work.take())return false;
            const auto* cls=observed.class_info(c);const auto& row=auxiliary->data_->rows[size_t(c)];
            if(!cls||row.class_id!=c||row.representative_site!=cls->representative_site||row.weight!=cls->weight||row.reference!=cls->reference)
              return fail(err,errc::invalid_graph,c,"RS auxiliary class layout differs");
          }
          return work.take(0);
        }();
        if(!checked_add(reuse->binding_work,report.work-auxiliary_before,reuse->binding_work))
          return fail(err,errc::overflow,cut,"RS auxiliary binding work overflows");
        if(!bound_auxiliary)return false;
        if(!checked_add(reuse->source_forms,auxiliary_forms,reuse->source_forms))
          return fail(err,errc::overflow,cut,"RS combined inside form count overflows");
      }
      const bool pruned=[&]() noexcept {
        fixed_tree skeleton{query};buffer<uint64_t> remap{query,true};
        if(!remap.resize(tree.nodes.size(),err))return false;
        for(size_t id=0;id<tree.nodes.size();++id){
          if(!work.take())return false;
          const auto& source=tree.nodes[id];
          bool hidden=source.selected&&id!=tree.cut;
          if(auxiliary&&source.parent!=none){
            if(source.parent>=id)return fail(err,errc::invalid_graph,id,"RS auxiliary parent order is invalid");
            if(id!=auxiliary_full&&(source.parent==auxiliary_full||remap[size_t(source.parent)]==none))hidden=true;
          }
          if(hidden){remap[id]=none;continue;}
          remap[id]=skeleton.nodes.size();
          if(!skeleton.nodes.push({source.source,none,source.logical_leaf,0,0,source.selected},err))return false;
          query.note_copy(sizeof(fixed_node));
        }
        for(size_t id=0;id<tree.nodes.size();++id){
          if(!work.take())return false;
          if(remap[id]==none)continue;
          const auto& source=tree.nodes[id];auto& target=skeleton.nodes[size_t(remap[id])];
          if(source.parent!=none&&(source.parent>=remap.size()||remap[size_t(source.parent)]==none))
            return fail(err,errc::invalid_graph,id,"RS inside boundary parent mapping differs");
          target.parent=source.parent==none?none:remap[size_t(source.parent)];target.children_begin=skeleton.children.size();
          if(id!=tree.cut&&id!=auxiliary_full)for(uint64_t c=0;c<source.child_count;++c){
            if(!work.take())return false;
            const auto child=tree.children[size_t(source.children_begin+c)];
            if(child>=remap.size()||remap[size_t(child)]==none)
              return fail(err,errc::invalid_graph,id,"RS inside boundary child mapping differs");
            if(!skeleton.children.push(remap[size_t(child)],err))return false;
            query.note_copy(sizeof(uint64_t));
          }
          target.child_count=skeleton.children.size()-target.children_begin;
        }
        skeleton.cut=remap[size_t(tree.cut)];
        if(skeleton.cut==none)return fail(err,errc::invalid_graph,cut,"RS inside boundary cut mapping differs");
        if(auxiliary){
          auxiliary_cut=remap[size_t(auxiliary_full)];
          if(auxiliary_cut==none||auxiliary_cut==skeleton.cut)
            return fail(err,errc::invalid_graph,cut,"RS auxiliary cut mapping differs");
        }
        // Preserve full canonical member inventory, but retire the full
        // source records/remapping before the smaller class tile plane.
        tree.nodes=static_cast<buffer<fixed_node>&&>(skeleton.nodes);
        tree.children=static_cast<buffer<uint64_t>&&>(skeleton.children);tree.cut=skeleton.cut;
        return work.take(0);
      }();
      if(!pruned)return false;
      reuse->evaluated_forms=tree.nodes.size();
    }
    report.root_cut=tree.cut==0;
    const auto parent=tree.nodes[size_t(tree.cut)].parent;report.parent=parent==none?none:tree.nodes[size_t(parent)].source;
    if(!data_->members.resize(tree.members.size(),err))return false;
    for(size_t i=0;i<tree.members.size();++i){if(!work.take())return false;data_->members[i]=tree.members[i];}
    output.note_copy(tree.members.size()*sizeof(uint64_t));
    buffer<uint64_t> path{query,true};
    for(auto id=tree.cut;id!=none;id=tree.nodes[size_t(id)].parent){
      if(!work.take()||!path.push(id,err))return false;
      if(path.size()>tree.nodes.size())return fail(err,errc::invalid_graph,id,"RS context path contains a cycle");
    }
    const auto width=report.classes<limits.tile_classes?report.classes:limits.tile_classes;uint64_t cells{};
    if(!width)return fail(err,errc::invalid_graph,0,"RS context observation domain has no classes");
    if(!checked_mul(tree.nodes.size(),width,cells)||cells>__SIZE_MAX__||report.classes>__SIZE_MAX__||width>__SIZE_MAX__)
      return fail(err,errc::overflow,0,"RS context tile or row span overflows");
    buffer<message> plane{query,true};buffer<cost_row> selected{query,true};
    if(!plane.resize(size_t(cells),err)||!selected.resize(size_t(width),err)||!data_->rows.resize(size_t(report.classes),err))return false;
    report.max_tile_classes=width;uint64_t baseline_total{},baseline_ua{},identity_total{};
    for(uint64_t first=0;first<report.classes;){
      if(!work.take())return false;
      ++report.tiles;const auto remaining=report.classes-first;const auto count=remaining<width?remaining:width;
      const bool loaded=auxiliary?inside_two_boundary_tile(carrier,observed,tree,*inside,auxiliary_cut,*auxiliary,
        first,count,width,plane,selected,work,report.node_class_cells,reuse->classes_reused):
        inside?inside_boundary_tile(carrier,observed,tree,*inside,first,count,width,plane,selected,
        work,report.node_class_cells,reuse->classes_reused):
        inside_tile(carrier,observed,tree,first,count,width,plane,selected,work,report.node_class_cells);
      if(!loaded)return false;
      for(uint64_t column=0;column<count;++column){
        if(!work.take())return false;
        const auto class_id=first+column;const auto* cls=observed.class_info(class_id);
        if(!cls||cls->reference>3)return fail(err,errc::invalid_graph,class_id,"RS context class mapping is invalid");
        rs_context_row row{};row.class_id=class_id;row.representative_site=cls->representative_site;
        row.weight=cls->weight;row.reference=cls->reference;
        for(unsigned a=0;a<4;++a)row.identity_inside[a]=selected[size_t(column)].cost[a];
        const auto& root=plane[size_t(column)];const auto ua=uint64_t(!(root.states&(1u<<row.reference)));
        uint64_t baseline{};if(!sum_cost(root.minimum,ua,baseline,err))return false;
        if(report.root_cut){
          for(unsigned a=0;a<4;++a){row.outside[a]=a==row.reference?0:infinity;row.incoming[a]=uint64_t(a!=row.reference);}
        }else{
          // H is the outside response conditioned at the current root. It
          // includes the incoming edge. Removing the path child adds only
          // sibling messages before transforming its cut edge exactly once.
          uint64_t incoming[4]{};for(unsigned a=0;a<4;++a)incoming[a]=uint64_t(a!=row.reference);
          for(size_t level=path.size()-1;level>0;--level){
            if(!work.take())return false;
            ++report.outside_steps;const auto parent_id=path[level],child_id=path[level-1];
            const auto& current=tree.nodes[size_t(parent_id)];uint64_t outside[4]{};
            for(unsigned t=0;t<4;++t){outside[t]=incoming[t];
              for(uint64_t s=0;s<current.child_count;++s){
                if(!work.take())return false;
                const auto sibling=tree.children[size_t(current.children_begin+s)];if(sibling==child_id)continue;
                const auto& value=plane[size_t(sibling*width+column)];uint64_t cost{};
                if(!sum_cost(value.minimum,uint64_t(!(value.states&(1u<<t))),cost,err)||
                   !sum_cost(outside[t],cost,outside[t],err))return false;
              }
            }
            for(unsigned a=0;a<4;++a){incoming[a]=infinity;
              for(unsigned t=0;t<4;++t){if(!work.take())return false;uint64_t cost{};
                if(!sum_cost(outside[t],uint64_t(a!=t),cost,err))return false;
                if(cost<incoming[a])incoming[a]=cost;
              }
            }
            if(level==1)for(unsigned a=0;a<4;++a){row.outside[a]=outside[a];row.incoming[a]=incoming[a];}
          }
        }
        uint64_t identity=infinity;
        for(unsigned a=0;a<4;++a){if(!work.take())return false;uint64_t cost{};
          if(!sum_cost(row.identity_inside[a],row.incoming[a],cost,err))return false;
          if(cost<identity)identity=cost;
        }
        if(identity!=baseline)return fail(err,errc::invalid_graph,class_id,"RS context identity closure disagrees with carrier");
        uint64_t weighted{},weighted_ua{},weighted_identity{};
        if(!checked_mul(baseline,row.weight,weighted)||!checked_mul(ua,row.weight,weighted_ua)||
           !checked_mul(identity,row.weight,weighted_identity)||!checked_add(baseline_total,weighted,baseline_total)||
           !checked_add(baseline_ua,weighted_ua,baseline_ua)||!checked_add(identity_total,weighted_identity,identity_total))
          return fail(err,errc::overflow,class_id,"RS context weighted identity cost overflows");
        data_->rows[size_t(class_id)]=row;output.note_copy(sizeof(row));++report.classes_completed;
      }
      first+=count;
    }
    if(!work.take(0)||!data_->carrier.share_from(carrier,err))return false;
    report.baseline_total=baseline_total;report.baseline_ua=baseline_ua;report.identity_total=identity_total;
    return true;
  }();
  report.prepared=completed;report.status=completed?rs_status::ready:failure_status(err);
  if(completed){data_->metrics=report;data_->ready=true;if(reuse)reuse->completed=true;}return completed;
}
bool rs_context::initialize_pair_selected(rs_context& second,const rs_fold& carrier,uint64_t first_cut,uint64_t second_cut,
    memory_budget& output,memory_budget& query,rs_context_limits limits,rs_context_metrics& first_report,
    rs_context_metrics& second_report,error& err) noexcept {
  first_report={};second_report={};first_report.cut=first_cut;second_report.cut=second_cut;
  if(this==&second||&first_report==&second_report||attempted_||second.attempted_){
    first_report.status=second_report.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS paired contexts need two fresh distinct owners and reports");
  }
  attempted_=second.attempted_=true;
  uint64_t total_work{};bool cancelled{};meter work{limits,total_work,cancelled,err};
  rs_context* owners[]{this,&second};rs_context_metrics* reports[]{&first_report,&second_report};
  const uint64_t cuts[]{first_cut,second_cut};
  const auto charge=[&](rs_context_metrics& report,uint64_t before) noexcept {
    if(!checked_add(report.work,total_work-before,report.work))
      return fail(err,errc::overflow,report.cut,"RS paired context phase work overflows");
    return true;
  };
  const bool completed=[&]() noexcept {
    // One cumulative meter; common compilation/inside work belongs to the
    // first report, while each cut owns its path/outside/closure row work.
    auto before=total_work;
    const bool compiled=[&]() noexcept {
      if(!work.take())return false;
      if(!carrier.fixed_storage())return fail(err,errc::unsupported,0,"RS paired contexts need a ready fixed carrier");
      if(&output==&query||&output==carrier.storage_->memory_||&query==carrier.storage_->memory_||
         &output==carrier.storage_->observation_owner_->memory_||&query==carrier.storage_->observation_owner_->memory_)
        return fail(err,errc::invalid_graph,0,"RS paired contexts need distinct output and private query budgets");
      const auto& observed=carrier.observations();
      for(unsigned side=0;side<2;++side){
        auto& report=*reports[side];report.classes=observed.class_count();report.sites=observed.site_count();
        report.logical_leaves=observed.leaf_count();
        const auto* node=carrier.node(cuts[side]);
        if(!node||cuts[side]==carrier.root()||node->logical_leaf!=none)
          return fail(err,errc::unsupported,cuts[side],"RS paired contexts need two proper internal cuts");
      }
      if(first_cut==second_cut)return fail(err,errc::unsupported,first_cut,"RS paired context cuts must be distinct");
      if(!limits.tile_classes||!observed.class_count())return fail(err,errc::invalid_graph,0,"RS paired context tile/class domain is empty");
      if(observed.class_count()>limits.max_classes)return fail(err,errc::resource_limit,observed.class_count(),"RS context class limit reached");
      for(auto* owner:owners){
        auto* allocation=output.allocate(sizeof(state),err);if(!allocation)return false;
        owner->data_=::new(allocation) state{output};
      }
      return true;
    }();
    if(!charge(first_report,before)||!compiled)return false;
    const auto& observed=carrier.observations();fixed_tree tree{query};
    before=total_work;const bool built=prepare_tree(carrier,carrier.root(),first_cut,tree,work);
    if(!charge(first_report,before)||!built)return false;
    uint64_t local_cuts[]{tree.cut,none};buffer<uint64_t> other_members{query,true};
    buffer<uint64_t> paths[]{buffer<uint64_t>{query,true},buffer<uint64_t>{query,true}};
    for(unsigned side=0;side<2;++side){
      auto& report=*reports[side];before=total_work;
      const bool prepared=[&]() noexcept {
        if(!work.take())return false;
        if(side){
          for(size_t id=0;id<tree.nodes.size();++id){
            if(!work.take())return false;
            if(tree.nodes[id].source==second_cut)local_cuts[1]=id;
          }
          if(local_cuts[1]==none)return fail(err,errc::invalid_graph,second_cut,"RS paired context second cut is outside the carrier");
          if(!fixed_members(tree,local_cuts[1],other_members,query,work))return false;
          if(other_members.empty()||other_members.size()!=carrier.node(second_cut)->clade.count)
            return fail(err,errc::invalid_graph,second_cut,"RS paired context members disagree with the cut");
          size_t a{},b{};
          while(a<tree.members.size()&&b<other_members.size()){
            if(!work.take())return false;
            if(tree.members[a]==other_members[b])return fail(err,errc::unsupported,second_cut,"RS paired context cuts must be disjoint");
            if(tree.members[a]<other_members[b])++a;else ++b;
          }
        }
        const auto& members=side?other_members:tree.members;
        report.carrier_forms=tree.nodes.size();report.part_leaves=members.size();report.root_cut=false;
        const auto parent=tree.nodes[size_t(local_cuts[side])].parent;
        if(parent==none)return fail(err,errc::invalid_graph,cuts[side],"RS paired proper cut has no parent");
        report.parent=tree.nodes[size_t(parent)].source;
        auto& stored=*owners[side]->data_;
        if(!stored.members.resize(members.size(),err))return false;
        for(size_t i=0;i<members.size();++i){if(!work.take())return false;stored.members[i]=members[i];}
        output.note_copy(members.size()*sizeof(uint64_t));
        for(auto id=local_cuts[side];id!=none;id=tree.nodes[size_t(id)].parent){
          if(!work.take()||!paths[side].push(id,err))return false;
          query.note_copy(sizeof(uint64_t));
          if(paths[side].size()>tree.nodes.size())return fail(err,errc::invalid_graph,id,"RS paired context path contains a cycle");
        }
        return work.take(0);
      }();
      if(!charge(report,before)||!prepared)return false;
    }
    const auto classes=observed.class_count(),width=classes<limits.tile_classes?classes:limits.tile_classes;
    uint64_t cells{};buffer<message> plane{query,true};buffer<cost_row> selected[]{buffer<cost_row>{query,true},buffer<cost_row>{query,true}};
    before=total_work;
    const bool allocated=[&]() noexcept {
      if(!checked_mul(tree.nodes.size(),width,cells)||cells>__SIZE_MAX__||classes>__SIZE_MAX__||width>__SIZE_MAX__)
        return fail(err,errc::overflow,0,"RS paired context tile or row span overflows");
      if(!plane.resize(size_t(cells),err))return false;
      for(unsigned side=0;side<2;++side){
        if(!selected[side].resize(size_t(width),err)||!owners[side]->data_->rows.resize(size_t(classes),err))return false;
        reports[side]->max_tile_classes=width;
      }
      return true;
    }();
    if(!charge(first_report,before)||!allocated)return false;
    uint64_t totals[2]{},uas[2]{},identities[2]{};
    for(uint64_t first=0;first<classes;){
      const auto remaining=classes-first,count=remaining<width?remaining:width;before=total_work;uint64_t second_rows{};
      const bool loaded=[&]() noexcept {
        if(!work.take())return false;
        ++first_report.tiles;
        return inside_pair_tile(carrier,observed,tree,local_cuts[1],first,count,width,plane,selected[0],selected[1],
          work,first_report.node_class_cells,second_rows);
      }();
      uint64_t copied{};
      if(!checked_mul(second_rows,sizeof(cost_row),copied)){
        if(!charge(first_report,before))return false;
        return fail(err,errc::overflow,first,"RS paired raw copy bytes overflow");
      }
      query.note_copy(copied);
      if(!charge(first_report,before)||!loaded)return false;
      for(unsigned side=0;side<2;++side){
        auto& report=*reports[side];before=total_work;
        const bool written=[&]() noexcept {
          if(side){
            if(!work.take())return false;
            ++report.tiles;
          }
          for(uint64_t column=0;column<count;++column){
            if(!work.take())return false;
            const auto class_id=first+column;const auto* cls=observed.class_info(class_id);
            if(!cls||cls->reference>3)return fail(err,errc::invalid_graph,class_id,"RS context class mapping is invalid");
            rs_context_row row{};row.class_id=class_id;row.representative_site=cls->representative_site;
            row.weight=cls->weight;row.reference=cls->reference;
            for(unsigned a=0;a<4;++a)row.identity_inside[a]=selected[side][size_t(column)].cost[a];
            const auto& root=plane[size_t(column)];const auto ua=uint64_t(!(root.states&(1u<<row.reference)));
            uint64_t baseline{};if(!sum_cost(root.minimum,ua,baseline,err))return false;
            uint64_t incoming[4]{};for(unsigned a=0;a<4;++a)incoming[a]=uint64_t(a!=row.reference);
            const auto& path=paths[side];
            for(size_t level=path.size()-1;level>0;--level){
              if(!work.take())return false;
              ++report.outside_steps;const auto parent_id=path[level],child_id=path[level-1];
              const auto& current=tree.nodes[size_t(parent_id)];uint64_t outside[4]{};
              for(unsigned t=0;t<4;++t){outside[t]=incoming[t];
                for(uint64_t s=0;s<current.child_count;++s){
                  if(!work.take())return false;
                  const auto sibling=tree.children[size_t(current.children_begin+s)];if(sibling==child_id)continue;
                  const auto& value=plane[size_t(sibling*width+column)];uint64_t cost{};
                  if(!sum_cost(value.minimum,uint64_t(!(value.states&(1u<<t))),cost,err)||
                     !sum_cost(outside[t],cost,outside[t],err))return false;
                }
              }
              for(unsigned a=0;a<4;++a){incoming[a]=infinity;
                for(unsigned t=0;t<4;++t){if(!work.take())return false;uint64_t cost{};
                  if(!sum_cost(outside[t],uint64_t(a!=t),cost,err))return false;
                  if(cost<incoming[a])incoming[a]=cost;
                }
              }
              if(level==1)for(unsigned a=0;a<4;++a){row.outside[a]=outside[a];row.incoming[a]=incoming[a];}
            }
            uint64_t identity=infinity;
            for(unsigned a=0;a<4;++a){if(!work.take())return false;uint64_t cost{};
              if(!sum_cost(row.identity_inside[a],row.incoming[a],cost,err))return false;
              if(cost<identity)identity=cost;
            }
            if(identity!=baseline)return fail(err,errc::invalid_graph,class_id,"RS context identity closure disagrees with carrier");
            uint64_t weighted{},weighted_ua{},weighted_identity{};
            if(!checked_mul(baseline,row.weight,weighted)||!checked_mul(ua,row.weight,weighted_ua)||
               !checked_mul(identity,row.weight,weighted_identity)||!checked_add(totals[side],weighted,totals[side])||
               !checked_add(uas[side],weighted_ua,uas[side])||!checked_add(identities[side],weighted_identity,identities[side]))
              return fail(err,errc::overflow,class_id,"RS context weighted identity cost overflows");
            owners[side]->data_->rows[size_t(class_id)]=row;output.note_copy(sizeof(row));++report.classes_completed;
          }
          return work.take(0);
        }();
        if(!charge(report,before)||!written)return false;
      }
      first+=count;
    }
    for(unsigned side=0;side<2;++side){
      before=total_work;const bool pinned=work.take(0)&&owners[side]->data_->carrier.share_from(carrier,err);
      if(!charge(*reports[side],before)||!pinned)return false;
    }
    for(unsigned side=0;side<2;++side){reports[side]->baseline_total=totals[side];reports[side]->baseline_ua=uas[side];reports[side]->identity_total=identities[side];}
    return true;
  }();
  for(unsigned side=0;side<2;++side){
    auto& report=*reports[side];report.cancelled=cancelled;report.prepared=completed;
    report.status=completed?rs_status::ready:failure_status(err);
    if(completed){owners[side]->data_->metrics=report;owners[side]->data_->ready=true;}
  }
  return completed;
}
bool rs_context::adopt_pair_context(rs_context& source,const rs_fold& carrier,uint64_t cut,memory_budget& output,error& err) noexcept {
  if(this==&source||attempted_||data_||!source.usable()||!carrier.fixed_storage())
    return fail(err,errc::invalid_graph,cut,"RS paired context transfer needs fresh destination and ready owners");
  const auto& stored=*source.data_;
  if(stored.memory!=&output||stored.metrics.cut!=cut||!stored.carrier.shares_backing(carrier)||
     stored.carrier.storage_->observation_owner_!=carrier.storage_->observation_owner_||
     !stored.metrics.prepared||stored.metrics.classes_completed!=carrier.observations().class_count()||
     stored.rows.size()!=carrier.observations().class_count()||stored.metrics.sites!=carrier.observations().site_count()||
     stored.metrics.logical_leaves!=carrier.observations().leaf_count())
    return fail(err,errc::invalid_graph,cut,"RS paired context transfer cut/carrier/class/budget differs");
  attempted_=true;data_=source.data_;source.data_=nullptr;
  return true;
}
bool rs_context::score_fixed_candidate(const rs_fold& candidate,uint64_t cut,memory_budget& query,
    rs_context_limits limits,rs_context_score_metrics& report,error& err) const noexcept {
  report={};report.candidate_cut=cut;
  if(!usable()||!candidate.usable()){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS contextual score needs ready context and candidate");}
  if(!candidate.fixed_storage()){report.status=rs_status::unsupported;return fail(err,errc::unsupported,0,"RS contextual score needs a fixed candidate");}
  const auto& carrier=data_->carrier;
  if(&query==data_->memory||&query==carrier.storage_->memory_||&query==carrier.storage_->observation_owner_->memory_||
     &query==candidate.storage_->memory_||&query==candidate.storage_->observation_owner_->memory_){
    report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS contextual score needs private query storage");}
  report.classes=data_->rows.size();meter work{limits,report.work,report.cancelled,err};
  const bool completed=[&]() noexcept {
    if(!work.take())return false;
    if(!limits.tile_classes)return fail(err,errc::invalid_graph,0,"RS contextual score tile width must be positive");
    if(report.classes>limits.max_classes)return fail(err,errc::resource_limit,report.classes,"RS contextual score class limit reached");
    if(cut>=candidate.node_count())return fail(err,errc::invalid_graph,cut,"RS candidate cut is outside its fixed fold");
    const rs_limits compatibility_limits{limits.work.max_work-report.work};
    const auto compatible=carrier.compatible_with(candidate,query,compatibility_limits,report.compatibility,err);
    report.work+=report.compatibility.work;
    if(limits.cancellation.stop_requested())report.cancelled=true;
    if(!compatible||!work.take(0))return false;
    if(!report.compatibility.compatible)return fail(err,errc::unsupported,cut,"RS candidate observation domain differs from carrier");
    // Compile only this candidate part. The whole candidate outside is never
    // scored, and class IDs/representatives stay those of the pinned carrier.
    fixed_tree part{query};if(!prepare_tree(candidate,cut,cut,part,work))return false;
    report.part_forms=part.nodes.size();
    if(part.members.size()!=data_->members.size())return fail(err,errc::unsupported,cut,"RS candidate cut has a different logical clade");
    for(size_t i=0;i<part.members.size();++i){if(!work.take())return false;
      if(part.members[i]!=data_->members[i])return fail(err,errc::unsupported,cut,"RS candidate cut has a different logical clade");}
    const auto width=report.classes<limits.tile_classes?report.classes:limits.tile_classes;uint64_t cells{};
    if(!width||!checked_mul(part.nodes.size(),width,cells)||cells>__SIZE_MAX__||width>__SIZE_MAX__)
      return fail(err,errc::overflow,0,"RS contextual score tile span overflows");
    buffer<message> plane{query,true};buffer<cost_row> selected{query,true};
    if(!plane.resize(size_t(cells),err)||!selected.resize(size_t(width),err))return false;
    report.max_tile_classes=width;uint64_t contextual_total{};
    for(uint64_t first=0;first<report.classes;){
      if(!work.take())return false;
      ++report.tiles;const auto remaining=report.classes-first;const auto count=remaining<width?remaining:width;
      if(!inside_tile(candidate,carrier.observations(),part,first,count,width,plane,selected,work,report.node_class_cells))return false;
      for(uint64_t column=0;column<count;++column){
        const auto class_id=first+column;const auto& row=data_->rows[size_t(class_id)];uint64_t best=infinity;
        for(unsigned a=0;a<4;++a){if(!work.take())return false;uint64_t cost{};
          if(!sum_cost(selected[size_t(column)].cost[a],row.incoming[a],cost,err))return false;
          if(cost<best)best=cost;
        }
        if(best==infinity)return fail(err,errc::invalid_graph,class_id,"RS candidate has no feasible contextual state");
        uint64_t weighted{};if(!checked_mul(best,row.weight,weighted)||!checked_add(contextual_total,weighted,contextual_total))
          return fail(err,errc::overflow,class_id,"RS contextual weighted score overflows");
        ++report.classes_completed;
      }
      first+=count;
    }
    if(!work.take(0))return false;
    report.contextual_total=contextual_total;return true;
  }();
  report.completed=completed;report.status=completed?rs_status::complete:failure_status(err);return completed;
}
} // namespace ogi_phylo
