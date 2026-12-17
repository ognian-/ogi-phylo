#include "cursors_branch.cpp"
#include <cstdio>
// Recover all pair ranks over the supplied lower-dimensional ingredient pool.
extern "C" int ranks(const uint8_t* raw,const int* sites,int n,uint8_t* out){
 if(n<=0||n>100000)return -1;
 std::vector<Group> groups(n);
 for(int i=0;i<n;++i)if(!groups[i].init(raw,sites+i*(Max+1)))return -1;
 for(int i=0;i<n;++i){
   for(int j=0;j<i;++j){
     int r=fast_rank(groups[i],groups[j]);
     if(r<0||r>=255)return -1;
     out[size_t(i)*(i-1)/2+j]=uint8_t(r);
   }
   if((i%2048)==0){std::printf("%d/%d\n",i,n); std::fflush(stdout);}
 }
 return 0;
}
