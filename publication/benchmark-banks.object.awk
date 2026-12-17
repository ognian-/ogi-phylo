# Input is the validated native JSON report. Find an object-valued member
# at the top level, even when further diagnostics follow it.
{
    for(i=1;i<=length;i++) {
        ch=substr($0,i,1)
        if(quoted) {
            if(escape)escape=0
            else if(ch=="\\")escape=1
            else if(ch=="\"") {
                quoted=0
                if(depth==1) key=substr($0,start+1,i-start-1)
            }
        } else if(ch=="\"") {quoted=1; start=i}
        else if(ch=="{" || ch=="[") {
            if(depth==1 && key==name && ch=="{")pos=i
            depth++
        } else if(ch=="}" || ch=="]") {
            depth--
            if(pos && depth==1) {print substr($0,pos,i-pos+1); found++; pos=0}
        } else if(ch=="," && depth==1) key=""
    }
}
END {if (found!=1 || depth || quoted)exit 1}
