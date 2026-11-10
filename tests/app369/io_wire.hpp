#pragma once
#include "io_files.hpp"

namespace app369_io {
// Normative section geometry, not the producer's reader/writer algorithm.
// Indices name the 47 u64 cells after the eight-byte v2 magic.
struct layout {
  uint64_t head[47]{},section[5]{},epoch[35]{},query[37]{};
  uint64_t body{},rows{},history{},members{},changed{},keys{},roles{};
};
inline uint64_t hash(const uint8_t* data,uint64_t size){uint64_t out=14695981039346656037ULL;for(uint64_t i=0;i<size;++i){out^=data[i];out*=1099511628211ULL;}return out;}
inline void reseal(bytes& file,unsigned version=2){
  IO369(file.size>=24);const uint64_t body=file.size-24;put_word(file.data+body,body);put_word(file.data+body+8,hash(file.data,body));
  memcpy(file.data+body+16,version==2?"L3LOCE2\0":"L3LOCE1\0",8);
}
inline layout inspect(const bytes& file){
  IO369(file.size>=384+296+24&&!memcmp(file.data,"L3LOCA2\0",8));layout out{};out.body=file.size-24;
  IO369(word(file.data+out.body)==out.body&&word(file.data+out.body+8)==hash(file.data,out.body)&&!memcmp(file.data+out.body+16,"L3LOCE2\0",8));
  for(unsigned n=0;n<47;++n)out.head[n]=word(file.data+8+8*n);
  IO369(out.head[0]==2&&out.head[1]==1&&out.head[2]==5);uint64_t at=384;
  for(unsigned n=0;n<5;++n){out.section[n]=at;IO369(out.head[31+n]&&out.head[31+n]<=out.body-at);at+=out.head[31+n];}
  IO369(at==out.body&&out.head[35]==296&&out.section[4]+296==out.body);
  for(unsigned n=0;n<37;++n)out.query[n]=word(file.data+out.section[4]+8*n);IO369(out.query[0]==1);
  IO369(out.head[34]>=35*8);for(unsigned n=0;n<35;++n)out.epoch[n]=word(file.data+out.section[3]+8*n);
  IO369(out.epoch[0]==1&&out.epoch[30]<=16&&out.epoch[31]<=512&&out.epoch[32]<=4096&&out.epoch[33]<=1024&&out.epoch[34]<=64);
  out.rows=out.section[3]+35*8;out.history=plus(out.rows,product(out.epoch[30],11*8));out.members=plus(out.history,product(out.epoch[31],8));
  out.changed=plus(out.members,product(out.epoch[32],8));out.keys=plus(out.changed,product(out.epoch[33],8));out.roles=plus(out.keys,product(out.epoch[34],16));
  IO369(plus(out.roles,product(out.epoch[34],8))==out.section[4]);return out;
}
inline void query_equal(const uint64_t (&a)[37],const uint64_t (&b)[37]){for(unsigned n=0;n<37;++n)IO369(a[n]==b[n]);}
inline void epoch_literal_equal(const bytes& a,const layout& x,const bytes& b,const layout& y){
  IO369(x.head[34]==y.head[34]);
  // Epoch-v1 header: version, policy and allowances; W spent and P spent are
  // independently compared by callers. Every other scalar is unchanged.
  for(unsigned n=0;n<35;++n)if(n!=3&&n!=5)IO369(x.epoch[n]==y.epoch[n]);
  IO369(x.section[4]-x.rows==y.section[4]-y.rows&&!memcmp(a.data+x.rows,b.data+y.rows,x.section[4]-x.rows));
}
inline void mutate_query(const char* source,const char* destination,unsigned field,uint64_t value){
  bytes file;file.read(source);const auto wire=inspect(file);IO369(field<37);put_word(file.data+wire.section[4]+8*field,value);reseal(file);file.write(destination);
}
// A bounded format-compatibility witness assembled from unchanged sections,
// not represented as an archive emitted by the earlier Release binary.
inline void v1_from_unbound_v2(const char* source,const char* destination){
  bytes file;file.read(source);const auto wire=inspect(file);IO369(wire.query[1]==0);for(unsigned n=2;n<37;++n)IO369(!wire.query[n]);
  const uint64_t body=wire.body-8-296,total=body+24;uint8_t* output=static_cast<uint8_t*>(malloc(total));IO369(output);
  memcpy(output,"L3LOCA1\0",8);
  for(unsigned n=0;n<46;++n){uint64_t value=wire.head[n<35?n:n+1];if(n==0)value=1;if(n==2)value=4;put_word(output+8+8*n,value);}
  memcpy(output+376,file.data+384,wire.section[4]-384);put_word(output+body,body);put_word(output+body+8,hash(output,body));memcpy(output+body+16,"L3LOCE1\0",8);
  FILE* result=fopen(destination,"wb");IO369(result&&fwrite(output,1,total,result)==total&&!ferror(result)&&fclose(result)==0);free(output);
}
inline void save_query_cells(const char* name,const uint64_t (&cells)[37]){FILE* file=fopen(name,"wb");IO369(file);for(auto value:cells){uint8_t bytes[8]{};put_word(bytes,value);IO369(fwrite(bytes,1,8,file)==8);}IO369(fclose(file)==0);}
inline void load_query_cells(const char* name,uint64_t (&cells)[37]){bytes file;file.read(name);IO369(file.size==296);for(unsigned n=0;n<37;++n)cells[n]=word(file.data+8*n);}
} // namespace app369_io
