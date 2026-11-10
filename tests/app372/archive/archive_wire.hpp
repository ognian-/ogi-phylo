#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "archive_fixture.hpp"

namespace archive372 {
constexpr uint64_t file_bound=8*mib;
inline uint64_t word(const uint8_t* at){uint64_t out{};for(unsigned i=0;i<8;++i)out|=uint64_t(at[i])<<(8*i);return out;}
inline void put_word(uint8_t* at,uint64_t value){for(unsigned i=0;i<8;++i)at[i]=uint8_t(value>>(8*i));}
inline uint64_t fnv64(const uint8_t* data,uint64_t count){uint64_t h=14695981039346656037ULL;for(uint64_t i=0;i<count;++i){h^=data[i];h*=1099511628211ULL;}return h;}
struct bytes {
  uint8_t* data{};uint64_t size{};
  bytes()=default;bytes(const bytes&)=delete;bytes& operator=(const bytes&)=delete;
  ~bytes(){free(data);}
  void allocate(uint64_t n){ARCH372(!data&&n<=file_bound);size=n;data=static_cast<uint8_t*>(malloc(size?size:1));ARCH372(data);}
  void read(const char* path){
    ARCH372(!data);FILE* f=fopen(path,"rb");ARCH372(f&&fseeko(f,0,SEEK_END)==0);
    const auto extent=ftello(f);ARCH372(extent>=0&&uint64_t(extent)<=file_bound&&fseeko(f,0,SEEK_SET)==0);
    allocate(uint64_t(extent));ARCH372(fread(data,1,size,f)==size&&!ferror(f)&&fclose(f)==0);
  }
  void write(const char* path,uint64_t count=none)const{
    if(count==none)count=size;ARCH372(count<=size);FILE* f=fopen(path,"wb");
    ARCH372(f&&fwrite(data,1,count,f)==count&&!ferror(f)&&fclose(f)==0);
  }
  uint64_t u64(uint64_t offset)const{ARCH372(offset<=size&&size-offset>=8);return word(data+offset);}
  void set(uint64_t offset,uint64_t value){ARCH372(offset<=size&&size-offset>=8);put_word(data+offset,value);}
};
inline void same_file(const char* left,const char* right){bytes a,b;a.read(left);b.read(right);ARCH372(a.size==b.size&&!memcmp(a.data,b.data,a.size));}
inline void clone(const bytes& source,bytes& destination){destination.allocate(source.size);memcpy(destination.data,source.data,size_t(source.size));}
inline void truncated(const bytes& source,const char* destination,uint64_t count){ARCH372(count<source.size);source.write(destination,count);}
inline void appended(const bytes& source,const char* destination){source.write(destination);FILE* f=fopen(destination,"ab");ARCH372(f&&fputc(0xa7,f)!=EOF&&fclose(f)==0);}
inline void seal(bytes& file,const char (&marker)[9]){
  ARCH372(file.size>=24);const auto body=file.size-24;
  file.set(body,body);file.set(body+8,fnv64(file.data,body));memcpy(file.data+body+16,marker,8);
}
inline void integrity(const bytes& file,const char (&magic)[9],const char (&marker)[9]){
  ARCH372(file.size>=32&&!memcmp(file.data,magic,8));const auto body=file.size-24;
  ARCH372(file.u64(body)==body&&file.u64(body+8)==fnv64(file.data,body)&&!memcmp(file.data+body+16,marker,8));
}
struct local_layout {uint64_t version{},batch{},limit_count{},tail_count{none},counters[10]{},outer_cut{};};
inline local_layout local(const bytes& file){
  integrity(file,"L3LSPRC\0","L3LSPEN\0");ARCH372(file.size>=8+33*8+24);
  const auto v=file.u64(8),count=file.u64(160);ARCH372((v==1&&count==13)||(v==2&&count==14));
  const auto batch=v==1?1:file.u64(272);ARCH372(v==1||batch>=2&&batch<=8);
  local_layout result{};result.version=v;result.batch=batch;result.limit_count=count;
  uint64_t at=8+(v==1?33u:34u)*8;
  const auto enumeration=[&](uint64_t maximum){ARCH372(file.u64(at)<=maximum);at+=8;};
  const auto record=[&](unsigned numbers,unsigned flags){
    ARCH372(file.u64(at)==numbers&&file.u64(at+8)<(uint64_t{1}<<flags));
    ARCH372(at<=file.size&&uint64_t(numbers+2)*8<=file.size-at);at+=uint64_t(numbers+2)*8;
  };
  enumeration(uint64_t(rs_status::unsupported));record(16,3); // Context19.
  ARCH372(at==8+(v==1?52u:53u)*8);
  enumeration(uint64_t(rs_status::unsupported));record(11,2);record(9,4);record(17,6); // Preparation44.
  ARCH372(at==8+(v==1?96u:97u)*8);
  enumeration(uint64_t(rs_local_spr_outcome::complete));enumeration(uint64_t(rs_local_spr_search_stop::invalid));
  record(36,7);record(9,4);
  enumeration(uint64_t(rs_status::unsupported));enumeration(uint64_t(rs_resolution::fixed_binary));record(25,2);
  record(17,6);record(19,7);
  for(unsigned start=0;start<16;++start){enumeration(uint64_t(rs_local_spr_search_stop::invalid));record(14,7);}
  ARCH372(at==(v==1?3912u:3920u));
  if(v==2){result.tail_count=at;ARCH372(file.u64(at)==10);at+=8;
    for(unsigned i=0;i<10;++i){result.counters[i]=file.u64(at);at+=8;}
    ARCH372((!result.counters[0]||result.counters[0]==batch)&&result.counters[1]<=batch&&result.counters[3]<=result.counters[2]);
  }
  result.outer_cut=at;ARCH372(at==(v==1?3912u:4008u));return result;
}
struct outer_layout {
  uint64_t version{},body{},header[47]{},sections[5]{},section_count{},epoch[37]{},epoch_words{},epoch_end{};
};
inline outer_layout outer(const bytes& file){
  ARCH372(file.size>=400);outer_layout x{};
  if(!memcmp(file.data,"L3LOCA2\0",8)){x.version=2;integrity(file,"L3LOCA2\0","L3LOCE2\0");}
  else {x.version=1;integrity(file,"L3LOCA1\0","L3LOCE1\0");}
  x.body=file.size-24;const unsigned header=x.version==2?47:46;x.section_count=x.version==2?5:4;
  for(unsigned i=0;i<header;++i)x.header[i]=file.u64(8+8*i);
  ARCH372(x.header[0]==x.version&&x.header[1]==1&&x.header[2]==x.section_count);
  uint64_t at=8+uint64_t(header)*8;
  for(unsigned i=0;i<x.section_count;++i){x.sections[i]=at;const auto n=x.header[31+i];ARCH372(n&&n<=x.body-at);at+=n;}
  ARCH372(at==x.body&&x.header[34]>=35*8);x.epoch_end=x.sections[3]+x.header[34];
  const auto epoch_version=file.u64(x.sections[3]);ARCH372(epoch_version==1||epoch_version==2);
  x.epoch_words=epoch_version==1?35:37;ARCH372(x.header[34]>=x.epoch_words*8);
  for(unsigned i=0;i<x.epoch_words;++i)x.epoch[i]=file.u64(x.sections[3]+8*i);
  ARCH372(x.epoch[30]<=16&&x.epoch[31]<=8192&&x.epoch[32]<=65536&&x.epoch[33]<=1024&&x.epoch[34]<=64);
  const auto payload=(x.epoch[30]*11+x.epoch[31]+x.epoch[32]+x.epoch[33]+x.epoch[34]*3)*8;
  ARCH372(x.header[34]==x.epoch_words*8+payload);
  if(x.version==2){ARCH372(x.header[35]==37*8&&x.sections[4]+37*8==x.body&&file.u64(x.sections[4])==1);}
  return x;
}
// Convert only the unchanged outer envelope: remove its query-size header
// word and query section, preserve the complete epoch bytes, and reseal v1.
inline void outer_v1(const bytes& source,const outer_layout& layout,bytes& destination){
  ARCH372(layout.version==2&&layout.header[35]==37*8);
  destination.allocate(source.size-8-layout.header[35]);
  memcpy(destination.data,"L3LOCA1\0",8);
  for(unsigned old=0,next=0;old<47;++old)if(old!=35){
    auto value=layout.header[old];if(old==0)value=1;if(old==2)value=4;
    put_word(destination.data+8+8*next++,value);
  }
  const auto begin=8+46*8;const auto bytes=layout.sections[4]-layout.sections[0];
  memcpy(destination.data+begin,source.data+layout.sections[0],size_t(bytes));seal(destination,"L3LOCE1\0");
}
} // namespace archive372
