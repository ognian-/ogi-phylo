#pragma once
#include "fixture.hpp"
// ORIGINAL App376 reader, written from RS-PREPARED-REFINEMENT.md. The closed
// <=App375 byte IO/FNV/key and old logical-value validators are reused with
// notice. No native section, current producer implementation or peer test is
// used to define the new payload's expected values.
#include "app373/refinement/refine_wire.hpp"
namespace prepared376_wire {
namespace t=prep376;namespace old=refine373_wire;using old::bytes;
struct layout {bool valid{};uint64_t version{},cell[168]{};old::layout held{};};
inline uint64_t at(const layout& l,unsigned n){return n&&n<=168?l.cell[n-1]:UINT64_MAX;}
inline bool set(bytes& b,const layout& l,unsigned n,uint64_t x){return n&&n<=(l.version==1?84u:l.version==2?101u:168u)&&old::set(b,l.held.refinement_offset+8*(n-1),x);}
inline bool declared(uint64_t kind,uint64_t seed,uint64_t depth){
  return (kind==0&&!seed&&!depth)||(kind==4&&!depth)||(kind==5&&depth>=1&&depth<=64);
}
inline bool prepared_laws(const layout& l){
  const auto* r=l.cell;const auto* a=r+101;const auto* z=r+114;const auto* h=l.held.header;
  if(l.version<3)return old::zero(r+101,67);
  uint64_t closed{},minimum{},after{},joint{},work{},starts_bound{},retained_bound{},accepted{};
  if(!old::add64(a[1],a[2],closed)||!old::add64(closed,a[3],closed)||closed!=a[0]||a[4]>a[1]||
      !old::multiply64(a[0],96,minimum)||a[5]<minimum||a[5]>h[10]||
      !old::add64(r[30],a[5],work)||work>h[10]||
      !old::multiply64(a[0],8,starts_bound)||a[8]>starts_bound||a[9]>a[8]||a[7]>a[8]||
      !old::multiply64(a[0],16,retained_bound)||a[12]>retained_bound||
      !old::add64(a[10],a[11],accepted)||accepted>a[6]||
      !old::add64(r[2],r[35],joint)||!old::add64(joint,r[90],joint)||joint>12672320)return false;
  if(!a[0])return old::zero(a,67);
  if(z[0]!=a[0]||z[6]<96||z[6]>a[5]||!old::add64(z[4],z[6],after)||after!=z[5]||after>h[10]||
      a[5]-z[6]>z[4]||z[8]>z[7]||z[10]>z[9]||z[2]<z[1]||z[11]>8||
      z[12]>z[11]||z[13]>z[12]||z[15]>z[12]||z[18]>16||
      z[22]>512||z[23]>128||z[24]>16||z[29]>uint64_t(ogi_phylo::errc::invalid_graph)||
      !old::add64(z[16],z[17],accepted)||accepted>z[14])return false;
  // Session counters are diagnostic overlaps with acquisition_trials. They
  // must fit the public actual-trial ceiling; they are not added a second time.
  uint64_t actual{};if(!old::add64(a[6],a[7],actual)||actual>r[2]||
      !old::add64(z[14],z[15],actual)||actual>r[2])return false;
  const unsigned last_index[]{14,15,12,13,16,17,18};
  const unsigned aggregate_index[]{6,7,8,9,10,11,12};
  for(unsigned i=0;i<7;++i)if(z[last_index[i]]>a[aggregate_index[i]])return false;
  // Remove LAST and validate the feasible earlier prefix independently.
  const auto previous=a[0]-1;uint64_t previous_min{},previous_starts{},previous_retained{},previous_accepted{};
  if(!old::multiply64(previous,96,previous_min)||a[5]-z[6]<previous_min||
      !old::multiply64(previous,8,previous_starts)||a[8]-z[12]>previous_starts||
      a[9]-z[13]>a[8]-z[12]||a[7]-z[15]>a[8]-z[12]||
      !old::multiply64(previous,16,previous_retained)||a[12]-z[18]>previous_retained||
      !old::add64(a[10]-z[16],a[11]-z[17],previous_accepted)||previous_accepted>a[6]-z[14]||
      z[18]>z[24]||(z[3]!=UINT64_MAX&&z[3]>=1))return false;
  for(unsigned i=25;i<=28;++i)if(!old::boolvalue(z[i]))return false;
  const bool published=z[25],adopted=z[26],cancelled=z[27],discarded=z[28];
  if(published){if(!a[1]||cancelled||discarded||z[29]||!z[11]||!z[18]||!z[22]||!z[24]||z[3]==UINT64_MAX)return false;}
  else if(adopted||(!discarded&&!a[2]))return false;
  if(discarded&&(!a[3]||cancelled||published||adopted||z[29]))return false;
  if(adopted){if(!a[4]||z[9]>=z[7]||z[2]<=z[1])return false;}
  else if(z[9]!=z[7]||z[10]!=z[8])return false;
  for(unsigned i=0;i<8;++i){const auto* d=z+30+3*i;
    if(i<z[11]){if(!declared(d[0],d[1],d[2]))return false;}
    else if(!old::zero(d,3))return false;
  }
  return true;
}
inline layout parse(const bytes& b){
  layout l{};auto& q=l.held;if(!old::bounded(b)||b.count<old::prefix_bytes+old::footer_bytes)return l;
  q.body_size=b.count-old::footer_bytes;
  if(::memcmp(b.data,"L3LOCA3\0",8)||::memcmp(b.data+q.body_size+16,"L3LOCE3\0",8)||
      old::u64(b,q.body_size)!=q.body_size||old::u64(b,q.body_size+8)!=old::checksum(b.data,q.body_size))return l;
  for(unsigned i=0;i<48;++i)q.header[i]=old::u64(b,8+8*i);
  const auto* h=q.header;if(h[0]!=3||h[1]!=1||h[2]!=6||h[3]>uint64_t(ogi_phylo::rs_normalization::explicit_binary)||
      h[27]>uint64_t(ogi_phylo::storage_backend::cdra)||h[44]>2||h[45]>10||h[8]>h[7]||h[10]>h[9]||h[12]>h[11])return l;
  size_t cursor=old::prefix_bytes;
  for(unsigned s=0;s<6;++s){const auto n=h[31+s];if(!n||cursor>q.body_size||n>q.body_size-cursor)return l;q.sections[s]={cursor,size_t(n)};cursor+=size_t(n);}
  if(cursor!=q.body_size)return l;q.refinement_offset=q.sections[5].offset;l.version=old::u64(b,q.refinement_offset);
  if(l.version<1||l.version>3)return l;const unsigned fixed=l.version==1?84:l.version==2?101:168;
  if(q.sections[5].size<fixed*8||q.sections[5].size%8)return l;
  for(unsigned i=0;i<fixed;++i)l.cell[i]=old::u64(b,q.refinement_offset+8*i);
  if(l.version==1)l.cell[84]=l.cell[26];
  for(unsigned i=0;i<101;++i)q.refine[i]=l.cell[i];
  // Old validators receive the logical compatible v1/v2 prefix. The actual
  // new wire extent and its banks are still computed independently below.
  q.wire_version=l.version==1?1:2;q.wire_fixed_cells=fixed;
  for(unsigned i=31;i<=38;++i)if(!old::boolvalue(q.refine[40+i]))return l;
  if(!old::boolvalue(q.refine[1])||!old::boolvalue(q.refine[3])||!old::boolvalue(q.refine[18])||
      !old::policy_valid(q)||!old::fork_valid(q)||!old::summary_valid(q)||!old::last_valid(q)||!old::generated_valid(q))return l;
  const auto* last=l.cell+40;q.member_count=last[39];q.choice_count=last[40];q.endpoint_choice_count=last[41];
  q.seed_key_words=last[42];q.endpoint_key_words=last[43];
  uint64_t cells=fixed,c{},e{},extent{};
  if(!old::multiply64(q.choice_count,4,c)||!old::multiply64(q.endpoint_choice_count,4,e)||
      !old::add64(cells,q.member_count,cells)||!old::add64(cells,c,cells)||!old::add64(cells,e,cells)||
      !old::add64(cells,q.seed_key_words,cells)||!old::add64(cells,q.endpoint_key_words,cells)||
      !old::multiply64(cells,8,extent)||extent!=q.sections[5].size)return l;
  cursor=q.refinement_offset+fixed*8;q.member_offset=cursor;cursor+=size_t(q.member_count)*8;
  q.seed_choices_offset=cursor;cursor+=size_t(c)*8;q.endpoint_choices_offset=cursor;cursor+=size_t(e)*8;
  q.seed_key_offset=cursor;cursor+=size_t(q.seed_key_words)*8;q.endpoint_key_offset=cursor;cursor+=size_t(q.endpoint_key_words)*8;
  if(cursor!=q.refinement_offset+q.sections[5].size||q.member_count>h[4])return l;
  uint64_t previous{};for(uint64_t i=0;i<q.member_count;++i){const auto x=old::u64(b,q.member_offset+size_t(i)*8);if(x>=h[4]||(i&&x<=previous))return l;previous=x;}
  if((q.seed_key_words&&!old::key_valid(b,q.seed_key_offset,q.seed_key_words,q.member_offset,q.member_count))||
      (q.endpoint_key_words&&!old::key_valid(b,q.endpoint_key_offset,q.endpoint_key_words,q.member_offset,q.member_count)))return l;
  q.valid=true;if(!old::historical_bounds(b,q,1,4,4)||!prepared_laws(l))return l;
  l.valid=true;return l;
}
inline bool matches(const layout& l,const ogi_phylo::rs_local_prepared_summary& s){
  if(!l.valid)return false;const uint64_t aggregate[]{s.attempts,s.finished,s.failures,s.discards,s.adoptions,s.work,s.candidates_scored,s.seed_evaluations,s.starts_started,s.starts_completed,s.accepted_nni,s.accepted_spr,s.retained};
  for(unsigned i=0;i<13;++i)if(l.cell[101+i]!=aggregate[i])return false;
  const auto& r=s.last;const uint64_t last[]{r.ordinal,r.input_revision,r.result_revision,r.part,r.before_work,r.after_work,r.work,r.before_total,r.before_ua,r.after_total,r.after_ua,r.starts,r.starts_started,r.starts_completed,r.candidates_scored,r.seed_evaluations,r.accepted_nni,r.accepted_spr,r.retained,r.new_contexts,r.retired_ports,r.retired_contexts,r.max_neighborhoods,r.max_spr_escapes,r.retain_limit,uint64_t(r.published),uint64_t(r.adopted),uint64_t(r.cancelled),uint64_t(r.discarded),uint64_t(r.error_code)};
  for(unsigned i=0;i<30;++i)if(l.cell[114+i]!=last[i])return false;
  for(unsigned i=0;i<8;++i){const auto& d=r.declared[i];if(l.cell[144+3*i]!=uint64_t(d.kind)||l.cell[145+3*i]!=d.generator_seed||l.cell[146+3*i]!=d.generator_depth)return false;}
  return true;
}
} // namespace prepared376_wire
