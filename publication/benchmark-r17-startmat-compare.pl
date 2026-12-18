#!/usr/bin/env perl
# Check entire endpoint dictionaries. The private seed sets alone cannot
# distinguish independently converging endpoints from a common novelty.
use strict;
use warnings;
use Digest::SHA;
@ARGV==3 or die "usage: $0 R16_CENSUS OUT_ROOT NEW_DIR\n";
my ($prog,$base,$out)=@ARGV;
sub digest {open my $f,'<:raw',$_[0] or die "$_[0] $!";return Digest::SHA->new(256)->addfile($f)->hexdigest}
sub rows {open my $f,'<',$_[0] or die "$_[0] $!";scalar <$f>;return map {chomp; [split /\t/]} <$f>}
mkdir $out or die "$out $!";
open my $table,'>',"$out/endpoints.tsv" or die $!;
print $table join("\t",qw(panel method match view private_left private_right shared_cover)),"\n";
local $ENV{PATH}='/nonexistent';
for my $panel (qw(d4-3 late portfolio frontier donors)) {
    my $folder="$base/panels/$panel";
    my $method=$panel eq 'd4-3'?'k32':'repair';
    my (%paths,%endpoint);
    for my $r (rows("$folder/files.tsv")) {
        my ($i,$s,$u,$hash,$p)=@$r;
        die "files changed" unless $hash eq digest($p);
        $paths{$i}=$p;
    }
    for my $r (rows("$folder/trace.tsv")) {
        my ($m,$side,$mode,$step,$column)=@$r;
        next unless $method eq $m && $step<=3;
        $endpoint{($side==1?'A':'B').($mode eq 'literal'?'L':'N')}=$paths{$column};
    }
    for my $pair (qw(AL-BL AN-BN AL-AN BL-BN)) {
        my ($a,$b)=map {$endpoint{$_}} split /-/,$pair;
        my $file="$out/$panel-$pair";
        my $pid=fork(); die $! unless defined $pid;
        unless ($pid) {
            open STDOUT,'>',"$file.tsv" or die $!;
            open STDERR,'>',"$file.work" or die $!;
            exec $prog,2,$a,$b;
            die "$!";
        }
        waitpid($pid,0); die "$file census" if $?;
        my %r;
        for my $x (rows("$file.tsv")) { $r{$x->[0]}{$x->[1]}=$x }
        for my $view (qw(raw contracted)) {
            my ($p,$q)=@{$r{$view}}{1,2};
            die 'one-sided shared cover' unless $p->[4]==$q->[4];
            print $table join("\t",$panel,$method,$pair,$view,$p->[3],$q->[3],$p->[4]),"\n";
        }
    }
}
close $table or die $!;
