#pragma once
Rights join_rights(const Rights& a,const Rights& b,bool meet){
    check(a.size()==b.size(),"rights universe");
    Rights result(a.size());
    for(U i=0;i<a.size();++i)result[i]=meet?(a[i]&b[i]):(a[i]|b[i]);
    return result;
}
U size_of(const Rights& rights){
    check(rights[0],"inherited licenses");
    return id(std::count(rights.begin(),rights.end(),uint8_t(1))-1);
}
