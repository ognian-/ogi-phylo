#pragma once
#include "source_best_fixture.hpp"
namespace loop_original {
namespace t=app388;namespace d=delivery_fixture;namespace f=source_best_fixture;
using namespace ogi_phylo;
enum class reference_profile {fixture_id,merged_sequence};
constexpr unsigned word_cap=128,row_cap=32,assigned_cap=64;
struct assigned_pair {uint64_t total{},ua{};};
struct word {d::clade_row rows[row_cap]{};unsigned count{};uint64_t total{},ua{};assigned_pair assigned[assigned_cap]{};unsigned assignments{};};
int compare(const word& a,const word& b){if(a.count!=b.count)return a.count<b.count?-1:1;for(unsigned n=0;n<a.count;++n){if(a.rows[n].mask!=b.rows[n].mask)return a.rows[n].mask<b.rows[n].mask?-1:1;if(a.rows[n].degree!=b.rows[n].degree)return a.rows[n].degree<b.rows[n].degree?-1:1;}return 0;}
word describe(const t::model& m){word out{};d::clade_row rows[t::max_nodes]{};out.count=d::identity(m,rows);A388(out.count<=row_cap);for(unsigned n=0;n<out.count;++n)out.rows[n]=rows[n];const auto value=t::score(m);out.total=value.total;out.ua=value.ua;return out;}
struct language {word words[word_cap]{};unsigned count{};uint64_t embeddings{},minimum_records{t::infinity},minimum_without_ua{t::infinity};};
bool has_assignment(const word& value,uint64_t total,uint64_t ua){for(unsigned n=0;n<value.assignments;++n)if(value.assigned[n].total==total&&value.assigned[n].ua==ua)return true;return false;}
void assignment(word& value,uint64_t total,uint64_t ua){A388(total>=value.total&&ua<=total);if(!has_assignment(value,total,ua)){A388(value.assignments<assigned_cap);value.assigned[value.assignments++]={total,ua};}}
bool contains(const language& set,const word& item){for(unsigned n=0;n<set.count;++n)if(!compare(set.words[n],item)){const auto& found=set.words[n];A388(found.total==item.total&&found.ua==item.ua);for(unsigned a=0;a<item.assignments;++a)if(!has_assignment(found,item.assigned[a].total,item.assigned[a].ua))return false;return true;}return false;}
void subset(const language& a,const language& b){for(unsigned n=0;n<a.count;++n)A388(contains(b,a.words[n]));}
void same(const language& a,const language& b){A388(a.count==b.count);subset(a,b);subset(b,a);}
void same_receipt(const language& a,const language& b){same(a,b);A388(a.minimum_records==b.minimum_records&&a.minimum_without_ua==b.minimum_without_ua);}
bool has(const language& a,uint64_t total,uint64_t ua){for(unsigned n=0;n<a.count;++n)if(has_assignment(a.words[n],total,ua))return true;return false;}
uint64_t minimum(const language& a){A388(a.count);uint64_t result=t::infinity;for(unsigned n=0;n<a.count;++n)if(a.words[n].total<result)result=a.words[n].total;return result;}

// Independent coherent expansion: choose ONE edge of EVERY sibling clade,
// then join the selected child displays. Only reached groups are expanded.
// A runtime continuation avoids containers and recursive template instantiation.
struct enumerate {
 const graph& g;const t::model& data;language out{};t::model current{};uint64_t names{},records{},without_ua{};uint64_t actual_total{},actual_ua{};bool path[t::max_nodes]{};
 using continuation=void(*)(void*);
 struct rest {enumerate* self{};uint64_t at{};unsigned model{},next{};continuation done{};void* user{};};
 enumerate(const graph& graph,const t::model& literal,reference_profile profile):g(graph),data(literal),current(literal){A388(g.finalized&&g.root<g.plan.nodes&&g.plan.nodes<=t::max_nodes&&data.leaves<64);current.count=0;current.ua=0;for(auto& n:current.node)n={};
  A388(g.nodes[g.root].kind==node_kind::ua&&g.reference_sequence.size==data.sites&&g.reference_sequence.offset<=g.plan.strings&&data.sites<=g.plan.strings-g.reference_sequence.offset);
  A388(g.reference_id.offset<=g.plan.strings&&g.reference_id.size<=g.plan.strings-g.reference_id.offset);if(profile==reference_profile::fixture_id){A388(g.reference_id.size==sizeof(t::identity)-1);for(unsigned n=0;n<sizeof(t::identity)-1;++n)A388(g.strings[g.reference_id.offset+n]==uint8_t(t::identity[n]));}
  for(unsigned p=0;p<data.sites;++p){A388(g.strings[g.reference_sequence.offset+p]==uint8_t("ACGT"[data.reference[p]]));A388(t::base_at(g,g.nodes[g.root].genome,p,data.reference[p])==data.boundary[p]);}
 }
 void leaf(uint64_t at,unsigned rank){A388(rank<data.leaves&&!(names&(uint64_t{1}<<rank)));names|=uint64_t{1}<<rank;const auto genome=g.nodes[at].genome;auto cursor=g.genome_storage.begin(genome);genome_entry entry{};uint64_t count{};
  for(unsigned p=0;p<data.sites;++p){A388(t::base_at(g,genome,p,data.reference[p])==data.leaf(rank,p));if(data.leaf(rank,p)!=data.reference[p]){A388(g.genome_storage.next(cursor,entry)&&entry.position==int32_t(p+1)&&entry.base==data.leaf(rank,p));++count;}}
  A388(!g.genome_storage.next(cursor,entry)&&genome.count==count);
 }
 static void finish(void* pointer){auto& self=*static_cast<enumerate*>(pointer);A388(self.names==(uint64_t{1}<<self.data.leaves)-1&&self.current.node[0].degree==1&&++self.out.embeddings<=100000);auto value=describe(self.current);assignment(value,self.actual_total,self.actual_ua);unsigned slot{};while(slot<self.out.count&&compare(self.out.words[slot],value))++slot;if(slot==self.out.count){A388(self.out.count<word_cap);self.out.words[self.out.count++]=value;}else {A388(self.out.words[slot].total==value.total&&self.out.words[slot].ua==value.ua);assignment(self.out.words[slot],self.actual_total,self.actual_ua);}if(self.records<self.out.minimum_records)self.out.minimum_records=self.records;if(self.without_ua<self.out.minimum_without_ua)self.out.minimum_without_ua=self.without_ua;}
 static void after(void* pointer){auto& r=*static_cast<rest*>(pointer);r.self->groups(r.at,r.model,r.next,r.done,r.user);}
 void edge_values(const edge& edge){A388(edge.parent<g.plan.nodes&&edge.child<g.plan.nodes&&edge.mutation_begin<=g.plan.mutations&&edge.mutation_count<=g.plan.mutations-edge.mutation_begin&&data.sites<=16);uint8_t composed[16]{};for(unsigned p=0;p<data.sites;++p)composed[p]=t::base_at(g,g.nodes[edge.parent].genome,p,data.reference[p]);
  for(uint64_t n=0;n<edge.mutation_count;++n){const auto& event=g.mutations[edge.mutation_begin+n];A388(event.position>0&&uint64_t(event.position)<=data.sites&&event.allele_count&&event.alleles_begin<=g.plan.alleles&&event.allele_count<=g.plan.alleles-event.alleles_begin);const auto p=unsigned(event.position-1);A388(event.parent==t::base_at(g,g.nodes[edge.parent].genome,p,data.reference[p]));if(event.has_reference)A388(event.reference==data.reference[p]);const auto child=t::base_at(g,g.nodes[edge.child].genome,p,data.reference[p]);for(uint64_t a=0;a<event.allele_count;++a)A388(g.alleles[event.alleles_begin+a]==child);composed[p]=child;}
  for(unsigned p=0;p<data.sites;++p)A388(composed[p]==t::base_at(g,g.nodes[edge.child].genome,p,data.reference[p]));
 }
 void groups(uint64_t at,unsigned model,unsigned index,continuation done,void* user){const auto& n=g.nodes[at];uint64_t labels[t::max_degree]{};unsigned count{};
  A388(n.outgoing_begin<=g.plan.edges&&n.outgoing_count<=g.plan.edges-n.outgoing_begin);for(uint64_t j=0;j<n.outgoing_count;++j){const auto id=g.outgoing[n.outgoing_begin+j];A388(id<g.plan.edges&&g.edges[id].parent==at);const auto label=g.edges[id].clade;bool found{};for(unsigned k=0;k<count;++k)found|=labels[k]==label;if(!found){A388(count<t::max_degree);labels[count++]=label;}}
  for(unsigned j=0;j<count;++j)for(unsigned k=j+1;k<count;++k)if(labels[k]<labels[j]){const auto old=labels[j];labels[j]=labels[k];labels[k]=old;}
  A388(count&&(at==g.root?count==1:count>=2));if(index==count){done(user);return;}A388(index<count);rest next{this,at,model,index+1,done,user};
  for(uint64_t j=0;j<n.outgoing_count;++j){const auto& edge=g.edges[g.outgoing[n.outgoing_begin+j]];if(edge.clade!=labels[index])continue;edge_values(edge);const auto old=records,old_without=without_ua,old_total=actual_total,old_ua=actual_ua;records=t::add(records,edge.mutation_count);if(at!=g.root)without_ua=t::add(without_ua,edge.mutation_count);for(unsigned p=0;p<data.sites;++p){const auto change=uint64_t(t::base_at(g,g.nodes[edge.parent].genome,p,data.reference[p])!=t::base_at(g,g.nodes[edge.child].genome,p,data.reference[p]));actual_total=t::add(actual_total,change);if(at==g.root)actual_ua=t::add(actual_ua,change);}visit(edge.child,int(model),after,&next);records=old;without_ua=old_without;actual_total=old_total;actual_ua=old_ua;}
 }
 void visit(uint64_t at,int parent,continuation done,void* user){A388(at<g.plan.nodes&&!path[at]&&current.count<t::max_nodes);path[at]=true;const auto saved_count=current.count;const auto saved_names=names;const auto saved_degree=parent>=0?current.node[unsigned(parent)].degree:0;const auto model=current.count++;auto& target=current.node[model];target={};target.active=true;target.parent=parent;
  if(parent>=0){auto& p=current.node[unsigned(parent)];A388(p.degree<t::max_degree);p.child[p.degree++]=int(model);}const auto& n=g.nodes[at];
  if(n.kind==node_kind::leaf){A388(!n.outgoing_count);const auto aliases=n.sample_count?n.sample_count:uint64_t(n.compat_sample_present);A388(aliases&&aliases<=data.leaves);if(n.sample_count)A388(n.samples_begin<=g.plan.samples&&aliases<=g.plan.samples-n.samples_begin);
   for(uint64_t a=0;a<aliases;++a){const auto name=n.sample_count?g.samples[n.samples_begin+a]:n.compat_sample;unsigned rank{};while(rank<data.leaves&&!d::name_equal(g,name,rank))++rank;leaf(at,rank);if(aliases==1)target.leaf=int(rank);else {A388(current.count<t::max_nodes&&target.degree<t::max_degree);const auto child=current.count++;current.node[child]={};current.node[child].active=true;current.node[child].leaf=int(rank);current.node[child].parent=int(model);target.child[target.degree++]=int(child);}}
   done(user);
  }else {A388((at==g.root)==(n.kind==node_kind::ua));groups(at,model,0,done,user);}
  current.count=saved_count;names=saved_names;if(parent>=0)current.node[unsigned(parent)].degree=saved_degree;path[at]=false;
 }
 language run(){visit(g.root,-1,finish,this);A388(out.count&&out.embeddings);for(unsigned n=0;n<out.count;++n)for(unsigned k=n+1;k<out.count;++k)if(compare(out.words[k],out.words[n])<0){const auto old=out.words[n];out.words[n]=out.words[k];out.words[k]=old;}return out;}
};
language displays(const graph& graph,const t::model& data,reference_profile profile=reference_profile::fixture_id){enumerate walk{graph,data,profile};return walk.run();}
void write(const char* path,const language& set){FILE* file=::fopen(path,"wx");A388(file&&::fprintf(file,"LoopLanguage2 %u %llu %llu\n",set.count,(unsigned long long)set.minimum_records,(unsigned long long)set.minimum_without_ua)>0);for(unsigned n=0;n<set.count;++n){const auto& w=set.words[n];A388(w.assignments&&::fprintf(file,"%u %llu %llu %u\n",w.count,(unsigned long long)w.total,(unsigned long long)w.ua,w.assignments)>0);for(unsigned r=0;r<w.count;++r)A388(::fprintf(file,"%llu %u\n",(unsigned long long)w.rows[r].mask,w.rows[r].degree)>0);for(unsigned a=0;a<w.assignments;++a)A388(::fprintf(file,"%llu %llu\n",(unsigned long long)w.assigned[a].total,(unsigned long long)w.assigned[a].ua)>0);}A388(!::fclose(file));}
language read(const char* path){FILE* file=::fopen(path,"r");A388(file);language out{};char tag[32]{};unsigned long long a{},b{};A388(::fscanf(file,"%31s %u %llu %llu",tag,&out.count,&a,&b)==4&&!::strcmp(tag,"LoopLanguage2")&&out.count&&out.count<=word_cap);out.minimum_records=a;out.minimum_without_ua=b;for(unsigned n=0;n<out.count;++n){auto& w=out.words[n];unsigned assignments{};A388(::fscanf(file,"%u %llu %llu %u",&w.count,&a,&b,&assignments)==4&&w.count&&w.count<=row_cap&&assignments&&assignments<=assigned_cap);w.total=a;w.ua=b;for(unsigned r=0;r<w.count;++r){A388(::fscanf(file,"%llu %u",&a,&w.rows[r].degree)==2);w.rows[r].mask=a;}for(unsigned x=0;x<assignments;++x){A388(::fscanf(file,"%llu %llu",&a,&b)==2);assignment(w,a,b);}}char extra{};A388(::fscanf(file," %c",&extra)==EOF&&!::ferror(file)&&!::fclose(file));return out;}
} // namespace loop_original
