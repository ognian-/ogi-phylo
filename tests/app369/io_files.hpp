#pragma once
// Reuse the completed C336 bounded host-file fixture, not a producer codec.
#include "../app368/io_files.hpp"
namespace app369_io {
using app368_io::bytes;
using app368_io::word;
using app368_io::put_word;
using app368_io::path;
using app368_io::exists;
using app368_io::erase;
using app368_io::copy;
using app368_io::same_file;
using app368_io::file_bound;
[[noreturn]] inline void fail(const char* condition,int line){
  fprintf(stderr,"App369 IO:%d %s\n",line,condition);abort();
}
#define IO369(x) do{if(!(x))::app369_io::fail(#x,__LINE__);}while(false)
inline uint64_t plus(uint64_t a,uint64_t b){IO369(b<=~uint64_t{}-a);return a+b;}
inline uint64_t product(uint64_t a,uint64_t b){IO369(!a||b<=~uint64_t{}/a);return a*b;}
} // namespace app369_io
