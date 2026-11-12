#pragma once
#include <ogi_phylo/rs_local_prepared_refinement.hpp>
// ORIGINAL C345/App377. Reuse notice: closed App373 supplies bounded byte IO,
// FNV, little-endian cells, checked integer operations and binary-key checks.
// Closed App372 documented the epoch's appended kind/cut-batch coordinates;
// the unchanged prepared scalar mapping follows the public App376 schema.
// This reader was authored from public docs/headers, not a producer archive or
// implementation. Sections1..3 and5 remain opaque scientific values.
#include "app373/refinement/refine_wire.hpp"
namespace large377_wire {
namespace old=refine373_wire;using old::bytes;
constexpr uint64_t legacy_ceiling=600000000000ULL,large_ceiling=2000000000000ULL;
struct layout {
  bool valid{};uint64_t version{},tag{},header[48]{},epoch[37]{},refinement[168]{};
  unsigned header_cells{},section_count{},epoch_cells{},refinement_cells{};
  old::section sections[6]{};size_t body{},banks{};
};
inline uint64_t h(const layout& l,unsigned n){return n&&n<=l.header_cells?l.header[n-1]:UINT64_MAX;}
inline uint64_t e(const layout& l,unsigned n){return n&&n<=l.epoch_cells?l.epoch[n-1]:UINT64_MAX;}
inline uint64_t r(const layout& l,unsigned n){return n&&n<=168?l.refinement[n-1]:UINT64_MAX;}
inline bool set_h(bytes& b,const layout& l,unsigned n,uint64_t x){return n&&n<=l.header_cells&&old::set(b,8+8*(n-1),x);}
inline bool set_e(bytes& b,const layout& l,unsigned n,uint64_t x){return n&&n<=l.epoch_cells&&old::set(b,l.sections[3].offset+8*(n-1),x);}
inline bool set_r(bytes& b,const layout& l,unsigned n,uint64_t x){return n&&n<=l.refinement_cells&&old::set(b,l.sections[5].offset+8*(n-1),x);}
inline bool seal(bytes& b){
  if(!old::bounded(b)||b.count<24||b.data[6]<'1'||b.data[6]>'3')return false;
  const auto body=b.count-24;char footer[]{'L','3','L','O','C','E',char(b.data[6]),0};
  if(!old::set(b,body,body)||!old::set(b,body+8,old::checksum(b.data,body)))return false;
  ::memcpy(b.data+body+16,footer,8);return true;
}
inline bool declaration(uint64_t kind,uint64_t seed,uint64_t depth){return (kind==0&&!seed&&!depth)||(kind==4&&!depth)||(kind==5&&depth>=1&&depth<=64);}
inline bool prepared_laws(const layout& l,uint64_t initial_plan){
  const auto* a=l.refinement+101;const auto* z=l.refinement+114;
  if(l.refinement_cells<168)return old::zero(a,67);
  uint64_t attempts{},minimum{},end{},actual{},accepted{};
  if(!old::add64(a[1],a[2],attempts)||!old::add64(attempts,a[3],attempts)||attempts!=a[0]||a[4]>a[1]||
      !old::multiply64(a[0],96,minimum)||a[5]<minimum||a[5]>h(l,11)||
      !old::add64(a[6],a[7],actual)||actual>r(l,3)||a[9]>a[8]||a[7]>a[8]||
      !old::add64(a[10],a[11],accepted)||accepted>a[6])return false;
  if(!a[0])return old::zero(a,67);
  if(z[0]!=a[0]||z[6]<96||z[6]>a[5]||!old::add64(z[4],z[6],end)||end!=z[5]||end>h(l,11)||a[5]-z[6]>z[4]||
      z[8]>z[7]||z[10]>z[9]||z[2]<z[1]||z[11]>8||z[12]>z[11]||z[13]>z[12]||z[15]>z[12]||
      z[18]>16||z[18]>z[24]||z[22]>512||z[23]>128||z[24]>16||z[29]>6||
      (z[3]!=UINT64_MAX&&z[3]>=initial_plan))return false;
  const unsigned last[]{14,15,12,13,16,17,18},aggregate[]{6,7,8,9,10,11,12};
  for(unsigned i=0;i<7;++i)if(z[last[i]]>a[aggregate[i]])return false;
  for(unsigned i=25;i<=28;++i)if(!old::boolvalue(z[i]))return false;
  if(z[25]){if(!a[1]||z[27]||z[28]||z[29]||!z[11]||!z[18]||!z[22]||!z[24]||z[3]==UINT64_MAX)return false;}
  else if(z[26]||(!z[28]&&!a[2]))return false;
  if(z[28]&&(!a[3]||z[25]||z[26]||z[27]||z[29]))return false;
  if(z[26]){if(!a[4]||z[9]>=z[7]||z[2]<=z[1])return false;}
  else if(z[9]!=z[7]||z[10]!=z[8])return false;
  for(unsigned i=0;i<8;++i){const auto* d=z+30+3*i;if(i<z[11]){if(!declaration(d[0],d[1],d[2]))return false;}else if(!old::zero(d,3))return false;}
  return true;
}
inline layout parse(const bytes& b,uint64_t initial_plan=2,uint64_t band_min=101,uint64_t band_max=1300){
  layout l{};if(!old::bounded(b)||b.count<8+46*8+24)return l;
  if(::memcmp(b.data,"L3LOCA",6)||b.data[7]||b.data[6]<'1'||b.data[6]>'3')return l;
  l.version=b.data[6]-'0';l.header_cells=45+unsigned(l.version);l.section_count=3+unsigned(l.version);l.body=b.count-24;
  char footer[]{'L','3','L','O','C','E',char(b.data[6]),0};
  if(::memcmp(b.data+l.body+16,footer,8)||old::u64(b,l.body)!=l.body||old::u64(b,l.body+8)!=old::checksum(b.data,l.body))return l;
  for(unsigned i=0;i<l.header_cells;++i)l.header[i]=old::u64(b,8+8*i);
  l.tag=h(l,2);if(h(l,1)!=l.version||h(l,3)!=l.section_count||(l.tag!=1&&l.tag!=2)||(l.tag==2&&l.version!=3))return l;
  const auto ceiling=l.tag==2?large_ceiling:legacy_ceiling;
  if(!h(l,10)||!h(l,12)||h(l,10)>ceiling||h(l,12)>ceiling||h(l,11)>h(l,10)||h(l,13)>h(l,12)||
      !h(l,14)||h(l,14)>legacy_ceiling||h(l,9)>h(l,8))return l;
  size_t cursor=8+8*l.header_cells;
  for(unsigned i=0;i<l.section_count;++i){const auto n=l.header[31+i];if(!n||cursor>l.body||n>l.body-cursor)return l;l.sections[i]={cursor,size_t(n)};cursor+=size_t(n);}
  if(cursor!=l.body||l.sections[3].size<35*8||l.sections[3].size%8)return l;
  const auto ev=old::u64(b,l.sections[3].offset);if(ev<1||ev>3)return l;l.epoch_cells=ev==1?35:37;
  if(l.sections[3].size<8*l.epoch_cells)return l;
  for(unsigned i=0;i<l.epoch_cells;++i)l.epoch[i]=old::u64(b,l.sections[3].offset+8*i);
  if(e(l,2)!=h(l,5)||e(l,3)!=h(l,10)||e(l,4)!=h(l,11)||e(l,5)!=h(l,12)||e(l,6)!=h(l,13)||
      !e(l,28)||e(l,28)>legacy_ceiling||!e(l,29)||!e(l,30)||e(l,30)>64||e(l,27)>1||e(l,31)>e(l,12))return l;
  if(ev==3){if(l.tag!=2||l.version!=3||e(l,36)!=2)return l;}
  else if(l.tag!=1||(ev==2&&e(l,36)!=1))return l;
  if(ev==3&&(e(l,15)!=301||e(l,16)!=1300||e(l,13)!=uint64_t(ogi_phylo::rs_locus_search_domain::whole_locus)||
      e(l,14)!=uint64_t(ogi_phylo::rs_locus_endpoint_storage::owned_local)))return l;
  if(ev>1&&(!e(l,37)||e(l,37)>8))return l;
  uint64_t epoch_cells=l.epoch_cells,rows{},triples{},epoch_bytes{};
  if(!old::multiply64(e(l,31),11,rows)||!old::multiply64(e(l,35),3,triples)||
      !old::add64(epoch_cells,rows,epoch_cells)||!old::add64(epoch_cells,e(l,32),epoch_cells)||
      !old::add64(epoch_cells,e(l,33),epoch_cells)||!old::add64(epoch_cells,e(l,34),epoch_cells)||
      !old::add64(epoch_cells,triples,epoch_cells)||!old::multiply64(epoch_cells,8,epoch_bytes)||epoch_bytes!=l.sections[3].size)return l;
  if(l.version<3){l.valid=true;return l;}
  const auto& section=l.sections[5];if(section.size<8||section.size%8)return l;const auto rv=old::u64(b,section.offset);
  if(rv<1||rv>3)return l;l.refinement_cells=rv==1?84:rv==2?101:168;if(section.size<l.refinement_cells*8)return l;
  for(unsigned i=0;i<l.refinement_cells;++i)l.refinement[i]=old::u64(b,section.offset+8*i);
  if(rv==1)l.refinement[84]=l.refinement[26];
  uint64_t cells=l.refinement_cells,choices{},endpoint{},extent{},joint{};
  // Tag2 uses its declared saved trial ceiling. Only tag1 inherits the closed
  // legacy hard joint ceiling; no different preset's geometry is inferred.
  if(!old::multiply64(r(l,81),4,choices)||!old::multiply64(r(l,82),4,endpoint)||
      !old::add64(cells,r(l,80),cells)||!old::add64(cells,choices,cells)||!old::add64(cells,endpoint,cells)||
      !old::add64(cells,r(l,83),cells)||!old::add64(cells,r(l,84),cells)||!old::multiply64(cells,8,extent)||extent!=section.size||
      !old::add64(r(l,3),r(l,36),joint)||!old::add64(joint,r(l,91),joint)||(l.tag==1&&joint>12672320)||joint>e(l,25)||
      !prepared_laws(l,initial_plan))return l;
  l.banks=section.offset+8*l.refinement_cells;
  // Historical old one-shot banks are preserved verbatim. Their independent
  // binary decoding remains useful even though a prepared session has none.
  const auto member_count=r(l,80);const auto member_at=l.banks;cursor=member_at+size_t(member_count)*8;
  if(member_count&&(member_count<band_min||member_count>band_max||member_count>h(l,5)))return l;
  uint64_t previous{};for(uint64_t i=0;i<member_count;++i){const auto value=old::u64(b,member_at+size_t(i)*8);if(value>=h(l,5)||(i&&value<=previous))return l;previous=value;}
  if(!old::choices_valid(b,cursor,r(l,81),initial_plan))return l;cursor+=size_t(choices)*8;
  if(!old::choices_valid(b,cursor,r(l,82),initial_plan))return l;cursor+=size_t(endpoint)*8;
  if(r(l,83)&&!old::key_valid(b,cursor,r(l,83),member_at,member_count))return l;cursor+=size_t(r(l,83))*8;
  if(r(l,84)&&!old::key_valid(b,cursor,r(l,84),member_at,member_count))return l;
  l.valid=true;return l;
}
inline bool matches(const layout& l,const ogi_phylo::rs_local_prepared_summary& s){
  if(!l.valid)return false;const uint64_t a[]{s.attempts,s.finished,s.failures,s.discards,s.adoptions,s.work,s.candidates_scored,s.seed_evaluations,s.starts_started,s.starts_completed,s.accepted_nni,s.accepted_spr,s.retained};
  for(unsigned i=0;i<13;++i)if(r(l,102+i)!=a[i])return false;
  const auto& z=s.last;const uint64_t last[]{z.ordinal,z.input_revision,z.result_revision,z.part,z.before_work,z.after_work,z.work,z.before_total,z.before_ua,z.after_total,z.after_ua,z.starts,z.starts_started,z.starts_completed,z.candidates_scored,z.seed_evaluations,z.accepted_nni,z.accepted_spr,z.retained,z.new_contexts,z.retired_ports,z.retired_contexts,z.max_neighborhoods,z.max_spr_escapes,z.retain_limit,uint64_t(z.published),uint64_t(z.adopted),uint64_t(z.cancelled),uint64_t(z.discarded),uint64_t(z.error_code)};
  for(unsigned i=0;i<30;++i)if(r(l,115+i)!=last[i])return false;
  for(unsigned i=0;i<8;++i){const auto& d=z.declared[i];if(r(l,145+3*i)!=uint64_t(d.kind)||r(l,146+3*i)!=d.generator_seed||r(l,147+3*i)!=d.generator_depth)return false;}
  return true;
}
} // namespace large377_wire
