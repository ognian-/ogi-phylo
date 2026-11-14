#pragma once
#include "integration_support.hpp"

// App385 ORIGINAL archive framing. Reuse notice: the public Original App373
// byte/FNV framing, App376 fixed payloads1..3 and App378 continued payload4
// define the old scalar extents. Only the new public19-cell summary is added.
// Sections1..5 remain opaque; numerical/history authority is normal restore.
namespace app385_wire {
namespace t=app385;namespace i=app385_integration;using namespace ogi_phylo;
constexpr size_t prefix=392,footer=24,maximum=8*1024*1024;
struct bytes {
 uint8_t* data{};size_t count{};
 bytes()=default;~bytes(){::free(data);}bytes(const bytes&)=delete;bytes& operator=(const bytes&)=delete;
 void allocate(size_t size){A385(size<=maximum);::free(data);data=static_cast<uint8_t*>(::malloc(size?size:1));A385(data);count=size;}
};
inline uint64_t u64(const bytes& b,size_t offset){if(offset>b.count||b.count-offset<8)return t::none;uint64_t out{};for(unsigned n=0;n<8;++n)out|=uint64_t(b.data[offset+n])<<(8*n);return out;}
inline void set(bytes& b,size_t offset,uint64_t value){A385(offset<=b.count&&b.count-offset>=8);for(unsigned n=0;n<8;++n)b.data[offset+n]=uint8_t(value>>(8*n));}
inline uint64_t checksum(const uint8_t* data,size_t count){uint64_t out=14695981039346656037ULL;for(size_t n=0;n<count;++n){out^=data[n];out*=1099511628211ULL;}return out;}
inline void seal(bytes& b){A385(b.count>=prefix+footer);const auto body=b.count-footer;set(b,body,body);set(b,body+8,checksum(b.data,body));::memcpy(b.data+body+16,"L3LOCE3\0",8);}
inline void read(const char* file,bytes& b){FILE* f=::fopen(file,"rb");A385(f&&::fseek(f,0,SEEK_END)==0);const auto length=::ftell(f);A385(length>=0&&uint64_t(length)<=maximum&&::fseek(f,0,SEEK_SET)==0);b.allocate(size_t(length));i::read_exact(f,b.data,b.count);A385(::fgetc(f)==EOF&&::fclose(f)==0);}
inline void write(const char* file,const bytes& b){FILE* f=::fopen(file,"wb");A385(f);i::write_exact(f,b.data,b.count);A385(::fclose(f)==0);}
inline void clone(const bytes& source,bytes& out){out.allocate(source.count);::memcpy(out.data,source.data,source.count);}
struct layout {bool valid{};size_t body{},section[6]{},size[6]{},fixed{};uint64_t version{},tag{},cell[326]{};};
inline layout parse(const bytes& b){
 layout out{};if(b.count<prefix+footer||b.count>maximum)return out;out.body=b.count-footer;
 if(::memcmp(b.data,"L3LOCA3\0",8)||::memcmp(b.data+out.body+16,"L3LOCE3\0",8)||u64(b,out.body)!=out.body||u64(b,out.body+8)!=checksum(b.data,out.body)||u64(b,8)!=3||u64(b,24)!=6)return out;
 out.tag=u64(b,16);size_t cursor=prefix;
 for(unsigned n=0;n<6;++n){const auto size=u64(b,8+8*(31+n));if(!size||cursor>out.body||size>out.body-cursor)return out;out.section[n]=cursor;out.size[n]=size_t(size);cursor+=size_t(size);}
 if(cursor!=out.body||out.size[5]%8)return out;out.version=u64(b,out.section[5]);
 switch(out.version){case 1:out.fixed=84;break;case 2:out.fixed=101;break;case 3:out.fixed=168;break;case 4:out.fixed=307;break;case 5:out.fixed=168+19;break;case 6:out.fixed=307+19;break;default:return out;}
 if(out.size[5]<8*out.fixed)return out;
 if((out.version==4||out.version==6)!=(out.tag==3))return out;
 for(size_t n=0;n<out.fixed;++n)out.cell[n]=u64(b,out.section[5]+8*n);
 uint64_t cells=out.fixed,extra{};
 if(!checked_mul(out.cell[80],4,extra)||!checked_add(cells,extra,cells)||!checked_mul(out.cell[81],4,extra)||!checked_add(cells,extra,cells)||!checked_add(cells,out.cell[79],cells)||!checked_add(cells,out.cell[82],cells)||!checked_add(cells,out.cell[83],cells))return out;
 if(out.version==4||out.version==6){if(out.cell[201]>8)return out;for(uint64_t n=0;n<out.cell[201];++n)if(!checked_add(cells,out.cell[210+13*n],cells)||!checked_add(cells,out.cell[211+13*n],cells))return out;}
 if(!checked_mul(cells,8,extra)||extra!=out.size[5])return out;
 out.valid=true;return out;
}
inline void summary_matches(const layout& l,const rs_local_enrichment_summary& summary){A385(l.valid&&(l.version==5||l.version==6));uint64_t cells[19]{};i::summary_cells(summary,cells);const size_t base=l.version==5?168:307;A385(!::memcmp(l.cell+base,cells,sizeof cells));}
inline void reject(const char* file,const bytes& b,errc expected=errc::none,const char* message=nullptr){write(file,b);t::roles memory{};i::io_roles io{};rs_local_domain owner{};uint64_t extra{};rs_local_domain_persistence_metrics m{};error e{};
 A385(!owner.restore(file,memory.budgets(),memory.output(),io.budgets(memory.scratch),io.io,t::persistence(),extra,m,e)&&!m.restored&&!m.published);
 if(expected!=errc::none)A385(e.code==expected&&(!message||(e.message&&!::strcmp(e.message,message))));
 rs_local_enrichment_summary sentinel{};sentinel.attempts=11;const auto original=sentinel;A385(!owner.inspect_enrichment(sentinel,e));i::same(original,sentinel);owner.reset();A385(memory.empty()&&io.empty()&&::unlink(file)==0);
}
// An explicit old-format construction, never a claim that old producer code
// emitted this file. There is no enrichment authority in these old payloads.
inline void downgrade(const bytes& modern,const layout& l,unsigned version,bytes& old){
 A385(l.valid&&l.version==5&&version>=1&&version<=3);
 const size_t held=version==1?84:version==2?101:168;
 const size_t removed=(l.fixed-held)*8;old.allocate(modern.count-removed);
 const auto first=l.section[5]+held*8,tail=l.section[5]+l.fixed*8;
 ::memcpy(old.data,modern.data,first);::memcpy(old.data+first,modern.data+tail,modern.count-tail);
 set(old,l.section[5],version);set(old,8+8*36,l.size[5]-removed);seal(old);A385(parse(old).valid);
}
inline void roundtrip_and_legacy(const char* directory,const char* archive,const rs_local_domain& source,const t::literal& original,const i::choices& expected){
 char malformed[1024]{},legacy[1024]{};t::path(malformed,directory,original.neutral?"App385-rejected-neutral-wire.l3":"App385-rejected-strict-wire.l3");t::path(legacy,directory,original.neutral?"App385-CONSTRUCTED-neutral-old-wire.l3":"App385-CONSTRUCTED-strict-old-wire.l3");
 bytes modern{};read(archive,modern);const auto parsed=parse(modern);A385(parsed.valid&&parsed.version==5);summary_matches(parsed,t::summary(source));
 // Each mutation has a valid outer checksum so restore must reject semantics.
 for(unsigned variant=0;variant<4;++variant){bytes bad{};clone(modern,bad);const auto extension=parsed.section[5]+168*8;
  if(variant==0)set(bad,extension,0); // Hidden nonzero history beneath unbound.
  if(variant==1)set(bad,16,3);        // Ordinary inner5 with continued profile.
  if(variant==2)set(bad,parsed.section[5],6); // Continued inner6 with ordinary profile/extent.
  if(variant==3)set(bad,extension+5*8,t::none); // Impossible admitted attempt count.
  seal(bad);reject(malformed,bad);
 }
 // Unprepared history supports constructed inner1/2 reader positives only.
 // A prepared inner3 requires a real completed history; its positive is the
 // retained app376_prepared_wire parent, not an invented zero-history record.
 for(unsigned version=1;version<=2;++version){bytes old{};downgrade(modern,parsed,version,old);write(legacy,old);
  t::roles memory{};rs_local_domain owner{};i::restore(owner,legacy,memory);i::choices actual{};i::capture(owner,original,actual);i::same(expected,actual);i::verify_choices(actual,original,&owner);
  const auto history=t::summary(owner);A385(!history.bound&&!history.attempts&&!history.finished&&!history.failures&&!history.work&&!history.ordinary_objectives&&!history.ordinary_cells&&!history.context_objectives&&!history.captured&&!history.admitted&&!history.new_contexts);
  // All original observations and the adopted whole witness still bind.
  error e{};const auto* whole=owner.carrier_view(e);A385(whole);const auto truth=t::verify(*whole,original);const auto state=t::inspect(owner);A385(truth.total==state.score&&truth.ua==state.ua);
  owner.reset();A385(memory.empty()&&::unlink(legacy)==0);
 }
 // The outer checksum and format extent are valid, but an empty prepared3
 // history is semantically impossible. Do not count this as a reader positive.
 bytes empty_prepared{};downgrade(modern,parsed,3,empty_prepared);char invalid_prepared[1024]{};t::path(invalid_prepared,directory,original.neutral?"App385-CONSTRUCTED-empty-neutral-prepared3-negative.l3":"App385-CONSTRUCTED-empty-strict-prepared3-negative.l3");
 reject(invalid_prepared,empty_prepared,errc::malformed,"prepared payload requires a nonempty completed history");
}
} // namespace app385_wire
