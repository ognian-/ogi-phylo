#pragma once
#include "io_files.hpp"

namespace app368_io {
// Public v1/v2 scalar geometry from Root's normative format contract and the
// completed App369 IO original. Header indices remain raw for each version;
// v2 adds header[35] and a fifth section without changing the first four.
struct archive_layout {
  uint64_t header[47]{},section[5]{},bank[7]{},bank_count[7]{};
  uint64_t epoch[35]{},query[37]{},rows{},history{},part_members{},changed{},keys{},roles{};
  uint64_t body{},version{};
};
inline uint64_t hash(const uint8_t* data,uint64_t size){uint64_t value=14695981039346656037ULL;for(uint64_t i=0;i<size;++i){value^=data[i];value*=1099511628211ULL;}return value;}
inline uint64_t container_version(const bytes& file){
  IO368(file.size>=8);if(!memcmp(file.data,"L3LOCA1\0",8))return 1;
  IO368(!memcmp(file.data,"L3LOCA2\0",8));return 2;
}
inline void reseal(bytes& file){
  IO368(file.size>=400);const auto version=container_version(file),body=file.size-24;
  put_word(file.data+body,body);put_word(file.data+body+8,hash(file.data,body));
  // Semantic header-version mutations keep a correct container trailer.
  memcpy(file.data+body+16,version==2?"L3LOCE2\0":"L3LOCE1\0",8);
}
inline archive_layout inspect_archive(const bytes& file){
  IO368(file.size>=400);archive_layout out{};out.version=container_version(file);out.body=file.size-24;
  const unsigned header_words=out.version==2?47:46,sections=out.version==2?5:4;
  IO368(file.size>=8+uint64_t(header_words)*8+24);
  IO368(word(file.data+out.body)==out.body&&word(file.data+out.body+8)==hash(file.data,out.body)&&!memcmp(file.data+out.body+16,out.version==2?"L3LOCE2\0":"L3LOCE1\0",8));
  for(unsigned i=0;i<header_words;++i)out.header[i]=word(file.data+8+8*i);IO368(out.header[0]==out.version&&out.header[1]==1&&out.header[2]==sections);uint64_t at=8+uint64_t(header_words)*8;
  for(unsigned i=0;i<sections;++i){out.section[i]=at;IO368(out.header[31+i]&&out.header[31+i]<=out.body-at);at+=out.header[31+i];}IO368(at==out.body);
  if(out.version==2){
    IO368(out.header[35]==37*8&&out.section[4]+37*8==out.body);
    for(unsigned i=0;i<37;++i)out.query[i]=word(file.data+out.section[4]+8*i);
    // App368 never invokes an owned query: its new query section is unbound.
    IO368(out.query[0]==1);for(unsigned i=1;i<37;++i)IO368(!out.query[i]);
  }
  const auto values=out.section[2];IO368(out.header[33]>=23*8&&word(file.data+values)==1);at=values+23*8;
  constexpr uint64_t widths[]{2,10,8,4,4,4,1};for(unsigned bank=0;bank<7;++bank){out.bank_count[bank]=word(file.data+values+8*(16+bank));out.bank[bank]=at;IO368(out.bank_count[bank]<file_bound/8/widths[bank]);const auto bytes=out.bank_count[bank]*widths[bank]*8;IO368(bytes<=out.section[3]-at);at+=bytes;}IO368(at==out.section[3]);
  const auto epoch=out.section[3];IO368(out.header[34]>=35*8);for(unsigned i=0;i<35;++i)out.epoch[i]=word(file.data+epoch+8*i);IO368(out.epoch[0]==1&&out.epoch[30]<=16&&out.epoch[31]<=512&&out.epoch[32]<=4096&&out.epoch[33]<=1024&&out.epoch[34]<=64);
  const auto epoch_end=out.version==2?out.section[4]:out.body;
  out.rows=epoch+35*8;out.history=out.rows+out.epoch[30]*11*8;out.part_members=out.history+out.epoch[31]*8;out.changed=out.part_members+out.epoch[32]*8;out.keys=out.changed+out.epoch[33]*8;out.roles=out.keys+out.epoch[34]*2*8;IO368(out.roles+out.epoch[34]*8==epoch_end);return out;
}
inline void semantic_word(const char* source,const char* target,uint64_t offset,uint64_t value){bytes file;file.read(source);IO368(offset<=file.size&&file.size-offset>=8);put_word(file.data+offset,value);reseal(file);file.write(target);}
inline uint64_t find_literal(const bytes& file,uint64_t begin,uint64_t length,const char* literal){const auto count=strlen(literal);IO368(begin<=file.size&&length<=file.size-begin&&count<=length);uint64_t found=~uint64_t{};for(uint64_t at=begin;at+count<=begin+length;++at)if(!memcmp(file.data+at,literal,count)){IO368(found==~uint64_t{});found=at;}IO368(found!=~uint64_t{});return found;}
struct wire_range {uint64_t first{},count{};};
inline wire_range range_at(const bytes& file,uint64_t offset){IO368(offset<=file.size&&file.size-offset>=16);return {word(file.data+offset),word(file.data+offset+8)};}
inline uint64_t member_mask(const bytes& file,const archive_layout& layout,wire_range members){
  IO368(members.count&&members.count<=32&&members.first<=layout.bank_count[6]&&members.count<=layout.bank_count[6]-members.first);uint64_t mask{},previous{};
  for(uint64_t n=0;n<members.count;++n){const auto leaf=word(file.data+layout.bank[6]+(members.first+n)*8);IO368(leaf<32&&(!n||previous<leaf));mask|=uint64_t{1}<<leaf;previous=leaf;}return mask;
}
inline uint64_t partition_at(const bytes& file,const archive_layout& layout,uint64_t port,uint64_t ordinal){
  IO368(port<layout.bank_count[1]);const auto partitions=range_at(file,layout.bank[1]+port*10*8+2*8);IO368(ordinal<partitions.count&&partitions.first+ordinal<layout.bank_count[2]);return partitions.first+ordinal;
}
inline uint64_t context_at(const bytes& file,const archive_layout& layout,uint64_t partition,unsigned side,uint64_t ordinal){
  IO368(partition<layout.bank_count[2]&&side<2);const auto contexts=range_at(file,layout.bank[2]+partition*8*8+(4+side*2)*8);IO368(ordinal<contexts.count&&contexts.first+ordinal<layout.bank_count[3]);return contexts.first+ordinal;
}
// Reverse one complete ordered partition while retaining the codec's ordered,
// complete context/node banks. Node child indexes stay local to each context.
inline void reverse_partition(const bytes& original,bytes& changed,const archive_layout& layout,uint64_t partition){
  IO368(original.size==changed.size&&partition<layout.bank_count[2]);const auto at=layout.bank[2]+partition*8*8;const auto left=range_at(original,at+4*8),right=range_at(original,at+6*8);
  IO368(left.count&&right.count&&left.first+left.count==right.first&&right.first+right.count<=layout.bank_count[3]);
  memcpy(changed.data+at,original.data+at+16,16);memcpy(changed.data+at+16,original.data+at,16);
  put_word(changed.data+at+4*8,left.first);put_word(changed.data+at+5*8,right.count);put_word(changed.data+at+6*8,left.first+right.count);put_word(changed.data+at+7*8,left.count);
  uint64_t next_node{};
  for(uint64_t current=0;current<layout.bank_count[3];++current){uint64_t previous=current;
    if(current>=left.first&&current<left.first+right.count)previous=right.first+current-left.first;
    else if(current>=left.first+right.count&&current<right.first+right.count)previous=left.first+current-left.first-right.count;
    const auto from=layout.bank[3]+previous*4*8,to=layout.bank[3]+current*4*8;const auto nodes=range_at(original,from);
    IO368(nodes.count&&nodes.first<=layout.bank_count[4]&&nodes.count<=layout.bank_count[4]-nodes.first&&next_node<=layout.bank_count[4]&&nodes.count<=layout.bank_count[4]-next_node);
    put_word(changed.data+to,next_node);put_word(changed.data+to+8,nodes.count);memcpy(changed.data+to+16,original.data+from+16,16);
    memcpy(changed.data+layout.bank[4]+next_node*4*8,original.data+layout.bank[4]+nodes.first*4*8,nodes.count*4*8);next_node+=nodes.count;
  }
  IO368(next_node==layout.bank_count[4]);
}
// Swap two sibling logical-leaf values inside exactly one context. Every
// range, kind, child index, node count and complete member set stays legal.
inline void swap_context_cherry(bytes& file,const archive_layout& layout,uint64_t context){
  IO368(context<layout.bank_count[3]);const auto nodes=range_at(file,layout.bank[3]+context*4*8);IO368(nodes.count>=3&&nodes.first<=layout.bank_count[4]&&nodes.count<=layout.bank_count[4]-nodes.first);bool swapped{};
  for(uint64_t n=0;n<nodes.count&&!swapped;++n){const auto at=layout.bank[4]+(nodes.first+n)*4*8;if(word(file.data+at)!=1)continue;const auto left=word(file.data+at+16),right=word(file.data+at+24);IO368(left<n&&right<n&&left!=right);const auto a=layout.bank[4]+(nodes.first+left)*4*8,b=layout.bank[4]+(nodes.first+right)*4*8;if(word(file.data+a)||word(file.data+b))continue;const auto x=word(file.data+a+8),y=word(file.data+b+8);IO368(x<32&&y<32&&x!=y);put_word(file.data+a+8,y);put_word(file.data+b+8,x);swapped=true;}
  IO368(swapped);
}
// A legal noncanonical postorder numbering: physically exchange two sibling
// leaf records and remap every binary child reference, preserving semantics.
inline void reindex_outside_cherry(const bytes& original,bytes& changed,const archive_layout& layout){
  IO368(original.size==changed.size);uint64_t a=~uint64_t{},b=~uint64_t{};
  for(uint64_t n=0;n<layout.bank_count[5]&&a==~uint64_t{};++n){const auto at=layout.bank[5]+n*4*8;if(word(original.data+at)!=1)continue;const auto left=word(original.data+at+16),right=word(original.data+at+24);IO368(left<n&&right<n&&left!=right);if(word(original.data+layout.bank[5]+left*4*8)==0&&word(original.data+layout.bank[5]+right*4*8)==0){a=left;b=right;}}
  IO368(a!=~uint64_t{}&&a!=b);memcpy(changed.data+layout.bank[5]+a*4*8,original.data+layout.bank[5]+b*4*8,4*8);memcpy(changed.data+layout.bank[5]+b*4*8,original.data+layout.bank[5]+a*4*8,4*8);
  for(uint64_t n=0;n<layout.bank_count[5];++n){const auto at=layout.bank[5]+n*4*8;if(word(original.data+at)!=1)continue;for(unsigned side=0;side<2;++side){const auto old=word(original.data+at+(2+side)*8),now=old==a?b:old==b?a:old;IO368(now<n);put_word(changed.data+at+(2+side)*8,now);}}
}
} // namespace app368_io
