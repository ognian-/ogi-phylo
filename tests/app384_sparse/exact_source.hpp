#pragma once
// Exact bounded values/ownership observer for these tiny Original literals.
// It is not a producer cache, fingerprint authority or scientific scorer.
#include <ogi_phylo/graph.hpp>
#include <string.h>
namespace app384_exact {
using namespace ogi_phylo;
template<class T,size_t N> struct records {
 T values[N]{};const T* addresses[N]{};size_t count{};
 template<class Table> bool take(const Table& table){if(table.size()>N)return false;count=size_t(table.size());for(size_t i=0;i<count;++i){addresses[i]=&table[i];::memcpy(&values[i],&table[i],sizeof(T));}return true;}
 template<class Table> bool same(const Table& table)const{if(table.size()!=count)return false;for(size_t i=0;i<count;++i)if(&table[i]!=addresses[i]||::memcmp(&values[i],&table[i],sizeof(T)))return false;return true;}
};
// Expected complete nonreference sequence. Positive reference coordinates are
// supplied independently; no point-only loop or handle equality can hide extras.
inline bool genome(const graph& g,uint64_t id,const uint8_t* expected,const uint8_t* reference,unsigned sites){if(id>=g.nodes.size()||!expected||!reference)return false;auto cursor=g.genome_storage.begin(g.nodes[id].genome);genome_entry entry{};uint64_t count{};for(unsigned p=0;p<sites;++p){if(expected[p]>3||reference[p]>3)return false;if(expected[p]==reference[p])continue;if(!g.genome_storage.next(cursor,entry)||entry.position!=int32_t(p+1)||entry.base!=expected[p])return false;++count;}return !g.genome_storage.next(cursor,entry)&&g.nodes[id].genome.count==count;}
class image {
 static constexpr size_t nodes_cap=64,entries_cap=64;
 const graph* owner_{};memory_budget* memory_{};bool ok_{},check_provider_history_{true};uint64_t root_{};source_format format_{};bool finalized_{};
 text_ref reference_id_{},reference_sequence_{},newick_{};graph_plan plan_{};graph_metrics metrics_{};
 records<node,nodes_cap> nodes_{};records<edge,256> edges_{};records<mutation,2048> mutations_{};
 records<int32_t,2048> alleles_{};records<uint8_t,4096> strings_{};records<text_ref,64> samples_{},annotations_{};
 records<uint64_t,256> outgoing_{},incoming_{};records<uint64_t,nodes_cap> topological_{};
 genome_entry entries_[nodes_cap][entries_cap]{};size_t entry_counts_[nodes_cap]{};
 genome_mode mode_{};genome_metrics genome_metrics_{};uint64_t stored_nodes_{},stored_entries_{},index_bytes_{},node_bytes_{},sharing_{};
 uint64_t limit_{},current_{},peak_{},scratch_{},scratch_peak_{},allocations_{},copies_{};
 public:
 // A workspace MAIN budget also owns admitted descriptors/history unrelated
 // to this immutable graph. That caller keeps role bounds/drain checks and
 // passes false; record/storage/address/genome/owner checks always remain exact.
 explicit image(const graph& g,bool check_provider_history=true):owner_(&g),memory_(g.memory),check_provider_history_(check_provider_history),root_(g.root),format_(g.format),finalized_(g.finalized),reference_id_(g.reference_id),reference_sequence_(g.reference_sequence),newick_(g.newick){
  if(!memory_||!nodes_.take(g.nodes)||!edges_.take(g.edges)||!mutations_.take(g.mutations)||!alleles_.take(g.alleles)||!strings_.take(g.strings)||!samples_.take(g.samples)||!annotations_.take(g.annotations)||!outgoing_.take(g.outgoing)||!incoming_.take(g.incoming)||!topological_.take(g.topological))return;
  ::memcpy(&plan_,&g.plan,sizeof plan_);::memcpy(&metrics_,&g.metrics,sizeof metrics_);::memcpy(&genome_metrics_,&g.genome_storage.metrics(),sizeof genome_metrics_);mode_=g.genome_storage.mode();stored_nodes_=g.genome_storage.stored_nodes();stored_entries_=g.genome_storage.stored_entries();index_bytes_=g.genome_storage.index_bytes();node_bytes_=g.genome_storage.stored_node_bytes();sharing_=g.genome_storage.sharing_hits();
  for(size_t n=0;n<nodes_.count;++n){auto cursor=g.genome_storage.begin(g.nodes[n].genome);genome_entry entry{};while(g.genome_storage.next(cursor,entry)){if(entry_counts_[n]==entries_cap)return;entries_[n][entry_counts_[n]++]=entry;}if(entry_counts_[n]!=g.nodes[n].genome.count)return;}
  limit_=memory_->limit();current_=memory_->current();peak_=memory_->peak();scratch_=memory_->scratch_current();scratch_peak_=memory_->scratch_peak();allocations_=memory_->allocation_count();copies_=memory_->tracked_copy_bytes();ok_=true;
 }
 bool valid()const{return ok_;}
 bool same(const graph& g)const{
  if(!ok_||&g!=owner_||g.memory!=memory_||g.root!=root_||g.format!=format_||g.finalized!=finalized_||::memcmp(&g.reference_id,&reference_id_,sizeof reference_id_)||::memcmp(&g.reference_sequence,&reference_sequence_,sizeof reference_sequence_)||::memcmp(&g.newick,&newick_,sizeof newick_)||::memcmp(&g.plan,&plan_,sizeof plan_)||::memcmp(&g.metrics,&metrics_,sizeof metrics_))return false;
  if(!nodes_.same(g.nodes)||!edges_.same(g.edges)||!mutations_.same(g.mutations)||!alleles_.same(g.alleles)||!strings_.same(g.strings)||!samples_.same(g.samples)||!annotations_.same(g.annotations)||!outgoing_.same(g.outgoing)||!incoming_.same(g.incoming)||!topological_.same(g.topological))return false;
  if(g.genome_storage.mode()!=mode_||g.genome_storage.stored_nodes()!=stored_nodes_||g.genome_storage.stored_entries()!=stored_entries_||g.genome_storage.index_bytes()!=index_bytes_||g.genome_storage.stored_node_bytes()!=node_bytes_||g.genome_storage.sharing_hits()!=sharing_||::memcmp(&g.genome_storage.metrics(),&genome_metrics_,sizeof genome_metrics_))return false;
  for(size_t n=0;n<nodes_.count;++n){auto cursor=g.genome_storage.begin(g.nodes[n].genome);genome_entry entry{};for(size_t i=0;i<entry_counts_[n];++i)if(!g.genome_storage.next(cursor,entry)||entry.position!=entries_[n][i].position||entry.base!=entries_[n][i].base)return false;if(g.genome_storage.next(cursor,entry))return false;}
  return !check_provider_history_||(memory_->limit()==limit_&&memory_->current()==current_&&memory_->peak()==peak_&&memory_->scratch_current()==scratch_&&memory_->scratch_peak()==scratch_peak_&&memory_->allocation_count()==allocations_&&memory_->tracked_copy_bytes()==copies_);
 }
};
} // namespace app384_exact
