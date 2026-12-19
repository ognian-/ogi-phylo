#!/usr/bin/env perl
# Offline only. Compare exact incidence and shape recipes with a checked
# historical receipt. Never pass historical support identities to discovery.
use strict;
use warnings;
use Digest::SHA qw(sha256 sha256_hex);
use JSON::PP qw(decode_json);
sub slurp {
    my ($path) = @_;
    open my $h, '<:raw', $path or die "$path: $!";
    local $/;
    return <$h>;
}
sub digest {
    my ($file) = @_;
    open my $h, '<:raw', $file or die "$file: $!";
    return Digest::SHA->new(256)->addfile($h)->hexdigest;
}
sub line { print join("\t",@_), "\n"; }
sub check { my ($ok, $item) = @_; die "$item\n" unless $ok; }
my ($ref_dir, @cases) = @ARGV;
die "usage: $0 REFERENCE DIRNAME=PATH...\n" unless @cases;
my ($obs,$ref);
my %block_id;
# The same site set has the same named-tip occurrence classes. The local
# ordinal of a block can differ. Use one collision-free dictionary per audit.
sub identify {
    my ($parts) = @_;
    my @out;
    for my $block (@$parts){
        my $signature=join ',',sort {$a<=>$b} @$block;
        push @out,($block_id{$signature} //= (1 + scalar keys %block_id));
    }
    return \@out;
}
sub recipe {
    my ($kind,$index,$ids,$xy) = @_;
    my (@terms,%owners);
    for(my $i=0;$i<@$xy;$i+=2) {
        my ($u,$v)=@$xy[$i,$i+1];
        if($kind eq 'm') {
            $u=$ids->[$u] // die "missing block";
            $owners{$u}=1;
        }
        check($u<65536 && $v<65536 && $index<=4294967295,"recipe exceeds key width");
        push @terms, $u*65536 + $v;
    }
    my $width=scalar(keys %owners);
    my $key=pack('aL<*',$kind,$index,sort {$a<=>$b} @terms);
    return ($key,$width);
}
sub read_proof {
    my ($dir) = @_;
    my $proof="$dir/proof.txt";
    open my $in,'<:raw',$proof or die "$proof: $!";
    my $head=<$in>;
    my %h=($head =~ /\b(\w+)=([^\s]+)/g);
    $obs //= $h{observations_sha256};
    $ref //= $h{reference_sha256};
    check($obs eq $h{observations_sha256} && $ref eq $h{reference_sha256}
        && $h{sites}==10299 && $h{leaves}==794 && $h{upper_bound}==9364, "foreign d3 receipt");
    my (@parts,@records);
    my $pin=Digest::SHA->new(256);
    while(<$in>){
        next unless index($_,'topology_certify_structural_site ')==0 || index($_,'topology_certify_hybrid ')==0;
        if(/^topology_certify_structural_site S block=(\d+) ordinal=(\d+) site=(\d+)/) {
            $pin->add($_);
            push @{$parts[$1]},$3;
        } elsif(/^topology_certify_hybrid S ordinal=\d+ kind=([mq]) index=(\d+) n=(\d+) d=(\d+) terms=([0-9,:]+)/){
            my ($kind,$index,$mass,$xy)=($1,$2,$3,$5);
            push @records,[$kind,$index,[split /[:,]/,$xy]] if $mass;
        } elsif(/ kind=[mq] /){die "unrecognized interaction in $proof"}
    }
    check(@parts==$h{structural_rows} && !grep(!defined($_),@parts),"partition size");
    my $sets=identify(\@parts);
    my (%m,%q,%wide);
    for my $row (@records){
        my ($kind,$index,$terms)=@$row;
        my ($key,$n)=recipe($kind,$index,$sets,$terms);
        if($kind eq 'm'){ $m{$key}=1; $wide{$key}=1 if $n>=8 }
        else { $q{$key}=1 }
    }
    my %multi=map { $sets->[$_] => 1 } grep { @{$parts[$_]}>1 } 0..$#parts;
    return { h=>\%h,blocks=>$sets,pin=>$pin->hexdigest,m=>\%m,q=>\%q,wide=>\%wide,multi=>\%multi };
}
sub overlap {
    my ($x,$y)=@_;
    return scalar grep { exists $y->{$_} } keys %$x;
}
my $target=read_proof($ref_dir);
sub bank {
    my ($file,$proof) = @_;
    my $raw=slurp($file);
    my $sha=substr($raw,-32,32,'');
    check($sha eq sha256($raw),"checkpoint digest");
    my ($format,$ob,$rf,@z)=unpack('a8H64H64x32Q<24',$raw);
    check(($format eq "L3DISC01" || $format eq "L3DISC02") && $ob eq $obs && $rf eq $ref,"foreign checkpoint");
    my ($pass,$np,$nl,$nc,$ni,$ns,$na)=@z[5,12..17];
    my $pos=296;
    my @ledger;
    my ($all_m,$all_q)=(0,0);
    for(my $i=0;$i<$np;++$i) {
        my ($kind,$ix,$n)=unpack('Q<3',substr($raw,$pos,24));
        $pos+=24;
        if($kind==3 || $kind==4) {
           if($kind==3){++$all_m}else{++$all_q}
           my @xy=unpack('Q<*',substr($raw,$pos,16*$n));
           my $tag=$kind==3?'m':'q';
           my ($key)=recipe($tag,$ix,$proof->{blocks},\@xy);
           $ledger[$i]=$key if exists $target->{$tag}{$key};
        }
        $pos+=16*$n;
    }
    check($pos==296+24*$np+16*$nl,"primitive count");
    $pos+=16*($nc+$ni);
    my %positive;
    for(my $i=0;$i<$ns;++$i) {
        my ($id,$n,$d)=unpack('Q<3',substr($raw,$pos,24));
        check($id<$np+$nc && $n && $d,"state payment");
        $positive{$id}=1;
        $pos+=24;
    }
    my $tail=$na+16*$z[18]+8*$z[19]*$z[1]+4*$z[21]*($z[22]?$z[2]:$z[1])+$z[23]+($format eq 'L3DISC02'?40:0);
    check(length($raw)==$pos+$tail && (!$na || $na==$np+$nc),"state layout");
    my $mask=substr($raw,$pos,$na);
    my $active=$na?unpack('%32C*',$mask):$np+$nc;
    my (%rows,%kept,%pay);
    for(my $i=0;$i<@ledger;++$i) {
        my $k=$ledger[$i] // next;
        $rows{$k}=1;
        $kept{$k}=1 if !$na || ord(substr($mask,$i,1));
        $pay{$k}=1 if $positive{$i};
    }
    my @overlap;
    for my $x(qw(m q)){
        push @overlap,map { overlap($target->{$x},$_) } (\%rows,\%kept,\%pay);
    }
    return ($pass,$np+$nc,$active,$ns,$all_m,$all_q,@overlap);
}
line(qw(trial lower blocks intrinsic structural multi common_multi m wide_m q ref_m ref_q pass rows active positive incidence shapes ref_m_catalog ref_m_active ref_m_paid ref_q_catalog ref_q_active ref_q_paid partition_sha256 proof_sha256));
for my $pair ('reference='.$ref_dir,@cases){
    my ($id,$dir)=split /=/,$pair,2;
    my $p=$id eq 'reference'?$target:read_proof($dir);
    my $h=$p->{h};
    my $json=decode_json(slurp($id eq 'reference'?"$dir/../verify/checked.json":"$dir/RESULT.json"));
    my $hash=digest("$dir/proof.txt");
    check($json->{verified} && $hash eq $json->{proof_sha256} && $json->{lower_bound}==$h->{lower_bound}
          && $json->{source_sha256} eq digest("$dir/source.pb") && $json->{observations_sha256} eq $obs
          && $json->{reference_sha256} eq $ref,"invalid result $id");
    check($id ne 'reference' || $hash eq 'a6806af0d490105f255631e96572cd88b2559cd778442d4fce6d00e6d8a9b526',
          "wrong historical comparison");
    my @status=bank("$dir/discovery.bin",$p);
    line($id,@$h{qw(lower_bound structural_rows structural_intrinsic structural_lower)},scalar(keys %{$p->{multi}}),overlap($p->{multi},$target->{multi}),
      scalar(keys %{$p->{m}}),scalar(keys %{$p->{wide}}),scalar(keys %{$p->{q}}),overlap($p->{m},$target->{m}),overlap($p->{q},$target->{q}),@status,$p->{pin},$hash);
}
