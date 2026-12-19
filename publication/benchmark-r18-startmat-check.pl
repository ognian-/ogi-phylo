#!/usr/bin/env perl
# Reopen every scored input, saved SPR worker and controlled founder event
# against the original observations, outside the measured optimizer.
use strict;
use warnings;
use Cwd qw(abs_path getcwd);
use File::Basename qw(basename dirname);
use JSON::PP qw(decode_json);
use Digest::SHA;
@ARGV==2 or die "usage: $0 ARCHIVE_ROOT TRIAL\n";
my ($a,$d)=map {abs_path($_)} @ARGV;
my ($name,$h,$run,$out)=(basename($d),dirname($d),"$d/run","$d-replay");
my $checker="$a/larch3-r14.Gf6cTdtK/founder/checker/check";
my $origin="$a/larch3-r12.SDetaCcP/startmat/founders/source.pb";
sub sha {open my $f,'<:raw',$_[0] or die "$_[0] $!";return Digest::SHA->new(256)->addfile($f)->hexdigest}
sub data {open my $f,'<',$_[0] or die "$_[0] $!";local $/;return scalar <$f>}
sub same {my ($x,$y,$msg)=@_; die "$msg: ".($x//'?')." vs ".($y//'?')."\n" unless defined($x)&&defined($y)&&$x eq $y}
sub verify {my $cwd=getcwd; chdir $_[0] or die $!; system('sha256sum','--quiet','-c','SHA256SUMS')==0 or die "manifest $_[0]"; chdir $cwd or die $!}
sub tab {join("\t",map {defined($_)?$_:'-'} @_)."\n"}
verify($d);
system('sha256sum','--quiet','-c',"$d/inputs.sha256")==0 or die 'inputs';
same(sha($checker),'02d5bf285eb428e5fcfcda17c53683ef8cd5263d9f6ebc9624d8eb168abe1b16','checker');
same(sha($origin),'8db65f73d985df23216ea2e74b5cc65a8cf65d1028fe70d23c173bda4f919620','observations');
same(sha("$run/source.pb"),'05438077ee88b8ae4f1e39198465c65f7cef5cc79e8f65a6b1005565aab6f5e3','leader');
my $j=decode_json(data("$run/RESULT.json"));
my ($s,$t,$events,$f)=($j->{settings},$j->{trajectory},$j->{founders}{events},$j->{family});
same($j->{observations_sha256},'d3546abc251dcf8e9619a4111544120e9f74f8efce585a6fdcdff8e9af30c65b','names');
same($j->{reference_sha256},'cda82fbabbb49c02998325494f1f32c8a004ef3d3a99d277389fafdcca5ab7cc','reference');
same($s->{seed},799403361,'seed');
same($s->{tbr_passes},0,'TBR');
same($j->{founders}{round_limit},1,'rounds');
same($j->{readback},'semantic','readback');
same($j->{opening_total},59466,'start') if defined $j->{opening_total};
die 'audit exceeded' unless $t->{audit_work}<=2400000000;
my @paths=(['start','source.pb',59466,2]);
my ($spent,$best,$partial)=(0,59466,0);
for my $i (0..$#$events) {
    my $x=$events->[$i];
    same($x->{id},$i,'event');
    die "forward parent $i" if grep {$_>=$i || !$events->[$_]{verified}} @{$x->{parents}};
    $spent+=$x->{work}+$x->{selection_work}+$x->{publication_work};
    same($x->{work_at},$spent,"work $i");
    if ($x->{verified}) {
        die 'unexpected path' unless $x->{path}=~m{^(?:search/)?[A-Za-z0-9_-]+\.pb$};
        push @paths,["e$i",$x->{path},$x->{total},$x->{actual_UA}];
        $best=$x->{total} if $x->{total}<$best;
    } elsif ($x->{stop} ne 'completed_declared_menu') { ++$partial }
    same($x->{best_at},$best,"best $i");
}
same($spent,$t->{work},'founder charges');
same($best,$j->{upper_bound},'winner');
my (@workers,@extra);
if ($name eq 'long' || $name eq 'short') {
    same($t->{arm},'single','mode');
    same($t->{work_limit},12000000000,'limit');
    same($s->{leader_seconds},$name eq 'long'?336:165,'lease');
    same($s->{leader_pulses},16,'pulse cap');
    same($s->{scout_waves},2,'waves');
    same($s->{threads},2,'threads');
    same($s->{memory_mib},16384,'memory');
    same($s->{seconds},640,'wall');
    same($s->{spr_seconds},340,'SPR budget');
    die 'settings' if $s->{refine} || $s->{donors} || !$j->{leader}{saved} || $spent>9600000000;
    my $L=$j->{leader};
    push @paths,['spr','search/spr-leader.pb',$L->{total},$L->{actual_UA}];
    my $count=0;
    for (split /\n/,data("$run/search/LEDGER.jsonl")) {
        my $x=decode_json($_);
        if ($x->{event} eq 'spr-worker') {
            push @workers,$x;
            die 'unchecked worker' if !$x->{checked} && !$x->{censored};
        } elsif ($x->{event} eq 'spr-donor') {
            my $p=basename($x->{path});
            die 'donor path' unless $p=~/^spr-donor-\d+\.pb$/;
            push @paths,['spr-'.++$count,"search/$p",$x->{TOTAL},$x->{actual_UA}];
        }
    }
    die 'missing leader' unless @workers && $workers[0]{leader};
    same($workers[0]{width},2,'protected width');
    same($workers[0]{seed},2718,'leader seed');
    same($workers[0]{TOTAL},$L->{total},'leader score');
    same($workers[0]{full_passes},$L->{full_passes},'leader passes');
    same($workers[0]{drift_completed},$L->{drift},'leader pulses');
    same($events->[0]{total},$j->{plateau_total},'handoff');
} elsif ($name=~/^scout([12])-r(\d+)$/) {
    my ($scout,$rank)=("scout$1",$2);
    same($t->{arm},'horizon','mode');
    same($t->{work_limit},28000000000,'limit');
    same($s->{threads},1,'threads');
    same($s->{seconds},1800,'seconds');
    same($s->{memory_mib},8192,'memory');
    same($s->{donors},1,'one replacement source');
    die 'settings' unless $s->{refine} && $t->{literal_start} && !$j->{plateau_ran};
    same(sha("$run/input-0.pb"),sha("$h/$scout-literal/run/source.pb"),'donor');
    same($f->{selection},'replace_rule','selection');
    same($f->{replacement}{rank},$rank,'rank');
    same($f->{horizon},3,'horizon');
    same($f->{direct_start},0,'direct start');
    same($f->{direct_work}+$f->{work},$spent,'leases');
    die 'budget' if $f->{work}>16000000000 || $f->{direct_work}>9600000000;
    verify("$h/leader-literal");
    verify("$h/leader-literal-replay");
    my $base="$h/leader-literal/run";
    my $direct=decode_json(data("$base/RESULT.json"))->{founders}{events};
    for my $i (0..5) {
        my ($u,$v)=($events->[$i],$direct->[$i]);
        same($u->{$_},$v->{$_},"direct $i $_") for qw(kind total actual_UA stop work_at);
        same(sha("$run/$u->{path}"),sha("$base/$v->{path}"),"direct bytes $i");
    }
    same($events->[5]{work_at},$f->{direct_work},'direct endpoint');
    same($events->[4]{total},$f->{direct_total},'direct horizon');
    same($events->[6]{kind},'donor','side source');
    same($events->[6]{selection_work},$f->{screen_work},'screen');
    if ($f->{nominee}) {
        my $x=$events->[$f->{nominee}];
        same($x->{kind},'replacement','intervention');
        same(join(',',@{$x->{parents}}),'0,6','intervention parents');
    }
    my $last=$#$events;
    for my $key (qw(normalized literal)) {
        my $b=$f->{$key}; next unless $b->{first};
        my $first=$b->{first};
        my $calls=$last-$first+1;
        die "path $key" unless $calls>0 && $b->{work}<=$f->{lease};
        same($b->{work},$events->[$last]{work_at}-$events->[$first-1]{work_at},"$key ledger");
        same($b->{total},$events->[$b->{end}]{total},"$key endpoint");
        same($b->{start},$key eq 'literal'?$f->{nominee}:$f->{assignment},"$key origin");
        if ($b->{complete}) {same($calls,3,"$key calls");same($b->{calls},3,"$key verified calls")}
        $last=$first-1;
    }
} else { die 'trial name' }
push @paths,['winner','witness.pb',$best,$j->{actual_UA}];
my $dest="$out.tmp.$$";
mkdir $dest or die $!;
die "existing $out" if -e $out;
my $n=0;
{
    local $ENV{PATH}='/nonexistent';
    open my $verify,'-|',$checker,$origin,map {"$run/$_->[1]"} @paths or die $!;
    open my $log,'>',"$dest/checked.tsv" or die $!;
    while (<$verify>) {
        chomp;
        my ($id,$total,$ua,$cost,$obs,$ref,$lit,$topo)=split /\t/;
        same($id,$n,'profile index');
        my ($key,$file,$score,$actual)=@{$paths[$n++]};
        same($total,$score,"total $key"); same($ua,$actual,"UA $key");
        same($obs,$j->{observations_sha256},'observations');
        same($ref,$j->{reference_sha256},'reference');
        same($lit,$j->{best_checked}{literal_sha256},'winner semantics') if $key eq 'winner';
        print $log tab($key,$file,$total,$ua,sha("$run/$file"),$cost,$lit,$topo);
    }
    close $log or die $!;
    close $verify or die "checker $!";
}
same($n,scalar @paths,'profile count');
open my $w,'>',"$dest/workers.tsv" or die $!;
my @fields=qw(leader slot seed input_generation width requested_width width_retries pulse_limit input_total TOTAL actual_UA checked capped censored lease_ns scan_ns wall_ns full_passes drift_started drift_completed neutral_escapes neutral_commits pairs_considered strict_gains);
print $w tab('run',@fields);
for my $x (@workers) { print $w tab($name,@$x{@fields}) }
close $w or die $!;
my ($wall,$user,$sys)=split /\s+/,data("$d/time");
open my $g,'>',"$dest/summary.tsv" or die $!;
my $header=tab(qw(run winner ua stop partial intake_work trajectory_work audit_work audited wall_s cpu_s replayed));
my $row=tab($name,$best,$j->{actual_UA},$j->{stop},$partial,$j->{profile_work},$spent,$t->{audit_work},$t->{audited},$wall,sprintf('%.3f',$user+$sys),$n);
print $g $header,$row; close $g or die $!;
open my $m,'>',"$dest/SHA256SUMS" or die $!;
for my $file (qw(checked.tsv summary.tsv workers.tsv),"$d/SHA256SUMS",$checker,$origin) {
    print $m sha(substr($file,0,1) eq '/'?$file:"$dest/$file"),"  $file\n";
}
close $m or die $!;
rename $dest,$out or die "$out $!";
print $header,$row;
