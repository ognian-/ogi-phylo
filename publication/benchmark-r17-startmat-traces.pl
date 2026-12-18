#!/usr/bin/env perl
# One panel consists of two tied starts, their reassigned forms, and all
# observed continuations. Repeated files share a census column. Every
# lookup uses the recorded parent and the literal bytes.
use strict;
use warnings;
use JSON::PP qw(decode_json);
use Digest::SHA;
use File::Basename qw(basename);
use Cwd qw(abs_path);
@ARGV>=2 or die "usage: $0 ARCHIVE_ROOT OUT_ROOT [panels...]\n";
my ($A,$H,@panels)=@ARGV;
$A=abs_path($A); $H=abs_path($H);
@panels=qw(d4-0 d4-1 d4-2 d4-3 late frontier portfolio donors) unless @panels;
my $R="$A/larch3-r16.ukqoVen2/founder";
my $original="$A/universal-spr-grammar.Y6PJCZcr/runs/d4/initial-cold/witness.pb";
sub data { open my $f,'<',$_[0] or die "$_[0] $!";local $/;return scalar <$f> }
sub hashfile {open my $f,'<:raw',$_[0] or die "$_[0] $!";return Digest::SHA->new(256)->addfile($f)->hexdigest}
sub line {my $f=shift;print $f join("\t",@_),"\n" or die $!}
sub match {my ($a,$b,$msg)=@_;die "$msg: $a vs $b\n" unless defined($a)&&defined($b)&&"$a" eq "$b"}
my $oo="$H/panels";
mkdir $oo unless -d $oo;
local $ENV{PATH}='/nonexistent';
for my $panel (@panels) {
    my $d4=$panel=~/^d4-([0-3])$/;
    my @label=$d4 ? ('leader',"donor-00000$1") : $panel eq 'late' ? ('ascending','wide') : ('1','2');
    my $out="$oo/$panel";
    mkdir $out or die "$out $!";
    my (%id,@paths,@sha,@score,@ua,@rows,%profile);
    my $intern=sub {
        my ($p,$s,$u,$ref)=@_;
        my $h=hashfile($p);
        if ($ref) {
            match($ref->[4],$h,"R16 start $p");
            match($ref->[2],$s,"R16 total $p");
            match($ref->[3],$u,"R16 UA $p");
        }
        if (!exists $id{$h}) {
            $id{$h}=scalar @paths;
            push @paths,$p; push @sha,$h; push @score,$s; push @ua,$u;
        }
        my $k=$id{$h};
        match($s,$score[$k],'duplicate total');
        match($u,$ua[$k],'duplicate UA');
        return $k;
    };
    # Reserve both raw parent columns before any descendant. Do not let
    # a successful early intervention become the second parent.
    for my $slot (@label) {
        my $base=$d4 ? "$H/d4-$slot-literal" : "$R/$panel-$slot-literal";
        my $x=decode_json(data("$base/run/RESULT.json"))->{founders}{events}[0];
        $intern->("$base/run/source.pb",$x->{total},$x->{actual_UA});
    }
    my %start;
    for my $mode (qw(literal normalized)) {
        for my $i (0,1) {
            my $slot=$i+1;
            my $run=$d4 ? "$H/d4-$label[$i]-$mode" : "$R/$panel-$label[$i]-$mode";
            my $dir="$run/run";
            my $j=decode_json(data("$dir/RESULT.json"));
            my $e=$j->{founders}{events};
            my %prior;
            unless ($d4) {
                for (split /\n/,data("$run-replay/checked.tsv")) {
                    my @r=split /\t/;
                    $prior{$r[1]}=\@r;
                }
            }
            match($j->{trajectory}{arm},'single','arm');
            match($j->{trajectory}{literal_start}?1:0,$mode eq 'literal'?1:0,'restart');
            match(scalar @$e,6,'one full round');
            my $record=sub {
                my ($path,$total,$u)=@_;
                die "unverified R16 literal $path" unless $d4 || exists $prior{$path};
                return $intern->("$dir/$path",$total,$u,$prior{$path});
            };
            my $seed=$mode eq 'literal'?0:1;
            my $first=$e->[$seed];
            my $col=$record->($first->{path},$first->{total},$first->{actual_UA});
            match($col,$i,'seed column') unless $seed;
            $start{$mode}{$slot}=$col;
            push @rows,['repair',$slot,$mode,0,$col,$score[$col],$e->[1]{work_at},'start'];
            my $parent=$seed;
            for my $step (1..4) {
                my $x=$e->[$step+1];
                match($x->{parents}[0],$parent,'repair parent');
                if ($x->{verified}) {
                    $col=$record->($x->{path},$x->{total},$x->{actual_UA});
                    $parent=$x->{id};
                } elsif (!($d4 && $x->{kind} eq 'indexed' && $x->{stop} eq 'repair_work_cap')) {
                    match($x->{stop},'completed_declared_menu','unexpected censored repair')
                }
                match($x->{best_at},$score[$col],'best');
                push @rows,['repair',$slot,$mode,$step,$col,$score[$col],$x->{work_at},$x->{kind}.'-'.$x->{stop}];
            }
            match($j->{upper_bound},$score[$col],'repair endpoint');
        }
    }
    if ($d4) {
        for my $mode (qw(literal normalized)) {
            for my $i (0,1) {
                my $dir="$H/k32-$label[$i]-$mode/run";
                my $j=decode_json(data("$dir/RESULT.json"));
                my $col=$start{$mode}{$i+1};
                match(hashfile("$dir/source.pb"),$sha[$col],'K32 seed');
                match($j->{stop},'complete','K32 status');
                push @rows,['k32',$i+1,$mode,0,$col,$score[$col],0,'start'];
                my ($work,$step)=(0,0);
                for my $x (@{$j->{passes}}) {
                    $work+=$x->{work}; ++$step;
                    match($x->{literal},$score[$col],'K32 opening');
                    die 'partial K32' unless $x->{exact};
                    if ($x->{admitted}) {
                        $col=$intern->("$dir/offer-$step.pb",$x->{checked},0);
                    }
                    match($score[$col],$x->{checked},'K32 step');
                    push @rows,['k32',$i+1,$mode,$step,$col,$score[$col],$work,$x->{admitted}?'gain':'flat'];
                }
                match($j->{upper_bound},$score[$col],'K32 endpoint');
                match($j->{tbr_work},$work,'K32 charge');
                my $winner=$intern->("$dir/witness.pb",$j->{upper_bound},$j->{actual_UA});
                $profile{$winner}=$j->{best_checked}{literal_sha256};
            }
        }
        open my $check,'-|',"$H/tools/checker/check",$original,@paths or die $!;
        open my $o,'>',"$out/checked.tsv" or die $!;
        my @top;
        while (<$check>) {
            print $o $_; chomp;
            my ($k,$s,$u,$w,$obs,$ref,$lit,$topo)=split /\t/;
            match($s,$score[$k],'R12 score'); match($u,$ua[$k],'R12 UA');
            match($obs,'39859f36729feaf0015ecd3ae6c4f5e3c761123ca66c61876fffc5a629cca1e5','R12 observations');
            match($ref,'8a49321f02d50d6cf184a79fe297595ce6911a50a5e57291b785a47bc621c2d4','R12 reference');
            match($lit,$profile{$k},'K32 winner') if exists $profile{$k};
            push @top,$topo;
        }
        close $check or die "R12 $!";
        close $o or die $!;
        match(scalar @top,scalar @paths,'R12 checks');
        for my $i (1,2) {match($top[$start{literal}{$i}],$top[$start{normalized}{$i}],'reassignment')}
        die 'same tree' if $top[0] eq $top[1];
    }
    open my $files,'>',"$out/files.tsv" or die $!;
    line($files,qw(column score ua digest path));
    for my $k (0..$#paths) {line($files,$k,$score[$k],$ua[$k],$sha[$k],$paths[$k])}
    close $files or die $!;
    open my $trace,'>',"$out/trace.tsv" or die $!;
    line($trace,qw(method owner mode step column total work choice));
    for (@rows) {line($trace,@$_)}
    close $trace or die $!;
    my $pid=fork();
    die "fork $!" unless defined $pid;
    unless ($pid) {
        open STDOUT,'>',"$out/ownership.tsv" or die $!;
        open STDERR,'>',"$out/work" or die $!;
        exec "$H/tools/incidence/private",2,@paths;
        die "exec $!";
    }
    waitpid($pid,0); die "census $panel $?" if $?;
    my @measured=split /\n/,data("$out/work");
    my $cost=pop @measured;
    match(scalar @measured,scalar @paths,'profile count');
    for (@measured) {my ($k,$s,$u)=split /\t/;match($s,$score[$k-1],'census score');match($u,$ua[$k-1],'census UA')}
    print "$panel ",scalar @paths," checked literals $cost\n";
}
