#pragma once
#include "io_files.hpp"

namespace app368_io {
// Public version1 scalar schema, copied as field declarations from Root's
// normative English format contract. No producer codec is called here.
struct archive_layout {
  uint64_t header[46]{},section[4]{},bank[7]{},bank_count[7]{};
  uint64_t epoch[35]{},rows{},history{},part_members{},changed{},keys{},roles{};
  uint64_t body{};
};
inline uint64_t hash(const uint8_t* data,uint64_t size){uint64_t value=14695981039346656037ULL;for(uint64_t i=0;i<size;++i){value^=data[i];value*=1099511628211ULL;}return value;}
inline void reseal(bytes& file){IO368(file.size>=400);const auto body=file.size-24;put_word(file.data+body,body);put_word(file.data+body+8,hash(file.data,body));memcpy(file.data+body+16,"L3LOCE1\0",8);}
inline archive_layout inspect_archive(const bytes& file){
  IO368(file.size>=400&&!memcmp(file.data,"L3LOCA1\0",8));archive_layout out{};out.body=file.size-24;
  IO368(word(file.data+out.body)==out.body&&word(file.data+out.body+8)==hash(file.data,out.body)&&!memcmp(file.data+out.body+16,"L3LOCE1\0",8));
  for(unsigned i=0;i<46;++i)out.header[i]=word(file.data+8+8*i);IO368(out.header[0]==1&&out.header[1]==1&&out.header[2]==4);uint64_t at=376;
  for(unsigned i=0;i<4;++i){out.section[i]=at;IO368(out.header[31+i]&&out.header[31+i]<=out.body-at);at+=out.header[31+i];}IO368(at==out.body);
  const auto values=out.section[2];IO368(out.header[33]>=23*8&&word(file.data+values)==1);at=values+23*8;
  constexpr uint64_t widths[]{2,10,8,4,4,4,1};for(unsigned bank=0;bank<7;++bank){out.bank_count[bank]=word(file.data+values+8*(16+bank));out.bank[bank]=at;IO368(out.bank_count[bank]<file_bound/8/widths[bank]);const auto bytes=out.bank_count[bank]*widths[bank]*8;IO368(bytes<=out.section[3]-at);at+=bytes;}IO368(at==out.section[3]);
  const auto epoch=out.section[3];IO368(out.header[34]>=35*8);for(unsigned i=0;i<35;++i)out.epoch[i]=word(file.data+epoch+8*i);IO368(out.epoch[0]==1&&out.epoch[30]<=16&&out.epoch[31]<=512&&out.epoch[32]<=4096&&out.epoch[33]<=1024&&out.epoch[34]<=64);
  out.rows=epoch+35*8;out.history=out.rows+out.epoch[30]*11*8;out.part_members=out.history+out.epoch[31]*8;out.changed=out.part_members+out.epoch[32]*8;out.keys=out.changed+out.epoch[33]*8;out.roles=out.keys+out.epoch[34]*2*8;IO368(out.roles+out.epoch[34]*8==out.body);return out;
}
inline void semantic_word(const char* source,const char* target,uint64_t offset,uint64_t value){bytes file;file.read(source);IO368(offset<=file.size&&file.size-offset>=8);put_word(file.data+offset,value);reseal(file);file.write(target);}
inline uint64_t find_literal(const bytes& file,uint64_t begin,uint64_t length,const char* literal){const auto count=strlen(literal);IO368(begin<=file.size&&length<=file.size-begin&&count<=length);uint64_t found=~uint64_t{};for(uint64_t at=begin;at+count<=begin+length;++at)if(!memcmp(file.data+at,literal,count)){IO368(found==~uint64_t{});found=at;}IO368(found!=~uint64_t{});return found;}
} // namespace app368_io
