#!/usr/bin/env perl
# Use the R17 complete named partitions and its zero-edge view unchanged.
use strict;
use warnings;
use Digest::SHA;
use Cwd qw(abs_path);
@ARGV==3 or die "usage: $0 ARCHIVE_ROOT OUT SCOUT\n";
my ($a,$h,$b)=@ARGV;
$a=abs_path($a); $h=abs_path($h);
$b=~/^scout[12]$/ or die 'scout';
my $out="$h/$b-census";
my $private="$a/larch3-r17.beSc2vA4/founder/tools/incidence/private";
sub sha {open my $f,'<:raw',$_[0] or die "$_[0] $!";return Digest::SHA->new(256)->addfile($f)->hexdigest}
sha($private) eq '8b0a13425cd49ca0ba2b5bddfd93163598bdb6a5f3233eb28a3d27287bd87803' or die 'wrong census';
my (%r,@paths,@counts);
for my $name ('leader',$b) {
    for my $mode (qw(literal normalized)) {
        my $d="$h/$name-$mode";
        open my $f,'<',"$d-replay/checked.tsv" or die $!;
        while (<$f>) {
            chomp; my ($event,$p,$total,$ua,$hash,undef,undef,$top)=split /\t/;
            next unless $event=~/^event-([0-5])$/;
            my $i=$1;
            my $file="$d/run/$p";
            die "altered witness $file" if sha($file) ne $hash;
            $r{"$name-$mode-$i"}=[$file,$total,$ua,$hash,$top];
        }
    }
    die 'intake mismatch' unless $r{"$name-literal-0"}[3] eq $r{"$name-normalized-0"}[3]
        && $r{"$name-literal-1"}[3] eq $r{"$name-normalized-1"}[3]
        && $r{"$name-literal-0"}[4] eq $r{"$name-normalized-1"}[4];
}
mkdir $out or die "$out $!";
open my $files,'>',"$out/files.tsv" or die $!;
my @order=("leader-literal-0","$b-literal-0","leader-normalized-1","$b-normalized-1");
for my $name ('leader',$b){for my $mode(qw(literal normalized)){push @order,map {"$name-$mode-$_"} 2..5}}
for my $key (@order) {
    my $k=$r{$key} or die "missing $key";
    print $files join("\t",scalar @paths,$key,@$k),"\n";
    push @paths,$k->[0];push @counts,"$k->[1]\t$k->[2]";
}
close $files or die $!;
my $pid=fork(); die $! unless defined $pid;
unless ($pid) {
    open STDOUT,'>',"$out/rows.tsv" or die $!;
    open STDERR,'>',"$out/work" or die $!;
    local $ENV{PATH}='/nonexistent';
    exec $private,2,@paths;
    die $!;
}
waitpid($pid,0);die 'census failed' if $?;
open my $w,'<',"$out/work" or die $!;
for my $i (1..@paths) {
    my $row=<$w>; chomp $row;
    die 'profile mismatch' unless $row eq "$i\t$counts[$i-1]";
}
my $work=<$w>; die 'missing charge' unless $work=~/^work=\d+$/;
print $work;
