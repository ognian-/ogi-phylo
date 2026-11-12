#pragma once
#include <ogi_phylo/rs_local_prepared_refinement.hpp>
// App378 ORIGINAL, public RS-CONTINUED-PREPARED-REFINEMENT.md only.
// Reuse notice: CLOSED C345 framing/scalar mapping and CLOSED App373 bounded
// byte IO/FNV/checked arithmetic/binary-key decoder. No producer archive,
// implementation, current peer original or numerical receipt defines a law.
#include "campaign345_large_prepared/wire.hpp"
namespace continued378_wire {
namespace closed=large377_wire;namespace old=closed::old;using old::bytes;
constexpr uint64_t old_joint=12672320,new_joint=50689280,none=UINT64_MAX;
struct tail {size_t members{},key{};uint64_t count{},words{};};
struct layout {bool valid{};closed::layout prefix{};uint64_t word[307]{};size_t held_end{};tail terminal[8]{};};
inline uint64_t v(const layout& l,unsigned i){return i<307?l.word[i]:none;}
inline uint64_t h(const layout& l,unsigned n){return closed::h(l.prefix,n);}
inline uint64_t e(const layout& l,unsigned n){return closed::e(l.prefix,n);}
inline bool set(bytes& b,const layout& l,unsigned i,uint64_t x){return i<l.prefix.refinement_cells&&old::set(b,l.prefix.sections[5].offset+8*i,x);}
inline bool set_h(bytes& b,const layout& l,unsigned n,uint64_t x){return closed::set_h(b,l.prefix,n,x);}
inline bool set_e(bytes& b,const layout& l,unsigned n,uint64_t x){return closed::set_e(b,l.prefix,n,x);}
inline bool seal(bytes& b){return closed::seal(b);}
inline bool members_valid(const bytes& b,size_t offset,uint64_t count,uint64_t leaves){
  uint64_t previous{};for(uint64_t i=0;i<count;++i){const auto value=old::u64(b,offset+size_t(i)*8);if(value>=leaves||(i&&value<=previous))return false;previous=value;}return true;
}
inline bool prepared_valid(const layout& l,uint64_t initial_plan){
  const auto* a=l.word+101;const auto* z=l.word+114;uint64_t sum{},minimum{},end{},accepted{};
  if(!old::add64(a[1],a[2],sum)||!old::add64(sum,a[3],sum)||sum!=a[0]||a[4]>a[1]||
      !old::multiply64(a[0],96,minimum)||a[5]<minimum||a[5]>h(l,11)||
      !old::add64(a[6],a[7],sum)||sum>v(l,2)||a[9]>a[8]||a[7]>a[8]||
      !old::add64(a[10],a[11],accepted)||accepted>a[6]||v(l,177)||v(l,179)>v(l,178)||v(l,180)>1)return false;
  if(!a[0])return old::zero(a,67)&&!v(l,178)&&!v(l,179)&&!v(l,180)&&old::zero(l.word+181,16);
  if(z[0]!=a[0]||z[6]<96||z[6]>a[5]||!old::add64(z[4],z[6],end)||end!=z[5]||end>h(l,11)||a[5]-z[6]>z[4]||
      z[8]>z[7]||z[10]>z[9]||z[2]<z[1]||z[11]>8||z[12]>z[11]||z[13]>z[12]||z[15]>z[12]||z[18]>16||
      z[18]>z[24]||z[22]>512||z[23]>128||z[24]>16||z[29]>6||(z[3]!=none&&z[3]>=initial_plan))return false;
  const unsigned last[]{14,15,12,13,16,17,18},aggregate[]{6,7,8,9,10,11,12};for(unsigned i=0;i<7;++i)if(z[last[i]]>a[aggregate[i]])return false;
  for(unsigned i=25;i<=28;++i)if(!old::boolvalue(z[i]))return false;
  if(z[25]){if(!a[1]||z[27]||z[28]||z[29]||!z[11]||!z[18]||!z[22]||!z[24]||z[3]==none)return false;}
  else if(z[26]||(!z[28]&&!a[2]))return false;
  if(z[28]&&(!a[3]||z[25]||z[26]||z[27]||z[29]))return false;
  if(z[26]){if(!a[4]||z[9]>=z[7]||z[2]<=z[1])return false;}else if(z[9]!=z[7]||z[10]!=z[8])return false;
  for(unsigned i=0;i<8;++i){const auto* d=l.word+144+3*i;const auto attempt=v(l,181+2*i),index=v(l,182+2*i);
    if(i>=z[11]){if(!old::zero(d,3)||attempt||index)return false;}
    else if(d[0]==6){if(d[1]||d[2]||!attempt||attempt>z[0]||index>=8)return false;}
    else if(!closed::declaration(d[0],d[1],d[2])||attempt||index)return false;
  }return true;
}
inline layout parse(const bytes& b,uint64_t initial_plan=2,uint64_t band_min=101,uint64_t band_max=1300){
  layout l{};if(!old::bounded(b)||b.count<392+24)return l;
  // Old kind2 payload2/3 retains its closed reader and finite history bound.
  if(old::u64(b,16)!=3){l.prefix=closed::parse(b,initial_plan,band_min,band_max);if(!l.prefix.valid)return l;
    for(unsigned i=0;i<168;++i)l.word[i]=l.prefix.refinement[i];l.valid=true;return l;}
  auto& p=l.prefix;p.version=3;p.tag=3;p.header_cells=48;p.section_count=6;p.epoch_cells=37;p.refinement_cells=307;p.body=b.count-24;
  if(::memcmp(b.data,"L3LOCA3\0",8)||::memcmp(b.data+p.body+16,"L3LOCE3\0",8)||old::u64(b,p.body)!=p.body||old::u64(b,p.body+8)!=old::checksum(b.data,p.body))return l;
  for(unsigned i=0;i<48;++i)p.header[i]=old::u64(b,8+8*i);
  if(h(l,1)!=3||h(l,2)!=3||h(l,3)!=6||!h(l,10)||!h(l,12)||h(l,10)>closed::large_ceiling||h(l,12)>closed::large_ceiling||
      h(l,11)>h(l,10)||h(l,13)>h(l,12)||!h(l,14)||h(l,14)>closed::legacy_ceiling||h(l,9)>h(l,8))return l;
  size_t cursor=392;for(unsigned i=0;i<6;++i){const auto n=p.header[31+i];if(!n||cursor>p.body||n>p.body-cursor)return l;p.sections[i]={cursor,size_t(n)};cursor+=size_t(n);}if(cursor!=p.body||p.sections[3].size<37*8||p.sections[5].size<307*8||p.sections[5].size%8)return l;
  for(unsigned i=0;i<37;++i)p.epoch[i]=old::u64(b,p.sections[3].offset+8*i);
  if(e(l,1)!=4||e(l,36)!=3||!e(l,37)||e(l,37)>8||e(l,2)!=h(l,5)||e(l,3)!=h(l,10)||e(l,4)!=h(l,11)||e(l,5)!=h(l,12)||e(l,6)!=h(l,13)||
      e(l,15)!=301||e(l,16)!=1300||e(l,13)!=uint64_t(ogi_phylo::rs_locus_search_domain::whole_locus)||e(l,14)!=uint64_t(ogi_phylo::rs_locus_endpoint_storage::owned_local)||
      !e(l,28)||e(l,28)>closed::legacy_ceiling||!e(l,29)||!e(l,30)||e(l,30)>64||e(l,27)>1||e(l,31)>e(l,12))return l;
  uint64_t epoch=37,rows{},triples{},extent{};
  if(!old::multiply64(e(l,31),11,rows)||!old::multiply64(e(l,35),3,triples)||!old::add64(epoch,rows,epoch)||!old::add64(epoch,e(l,32),epoch)||
      !old::add64(epoch,e(l,33),epoch)||!old::add64(epoch,e(l,34),epoch)||!old::add64(epoch,triples,epoch)||!old::multiply64(epoch,8,extent)||extent!=p.sections[3].size)return l;
  for(unsigned i=0;i<307;++i)l.word[i]=old::u64(b,p.sections[5].offset+8*i);if(v(l,0)!=4)return l;for(unsigned i=0;i<168;++i)p.refinement[i]=l.word[i];
  if(v(l,1)!=1||v(l,3)||!old::zero(l.word+4,14)||!old::boolvalue(v(l,18)))return l;
  if(!v(l,18)){if(!old::zero(l.word+19,7))return l;}
  else if(!v(l,19)||v(l,19)>closed::legacy_ceiling||!v(l,20)||!v(l,21)||v(l,21)>64||!v(l,22)||v(l,22)>64||v(l,23)>3||!v(l,24)||v(l,24)>old_joint||!v(l,25)||v(l,25)>2)return l;
  uint64_t joint{},end{};if(!old::add64(v(l,2),v(l,35),joint)||!old::add64(joint,v(l,90),joint)||v(l,168)!=1||!v(l,169)||!v(l,170)||
      v(l,171)!=v(l,172)||v(l,172)>old_joint||v(l,172)>=v(l,173)||v(l,173)>new_joint||e(l,25)!=v(l,173)||joint<v(l,171)||joint>v(l,173)||
      v(l,176)!=13||!old::add64(v(l,174),v(l,176),end)||end!=v(l,175)||end>h(l,11)||!prepared_valid(l,initial_plan)||v(l,201)>8||v(l,202)>1)return l;
  if(!v(l,197)){if(v(l,201)||!old::zero(l.word+203,104))return l;}
  else if(v(l,197)>v(l,101)||v(l,198)>v(l,199)||v(l,200)>=initial_plan)return l;
  uint64_t cells=307,choice_cells{},endpoint_cells{};
  if(!old::multiply64(v(l,80),4,choice_cells)||!old::multiply64(v(l,81),4,endpoint_cells)||!old::add64(cells,v(l,79),cells)||
      !old::add64(cells,choice_cells,cells)||!old::add64(cells,endpoint_cells,cells)||!old::add64(cells,v(l,82),cells)||!old::add64(cells,v(l,83),cells))return l;
  const auto used=v(l,201);for(unsigned i=0;i<8;++i){const auto* d=l.word+203+13*i;if(i>=used){if(!old::zero(d,13))return l;continue;}
    if(d[0]>=8||d[7]<band_min||d[7]>band_max||d[7]>h(l,5)||d[10]>d[9]||(d[11]!=0&&d[11]!=4&&d[11]!=5&&d[11]!=6)||d[12]>10)return l;
    for(unsigned prior=0;prior<i;++prior)if(v(l,203+13*prior)==d[0])return l;
    uint64_t words{};if(!old::multiply64(d[7],4,words)||words<2||d[8]!=words-2||!old::add64(cells,d[7],cells)||!old::add64(cells,d[8],cells))return l;
  }
  if(!old::multiply64(cells,8,extent)||extent!=p.sections[5].size)return l;
  p.banks=p.sections[5].offset+307*8;cursor=p.banks;const auto member_at=cursor;cursor+=size_t(v(l,79))*8;
  if(v(l,79)&&(v(l,79)<band_min||v(l,79)>band_max||!members_valid(b,member_at,v(l,79),h(l,5))))return l;
  if(!old::choices_valid(b,cursor,v(l,80),initial_plan))return l;cursor+=size_t(choice_cells)*8;if(!old::choices_valid(b,cursor,v(l,81),initial_plan))return l;cursor+=size_t(endpoint_cells)*8;
  if(v(l,82)&&!old::key_valid(b,cursor,v(l,82),member_at,v(l,79)))return l;cursor+=size_t(v(l,82))*8;if(v(l,83)&&!old::key_valid(b,cursor,v(l,83),member_at,v(l,79)))return l;cursor+=size_t(v(l,83))*8;l.held_end=cursor;
  for(unsigned i=0;i<used;++i){auto& out=l.terminal[i];out.count=v(l,210+13*i);out.words=v(l,211+13*i);out.members=cursor;cursor+=size_t(out.count)*8;out.key=cursor;cursor+=size_t(out.words)*8;
    if(!members_valid(b,out.members,out.count,h(l,5))||!old::key_valid(b,out.key,out.words,out.members,out.count))return l;}
  if(cursor!=p.sections[5].offset+p.sections[5].size)return l;p.valid=true;l.valid=true;return l;
}
inline bool matches(const layout& l,const ogi_phylo::rs_local_prepared_metrics& m){
  if(!l.valid||!closed::matches(l.prefix,m.summary))return false;
  if(v(l,178)!=m.summary.spr_improving_prefixes||v(l,179)!=m.summary.last.spr_improving_prefixes||v(l,180)!=uint64_t(m.summary.last.spr_policy)||
      v(l,197)!=m.terminal_attempt||(v(l,197)&&v(l,200)!=m.terminal_part)||v(l,201)!=m.terminal_count)return false;
  for(unsigned i=0;i<8;++i){const auto& start=m.summary.last.declared[i];if(v(l,181+2*i)!=start.terminal_attempt||v(l,182+2*i)!=start.terminal_index)return false;const auto& t=m.terminal[i];
    const uint64_t row[]{t.declaration,t.seed_identity,t.generator_seed,t.generator_depth,t.generator_next_rng,t.generator_draws,t.generator_edits,t.members,t.key_words,t.total,t.ua,uint64_t(t.seed_kind),uint64_t(t.stop)};
    for(unsigned j=0;j<13;++j)if(v(l,203+13*i+j)!=row[j])return false;}
  if(v(l,197)&&v(l,197)==m.summary.last.ordinal){const auto& z=m.summary.last;if(!z.published||v(l,198)!=z.input_revision||v(l,199)!=z.result_revision||v(l,200)!=z.part||v(l,202)!=uint64_t(z.spr_policy))return false;}
  return true;
}
inline bool matches(const layout& l,const ogi_phylo::rs_local_continuation_record& a){const uint64_t expected[]{uint64_t(a.present),a.revision,a.query_ordinal,a.joint_trials,a.old_ceiling,a.new_ceiling,a.before_work,a.after_work,a.work};for(unsigned i=0;i<9;++i)if(v(l,168+i)!=expected[i])return false;return l.valid;}
} // namespace continued378_wire
