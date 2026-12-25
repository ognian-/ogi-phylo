// A bitmap row holds one mixed radix block. Bit k and its reversed
// position are set exactly when a previously built child k is nonempty.
// A parent i can use low digits l only with i-low minus l, without borrow.
// Higher digits follow the ordinary submultiset recursion. Count unordered
// splits by numeric index and halve the coefficient for identical halves.
struct Sparse {
  const std::vector<Color>& colors;
  int width=1,keys=0;
  U possible[64]{},ways[64][64]{};
  std::vector<U> front,back;
  U scans=0;
  explicit Sparse(const Junction& j):colors(j.colors) {
    for (auto c:colors) {
      if (width*(c.total+1)>64) break;
      width*=c.total+1;
      ++keys;
    }
    front.resize(j.dp.size()/width);
    back.resize(front.size());
    for (int i=0;i<width;++i) for (int k=0;k<=i;++k) {
      U choose=1;
      for (int r=0;r<keys;++r) {
        auto [m,n,s]=colors[r];
        choose*=j.choose[i/s%(n+1)][k/s%(n+1)];
      }
      if (choose) {
        possible[i]|=U(1)<<k;
        ways[i][k]=choose;
      }
    }
  }
  void mark(int i) {
    front[i/width]|=U(1)<<(i%width);
    back[i/width]|=U(1)<<(63-i%width);
  }
  template<class F>
  void each(const Junction& j,int i,const std::array<int,30>& active,
            int kinds,const std::array<int,30>& digits,F combine) {
    int high=i/width,low=i%width;
    auto visit=[&](auto&& self,int pos,int left,U weight)->void {
      if (left*2>i) return;
      if (pos>=0 && active[pos]>=keys) {
        int r=active[pos],n=digits[r];
        for (int k=0;k<=n;++k)
          self(self,pos-1,left+k*colors[r].step,weight*j.choose[n][k]);
        return;
      }
      int row=left/width;
      ++scans;
      U both=possible[low]&front[row]&(back[high-row]>>(63-low));
      while (both) {
        int k=__builtin_ctzll(both);
        int a=left+k;
        if (2*a>i) break;
        U copies=weight*ways[low][k];
        if (a*2==i) {
          check(copies%2==0);
          copies/=2;
        }
        combine(a,copies);
        both&=both-1;
      }
    };
    visit(visit,kinds-1,0,1);
  }
};
