#pragma once
#include <ogi_phylo/rs_local_refinement.hpp>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ORIGINAL App373 archive-value oracle, authored from the public v3 document.
// The author has not compiled or executed this source or read producer code.
// Sections1..5 are deliberately opaque. A successful parse is a framing and
// refinement-value check, not authority for native PB, observations, language,
// epoch/query history, current-word rebinding, or fresh whole scientific score.
namespace refine373_wire {
constexpr size_t max_bytes=size_t{8}*1024*1024;
constexpr uint64_t none=UINT64_MAX,joint_trial_limit=12672320,fork_work_limit=600000000000;
constexpr size_t prefix_bytes=8+48*8,footer_bytes=24,refinement_cells=84,refinement_v2_cells=101;
struct bytes {uint8_t* data{};size_t count{};};
// Explicit ownership: do not copy this POD to create another owner; use clone.
inline void release(bytes& value) {free(value.data);value={};}
inline bool bounded(const bytes& value) {return value.count<=max_bytes&&(!value.count||value.data);}
inline bool clone(const bytes& source,bytes& destination) {
  if(!bounded(source))return false;
  bytes fresh{};fresh.data=static_cast<uint8_t*>(malloc(source.count?source.count:1));
  if(!fresh.data)return false;fresh.count=source.count;
  if(fresh.count)memcpy(fresh.data,source.data,fresh.count);
  release(destination);destination=fresh;return true;
}
inline bool read(const char* path,bytes& destination) {
  if(!path)return false;FILE* file=fopen(path,"rb");if(!file)return false;
  bool ok=fseek(file,0,SEEK_END)==0;const long length=ok?ftell(file):-1;
  ok=ok&&length>=0&&uint64_t(length)<=max_bytes&&fseek(file,0,SEEK_SET)==0;
  bytes fresh{};
  if(ok) {
    fresh.count=size_t(length);fresh.data=static_cast<uint8_t*>(malloc(fresh.count?fresh.count:1));ok=fresh.data!=nullptr;
    if(ok)ok=fread(fresh.data,1,fresh.count,file)==fresh.count&&fgetc(file)==EOF&&!ferror(file);
  }
  const bool closed=fclose(file)==0;
  if(!ok||!closed){release(fresh);return false;}release(destination);destination=fresh;return true;
}
inline bool write(const char* path,const bytes& source) {
  if(!path||!bounded(source))return false;FILE* file=fopen(path,"wb");if(!file)return false;
  const bool wrote=!source.count||fwrite(source.data,1,source.count,file)==source.count;
  const bool closed=fclose(file)==0;return wrote&&closed;
}
inline bool get(const bytes& source,size_t offset,uint64_t& value) {
  if(!bounded(source)||offset>source.count||source.count-offset<8)return false;
  value=0;for(unsigned b=0;b<8;++b)value|=uint64_t(source.data[offset+b])<<(8*b);return true;
}
inline uint64_t u64(const bytes& source,size_t offset) {
  uint64_t value{};return get(source,offset,value)?value:none;
}
inline bool set(bytes& destination,size_t offset,uint64_t value) {
  if(!bounded(destination)||offset>destination.count||destination.count-offset<8)return false;
  for(unsigned b=0;b<8;++b)destination.data[offset+b]=uint8_t(value>>(8*b));return true;
}
inline uint64_t checksum(const uint8_t* source,size_t count) {
  uint64_t value=14695981039346656037ull;
  for(size_t i=0;i<count;++i){value^=source[i];value*=1099511628211ull;}return value;
}
inline bool seal(bytes& value) {
  if(!bounded(value)||value.count<prefix_bytes+footer_bytes)return false;
  const size_t body=value.count-footer_bytes;
  if(!set(value,body,body)||!set(value,body+8,checksum(value.data,body)))return false;
  constexpr char magic[8]{'L','3','L','O','C','E','3',0};memcpy(value.data+body+16,magic,8);return true;
}
inline bool add64(uint64_t a,uint64_t b,uint64_t& result) {
  if(b>none-a)return false;result=a+b;return true;
}
inline bool multiply64(uint64_t a,uint64_t b,uint64_t& result) {
  if(a&&b>none/a)return false;result=a*b;return true;
}
inline bool boolvalue(uint64_t value) {return value<=1;}

enum class problem : uint8_t {none,bytes,magic,version,extent,checksum,header,flags,policy,fork,summary,last,arrays,members,keys,choices};
struct section {size_t offset{},size{};};
struct layout {
  bool valid{};problem reason{problem::none};uint64_t header[48]{},refine[101]{};
  uint64_t wire_version{},wire_fixed_cells{};
  section sections[6]{};
  size_t body_size{},refinement_offset{},member_offset{},seed_choices_offset{},endpoint_choices_offset{},seed_key_offset{},endpoint_key_offset{};
  uint64_t member_count{},choice_count{},endpoint_choice_count{},seed_key_words{},endpoint_key_words{};
};
inline layout reject(layout value,problem reason) {value.valid=false;value.reason=reason;return value;}
inline uint64_t header_cell(const layout& value,unsigned one_based) {
  return one_based&&one_based<=48?value.header[one_based-1]:none;
}
inline uint64_t refine_cell(const layout& value,unsigned one_based) {
  return one_based&&one_based<=101?value.refine[one_based-1]:none;
}
inline uint64_t last_cell(const layout& value,unsigned one_based) {
  return one_based&&one_based<=44?value.refine[40+one_based-1]:none;
}
inline bool zero(const uint64_t* values,unsigned count) {
  for(unsigned i=0;i<count;++i)if(values[i])return false;return true;
}
inline bool objective_pairs(const uint64_t* last) {
  for(unsigned at=7;at<15;at+=2)if(last[at+1]>last[at])return false;return true;
}

// O(words log members) global-leaf decoder. The small seen bank is temporary
// test-side memory; no native allocation or expected WORK is inferred from it.
inline bool key_valid(const bytes& source,size_t offset,uint64_t words,
    size_t member_offset,uint64_t member_count) {
  uint64_t expected{};
  if(!member_count||!multiply64(member_count,4,expected)||expected<2||words!=expected-2)return false;
  if(words>max_bytes/8||member_count>max_bytes/8||offset>source.count||words>(source.count-offset)/8)return false;
  const size_t bank_bytes=size_t((member_count+7)/8);
  auto* seen=static_cast<uint8_t*>(calloc(bank_bytes,1));if(!seen)return false;
  uint64_t pending=1,leaves{};bool ok=true;
  for(uint64_t at=0;ok&&at<words;at+=2) {
    if(!pending){ok=false;break;}--pending;
    const auto tag=u64(source,offset+size_t(at)*8),value=u64(source,offset+size_t(at+1)*8);
    if(tag==1) {
      if(value||pending>words){ok=false;break;}pending+=2;
    } else if(tag==0) {
      uint64_t lo=0,hi=member_count;
      while(lo<hi) {
        const uint64_t mid=lo+(hi-lo)/2;
        if(u64(source,member_offset+size_t(mid)*8)<value)lo=mid+1;else hi=mid;
      }
      if(lo==member_count||u64(source,member_offset+size_t(lo)*8)!=value)ok=false;
      else {
        const auto bit=uint8_t(1u<<(lo%8));auto& cell=seen[size_t(lo/8)];
        if(cell&bit)ok=false;else{cell|=bit;++leaves;}
      }
    } else ok=false;
  }
  ok=ok&&!pending&&leaves==member_count;free(seen);return ok;
}
inline int compare_u64(const void* left,const void* right) {
  const auto a=*static_cast<const uint64_t*>(left),b=*static_cast<const uint64_t*>(right);return (a>b)-(a<b);
}
inline bool choices_valid(const bytes& source,size_t offset,uint64_t count,
    uint64_t plan_count=none,uint64_t derivation_ceiling=100000,uint64_t option_ceiling=64) {
  if(!count)return true;
  if(count>max_bytes/32||offset>source.count||count>(source.count-offset)/32)return false;
  auto* ports=static_cast<uint64_t*>(malloc(size_t(count)*sizeof(uint64_t)));if(!ports)return false;
  bool ok=true;
  for(uint64_t i=0;i<count;++i) {
    const size_t at=offset+size_t(i)*32;ports[size_t(i)]=u64(source,at);
    if(ports[size_t(i)]==none||ports[size_t(i)]>=plan_count||u64(source,at+8)>=derivation_ceiling||
      u64(source,at+16)>=option_ceiling||u64(source,at+24)>=option_ceiling){ok=false;break;}
  }
  if(ok) {
    qsort(ports,size_t(count),sizeof(uint64_t),compare_u64);
    for(uint64_t i=1;i<count;++i)if(ports[size_t(i-1)]==ports[size_t(i)]){ok=false;break;}
  }
  free(ports);return ok;
}
inline bool policy_valid(const layout& value) {
  const auto* r=value.refine;const auto* h=value.header;
  if(!r[18])return zero(r+19,7);
  return r[19]&&r[19]<=h[9]&&r[20]&&r[21]>=1&&r[21]<=64&&r[22]>=1&&r[22]<=64&&
    r[23]<=3&&r[24]>=1&&r[24]<=joint_trial_limit&&r[25]>=1&&r[25]<=2;
}
inline bool fork_valid(const layout& value) {
  const auto* r=value.refine;const auto* h=value.header;
  if(!r[3])return zero(r+4,14);
  uint64_t limit{},spent{},persistence{},joint{};
  return r[4]&&r[15]>0&&r[7]<=r[6]&&r[9]<=r[8]&&add64(r[6],r[15],limit)&&limit==h[9]&&limit<=fork_work_limit&&
    add64(r[7],r[14],spent)&&spent<=r[6]&&spent<=h[10]&&h[11]==r[8]&&r[16]>=18&&
    add64(r[9],r[16],persistence)&&persistence<=h[12]&&
    add64(r[2],r[35],joint)&&add64(joint,r[90],joint)&&r[17]<=joint&&r[17]<=joint_trial_limit;
}
inline bool summary_valid(const layout& value) {
  const auto* r=value.refine;const auto* l=r+40;const auto* h=value.header;
  const uint64_t attempts=r[26],legacy=r[84];uint64_t completed{},accepted{},work_end{},joint{},historical_min{},current_min{},terminal_min{};
  if(legacy>attempts||!multiply64(legacy,58,historical_min)||!multiply64(attempts-legacy,74,current_min)||!add64(historical_min,current_min,terminal_min))return false;
  if(attempts&&!r[18])return false;
  if(r[27]>attempts||r[28]!=attempts-r[27]||r[29]>r[27]||r[32]>r[31]||r[34]>r[33]||
    !add64(r[32],r[34],completed)||r[36]>completed||r[30]>h[10]||r[30]<terminal_min)return false;
  if(!r[1]){if(r[2]||attempts)return false;}
  else if(!add64(r[2],r[35],joint)||!add64(joint,r[90],joint)||joint>joint_trial_limit)return false;
  if(!attempts)return zero(r+26,58);
  if(l[0]!=attempts||l[6]<(attempts>legacy?74u:58u)||l[6]>r[30]||!add64(l[4],l[6],work_end)||work_end!=l[5]||l[5]>h[10]||
    r[30]-l[6]>l[4]||(r[18]&&l[6]>r[19])||l[16]>l[15]||l[18]>l[17]||
    l[15]>r[31]||l[16]>r[32]||l[17]>r[33]||l[18]>r[34]||l[19]>r[35]||
    !add64(l[20],l[21],accepted)||accepted>r[36]||l[20]>l[16]||l[21]>l[18]||
    l[23]>r[37]||l[24]>r[38]||l[25]>r[39]||l[31]>r[27]||l[32]>r[29]||
    uint64_t(!l[31])>r[28]||!objective_pairs(l))return false;
  return true;
}
inline bool last_valid(const layout& value) {
  const auto* r=value.refine;const auto* l=r+40;
  if(l[26]>10||l[27]>2||l[28]>6||l[29]>5)return false;
  if((l[29]==0||l[29]==2||l[29]>=4)&&l[30])return false;
  if(l[29]==3&&(!l[30]||l[30]>=l[0]))return false;
  if(!r[26])return true; // summary_valid already requires an all-zero LAST.
  const bool finished=l[31]!=0,adopted=l[32]!=0,cancelled=l[33]!=0,seed=l[36]!=0,prefix=l[37]!=0,complete=l[38]!=0;
  if(!seed) {
    if(l[39]||l[40]||l[41]||l[42]||l[43]||prefix||complete)return false;
  } else if(l[3]==none||!l[39]||!l[40]||!l[42])return false;
  if(prefix) {if(!seed||!l[43])return false;}
  else if(l[43]||complete)return false;
  if(complete&&(!prefix||(!l[16]&&!l[18])))return false;
  if(!finished&&l[41])return false;
  if(finished) {
    if(!seed||!prefix||cancelled||l[28]||!l[41]||l[22]<1||l[22]>2||l[2]<l[1])return false;
    if(l[27]==1) {if(l[26]<1||l[26]>3)return false;}
    else if(l[27]==2) {if(l[26]<4||l[26]>8)return false;}
    else return false;
  } else if(l[27]||adopted||l[2]!=l[1])return false;
  if(adopted) {
    if(!finished||l[13]>=l[7]||l[2]<=l[1]||l[13]!=l[11]||l[14]!=l[12])return false;
  } else if(l[13]!=l[7]||l[14]!=l[8])return false;
  if(cancelled&&(finished||l[26]!=9))return false;
  if(l[26]==9&&!cancelled)return false;
  if(l[26]==1&&!l[34])return false;
  if(l[26]==2&&!l[35])return false;
  return true;
}
// Complete public v2 metadata laws; v1 is mapped logically but its actual
// wire version/fixed extent remain observable and are never rewritten.
inline bool generated_valid(const layout& value) {
  const auto* r=value.refine;const auto* l=r+40;
  if(r[69]>5||r[84]>r[26]||r[85]>r[26]-r[84]||r[86]>r[85]||r[87]>r[86]||r[90]>r[85])return false;
  if(!r[85]&&!zero(r+85,6))return false;
  uint64_t edit_ceiling{};if(!multiply64(r[85],64,edit_ceiling)||r[89]>edit_ceiling)return false;
  if(!boolvalue(r[100])||r[96]>1||r[97]>r[96]||r[98]>1||r[94]>r[88]||r[95]>r[89]||r[96]>r[86]||r[97]>r[87]||r[98]>r[90])return false;
  if(value.wire_version==1)return r[84]==r[26]&&zero(r+85,16)&&r[69]<=3;
  if(value.wire_version!=2)return false;
  if(!r[26])return zero(r+84,17);
  if(r[69]>=4) {
    if(!r[85]||!r[100]||r[99]>value.header[4]||r[92]!=r[91]+uint64_t{0x9e3779b97f4a7c15ULL}*r[94]||r[95]>r[93])return false;
    if(r[69]==4&&(r[93]||r[95]))return false;
    if(r[69]==5&&(!r[93]||r[93]>64))return false;
    if(l[31]&&(!r[96]||!r[98]||!r[99]))return false;
  } else {
    if(!zero(r+91,10))return false;
    if(r[26]>r[84]&&r[85]>=r[26]-r[84])return false;
  }
  return true;
}
inline layout parse(const bytes& source) {
  layout out{};
  if(!bounded(source)||source.count<prefix_bytes+footer_bytes)return reject(out,problem::bytes);
  constexpr char begin[8]{'L','3','L','O','C','A','3',0},end[8]{'L','3','L','O','C','E','3',0};
  out.body_size=source.count-footer_bytes;
  if(memcmp(source.data,begin,8)||memcmp(source.data+out.body_size+16,end,8))return reject(out,problem::magic);
  if(u64(source,out.body_size)!=out.body_size)return reject(out,problem::extent);
  if(u64(source,out.body_size+8)!=checksum(source.data,out.body_size))return reject(out,problem::checksum);
  for(unsigned i=0;i<48;++i)out.header[i]=u64(source,8+size_t(i)*8);
  const auto* h=out.header;
  if(h[0]!=3||h[1]!=1||h[2]!=6)return reject(out,problem::version);
  if(h[3]>uint64_t(ogi_phylo::rs_normalization::explicit_binary)||h[27]>uint64_t(ogi_phylo::storage_backend::cdra)||
    h[44]>2||h[45]>10||h[8]>h[7]||h[10]>h[9]||h[12]>h[11])return reject(out,problem::header);
  uint64_t extent=prefix_bytes;
  for(unsigned s=0;s<6;++s) {
    const auto length=h[31+s];
    if(!length||extent>out.body_size||length>out.body_size-extent)return reject(out,problem::extent);
    out.sections[s]={size_t(extent),size_t(length)};
    if(!add64(extent,length,extent))return reject(out,problem::extent);
  }
  if(extent!=out.body_size)return reject(out,problem::extent);
  const auto last=out.sections[5];out.refinement_offset=last.offset;
  if(last.size<8||last.size%8)return reject(out,problem::extent);
  out.wire_version=u64(source,last.offset);
  if(out.wire_version!=1&&out.wire_version!=2)return reject(out,problem::version);
  out.wire_fixed_cells=out.wire_version==1?refinement_cells:refinement_v2_cells;
  if(last.size<out.wire_fixed_cells*8)return reject(out,problem::extent);
  for(unsigned i=0;i<out.wire_fixed_cells;++i)out.refine[i]=u64(source,last.offset+size_t(i)*8);
  if(out.wire_version==1)out.refine[84]=out.refine[26];
  const auto* r=out.refine;const auto* l=r+40;
  if(!boolvalue(r[1])||!boolvalue(r[3])||!boolvalue(r[18]))return reject(out,problem::flags);
  for(unsigned i=31;i<=38;++i)if(!boolvalue(l[i]))return reject(out,problem::flags);
  if(!policy_valid(out))return reject(out,problem::policy);
  if(!fork_valid(out))return reject(out,problem::fork);
  if(!summary_valid(out))return reject(out,problem::summary);
  if(!last_valid(out)||!generated_valid(out))return reject(out,problem::last);
  out.member_count=l[39];out.choice_count=l[40];out.endpoint_choice_count=l[41];
  out.seed_key_words=l[42];out.endpoint_key_words=l[43];
  uint64_t cells=out.wire_fixed_cells,seed_choice_cells{},endpoint_choice_cells{},size{};
  if(!multiply64(out.choice_count,4,seed_choice_cells)||!multiply64(out.endpoint_choice_count,4,endpoint_choice_cells)||
    !add64(cells,out.member_count,cells)||!add64(cells,seed_choice_cells,cells)||
    !add64(cells,endpoint_choice_cells,cells)||!add64(cells,out.seed_key_words,cells)||
    !add64(cells,out.endpoint_key_words,cells)||!multiply64(cells,8,size)||size!=last.size)return reject(out,problem::arrays);
  size_t cursor=last.offset+size_t(out.wire_fixed_cells)*8;out.member_offset=cursor;cursor+=size_t(out.member_count)*8;
  out.seed_choices_offset=cursor;cursor+=size_t(seed_choice_cells)*8;
  out.endpoint_choices_offset=cursor;cursor+=size_t(endpoint_choice_cells)*8;
  out.seed_key_offset=cursor;cursor+=size_t(out.seed_key_words)*8;
  out.endpoint_key_offset=cursor;cursor+=size_t(out.endpoint_key_words)*8;
  if(cursor!=last.offset+last.size||out.member_count>h[4])return reject(out,problem::arrays);
  uint64_t previous{};
  for(uint64_t i=0;i<out.member_count;++i) {
    const auto member=u64(source,out.member_offset+size_t(i)*8);
    if(member>=h[4]||(i&&member<=previous))return reject(out,problem::members);previous=member;
  }
  if((out.seed_key_words&&!key_valid(source,out.seed_key_offset,out.seed_key_words,out.member_offset,out.member_count))||
    (out.endpoint_key_words&&!key_valid(source,out.endpoint_key_offset,out.endpoint_key_words,out.member_offset,out.member_count)))
    return reject(out,problem::keys);
  if(!choices_valid(source,out.seed_choices_offset,out.choice_count)||
    !choices_valid(source,out.endpoint_choices_offset,out.endpoint_choice_count))return reject(out,problem::choices);
  out.valid=true;out.reason=problem::none;return out;
}

// Supply actual public PLAN geometry rather than inventing a language-section
// layout. Call with freshly parsed bytes. Historical coordinates are bounded
// here; this does not assert that those choices remain current or reachable.
inline bool historical_bounds(const bytes& source,const layout& value,uint64_t initial_plan_count,
    uint64_t band_min,uint64_t band_max,uint64_t derivation_ceiling=100000,uint64_t option_ceiling=64) {
  if(!value.valid||!bounded(source)||!band_min||band_max<band_min||!derivation_ceiling||derivation_ceiling>100000||
    !option_ceiling||option_ceiling>64||value.choice_count>initial_plan_count||value.endpoint_choice_count>initial_plan_count)return false;
  if(value.member_count&&(value.member_count<band_min||value.member_count>band_max||value.refine[43]>=initial_plan_count))return false;
  return choices_valid(source,value.seed_choices_offset,value.choice_count,initial_plan_count,derivation_ceiling,option_ceiling)&&
    choices_valid(source,value.endpoint_choices_offset,value.endpoint_choice_count,initial_plan_count,derivation_ceiling,option_ceiling);
}

// Explicit public field correspondence, with no struct representation/padding
// assumption and no saved summary used as a scientific score expectation.
inline bool matches(const layout& value,const ogi_phylo::rs_local_refinement_summary& actual) {
  if(!value.valid)return false;
  const uint64_t aggregate[14]{actual.attempts,actual.finished,actual.failures,actual.adoptions,actual.work,
    actual.nni_attempted,actual.nni_completed,actual.spr_attempted,actual.spr_completed,actual.candidates_scored,
    actual.accepted_steps,actual.new_contexts,actual.retired_ports,actual.retired_contexts};
  for(unsigned i=0;i<14;++i)if(value.refine[26+i]!=aggregate[i])return false;
  const auto& l=actual.last;
  const uint64_t last[44]{l.ordinal,l.input_revision,l.result_revision,l.part,l.before_work,l.after_work,l.work,
    l.before_total,l.before_ua,l.seed_total,l.seed_ua,l.endpoint_total,l.endpoint_ua,l.after_total,l.after_ua,
    l.nni_attempted,l.nni_completed,l.spr_attempted,l.spr_completed,l.candidates_scored,l.accepted_nni,l.accepted_spr,l.selected_endpoints,
    l.new_contexts,l.retired_ports,l.retired_contexts,uint64_t(l.stop),uint64_t(l.outcome),uint64_t(l.error_code),uint64_t(l.seed_kind),l.seed_identity,
    uint64_t(l.finished),uint64_t(l.adopted),uint64_t(l.cancelled),uint64_t(l.nni_plateau),uint64_t(l.spr_plateau),
    uint64_t(l.seed_ready),uint64_t(l.prefix_ready),uint64_t(l.prefix_completed),l.member_count,l.choice_count,l.endpoint_choice_count,l.seed_key_words,l.endpoint_key_words};
  for(unsigned i=0;i<44;++i)if(value.refine[40+i]!=last[i])return false;
  const uint64_t generated[6]{actual.generator_attempts,actual.constructions,actual.duplicate_starts,actual.generator_draws,actual.generator_edits,actual.seed_evaluations};
  for(unsigned i=0;i<6;++i)if(value.refine[85+i]!=generated[i])return false;
  const uint64_t generated_last[10]{l.generator_seed,l.generator_next_rng,l.generator_depth,l.generator_draws,l.generator_edits,l.constructions,l.duplicate_starts,l.seed_evaluations,l.required_groups,uint64_t(l.structural_retention)};
  for(unsigned i=0;i<10;++i)if(value.refine[91+i]!=generated_last[i])return false;
  return true;
}
} // namespace refine373_wire
