#pragma once
// Authored after the C336 source-first gate. This bounded cursor is an
// independent file fixture, not a production archive decoder.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

namespace app368_io {
[[noreturn]] inline void fail(const char* condition,int line){
  fprintf(stderr,"App368 IO:%d %s\n",line,condition);abort();
}
#define IO368(x) do{if(!(x))::app368_io::fail(#x,__LINE__);}while(false)
constexpr uint64_t file_bound=uint64_t{64}<<20;
inline void path(char (&out)[1024],const char* root,const char* leaf){
  const auto n=snprintf(out,sizeof out,"%s/%s",root,leaf);IO368(n>0&&size_t(n)<sizeof out);
}
inline bool exists(const char* file){return access(file,F_OK)==0;}
inline void erase(const char* file){if(exists(file))IO368(unlink(file)==0);}
struct bytes {
  uint8_t* data{};uint64_t size{};
  bytes()=default;bytes(const bytes&)=delete;bytes& operator=(const bytes&)=delete;
  ~bytes(){free(data);}
  void read(const char* name){
    IO368(!data);FILE* f=fopen(name,"rb");IO368(f&&fseeko(f,0,SEEK_END)==0);
    const auto n=ftello(f);IO368(n>=0&&uint64_t(n)<=file_bound&&fseeko(f,0,SEEK_SET)==0);
    size=uint64_t(n);data=static_cast<uint8_t*>(malloc(size?size:1));IO368(data);
    IO368(fread(data,1,size,f)==size&&!ferror(f)&&fclose(f)==0);
  }
  void write(const char* name,uint64_t count=~uint64_t{})const{
    if(count==~uint64_t{})count=size;IO368(count<=size);FILE* f=fopen(name,"wb");
    IO368(f&&fwrite(data,1,count,f)==count&&!ferror(f)&&fclose(f)==0);
  }
};
inline void copy(const char* from,const char* to){bytes b;b.read(from);b.write(to);}
inline void same_file(const char* left,const char* right){bytes a,b;a.read(left);b.read(right);IO368(a.size==b.size&&!memcmp(a.data,b.data,a.size));}
inline uint64_t word(const uint8_t* at){uint64_t value{};for(unsigned i=0;i<8;++i)value|=uint64_t(at[i])<<(8*i);return value;}
inline void put_word(uint8_t* at,uint64_t value){for(unsigned i=0;i<8;++i)at[i]=uint8_t(value>>(8*i));}
inline void patch_word(const char* source,const char* target,uint64_t offset,uint64_t value){
  bytes b;b.read(source);IO368(offset<=b.size&&b.size-offset>=8);put_word(b.data+offset,value);b.write(target);
}
inline void patch_byte(const char* source,const char* target,uint64_t offset){
  bytes b;b.read(source);IO368(offset<b.size);b.data[offset]^=0x40;b.write(target);
}
inline void truncate(const char* source,const char* target,uint64_t size){bytes b;b.read(source);IO368(size<b.size);b.write(target,size);}
inline void trailing(const char* source,const char* target){copy(source,target);FILE* f=fopen(target,"ab");IO368(f&&fputc(0x5a,f)!=EOF&&fclose(f)==0);}
struct cursor {
  const bytes& input;uint64_t at{};
  explicit cursor(const bytes& b):input{b}{}
  const uint8_t* raw(uint64_t n){IO368(at<=input.size&&n<=input.size-at);const auto* out=input.data+at;at+=n;return out;}
  uint64_t u64(){return word(raw(8));}
  void magic(const char (&expected)[9]){IO368(!memcmp(raw(8),expected,8));}
  void complete()const{IO368(at==input.size);}
};
} // namespace app368_io
