#!/usr/bin/env perl
# Freeze the forecast at the second repair. Labels from later checkpoints
# enter only after the stable, still-private set has been determined.
use strict;
use warnings;
use List::Util qw(min);
use JSON::PP qw(decode_json);
@ARGV==2 or die "usage: $0 OUT_ROOT NEW_DIR\n";
my ($base,$out)=@ARGV;
mkdir $out or die "$out $!";
sub read_rows {open my $f,'<',$_[0] or die "$_[0] $!"; scalar <$f>; return map { chomp; [split /\t/] } <$f>}
sub data {open my $f,'<',$_[0] or die $!; local $/; return scalar <$f>}
sub tab {my $f=shift;print $f join("\t",@_),"\n" or die $!}
sub table {my $name=shift;open my $f,'>',"$out/$name.tsv" or die $!;tab($f,@_);return $f}
my $counts=table('reuse',qw(panel view owner private shared_cover stable_after_assignment early_persistent early_shared
    seen_opposite_literal_2 seen_opposite_normalized_2 seen_opposite_literal_3 seen_opposite_normalized_3
    seen_opposite_both_3 new_opposite_3 retained_owner_both_3 retained_owner_both_final));
my $ranking=table('forecast',qw(panel method view persistent_A persistent_B prediction A_literal A_normalized B_literal B_normalized
    gain_B_over_better_A gain_A_over_better_B strict_result));
my $events=table('rules',qw(panel method view owner cover rule names arity shared_cover assignment_stable early_persistent
    own_literal own_normalized opposite_literal opposite_normalized));
my $switch=table('switches',qw(panel method view owner cover rule names arity shared_cover assignment_stable early_persistent
    own_literal own_normalized opposite_literal opposite_normalized));
my $cross=table('cross',qw(panel method view owner kept_L kept_N kept_both reused_L reused_N reused_both));
my $k32=table('k32',qw(label mode initial first second final total_work accepted literal_sha256));
for my $panel (qw(d4-0 d4-1 d4-2 d4-3 late frontier portfolio donors)) {
    my $d="$base/panels/$panel";
    my $d4=$panel=~/^d4-/;
    my @methods=$d4 ? qw(repair k32) : qw(repair);
    my (@modes,%slot,%total,%end,%count,%score); @modes=qw(literal normalized);
    for my $r (read_rows("$d/trace.tsv")) {
        my ($method,$owner,$mode,$step,$column,$value,$work,$choice)=@$r;
        my $key="$method-$owner-$mode";
        $slot{$key}[$step]=$column; $total{$key}[$step]=$value;
        $end{$key}=$step;
    }
    # For converged K32 menus the last checked incumbent remains the
    # endpoint. No extra producer or work is imputed to a flat call.
    if ($d4) {
        for my $i (1,2) { for my $mode (@modes) {
            my $key="k32-$i-$mode";
            for my $s ($end{$key}+1..3) {
                $slot{$key}[$s]=$slot{$key}[$end{$key}]; $total{$key}[$s]=$total{$key}[$end{$key}];
            }
        }}
    }
    for my $r (read_rows("$d/ownership.tsv")) {
        my ($view,$owner,$cover,$rule,$names,$arity,$shared,$mask)=@$r;
        my $other=3-$owner;
        my $bits=sub {
            my ($method,$i,$mode)=@_;
            return join('',map {substr($mask,$_,1)} @{$slot{"$method-$i-$mode"}});
        };
        my ($l,$n,$x,$y)=map { my $i=$_; map { $bits->('repair',$i,$_) } @modes } ($owner,$other);
        die 'owner mismatch' unless $l=~/^1/ && $x=~/^0/ && !grep {length($_)!=5} ($l,$n,$x,$y);
        my $fixed=($n=~/^1/ && $y=~/^0/)?1:0;
        my $retained=($l=~/^111/ && $n=~/^111/ && $x=~/^000/ && $y=~/^000/)?1:0;
        my $flags=$count{$view}{$owner}//=[(0)x13];
        my @v=(1,$shared,$fixed,$retained,$retained*$shared,
               substr($x,2,1),substr($y,2,1),substr($x,3,1),substr($y,3,1),
               substr($x,3,1)*substr($y,3,1),$retained*(substr($x,3,1)||substr($y,3,1)),
               substr($l,3,1)*substr($n,3,1),substr($l,4,1)*substr($n,4,1));
        $flags->[$_]+=$v[$_] for 0..$#v;
        for my $method (@methods) {
            my @k=map {my $i=$_; map { $bits->($method,$i,$_) } @modes} ($owner,$other);
            my @row=($panel,$method,$view,$owner,$cover,$rule,$names,$arity,$shared,$fixed,$retained,@k);
            tab($events,@row);
            tab($switch,@row) if $k[0]=~/0/ || $k[1]=~/0/ || $k[2]=~/1/ || $k[3]=~/1/;
            my ($a,$b,$c,$d)=map {substr($_,3,1)} @k;
            my @vals=($a,$b,$a*$b,$c,$d,$c*$d);
            $score{$method}{$view}{$owner}[$_]+=$vals[$_] for 0..$#vals;
        }
    }
    for my $view (qw(raw contracted)) {
        for my $i (1,2) {tab($counts,$panel,$view,$i,@{$count{$view}{$i}})}
        my ($u,$v)=map { $count{$view}{$_}[3] } (1,2);
        my $p=$u>$v?'A':$u<$v?'B':'abstain';
        for my $m (@methods) {
            for my $i (1,2) { tab($cross,$panel,$m,$view,$i,@{$score{$m}{$view}{$i}}) }
            my ($a,$b,$c,$d)=map {my $i=$_; map {$total{"$m-$i-$_"}[3]} @modes} (1,2);
            my ($A,$B)=(min($a,$b),min($c,$d));
            my $result=$p eq 'abstain'?'abstain':$A==$B?'tie':(($A<$B)==($p eq 'A'))?'win':'loss';
            my $quality=$d4 && $m eq 'repair' ? 'indexed-censored' : $result;
            tab($ranking,$panel,$m,$view,$u,$v,$p,$a,$b,$c,$d,$A-$B,$B-$A,$quality);
        }
    }
}
for my $label ('leader',map {"donor-00000$_"} 0..3) {
    for my $mode (qw(literal normalized)) {
        my $run="$base/k32-$label-$mode/run";
        my $j=decode_json(data("$run/RESULT.json"));
        my @scores=map {$_->{checked}} @{$j->{passes}};
        tab($k32,$label,$mode,$j->{opening_total},$scores[0],$scores[1]//'-',$j->{upper_bound},
            $j->{tbr_work},scalar(grep {$_->{admitted}} @{$j->{passes}}),$j->{best_checked}{literal_sha256});
    }
}
