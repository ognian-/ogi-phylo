#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/rs_local_session.hpp>
#include "original_tree_oracle.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// Standalone HOST Original: public headers, public transport examples and the
// separately frozen original_tree_oracle.hpp are its only project inputs.
// No production fixture header or implementation is included.
namespace construction_frontend_original {
using namespace ogi_phylo;
using namespace ogi_phylo::larch3;
constexpr uint64_t mib=uint64_t{1}<<20;
constexpr uint64_t work=500000000;
constexpr uint64_t persistence=500000000;
constexpr uint64_t trials=511;
const char* phase="startup";

void check(bool value,const std::string& message) {
  if(!value) throw std::runtime_error(std::string(phase)+": "+message);
}
void good(bool value,const error& e,const char* operation) {
  check(value&&e.code==errc::none,std::string(operation)+" code="+
      std::to_string(unsigned(e.code))+" "+(e.message?e.message:""));
}
struct File {
  FILE* value{};
  explicit File(FILE* input):value(input) {check(value!=nullptr,"open HOST stream");}
  File(const File&)=delete;
  File& operator=(const File&)=delete;
  ~File() {if(value) ::fclose(value);}
};
std::string path(const std::string& directory,const char* leaf) {
  check(!directory.empty(),"empty temporary directory");
  return directory+(directory.back()=='/'?"":"/")+leaf;
}
std::string quoted(const std::string& text) {
  std::string result="\"";
  for(unsigned char c:text) {
    check(c>=32&&c!=127,"control byte in authored path");
    if(c=='\\'||c=='\"') result+='\\';
    result+=char(c);
  }
  return result+'\"';
}
void write_input(const std::string& filename,const std::string& text) {
  File output{::fopen(filename.c_str(),"wbx")};
  check(::fwrite(text.data(),1,text.size(),output.value)==text.size()&&
      !::fflush(output.value),"write exclusive authored input");
}
std::string contents(FILE* file) {
  check(!::fflush(file)&&!::fseek(file,0,SEEK_SET),"rewind HOST output");
  std::string result;
  char bytes[4096];
  for(;;) {
    const size_t n=::fread(bytes,1,sizeof bytes,file);
    result.append(bytes,n);
    if(n<sizeof bytes) {check(::feof(file)&&!::ferror(file),"read HOST output");break;}
  }
  return result;
}
workspace_options options() {
  workspace_options result;
  result.aggregate_bytes=uint64_t{1024}*mib;
  result.controller_bytes=16*mib;result.seed_bytes=16*mib;
  result.working_bytes=16*mib;result.score_bytes=16*mib;
  result.merge_bytes=16*mib;result.output_bytes=16*mib;
  result.merge_preparation_bytes=16*mib;
  result.max_node_site_work=work;
  return result;
}
rs_locus_trajectory_limits trajectory() {
  rs_locus_trajectory_limits result;
  result.max_loci=4;
  result.domain=rs_locus_search_domain::whole_locus;
  result.endpoint_storage=rs_locus_endpoint_storage::owned_local;
  result.whole={3,3,2};
  result.search.local.kernel.work.max_work=work;
  result.search.local.kernel.tile_classes=4;
  result.search.local.max_trials=trials;
  result.search.local.max_nodes=64;result.search.local.max_moves=10000;
  result.search.starts=2;result.search.max_sweeps=2;
  result.search.max_keys=64;result.search.max_donors=8;
  return result;
}

original::Tree authored_tree() {
  auto result=original::small_tree();
  result.reference_id="front-original";
  // Concrete singleton observations are required by the public FASTA loader.
  // The six sequences and the unresolved Newick below are authored literals.
  const std::map<std::string,std::vector<uint8_t>> rows={
    {"zulu",{1,1,2,2,4,4,8,8}}, {"amber",{2,2,1,1,4,4,8,8}},
    {"cedar",{1,1,2,2,8,8,4,4}}, {"delta",{8,8,2,2,1,1,4,4}},
    {"birch",{4,4,1,1,2,2,8,8}}, {"moss",{2,2,4,4,8,8,1,1}}
  };
  for(auto& node:result.nodes) if(node.kind==node_kind::leaf) {
    node.masks=rows.at(node.names.at(0));node.fallback=false;
  }
  return result;
}
std::string alignment(const original::Tree& tree) {
  std::string result;
  for(const auto& node:tree.nodes) if(node.kind==node_kind::leaf) {
    check(node.names.size()==1,"FASTA fixture unexpectedly condensed");
    result+='>';result+=node.names[0];result+='\n';
    for(uint8_t mask:node.masks) {
      check(mask==1||mask==2||mask==4||mask==8,"nonconcrete FASTA oracle row");
      result+=mask==1?'A':mask==2?'C':mask==4?'G':'T';
    }
    result+='\n';
  }
  return result;
}
std::string graph_text(const graph& value,text_ref text) {
  check(text.offset<=value.strings.size()&&text.size<=value.strings.size()-text.offset,
      "raw graph text bounds");
  std::string result;
  for(uint64_t i=0;i<text.size;++i) result+=char(value.strings[text.offset+i]);
  return result;
}

// Independent raw observation decoder: inherit the parent mask, then apply
// exactly the edge's allele lists.  Stored chosen genomes are never scored.
original::Tree raw_tree(const graph& value) {
  check(value.finalized&&value.nodes.size()<128,"small finalized raw graph");
  original::Tree result;
  result.reference=graph_text(value,value.reference_sequence);
  result.reference_id=graph_text(value,value.reference_id);
  result.nodes.resize(size_t(value.nodes.size()));
  unsigned uas=0;
  for(uint64_t i=0;i<value.nodes.size();++i) {
    const auto& node=value.nodes[i];auto& out=result.nodes[size_t(i)];
    out.kind=node.kind;out.id=node.source_id;
    if(node.kind==node_kind::ua) {result.ua=unsigned(i);++uas;}
    for(uint64_t j=0;j<node.outgoing_count;++j) {
      const uint64_t edge_id=value.outgoing[node.outgoing_begin+j];
      check(edge_id<value.edges.size(),"raw outgoing edge bounds");
      const auto& edge=value.edges[edge_id];
      check(edge.parent==i&&edge.child<value.nodes.size(),"raw edge endpoints");
      out.children.push_back(unsigned(edge.child));
    }
    if(node.kind==node_kind::leaf) {
      if(node.sample_count) for(uint64_t j=0;j<node.sample_count;++j)
        out.names.push_back(graph_text(value,value.samples[node.samples_begin+j]));
      else {
        check(node.compat_sample_present,"raw leaf has no sample name");
        out.names.push_back(graph_text(value,node.compat_sample));out.fallback=true;
      }
    }
  }
  check(uas==1&&result.nodes[result.ua].children.size()==1,"one actual UA boundary");
  result.root=result.nodes[result.ua].children[0];
  std::vector<uint8_t> reference;
  for(char c:result.reference) reference.push_back(uint8_t(1u<<original::detail::reference_state(c)));
  std::vector<bool> seen(result.nodes.size(),false);
  std::function<void(unsigned,const std::vector<uint8_t>&)> visit=
      [&](unsigned index,const std::vector<uint8_t>& inherited) {
    check(index<result.nodes.size()&&!seen[index],"raw observation traversal is a tree");
    seen[index]=true;
    const auto& node=value.nodes[index];
    if(node.kind==node_kind::leaf) result.nodes[index].masks=inherited;
    for(uint64_t j=0;j<node.outgoing_count;++j) {
      const auto& edge=value.edges[value.outgoing[node.outgoing_begin+j]];
      auto row=inherited;
      for(uint64_t k=0;k<edge.mutation_count;++k) {
        const auto& mutation=value.mutations[edge.mutation_begin+k];
        check(mutation.position>0&&uint64_t(mutation.position)<=row.size()&&
            mutation.allele_count>0,"raw mutation site/list bounds");
        uint8_t mask=0;
        for(uint64_t a=0;a<mutation.allele_count;++a) {
          const int32_t state=value.alleles[mutation.alleles_begin+a];
          check(state>=0&&state<4,"raw allele state");mask|=uint8_t(1u<<unsigned(state));
        }
        row[size_t(mutation.position-1)]=mask;
      }
      visit(unsigned(edge.child),row);
    }
  };
  visit(result.ua,reference);
  check(std::find(seen.begin(),seen.end(),false)==seen.end(),"all raw nodes reached");
  return result;
}
std::string original_shape(const original::Tree& tree,unsigned index) {
  const auto& node=tree.nodes.at(index);
  if(node.kind==node_kind::leaf) {
    std::string result="[";for(const auto& name:node.names) result+=name+";";
    return result+"]";
  }
  std::string result="(";
  for(unsigned child:node.children) result+=original_shape(tree,child)+",";
  return result+")";
}
void verify_raw(const original::Tree& actual,const original::Tree& authored) {
  const original::Facts a(actual),b(authored);
  check(actual.reference==authored.reference&&actual.reference_id==authored.reference_id,
      "raw reference bytes/identity match authored input");
  check(a.names==b.names&&a.masks==b.masks,"raw complete logical observations match literals");
  check(original_shape(actual,actual.root)==original_shape(authored,authored.root),
      "loader/save/reload retains unresolved original child order and clades");
}

struct Fixed {
  original::Binary tree;
  std::vector<std::string> names;
  std::vector<std::vector<uint8_t>> masks;
  rs_normalization normalization{};
};
Fixed fixed_copy(const rs_fold& fold,uint64_t sites) {
  check(fold.usable()&&fold.node_count()<4096,"small fixed carrier view");
  Fixed result;result.normalization=fold.metrics().normalization;
  const uint64_t leaves=fold.metrics().logical_leaves;
  check(leaves>0&&leaves<=63,"bounded fixed logical roster");
  result.tree.root=int(fold.root());result.tree.nodes.resize(size_t(fold.node_count()));
  for(uint64_t rank=0;rank<leaves;++rank) {
    const auto name=fold.name(rank);
    result.names.emplace_back(reinterpret_cast<const char*>(name.data),name.size);
    std::vector<uint8_t> row;
    for(uint64_t site=1;site<=sites;++site) {
      error e{};uint8_t mask{};good(fold.mask(rank,site,mask,e),e,"fixed mask observer");
      row.push_back(mask);
    }
    result.masks.push_back(std::move(row));
  }
  for(uint64_t i=0;i<fold.node_count();++i) {
    const auto* node=fold.node(i);check(node,"fixed form observer");
    auto& target=result.tree.nodes[size_t(i)];
    auto cursor=fold.begin_clade(i);uint64_t rank{};
    while(fold.next_clade(cursor,rank)) {
      check(rank<leaves,"clade member rank bounds");target.members|=uint64_t{1}<<rank;
    }
    if(node->logical_leaf!=UINT64_MAX) target.rank=int(node->logical_leaf);
    else {
      check(node->partition_count==1,"fixed inner has one partition");
      const auto* partition=fold.partition(node->partitions_begin);
      check(partition&&partition->slot_count==2,"fixed binary two-child partition");
      int* children[2]={&target.left,&target.right};
      for(unsigned child=0;child<2;++child) {
        const auto* slot=fold.slot(partition->slots_begin+child);
        check(slot&&slot->alternative_count==1,"fixed slot has one alternative");
        const uint64_t form=fold.alternative(slot->alternatives_begin);
        check(form<fold.node_count(),"fixed child form bounds");*children[child]=int(form);
      }
    }
  }
  return result;
}
std::vector<uint64_t> clades(const original::Binary& tree) {
  std::vector<uint64_t> result;
  for(const auto& node:tree.nodes) result.push_back(node.members);
  std::sort(result.begin(),result.end());return result;
}
void verify_fixed(const Fixed& actual,const original::Tree& tree,rs_normalization normalization) {
  const original::Facts facts(tree);
  const auto expected=original::expected_binary(tree,facts,normalization);
  check(actual.names==facts.names&&actual.masks==facts.masks,"full original name/mask rows survive");
  check(clades(actual.tree)==clades(expected),"exact normalized rooted topology survives");
  const auto a=original::exhaustive_score(actual.tree,tree,facts);
  const auto b=original::exhaustive_score(expected,tree,facts);
  check(a.total==b.total&&a.ua==b.ua,"independent complete whole closure agrees");
}

struct Construction {
  bool invoked{},copied{};unsigned calls{};char failure[256]{};
  rs_local_construction_metrics metrics{};
  uint64_t ua{},root{},primary{};
  std::vector<rs_local_original_node> nodes;
  std::vector<uint64_t> children,members,selected,frozen;
  std::vector<rs_conditional_port_spec> plan;
  Fixed carrier;
};
void construction_callback(void* context,const rs_local_construction& value) noexcept {
  auto& out=*static_cast<Construction*>(context);out.invoked=true;++out.calls;
  try {
    error e{};good(value.inspect(out.metrics,e),e,"construction inspect callback");
    check(value.usable()&&value.carrier_view(),"available retained construction");
    out.ua=value.original_ua();out.root=value.original_root();out.primary=value.primary_cut();
    uint64_t child_end=0,member_end=0;
    for(uint64_t i=0;i<out.metrics.original_nodes;++i) {
      const auto* node=value.original_node(i);check(node,"original record callback");
      out.nodes.push_back(*node);
      if(node->children_count) {
        check(node->children_begin<=UINT64_MAX-node->children_count,"original child bounds");
        child_end=std::max(child_end,node->children_begin+node->children_count);
      }
      if(node->logical_count) {
        check(node->logical_begin<=UINT64_MAX-node->logical_count,"original member bounds");
        member_end=std::max(member_end,node->logical_begin+node->logical_count);
      }
    }
    check(member_end<4096&&child_end<4096,"small copied original lists");
    out.children.resize(size_t(child_end));out.members.resize(size_t(member_end));
    for(const auto& node:out.nodes) {
      for(uint64_t j=0;j<node.children_count;++j) {
        const uint64_t at=node.children_begin+j;
        out.children[size_t(at)]=value.original_children()[at];
      }
      for(uint64_t j=0;j<node.logical_count;++j) {
        const uint64_t at=node.logical_begin+j;
        out.members[size_t(at)]=value.original_members()[at];
      }
    }
    for(size_t i=0;i<value.plan_count();++i) {
      out.selected.push_back(value.selected_original_node(i));out.plan.push_back(value.plan()[i]);
    }
    for(size_t i=0;i<value.frozen_count();++i) out.frozen.push_back(value.frozen_members()[i]);
    // Observers only: no score/query/persistence/share call and no workspace
    // reentry.  Every derived pointer dies before this callback returns.
    out.carrier=fixed_copy(*value.carrier_view(),out.metrics.identity.sites);
    out.copied=true;
  } catch(const std::exception& failure) {
    ::snprintf(out.failure,sizeof out.failure,"%s",failure.what());
  } catch(...) {::snprintf(out.failure,sizeof out.failure,"unknown HOST copy exception");}
}
Construction capture(workspace& w,rs_local_domain_handle owner,memory_budget& main) {
  resident_rs_local_domain_report before{},after{};error e{};
  good(w.inspect_rs_local_domain(owner,before,e),e,"owner before callback");
  const uint64_t current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes();
  Construction result;
  good(w.inspect_rs_local_domain_construction_view(owner,&result,construction_callback,e),e,
      "retained original callback");
  good(w.inspect_rs_local_domain(owner,after,e),e,"owner after callback");
  check(result.invoked&&result.calls==1&&result.copied,result.failure);
  check(main.current()==current&&main.allocation_count()==allocations&&
      main.tracked_copy_bytes()==copies,"callback wrapper has no MAIN allocation/copy effects");
  check(before.domain.allowances.work_spent==after.domain.allowances.work_spent&&
      before.domain.allowances.persistence_spent==after.domain.allowances.persistence_spent,
      "callback has no W/P debit");
  for(unsigned i=0;i<8;++i) check(
      before.budgets[i].current_bytes==after.budgets[i].current_bytes&&
      before.budgets[i].allocations==after.budgets[i].allocations&&
      before.budgets[i].tracked_copy_bytes==after.budgets[i].tracked_copy_bytes,
      "callback has no owner-provider allocation/copy effects");
  return result;
}
void verify_construction(const Construction& actual,const original::Tree& tree,
    rs_normalization normalization,rs_chart_band band) {
  const original::Facts facts(tree);
  const auto expected=original::expected_parts(tree,facts,band);
  check(actual.metrics.attempted&&actual.metrics.completed&&actual.metrics.identity_verified&&
      actual.metrics.identity.completed&&!actual.metrics.no_ports,"complete retained construction facts");
  check(actual.ua==tree.ua&&actual.root==tree.root&&actual.nodes.size()==tree.nodes.size(),
      "original graph index mapping survives retirement");
  check(actual.metrics.original_nodes==tree.nodes.size()&&actual.metrics.original_edges+1==tree.nodes.size()&&
      actual.metrics.logical_leaves==facts.names.size(),"original and logical counts");
  check(actual.metrics.band.min_leaves==band.min_leaves&&actual.metrics.band.max_leaves==band.max_leaves,
      "retained original carve band");
  for(size_t i=0;i<tree.nodes.size();++i) {
    const auto& a=actual.nodes[i];const auto& b=tree.nodes[i];
    check(a.source_id==b.id&&a.kind==b.kind&&a.parent==facts.parent[i],
        "original kind/external ID/parent retained exactly");
    check(a.children_count==b.children.size(),"original child count");
    if(a.children_count) check(a.children_begin<=actual.children.size()&&
        a.children_count<=actual.children.size()-a.children_begin,"original child range");
    for(size_t j=0;j<b.children.size();++j)
      check(actual.children[size_t(a.children_begin)+j]==b.children[j],"original finalized child order");
    check(a.logical_count==facts.members[i].size(),"original logical member count");
    if(a.logical_count) check(a.logical_begin<=actual.members.size()&&
        a.logical_count<=actual.members.size()-a.logical_begin,"original logical member range");
    for(size_t j=0;j<facts.members[i].size();++j)
      check(actual.members[size_t(a.logical_begin)+j]==facts.members[i][j],"original child/name member order");
    if(i==tree.ua) check(a.normalized_form==UINT64_MAX,"UA has no free form binding");
    else check(a.normalized_form<actual.carrier.tree.nodes.size()&&
        actual.carrier.tree.nodes[size_t(a.normalized_form)].members==facts.sets[i],
        "original form binds its exact complete logical clade");
  }
  check(actual.selected==expected&&actual.plan.size()==expected.size()&&
      actual.metrics.parts==expected.size(),"constructor PLAN uses independent maximal original clades");
  uint64_t covered=0;
  for(size_t i=0;i<expected.size();++i) {
    check(actual.plan[i].carrier_cut==actual.nodes[size_t(expected[i])].normalized_form&&
        actual.plan[i].role==rs_conditional_port_role::mandatory,"exact mandatory constructor PLAN binding");
    covered|=facts.sets[size_t(expected[i])];
  }
  uint64_t frozen=0;
  for(uint64_t rank:actual.frozen) {
    check(rank<facts.names.size()&&!(frozen&(uint64_t{1}<<rank)),"exact nonduplicate frozen ranks");
    frozen|=uint64_t{1}<<rank;
  }
  check(frozen==(facts.sets[tree.root]^covered)&&actual.metrics.frozen_leaves==actual.frozen.size()&&
      actual.metrics.covered_leaves==original::detail::cardinality(covered),"exact original frozen complement");
  check(!expected.empty()&&actual.primary==actual.plan[0].carrier_cut,"first sorted original is primary");
  verify_fixed(actual.carrier,tree,normalization);
  const auto score=original::exhaustive_score(actual.carrier.tree,tree,facts);
  check(actual.metrics.identity.score==score.total&&actual.metrics.identity.ua_score==score.ua,
      "construction identity has independent whole-assignment oracle");
}

std::vector<uint64_t> owner_key(workspace& w,rs_local_domain_handle handle) {
  error e{};resident_rs_local_domain_report r{};rs_local_trial_accounting t{};
  good(w.inspect_rs_local_domain(handle,r,e),e,"owner key");
  good(w.inspect_rs_local_domain_trials(handle,t,e),e,"owner trial key");
  const auto& d=r.domain;const auto& a=d.allowances;
  return {handle.generation,d.revision,d.leaves,d.sites,d.classes,d.ports,d.partitions,d.contexts,
    d.loci,d.moves,d.starts,d.adoptions,d.next_rng,d.score,d.ua,d.changed_parts,d.new_contexts,d.no_change,
    a.work_limit,a.work_spent,a.persistence_limit,a.persistence_spent,
    t.acquisition_trials,t.refinement_candidates,t.refinement_seed_evaluations,t.joint_trials,t.joint_ceiling};
}
rs_local_domain_handle lookup(workspace& w,const char* name) {
  error e{};rs_local_domain_handle handle{};good(w.lookup_rs_local_domain(name,handle,e),e,"local owner lookup");return handle;
}
uint64_t revision(workspace& w,rs_local_domain_handle h) {
  error e{};resident_rs_local_domain_report report{};good(w.inspect_rs_local_domain(h,report,e),e,"owner revision");
  return report.domain.revision;
}
void verify_output(workspace& w,rs_fold_handle output,const original::Tree& tree,
    rs_normalization normalization) {
  error e{};const auto* fold=w.rs_fold_view(output,e);good(fold!=nullptr,e,"owned output view");
  const Fixed actual=fixed_copy(*fold,tree.reference.size());verify_fixed(actual,tree,normalization);
  const auto identity=fold->observations().reference_identity();
  check(identity.size==tree.reference_id.size()&&
      (!identity.size||!::memcmp(identity.data,tree.reference_id.data(),identity.size)),"owned reference ID exact bytes");
  const original::Facts facts(tree);
  const auto expected=original::exhaustive_score(actual.tree,tree,facts);
  resident_rs_score_report report{};good(w.rs_score(output,{work},report,e),e,"actual output fresh full score");
  check(report.completed&&report.scoring.completed&&report.scoring.score==expected.total&&
      report.scoring.ua_score==expected.ua&&report.scoring.sites==tree.reference.size(),
      "output complete weighted score equals independent whole enumeration");
}
void export_reload(workspace& w,rs_fold_handle output,const std::string& filename,
    const original::Tree& tree,rs_normalization normalization) {
  error e{};resident_rs_checkpoint_report report{};rs_checkpoint_limits limits;
  limits.work.max_work=work;
  limits.max_output_bytes=4*mib;limits.max_record_bytes=mib;
  limits.max_nodes=256;limits.max_edges=512;
  good(w.rs_checkpoint(output,filename.c_str(),limits,report,e),e,"public Native export of actual finished output");
  check(report.completed&&report.checkpoint.published&&report.checkpoint.verified,
      "owned Native export independently verified before publication");
  good(w.drop_rs_fold(output,e),e,"retire finished output before fresh reload");
  object_handle raw{};good(w.load("fresh_native_reload",filename.c_str(),raw,e),e,"fresh Native reload");
  rs_fold_handle reloaded{};resident_rs_fold_report loaded{};
  good(w.create_rs_fold("fresh_native_fold",raw,rs_normalization::lexical_left_comb,{work},reloaded,loaded,e),e,
      "fresh binary reload fold");
  good(w.drop_graph(raw,e),e,"retire fresh reload source graph");
  verify_output(w,reloaded,tree,normalization);
  good(w.drop_rs_fold(reloaded,e),e,"retire fresh reload output");
}

struct Submission {
  bool ok{},refined{};parse_status status{};uint64_t committed{};
  errc code{errc::none};uint64_t offset{};std::string message,output;
};
Submission submit(workspace& w,command_frontend& frontend,const std::string& source) {
  File output{::tmpfile()};error e{};Submission result;
  const byte_view bytes{reinterpret_cast<const uint8_t*>(source.data()),source.size(),0};
  if(!frontend.begin(bytes,e)) {
    result.status=parse_status::invalid;result.code=e.code;result.offset=e.offset;
    result.message=e.message?e.message:"";result.output=contents(output.value);
    return result;
  }
  result.status=frontend.refine(1,e);result.refined=result.status==parse_status::ready;
  if(result.refined) {
    dispatch_result dispatched{};result.ok=frontend.dispatch(w,output.value,dispatched,e);
    result.committed=dispatched.committed_commands;
  }
  result.code=e.code;result.offset=e.offset;result.message=e.message?e.message:"";
  result.output=contents(output.value);
  return result;
}
void success(const Submission& result,uint64_t commits) {
  check(result.refined&&result.ok&&result.code==errc::none&&result.committed==commits,
      "authored success prefix "+result.message+" output="+result.output);
}
void rejected(const Submission& result,uint64_t expected_commits,const std::string& command) {
  check(!result.ok&&result.committed==expected_commits,
      "rejected command="+command+" expected_committed="+std::to_string(expected_commits)+
      " actual_committed="+std::to_string(result.committed)+" ok="+std::to_string(result.ok)+
      " refined="+std::to_string(result.refined)+" parse_status="+std::to_string(unsigned(result.status))+
      " code="+std::to_string(unsigned(result.code))+" offset="+std::to_string(result.offset)+
      " message="+result.message+" output="+result.output);
}
using Row=std::map<std::string,std::string>;
Row row(const std::string& text,const std::string& prefix) {
  std::istringstream input(text);std::string line;Row result;unsigned found=0;
  while(std::getline(input,line)) if(line.compare(0,prefix.size(),prefix)==0&&
      (line.size()==prefix.size()||line[prefix.size()]==' ')) {
    ++found;std::istringstream words(line.substr(prefix.size()));std::string word;
    while(words>>word) {const auto split=word.find('=');if(split!=std::string::npos)
      check(result.emplace(word.substr(0,split),word.substr(split+1)).second,"duplicate public result key");}
  }
  check(found==1,"exactly one public tagged row: "+prefix+" output="+text);return result;
}
uint64_t number(const Row& value,const char* key) {
  const auto found=value.find(key);check(found!=value.end(),std::string("public numeric key ")+key);
  const std::string& s=found->second;check(!s.empty(),"empty public integer");uint64_t n=0;
  for(char c:s) {check(c>='0'&&c<='9'&&n<=(UINT64_MAX-uint64_t(c-'0'))/10,"public uint64 syntax");n=n*10+uint64_t(c-'0');}
  return n;
}
void construction_row(const std::string& text,const char* name,const Construction& expected,bool accepted) {
  const auto value=row(text,std::string("rs_local_domain_carve_construction ")+name);
  const auto& m=expected.metrics;
  check(number(value,"accepted")==uint64_t(accepted)&&number(value,"attempted")==m.attempted&&
      number(value,"completed")==m.completed&&number(value,"no_ports")==m.no_ports&&
      number(value,"identity_verified")==m.identity_verified&&number(value,"identity_completed")==m.identity.completed,
      "authored construction status derives from new attempted construction");
  check(number(value,"normalization")==uint64_t(m.normalization.normalization)&&
      number(value,"original_nodes")==m.original_nodes&&number(value,"original_edges")==m.original_edges&&
      number(value,"logical_leaves")==m.logical_leaves&&number(value,"parts")==m.parts&&
      number(value,"covered_leaves")==m.covered_leaves&&number(value,"frozen_leaves")==m.frozen_leaves&&
      number(value,"min_leaves")==m.band.min_leaves&&number(value,"max_leaves")==m.band.max_leaves,
      "authored construction topology counts/band");
  check(number(value,"identity_total")==m.identity.score&&number(value,"identity_ua")==m.identity.ua_score&&
      number(value,"identity_classes")==m.identity.classes&&number(value,"identity_sites")==m.identity.sites,
      "authored construction full identity facts");
}
void no_old_rows(const Submission& result,const char* attempted,const char* old_name) {
  check(result.output.find(std::string("rs_local_domain_carve ")+old_name+" ")==std::string::npos&&
      result.output.find(std::string("rs_local_domain_carve_construction ")+old_name+" ")==std::string::npos,
      "failure exposed prior owner as new output");
  check(result.output.find("rs_local_domain_policy ")==std::string::npos,
      "failed carve exposed policy rows");
  std::istringstream lines(result.output);std::string line;
  while(std::getline(lines,line)) {
    const std::string tag=line.substr(0,line.find(' '));
    check(tag.find("port")==std::string::npos&&tag.find("_row")==std::string::npos,
        "failed carve exposed old language observations");
  }
  (void)attempted;
}
std::string line_call(const std::string& name,const std::vector<std::string>& values,
    const char* verb="rs_local_domain_line_begin") {
  check(values.size()==7,"seven numeric line arguments");std::string result=verb;
  result+='(';result+=name;
  for(const auto& value:values) result+=","+value;
  return result+");\n";
}
resident_rs_local_session_report session(workspace& w,rs_local_domain_handle owner) {
  resident_rs_local_session_report report{};error e{};
  good(w.inspect_rs_local_session(owner,report,e),e,"native session status after authored command");return report;
}
std::vector<uint64_t> cursor_key(workspace& w,rs_local_domain_handle owner) {
  const auto r=session(w,owner);const auto& s=r.session;
  return {uint64_t(s.phase),uint64_t(s.stop),s.input_revision,s.revision,s.next_part,s.next_start,s.parts,s.steps,
    s.work,s.trials,s.control_work,s.copy_bytes,s.active,s.completed,s.retained,
    uint64_t(s.operation.profile),s.operation.max_trials,s.operation.max_part_rounds,
    s.operation.max_quanta,s.operation.seed,uint64_t(s.completion),s.loci_drawn,s.grafts,
    s.collective_probes,s.collective_refutations,s.collective_censors,s.fallback_probes,s.fallback_completed};
}

void native_vertical(const std::string& directory,const std::string& fasta,const std::string& newick,
    const std::string& reference,const std::string& saved,const original::Tree& authored) {
  phase="native workspace raw import/save/carve/lifetime";
  memory_budget main{64*mib};
  {
    workspace w{main,options()};error e{};object_handle imported{};resident_text_import_report input{};
    good(w.load_fasta_newick("raw_import",fasta.c_str(),newick.c_str(),reference.c_str(),imported,input,e),e,
        "public original FASTA/Newick import");
    check(input.attempted&&input.completed&&input.published&&input.fasta.leaves==6,
        "raw unresolved import complete");
    const auto* original_view=w.graph_view(imported,e);good(original_view!=nullptr,e,"raw imported graph view");
    verify_raw(raw_tree(*original_view),authored);
    memory_budget writer{2*mib};native_save_metrics written{};
    good(w.save_graph(imported,saved.c_str(),writer,e,written),e,"save original unresolved native graph");
    check(written.bytes_written>0&&writer.current()==0,"exclusive raw save drains writer");
    good(w.drop_graph(imported,e),e,"retire original imported graph before native reload");
    object_handle original{};good(w.load("raw_saved",saved.c_str(),original,e),e,"reload saved raw original");
    const auto* view=w.graph_view(original,e);good(view!=nullptr,e,"raw saved original view");
    const auto tree=raw_tree(*view);verify_raw(tree,authored);
    rs_local_domain_handle owner{};rs_local_construction_metrics constructed{};resident_rs_local_domain_report started{};
    good(w.begin_rs_local_carved_experiment("native_held",original,rs_normalization::lexical_left_comb,{2,3},947,
        trajectory(),{work,0,persistence,0},owner,constructed,started,e),e,"native fresh original carve");
    check(started.published&&started.experiment_from_original&&started.construction_available&&
        !started.experiment_from_fold,"native reports retained original provenance");
    auto first=capture(w,owner,main);verify_construction(first,tree,rs_normalization::lexical_left_comb,{2,3});
    good(w.drop_graph(original,e),e,"retire original graph after owned construction");
    auto retired=capture(w,owner,main);verify_construction(retired,tree,rs_normalization::lexical_left_comb,{2,3});
    check(first.selected==retired.selected&&first.carrier.masks==retired.carrier.masks&&
        clades(first.carrier.tree)==clades(retired.carrier.tree),"retained callback is independent of source lifetime");
    object_handle next_source{};good(w.load("raw_retry",saved.c_str(),next_source,e),e,"fresh source for staged failures");
    const auto held=owner_key(w,owner);
    for(unsigned attempt=0;attempt<4;++attempt) {
      e={};rs_local_domain_handle rejected_owner{};rs_local_construction_metrics failure{};resident_rs_local_domain_report failed{};
      auto policy=trajectory();auto band=rs_chart_band{2,3};auto norm=rs_normalization::lexical_left_comb;
      auto allowance=rs_local_domain_allowances{work,0,persistence,0};
      if(attempt==0) band={4,4};
      if(attempt==1) band={0,3};
      if(attempt==2) norm=static_cast<rs_normalization>(99);
      if(attempt==3) allowance.work_limit=1;
      check(!w.begin_rs_local_carved_experiment("native_rejected",next_source,norm,band,99,policy,allowance,
          rejected_owner,failure,failed,e)&&e.code!=errc::none&&!failed.published,"native staged failure refuses publication");
      if(attempt==0) check(failure.completed&&failure.no_ports&&failure.identity_verified&&failure.parts==0,
          "honest successful no-port construction refuses proper domain");
      check(owner_key(w,lookup(w,"native_held"))==held,"failed native replacement preserves complete old owner history");
    }
    e={};rs_fold_handle held_output{};resident_rs_local_domain_report held_finished{};
    good(w.finish_rs_local_domain("native_after_failures",owner,held_output,held_finished,e),e,
        "observe actual prior carrier after every failed native replacement");
    verify_output(w,held_output,tree,rs_normalization::lexical_left_comb);
    good(w.drop_rs_fold(held_output,e),e,"retire failure-control carrier output");
    e={};rs_local_domain_handle replacement{};resident_rs_local_domain_report replaced{};
    good(w.begin_rs_local_carved_experiment("native_input",next_source,rs_normalization::input_order_left_comb,{2,3},123,
        trajectory(),{work,0,persistence,0},replacement,constructed,replaced,e),e,"atomic successful input-order replacement");
    Construction stale{};e={};
    check(!w.inspect_rs_local_domain_construction_view(owner,&stale,construction_callback,e)&&!stale.invoked,
        "stale replaced handle cannot invoke construction callback");
    e={};good(w.drop_graph(next_source,e),e,"retire replacement raw graph");
    auto final=capture(w,replacement,main);verify_construction(final,tree,rs_normalization::input_order_left_comb,{2,3});
    const auto archive=path(directory,"frontend-native-owner.archive");
    rs_chart_persistence_limits archive_limits;
    archive_limits.work.max_work=work;archive_limits.max_bytes=4*mib;archive_limits.max_record_bytes=mib;
    resident_rs_local_persistence_report archived{};
    good(w.checkpoint_rs_local_domain(replacement,archive.c_str(),archive_limits,archived,e),e,
        "bounded public local-owner checkpoint for provenance refusal");
    check(archived.persistence.attempted&&archived.persistence.completed&&archived.persistence.published&&
        archived.persistence.bytes<=archive_limits.max_bytes,"complete bounded owner checkpoint");
    rs_fold_handle output{};resident_rs_local_domain_report finished{};
    good(w.finish_rs_local_domain("native_finished",replacement,output,finished,e),e,"finish owned native output");
    good(w.drop_rs_local_domain(replacement,e),e,"retire native local owner");
    verify_output(w,output,tree,rs_normalization::input_order_left_comb);
    export_reload(w,output,path(directory,"frontend-native-finished.pb"),tree,rs_normalization::input_order_left_comb);
    rs_local_domain_handle restored{};resident_rs_local_persistence_report restoration{};
    uint64_t extra_persistence_work=0;e={};
    good(w.restore_rs_local_domain("native_restored",archive.c_str(),archive_limits,extra_persistence_work,
        restored,restoration,e),e,"bounded fresh public owner restore");
    check(restoration.persistence.completed&&restoration.persistence.restored&&
        !restoration.common.construction_available,"restored owner does not claim original unresolved provenance");
    const auto restored_history=owner_key(w,restored);
    const uint64_t restored_allocations=main.allocation_count(),restored_copies=main.tracked_copy_bytes(),
        restored_current=main.current();
    Construction unavailable{};e={};
    check(!w.inspect_rs_local_domain_construction_view(restored,&unavailable,construction_callback,e)&&
        e.code==errc::unsupported&&!unavailable.invoked&&unavailable.calls==0&&!unavailable.copied,
        "restored owner returns unsupported without invoking original-construction callback");
    check(owner_key(w,restored)==restored_history&&main.current()==restored_current&&
        main.allocation_count()==restored_allocations&&main.tracked_copy_bytes()==restored_copies,
        "unsupported provenance observer has no owner history or MAIN allocation effects");
    e={};good(w.drop_rs_local_domain(restored,e),e,"retire restored unsupported-provenance owner");
  }
  check(main.current()==0,"native workspace/providers fully retire");
}

struct Reply {uint64_t id{},committed{},code{},offset{};bool ok{},fatal{},quit{};std::string phase,body;};
void frame(FILE* input,uint64_t id,const std::string& source) {
  check(::fprintf(input,"request %llu %llu\n",(unsigned long long)id,(unsigned long long)source.size())>0&&
      ::fwrite(source.data(),1,source.size(),input)==source.size(),"write exact machine request bytes");
}
std::vector<Reply> decode(FILE* output,const frontend_options& limits) {
  check(!::fflush(output)&&!::fseek(output,0,SEEK_SET),"rewind machine output");
  char line[512]{};check(::fgets(line,sizeof line,output)!=nullptr,"machine readiness");
  unsigned long long source{},commands{},chunk{};int used{};
  check(::sscanf(line,"session protocol=1 max_source_bytes=%llu max_commands=%llu data_chunk_bytes=%llu id_rule=increasing%n",
      &source,&commands,&chunk,&used)==3&&line[used]=='\n'&&!line[used+1]&&
      source==limits.max_source_bytes&&commands==limits.max_commands&&chunk==4096,"exact public machine readiness");
  std::vector<Reply> result;std::string body;uint64_t body_id=0;bool have_body=false;
  while(::fgets(line,sizeof line,output)) {
    unsigned long long id{},count{};used=0;
    if(::sscanf(line,"data %llu %llu%n",&id,&count,&used)==2&&line[used]=='\n'&&!line[used+1]) {
      check(count>0&&count<=4096&&(!have_body||body_id==id),"machine exact frame identity/size");
      char bytes[4096];check(::fread(bytes,1,size_t(count),output)==size_t(count),"machine exact frame body");
      body.append(bytes,size_t(count));body_id=id;have_body=true;continue;
    }
    unsigned ok{},fatal{},quit{};unsigned long long committed{},code{},offset{};char stage[32]{};
    check(::sscanf(line,"done id=%llu ok=%u fatal=%u committed_commands=%llu code=%llu offset=%llu quit=%u phase=%31s%n",
        &id,&ok,&fatal,&committed,&code,&offset,&quit,stage,&used)==8&&line[used]=='\n'&&!line[used+1]&&
        ok<=1&&fatal<=1&&quit<=1&&(!have_body||body_id==id),"machine exact terminal record");
    check(result.empty()||result.back().id<id,"increasing machine reply IDs");
    result.push_back({id,committed,code,offset,bool(ok),bool(fatal),bool(quit),stage,body});
    body.clear();have_body=false;
  }
  check(::feof(output)&&!::ferror(output)&&!have_body,"complete machine transport");return result;
}

void authored_vertical(const std::string& directory,const std::string& saved,const original::Tree& authored) {
  phase="authored carve, seven expressions, failure rows and full_line transport";
  memory_budget main{64*mib},parser{32*mib};
  {
    workspace w{main,options()};command_frontend frontend{parser};error e{};object_handle original{};
    good(w.load("raw",saved.c_str(),original,e),e,"native import into authored workspace");
    const auto* graph=w.graph_view(original,e);good(graph!=nullptr,e,"authored raw graph");
    const auto tree=raw_tree(*graph);verify_raw(tree,authored);
    const auto carve=submit(w,frontend,"rs_local_domain_carve(held_previous_owner,raw,0,2,3,947,500000000,500000000,511);\n");
    success(carve,1);auto owner=lookup(w,"held_previous_owner");
    auto copied=capture(w,owner,main);verify_construction(copied,tree,rs_normalization::lexical_left_comb,{2,3});
    construction_row(carve.output,"held_previous_owner",copied,true);
    (void)row(carve.output,"rs_local_domain_carve held_previous_owner");
    const auto policy_row=row(carve.output,"rs_local_domain_policy held_previous_owner");
    check(policy_row.at("kind")=="legacy","authored carve explicit Legacy policy row");
    rs_locus_trajectory_limits policy{};rs_local_experiment_geometry geometry{};
    good(w.inspect_rs_local_domain_policy(owner,policy,geometry,e),e,"native policy from authored carve");
    rs_local_trial_accounting paid{};good(w.inspect_rs_local_domain_trials(owner,paid,e),e,"authored finite J");
    check(policy.domain==rs_locus_search_domain::whole_locus&&policy.endpoint_storage==rs_locus_endpoint_storage::owned_local&&
        policy.experiment==rs_locus_experiment_kind::legacy&&paid.joint_ceiling==trials,
        "authored carve owns whole-locus local endpoints and preserves requested finite J");
    success(submit(w,frontend,"drop(raw);\n"),1);
    copied=capture(w,owner,main);verify_construction(copied,tree,rs_normalization::lexical_left_comb,{2,3});

    const auto rev=revision(w,owner);
    const std::string expressions="const r = "+std::to_string(rev)+"+0;"
      "const w = (25000000+25000000)*2;const t = 20+3;const rounds = 2-1;"
      "const q = (2+2);const seed = 900+47;const tiers = 1-1;";
    auto begun=submit(w,frontend,expressions+line_call("held_previous_owner",{"r","w","t","rounds","q","seed","tiers"})+
        "rs_local_domain_session_status(held_previous_owner);\n");
    success(begun,2);
    auto status=session(w,owner);const auto& operation=status.session.operation;
    check(operation.profile==rs_local_session_profile::full_line&&operation.max_trials==23&&
        operation.max_part_rounds==1&&operation.max_quanta==4&&operation.seed==947&&
        !operation.repartition_enabled&&!operation.seams_enabled&&!operation.joint_search&&
        operation.loci_per_round==8&&operation.locus_min_leaves==13&&operation.locus_max_leaves==100,
        "all seven numeric expressions configure explicit full_line profile");
    check(status.session.input_revision==rev&&status.session.work_limit==100000000,
        "revision/work expressions bind exact native policy");
    const auto begin_row=row(begun.output,"rs_local_domain_line_begin held_previous_owner");
    check(begin_row.at("profile")=="full_line"&&number(begin_row,"profile_id")==uint64_t(rs_local_session_profile::full_line)&&
        begin_row.at("completion")=="none"&&number(begin_row,"completion_id")==0,
        "authored full_line profile/completion text has exact public IDs");
    for(const char* key:{"loci_drawn","grafts","collective_probes","collective_refutations","collective_censors",
        "fallback_probes","fallback_completed"}) check(number(begin_row,key)==0,"unadvanced line aggregate starts empty");
    const auto cursor=cursor_key(w,owner),history=owner_key(w,owner);
    success(submit(w,frontend,"rs_local_domain_session_advance(held_previous_owner,0);"
        "rs_local_domain_session_status(held_previous_owner);\n"),2);
    check(cursor_key(w,owner)==cursor&&owner_key(w,owner)==history,"authored advance0/status is pure");
    success(submit(w,frontend,"rs_local_domain_session_discard(held_previous_owner);\n"),1);
    const auto inactive=cursor_key(w,owner),held=owner_key(w,owner);
    const std::vector<std::string> numeric={std::to_string(rev),"10000000","23","1","4","947","0"};
    // Each one of the seven positions must contribute a numeric dependency;
    // one unresolved use blocks refinement of the complete submission.
    for(unsigned position=0;position<7;++position) {
      auto values=numeric;values[position]="missing_numeric_dependency+1";
      const auto command=line_call("held_previous_owner",values);
      const auto failure=submit(w,frontend,command);
      rejected(failure,0,command);check(!failure.refined&&failure.output.empty(),"blocked numeric dependency has no dispatch/output: "+command);
      check(owner_key(w,owner)==held&&cursor_key(w,owner)==inactive,"blocked line field preserves owner/session: "+command);
    }
    const std::vector<std::string> bad={"0","600000000001","0","5","4097","18446744073709551615+1","8"};
    for(unsigned position=0;position<7;++position) {
      auto values=numeric;values[position]=bad[position];
      const auto command=line_call("held_previous_owner",values);
      rejected(submit(w,frontend,command),0,command);
      check(owner_key(w,owner)==held&&cursor_key(w,owner)==inactive,"invalid numeric field has no scientific effects: "+command);
    }
    for(const char* invalid:{"0-1","1/(2-2)","1.5","18446744073709551616"}) {
      auto values=numeric;values[5]=invalid;const auto command=line_call("held_previous_owner",values);
      rejected(submit(w,frontend,command),0,command);
      check(owner_key(w,owner)==held&&cursor_key(w,owner)==inactive,"invalid u64 expression preserves history: "+command);
    }
    {
      auto values=numeric;values[1]="not_numeric";
      const auto command="const not_numeric = \"path-only\";"+line_call("held_previous_owner",values);
      rejected(submit(w,frontend,command),0,command);
      check(owner_key(w,owner)==held&&cursor_key(w,owner)==inactive,"quoted path has no numeric coercion: "+command);
    }
    auto boundary=numeric;boundary[2]="1";boundary[3]="4";boundary[4]="4096";boundary[5]="18446744073709551615";boundary[6]="7";
    success(submit(w,frontend,line_call("held_previous_owner",boundary)),1);
    status=session(w,owner);
    check(status.session.operation.seed==UINT64_MAX&&status.session.operation.max_part_rounds==4&&
        status.session.operation.max_quanta==4096&&status.session.operation.repartition_enabled&&
        status.session.operation.seams_enabled&&status.session.operation.joint_search,"full_line inclusive numeric boundaries");
    success(submit(w,frontend,"rs_local_domain_session_discard(held_previous_owner);\n"),1);
    success(submit(w,frontend,line_call("held_previous_owner",numeric,"rs_local_domain_session_begin")),1);
    check(session(w,owner).session.operation.profile==rs_local_session_profile::scoped_controller,
        "legacy session_begin keeps scoped_controller default");
    success(submit(w,frontend,"rs_local_domain_session_discard(held_previous_owner);\n"),1);

    success(submit(w,frontend,"load(raw_second,"+quoted(saved)+");\n"),1);
    const auto before_failures=owner_key(w,owner);
    const std::string noports_command="rs_local_domain_carve(failed_noport_owner,raw_second,0,4,4,23,500000000,500000000,511);\n";
    auto noports=submit(w,frontend,noports_command);
    rejected(noports,1,noports_command);check(noports.refined,"no-port carve reaches typed dispatcher: "+noports_command);
    const auto nr=row(noports.output,"rs_local_domain_carve_construction failed_noport_owner");
    check(number(nr,"accepted")==0&&number(nr,"attempted")==1&&number(nr,"completed")==1&&
        number(nr,"no_ports")==1&&number(nr,"parts")==0&&number(nr,"identity_verified")==1&&
        number(nr,"identity_completed")==1,"failed proper-domain publication reports its actual no-port construction");
    const auto failed_owner_row=row(noports.output,"rs_local_domain_carve failed_noport_owner");
    check(number(failed_owner_row,"workspace_published")==0,
        "no-port owner row reports failed publication of this attempted owner");
    const original::Facts facts(tree);const auto lexical=original::expected_binary(tree,facts,rs_normalization::lexical_left_comb);
    const auto identity=original::exhaustive_score(lexical,tree,facts);
    check(number(nr,"identity_total")==identity.total&&number(nr,"identity_ua")==identity.ua,
        "no-port identity is a fresh valid whole score");
    no_old_rows(noports,"failed_noport_owner","held_previous_owner");
    check(owner_key(w,lookup(w,"held_previous_owner"))==before_failures,"authored no-port failure preserves prior owner");
    const std::vector<std::pair<const char*,std::string>> failed_carves={
      {"failed_norm","99,2,3,23,500000000,500000000,511"},
      {"failed_band","0,0,3,23,500000000,500000000,511"},
      {"failed_work","0,2,3,23,1,500000000,511"},
      {"failed_joint","0,2,3,23,500000000,500000000,0"}
    };
    for(const auto& item:failed_carves) {
      const auto command=std::string("rs_local_domain_carve(")+item.first+",raw_second,"+item.second+");\n";
      auto failure=submit(w,frontend,command);
      const bool paid_work=::strcmp(item.first,"failed_work")==0;
      rejected(failure,paid_work?1:0,command);no_old_rows(failure,item.first,"held_previous_owner");
      if(paid_work) {
        const auto attempt=row(failure.output,std::string("rs_local_domain_carve_construction ")+item.first);
        const auto refused=row(failure.output,std::string("rs_local_domain_carve ")+item.first);
        check(failure.code==errc::resource_limit&&number(attempt,"accepted")==0&&
            number(attempt,"completed")==0&&number(attempt,"work")<=1&&
            number(refused,"workspace_published")==0&&number(refused,"W_limit")==1&&
            number(refused,"W_spent")<=1,
            "consumed WORK-limit admission has bounded work, no construction completion or publication: "+command+failure.output);
      }
      check(owner_key(w,lookup(w,"held_previous_owner"))==before_failures,"authored failed replacement holds W/P/J/RNG/domain: "+command);
    }
    e={};rs_fold_handle failure_control{};resident_rs_local_domain_report failure_finished{};
    good(w.finish_rs_local_domain("authored_after_failures",owner,failure_control,failure_finished,e),e,
        "actual old carrier after failed authored replacements");
    verify_output(w,failure_control,tree,rs_normalization::lexical_left_comb);
    good(w.drop_rs_fold(failure_control,e),e,"retire authored failure-control output");
    auto replacement=submit(w,frontend,"rs_local_domain_carve(replacement_input,raw_second,1,2,3,947,500000000,500000000,511);\n");
    success(replacement,1);const auto old=owner;owner=lookup(w,"replacement_input");
    Construction stale{};e={};
    check(!w.inspect_rs_local_domain_construction_view(old,&stale,construction_callback,e)&&!stale.invoked,
        "authored successful replacement invalidates prior owner callback handle");
    copied=capture(w,owner,main);verify_construction(copied,tree,rs_normalization::input_order_left_comb,{2,3});
    construction_row(replacement.output,"replacement_input",copied,true);
    success(submit(w,frontend,"drop(raw_second);\n"),1);
    copied=capture(w,owner,main);verify_construction(copied,tree,rs_normalization::input_order_left_comb,{2,3});

    // Same actual command dispatcher over byte-framed streams.  Advance0 is
    // deliberately used: this is transport/configuration identity coverage,
    // and makes no claim about a positively advanced full-line search domain.
    File input{::tmpfile()},output{::tmpfile()},diagnostics{::tmpfile()};
    const auto machine_rev=revision(w,owner);
    frame(input.value,0,"const mr = "+std::to_string(machine_rev)+";"+
        line_call("replacement_input",{"mr","10000000","7","1","1","947","0"})+
        "rs_local_domain_session_status(replacement_input);\n");
    frame(input.value,1,line_call("replacement_input",{"missing_line_dependency","10000000","7","1","1","947","0"}));
    frame(input.value,2,"rs_local_domain_session_advance(replacement_input,0);"
        "rs_local_domain_session_status(replacement_input);rs_local_domain_session_discard(replacement_input);\n");
    frame(input.value,3,"rs_local_domain_finish(authored_out,replacement_input);"
        "rs_local_domain_drop(replacement_input);rs_score(authored_out);\n");
    frame(input.value,UINT64_MAX,"quit;\n");
    check(!::fflush(input.value)&&!::fseek(input.value,0,SEEK_SET),"rewind exact framed input");e={};
    good(run_machine_session(input.value,output.value,diagnostics.value,w,frontend,1,e),e,"same public machine-session path");
    const auto replies=decode(output.value,frontend.options());
    const uint64_t ids[5]={0,1,2,3,UINT64_MAX},commits[5]={2,0,3,3,1};
    check(replies.size()==5,"five independently framed complete replies");
    for(size_t i=0;i<5;++i) {
      const auto& reply=replies[i];
      check(reply.id==ids[i]&&!reply.fatal&&reply.committed==commits[i]&&reply.quit==(i==4),"machine exact IDs/prefix/quit");
      if(i==1) check(!reply.ok&&reply.code>0&&reply.phase=="refine"&&reply.body.empty(),"blocked frame rejects and recovers");
      else check(reply.ok&&reply.code==0&&reply.offset==0&&reply.phase=="complete","machine complete successful request");
    }
    const auto machine_line=row(replies[0].body,"rs_local_domain_line_begin replacement_input");
    check(machine_line.at("profile")=="full_line"&&machine_line.at("completion")=="none",
        "machine payload retains full_line profile through existing framing");
    check(!contents(diagnostics.value).empty(),"recoverable numeric error is separated from result data");
    rs_fold_handle finished{};e={};good(w.lookup_rs_fold("authored_out",finished,e),e,"actual authored finish output handle");
    verify_output(w,finished,tree,rs_normalization::input_order_left_comb);
    export_reload(w,finished,path(directory,"frontend-authored-finished.pb"),tree,rs_normalization::input_order_left_comb);
  }
  check(main.current()==0&&parser.current()==0,"authored workspace/parser providers fully retire");
}

void run(const std::string& directory) {
  const auto authored=authored_tree();
  const auto fasta=path(directory,"frontend-original.fa"),newick=path(directory,"frontend-original.nwk"),
      reference=path(directory,"frontend-original-reference.fa"),saved=path(directory,"frontend-raw-original.pb");
  write_input(fasta,alignment(authored));
  write_input(newick,"((delta,birch)Q,moss,(cedar,(zulu,amber)A)P)R;\n");
  write_input(reference,">front-original\nAACCGGTT\n");
  native_vertical(directory,fasta,newick,reference,saved,authored);
  authored_vertical(directory,saved,authored);
  ::fprintf(stdout,"construction_frontend_original: raw import/save; maximal original carve; retained read-only callback; "
      "source retirement; exact W/P/J rollback; seven numeric expressions and blocked/invalid controls; "
      "full_line versus scoped profile; five byte-framed replies; authored finish/Native export/fresh reload; "
      "independent complete observations/topology/whole-assignment scores\n");
}
} // namespace construction_frontend_original

int main(int argc,char** argv) {
  try {
    construction_frontend_original::check(argc==2,"usage: executable TEMPORARY_DIRECTORY");
    construction_frontend_original::run(argv[1]);return 0;
  } catch(const std::exception& failure) {
    ::fprintf(stderr,"construction_frontend_original: %s\n",failure.what());return 1;
  }
}
