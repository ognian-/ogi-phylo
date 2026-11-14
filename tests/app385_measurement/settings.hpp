#pragma once
#include "transport.hpp"
#include "language.hpp"
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>

namespace app385_measure_client {
using namespace ogi_phylo;
namespace tr=app385_measurement;namespace lang=app385_measure_language;
constexpr uint64_t no_id=__UINT64_MAX__;
// Every numeric field is explicit in every request. Inactive fresh fields are
// zero in checkpoint/reload mode; they never replace restored owner allowances.
#define APP385_NUMBERS(X) \
 X(controller_bytes) X(domain_bytes) X(observations_bytes) X(context_bytes) X(local_bytes) X(scratch_bytes) X(primary_bytes) X(alternate_bytes) X(ordinary_bytes) X(input_bytes) X(carrier_bytes) X(export_scratch_bytes) \
 X(checkpoint_writer_bytes) X(reload_graph_bytes) X(reload_fold_bytes) X(io_bytes) X(client_bytes) \
 X(max_input_bytes) X(max_spool_bytes) X(input_buffer_bytes) X(max_names_bytes) \
 X(max_nodes) X(max_edges) X(max_record_bytes) X(prepare_work) X(selection_work) \
 X(snapshot_work) X(comparison_work) X(snapshot_words) X(snapshot_classes) X(snapshot_memory) \
 X(kernel_work) X(kernel_classes) X(kernel_tile) X(ordinary_node_site_work) X(ordinary_tile_sites) X(ordinary_active_sites) \
 X(radius) X(pair_cap) X(neutral) X(improving) \
 X(cumulative_rounds) X(cumulative_objectives) X(cumulative_cells) X(cumulative_retained) \
 X(cycles) X(query_work) X(query_prefixes) X(query_sources) X(query_options) X(query_derivations) X(query_witnesses) \
 X(export_work) X(export_bytes) X(persistence_work) X(persistence_bytes) X(persistence_record_bytes) \
 X(fresh_W_limit) X(fresh_W_spent) X(fresh_P_limit) X(fresh_P_spent) X(fresh_J_limit) X(fresh_max_loci) X(fresh_seed) \
 X(band_min) X(band_max) X(primary) X(protection_count)
struct request {
#define DECLARE(n) uint64_t n{};
 APP385_NUMBERS(DECLARE)
#undef DECLARE
 char ordinary[4096]{},checkpoint[4096]{},output_prefix[4096]{},profile[32]{},part0[4096]{},part1[4096]{},protections[4096]{};
};
inline bool number(const char* text,uint64_t& value,error& e){
 if(!*text)return fail(e,errc::malformed,0,"empty unsigned decimal");value=0;
 for(const char* p=text;*p;++p){if(*p<'0'||*p>'9')return fail(e,errc::malformed,0,"unsigned decimal required");uint64_t shifted{};if(!checked_mul(value,10,shifted)||!checked_add(shifted,uint64_t(*p-'0'),value))return fail(e,errc::overflow,0,"unsigned decimal overflow");}return true;
}
inline int request_line(FILE* file,char (&line)[8192],size_t& size,error& e){
 size=0;for(;;){const int byte=::fgetc(file);if(byte==EOF){if(::ferror(file)){fail(e,errc::io,0,"request read failed");return -1;}line[size]=0;return size?1:0;}if(!byte){fail(e,errc::malformed,0,"request contains an embedded NUL byte");return -1;}if(byte=='\n'){line[size]=0;return 1;}if(size+1>=sizeof line){fail(e,errc::resource_limit,0,"request line exceeds8191 bytes");return -1;}line[size++]=char(byte);}
}
inline bool read_request(const char* path,request& out,error& e){
 struct numeric {const char* name;uint64_t* value;bool seen;};
#define FIELD(n) {#n,&out.n,false},
 numeric numbers[]{APP385_NUMBERS(FIELD)};
#undef FIELD
 struct string {const char* name;char* value;size_t capacity;bool seen;};
 string strings[]{{"ordinary",out.ordinary,sizeof out.ordinary,false},{"checkpoint",out.checkpoint,sizeof out.checkpoint,false},{"output_prefix",out.output_prefix,sizeof out.output_prefix,false},{"profile",out.profile,sizeof out.profile,false},{"part0",out.part0,sizeof out.part0,false},{"part1",out.part1,sizeof out.part1,false},{"protections",out.protections,sizeof out.protections,false}};
 FILE* file=::fopen(path,"rb");if(!file)return fail(e,errc::io,0,"cannot open explicit request");bool ok=true;char line[8192]{};uint64_t ordinal{};
 while(ok){size_t size{};const int status=request_line(file,line,size,e);if(status<0){ok=false;break;}if(!status)break;++ordinal;const size_t end=size;if(!end||line[0]=='#')continue;
  char* equal=::strchr(line,'=');if(!equal){ok=fail(e,errc::malformed,ordinal,"request needs key=value");break;}*equal++=0;bool found=false;
  for(auto& n:numbers)if(!::strcmp(line,n.name)){found=true;if(n.seen){ok=fail(e,errc::malformed,ordinal,"duplicate numeric request key");break;}n.seen=true;ok=number(equal,*n.value,e);break;}
  if(!found)for(auto& s:strings)if(!::strcmp(line,s.name)){found=true;const size_t n=::strlen(equal);if(s.seen||n>=s.capacity){ok=fail(e,errc::malformed,ordinal,"duplicate or oversized string request key");break;}s.seen=true;::memcpy(s.value,equal,n+1);break;}
  if(!found)ok=fail(e,errc::malformed,ordinal,"unknown request key");
 }
 if(ok&&::ferror(file))ok=fail(e,errc::io,ordinal,"request read failed");if(::fclose(file)&&ok)ok=fail(e,errc::io,ordinal,"request close failed");
 if(ok)for(const auto& n:numbers)if(!n.seen){ok=fail(e,errc::malformed,0,"missing explicit numeric request key");break;}
 if(ok)for(const auto& s:strings)if(!s.seen){ok=fail(e,errc::malformed,0,"missing explicit string request key");break;}return ok;
}
inline bool validate(const request& r,const char* mode,error& e){
 const bool fresh=!::strcmp(mode,"fresh"),checkpoint=!::strcmp(mode,"checkpoint"),reload=!::strcmp(mode,"reload");
 if(!fresh&&!checkpoint&&!reload)return fail(e,errc::malformed,0,"mode must be fresh, checkpoint or reload");
 const uint64_t positive[]{r.controller_bytes,r.domain_bytes,r.observations_bytes,r.context_bytes,r.local_bytes,r.scratch_bytes,r.primary_bytes,r.alternate_bytes,r.ordinary_bytes,r.input_bytes,r.carrier_bytes,r.export_scratch_bytes,r.checkpoint_writer_bytes,r.reload_graph_bytes,r.reload_fold_bytes,r.io_bytes,r.client_bytes,r.max_input_bytes,r.max_spool_bytes,r.input_buffer_bytes,r.max_names_bytes,r.max_nodes,r.max_edges,r.max_record_bytes,r.prepare_work,r.selection_work,r.snapshot_work,r.comparison_work,r.snapshot_words,r.snapshot_classes,r.snapshot_memory,r.kernel_work,r.kernel_classes,r.kernel_tile,r.ordinary_node_site_work,r.ordinary_tile_sites,r.ordinary_active_sites,r.radius,r.pair_cap,r.cumulative_rounds,r.cumulative_objectives,r.cumulative_cells,r.cumulative_retained,r.query_work,r.query_prefixes,r.query_sources,r.query_options,r.query_derivations,r.query_witnesses,r.export_work,r.export_bytes,r.persistence_work,r.persistence_bytes,r.persistence_record_bytes};
 for(auto n:positive)if(!n)return fail(e,errc::malformed,0,"required active/provider bounds must be positive");
 uint64_t quota{},observers{};if(!checked_add(r.neutral,r.improving,quota)||!quota||quota>128||r.neutral>128||r.improving>128)return fail(e,errc::malformed,0,"neutral+improving must be1..128");
 if(!checked_mul(r.snapshot_memory,2,observers)||observers>=r.client_bytes)return fail(e,errc::resource_limit,0,"client bytes must exceed two explicit observer arenas");
 if(r.input_buffer_bytes>__SIZE_MAX__||r.max_nodes>__SIZE_MAX__||r.snapshot_words>__SIZE_MAX__)return fail(e,errc::resource_limit,0,"request exceeds host index size");
 if(!*r.output_prefix||(!reload&&(!*r.ordinary||!r.cycles))||(checkpoint&&!*r.checkpoint))return fail(e,errc::malformed,0,"explicit input/output paths and positive cycles required");
 if(fresh){if((r.protection_count==0)!=(*r.protections==0)||r.protection_count>r.max_nodes)return fail(e,errc::malformed,0,"fresh requires explicit protection count/path; zero means empty path");if(*r.checkpoint||!*r.part0||!*r.part1||!r.fresh_W_limit||!r.fresh_P_limit||!r.fresh_J_limit||!r.fresh_max_loci||r.fresh_W_spent>r.fresh_W_limit||r.fresh_P_spent>r.fresh_P_limit||r.primary>1||r.band_min<2||r.band_max<r.band_min)return fail(e,errc::malformed,0,"fresh needs explicit two selectors, profile, cumulative allowances/J and valid band");if(::strcmp(r.profile,"moderate")&&::strcmp(r.profile,"large"))return fail(e,errc::unsupported,0,"fresh profile must be moderate or large");if(!::strcmp(r.profile,"moderate")&&(r.fresh_W_limit>600000000000ULL||r.fresh_P_limit>600000000000ULL))return fail(e,errc::unsupported,0,"moderate cumulative W/P ceilings are600000000000");}
 else if(*r.profile||*r.part0||*r.part1||*r.protections||r.protection_count||r.fresh_W_limit||r.fresh_W_spent||r.fresh_P_limit||r.fresh_P_spent||r.fresh_J_limit||r.fresh_max_loci||r.fresh_seed||r.band_min||r.band_max||r.primary)return fail(e,errc::malformed,0,"inactive fresh settings must be explicit zero/empty on checkpoint/reload");
 if(reload&&(r.cycles||*r.ordinary||*r.checkpoint))return fail(e,errc::malformed,0,"fresh-process reload reads only explicit output-prefix artifacts and has no cycles");return true;
}
inline tr::funding_limits funding_for(const request& r){tr::funding_limits v{};const uint64_t roles[]{r.controller_bytes,r.domain_bytes,r.observations_bytes,r.context_bytes,r.local_bytes,r.scratch_bytes,r.primary_bytes,r.alternate_bytes};for(unsigned p=0;p<8;++p)v.roles[p]=roles[p];v.ordinary=r.ordinary_bytes;v.input=r.input_bytes;v.carrier=r.carrier_bytes;v.export_scratch=r.export_scratch_bytes;v.checkpoint_writer=r.checkpoint_writer_bytes;v.reload_graph=r.reload_graph_bytes;v.reload_fold=r.reload_fold_bytes;v.io=r.io_bytes;return v;}
inline input_limits input_for(const request& r){return {r.max_input_bytes,r.max_spool_bytes,size_t(r.input_buffer_bytes)};}
inline load_options load_for(const request& r){load_options v{};v.max_nodes=r.max_nodes;v.max_edges=r.max_edges;v.max_record_bytes=r.max_record_bytes;v.max_native_clade_work=r.prepare_work;return v;}
inline rs_context_limits kernel(const request& r,uint64_t work){return {.work={work},.max_classes=r.kernel_classes,.tile_classes=r.kernel_tile};}
inline lang::limits observation_for(const request& r){return {r.snapshot_words,r.snapshot_classes,r.snapshot_work,r.snapshot_memory};}
inline rs_chart_persistence_limits persistence_for(const request& r){return {{r.persistence_work},r.persistence_bytes,r.persistence_record_bytes,{}};}
inline rs_local_enrichment_limits enrichment_for(const request& r){rs_local_enrichment_limits v{};v.kernel=kernel(r,r.kernel_work);v.ordinary.tile_sites=r.ordinary_tile_sites;v.ordinary.max_active_sites=r.ordinary_active_sites;v.ordinary.max_node_site_work=r.ordinary_node_site_work;v.cumulative={r.cumulative_rounds,r.cumulative_objectives,r.cumulative_cells,r.cumulative_retained};v.radius=r.radius;v.pair_cap=r.pair_cap;v.neutral=r.neutral;v.improving=r.improving;return v;}
inline rs_chart_session_limits query_for(const request& r){rs_chart_session_limits v{};v.family.kernel=kernel(r,r.query_work);v.family.max_sources=r.query_sources;v.family.max_options=r.query_options;v.family.max_derivations=r.query_derivations;v.max_prefixes=r.query_prefixes;v.max_extra_witnesses=r.query_witnesses;return v;}
inline bool path(char(&out)[4096],const request& r,const char* suffix,error& e){const int n=::snprintf(out,sizeof out,"%s%s",r.output_prefix,suffix);return (n>0&&size_t(n)<sizeof out)||fail(e,errc::resource_limit,0,"output prefix path too long");}
inline void quote(const char* value){::putchar('"');if(value)for(const unsigned char* p=reinterpret_cast<const unsigned char*>(value);*p;++p){if(*p=='"'||*p=='\\')::printf("\\%c",*p);else if(*p<32||*p>=127)::printf("\\u%04x",unsigned(*p));else ::putchar(*p);}::putchar('"');}
inline void begin(const char* phase){::fputs("{\"phase\":",stdout);quote(phase);}
inline void n(const char* name,uint64_t value){::putchar(',');quote(name);::printf(":%llu",(unsigned long long)value);}
inline void text(const char* name,const char* value){::putchar(',');quote(name);::putchar(':');quote(value);}
inline void end(){::puts("}");}
inline void problem(const char* phase,const error& e){begin(phase);n("error",uint64_t(e.code));n("offset",e.offset);text("message",e.message);end();}
inline void provider(const char* phase,const char* name,const memory_budget& p){begin(phase);text("provider",name);n("limit",p.limit());n("current",p.current());n("peak",p.peak());n("scratch_current",p.scratch_current());n("scratch_peak",p.scratch_peak());n("allocations",p.allocation_count());n("copy_bytes",p.tracked_copy_bytes());end();}
inline void providers(const char* phase,const tr::funding& f,const memory_budget& client){for(unsigned p=0;p<tr::funding::provider_count;++p)provider(phase,tr::funding::provider_name(p),*f.provider(p));provider(phase,"measurement_client",client);}
inline void clocks(const char* phase){timespec wall{},cpu{};rusage usage{};const bool w=!::clock_gettime(CLOCK_MONOTONIC,&wall),c=!::clock_gettime(CLOCK_PROCESS_CPUTIME_ID,&cpu),u=!::getrusage(RUSAGE_SELF,&usage);begin(phase);n("wall_clock_available",w);n("process_cpu_available",c);n("rusage_available",u);n("monotonic_ns",w?uint64_t(wall.tv_sec)*1000000000ULL+uint64_t(wall.tv_nsec):0);n("process_cpu_ns",c?uint64_t(cpu.tv_sec)*1000000000ULL+uint64_t(cpu.tv_nsec):0);n("maxrss_native",u?uint64_t(usage.ru_maxrss):0);
#if defined(__linux__)
 text("maxrss_unit","KiB");
#else
 text("maxrss_unit","platform_native");
#endif
 end();}
}
