#!/bin/sh
# zonal-wire.sh - the Ethernet backbone ZonalBackbone (192.168.30.0/24) between the three zones, which
# run in the PRTE vECU container, and the Vehicle Computer, which runs in the PARA vECU container.
#
#   sh tools/zonal-wire.sh zones    PRTE vECU container: the bridge prtebr0 with the taps tap0
#                                   (WestZone), tap1 (EastZone) and tap2 (SouthZone), a VXLAN link to
#                                   the PARA vECU container on the bridge, and tcpdump on the bridge
#                                   into /tmp/zonal.pcap
#   sh tools/zonal-wire.sh hpc      PARA vECU container: the VXLAN link vx0 to the PRTE vECU container
#                                   with the Vehicle Computer's address 192.168.30.1/24, SOME/IP
#                                   Service Discovery (224.244.224.245) routed through it
#   sh tools/zonal-wire.sh report   PRTE vECU container: stops tcpdump and counts the SOME/IP messages
#                                   of the capture per service instance: Service Discovery offers,
#                                   subscriptions and their answers, Status events, method calls
#   sh tools/zonal-wire.sh down     either container: removes the VXLAN link
#
# The two containers of this project share one workspace volume. Each side writes its container
# address into .paio/zonal-wire/ of the project (a folder that never travels to the host) and waits
# up to two minutes for the other's, so `zones` and `hpc` run in either order. Run them before the
# ECUs: each zone then runs on its tap (ECU Settings PRTE_ETH_IFACE=tap0, tap1, tap2, then Run ECU),
# the Vehicle Computer on vx0 (Build ECU, then Run ECU in the PARA vECU window).
#
# Settings (environment variables): PCAP (/tmp/zonal.pcap), BRIDGE (prtebr0), LINK (vx0), VNI (4230).
set -u

PROJECT=$(cd "$(dirname "$0")/.." && pwd)
WIRE_DIR="$PROJECT/.paio/zonal-wire"
IDS="$PROJECT/tools/zonal-ids.txt"
PCAP=${PCAP:-/tmp/zonal.pcap}
BRIDGE=${BRIDGE:-prtebr0}
LINK=${LINK:-vx0}
VNI=${VNI:-4230}
HPC_CIDR=192.168.30.1/24

fail() {
    echo "zonal-wire: $*" >&2
    exit 1
}

# as root, or through sudo (the PRTE vECU user may run its network commands with sudo -n)
privileged() {
    if [ "$(id -u)" = 0 ]; then "$@"; else sudo -n "$@"; fi
}

publish() {
    if [ ! -d "$WIRE_DIR" ]; then
        mkdir -p "$WIRE_DIR" 2> /dev/null || privileged mkdir -p "$WIRE_DIR" || fail "cannot create $WIRE_DIR"
    fi
    # the PRTE vECU user (uid 1000) and the PARA vECU user (root) both write here
    chmod 0777 "$WIRE_DIR" 2> /dev/null || privileged chmod 0777 "$WIRE_DIR" 2> /dev/null
    { printf '%s\n' "$2" > "$WIRE_DIR/$1.addr.tmp" && mv -f "$WIRE_DIR/$1.addr.tmp" "$WIRE_DIR/$1.addr"; } ||
        fail "cannot write $WIRE_DIR/$1.addr"
    echo "zonal-wire: this container ($1) is $2"
}

# an address written in the last three minutes: one an earlier session left is not taken
fresh() {
    [ -s "$1" ] && [ -n "$(find "$1" -mmin -3 2> /dev/null)" ]
}

await() {
    waited=0
    while ! fresh "$WIRE_DIR/$1.addr"; do
        if [ "$waited" -ge 120 ]; then
            fail "no $1 container after 120 s: run 'sh tools/zonal-wire.sh $1' in it"
        fi
        if [ "$waited" = 0 ]; then
            echo "zonal-wire: waiting for the $1 container (sh tools/zonal-wire.sh $1)" >&2
        fi
        sleep 2
        waited=$((waited + 2))
    done
    cat "$WIRE_DIR/$1.addr"
}

zones() {
    command -v prte-setup-tap > /dev/null 2>&1 || fail "prte-setup-tap not found: run 'zones' in the PRTE vECU container"
    prte-setup-tap --bridge "$BRIDGE" --owner "$(id -un)" tap0 tap1 tap2 || exit 1
    dev=$(ip -4 route show default | awk '{print $5; exit}')
    [ -n "$dev" ] || fail "no default route"
    publish zones "$(ip -4 -o addr show dev "$dev" | awk '{split($4, a, "/"); print a[1]; exit}')"
    peer=$(await hpc) || exit 1
    privileged ip link del "$LINK" 2> /dev/null
    privileged ip link add "$LINK" type vxlan id "$VNI" remote "$peer" dstport 4789 dev "$dev" || exit 1
    privileged ip link set "$LINK" master "$BRIDGE" || exit 1
    privileged ip link set "$LINK" up || exit 1
    echo "zonal-wire: $LINK (VXLAN $VNI to $peer) is on $BRIDGE with tap0 (WestZone), tap1 (EastZone), tap2 (SouthZone)"
    privileged pkill -x tcpdump 2> /dev/null
    privileged rm -f "$PCAP"
    privileged tcpdump -i "$BRIDGE" -U -w "$PCAP" > /tmp/zonal-tcpdump.log 2>&1 &
    sleep 1
    pgrep -x tcpdump > /dev/null || { cat /tmp/zonal-tcpdump.log >&2; fail "tcpdump did not start"; }
    echo "zonal-wire: capturing $BRIDGE into $PCAP; run the zones on their taps, then: sh tools/zonal-wire.sh report"
}

hpc() {
    command -v python3 > /dev/null 2>&1 || fail "python3 not found: run 'hpc' in the PARA vECU container"
    publish hpc "$(python3 "$PROJECT/tools/vxlan.py" addr)" || exit 1
    peer=$(await zones) || exit 1
    privileged python3 "$PROJECT/tools/vxlan.py" down "$LINK" > /dev/null
    privileged python3 "$PROJECT/tools/vxlan.py" up "$LINK" "$VNI" "$peer" "$HPC_CIDR" || exit 1
    echo "zonal-wire: the Vehicle Computer is 192.168.30.1 on $LINK; Build ECU and Run ECU code/VehicleComputer"
}

down() {
    if command -v ip > /dev/null 2>&1; then
        privileged ip link del "$LINK" 2> /dev/null
    else
        privileged python3 "$PROJECT/tools/vxlan.py" down "$LINK"
    fi
    rm -f "$WIRE_DIR/zones.addr" "$WIRE_DIR/hpc.addr"
    echo "zonal-wire: $LINK removed"
}

report() {
    privileged pkill -x tcpdump 2> /dev/null
    sleep 1
    [ -s "$PCAP" ] || fail "no capture at $PCAP; run: sh tools/zonal-wire.sh zones"
    privileged chmod a+r "$PCAP" 2> /dev/null
    [ -s "$IDS" ] || fail "no $IDS"
    perl - "$PCAP" "$IDS" << 'PERL'
use strict;
use warnings;

my ($file, $ids) = @ARGV;
my (%node, %service, %instanceZone, %method, %event, %getter, %group);
open(my $id, '<', $ids) or die "zonal-wire: cannot read $ids: $!\n";
while (<$id>) {
    next if /^\s*(#|$)/;
    my @f = split;
    if ($f[0] eq 'node') { $node{$f[1]} = $f[2] }
    elsif ($f[0] eq 'service') { $service{hex $f[1]} = $f[2] }
    elsif ($f[0] eq 'instance') { $instanceZone{hex($f[1]) . '/' . hex($f[2])} = $f[3] }
    elsif ($f[0] eq 'method') { $method{hex($f[1]) . '/' . hex($f[2])} = $f[3] }
    elsif ($f[0] eq 'getter') { $getter{hex($f[1]) . '/' . hex($f[2])} = $f[3] }
    elsif ($f[0] eq 'event') { $event{hex($f[1]) . '/' . (hex($f[2]) & 0x7FFF)} = $f[3] }
    elsif ($f[0] eq 'eventgroup') { $group{hex($f[1]) . '/' . hex($f[2])} = $f[3] }
}
close($id);

open(my $fh, '<:raw', $file) or die "zonal-wire: cannot read $file: $!\n";
local $/;
my $pcap = <$fh>;
close($fh);
my $magic = unpack('V', substr($pcap, 0, 4));
my ($u32, $u16) = $magic == 0xa1b2c3d4 || $magic == 0xa1b23c4d ? ('V', 'v') : ('N', 'n');
my $nanos = $magic == 0xa1b23c4d || $magic == 0x4d3cb2a1;

my $nodeName = sub { $node{$_[0]} // $_[0] };
my $instanceOf = sub {
    my ($svc, $zoneIp) = @_;
    my $zone = $node{$zoneIp} // $zoneIp;
    return ($service{$svc} // sprintf('0x%04X', $svc)) . " $zone";
};
my (%offer, %find, %subscribe, %ack, %nack, %notify, %request, %response, %errors);
my ($frames, $someip, $sd, $first, $last) = (0, 0, 0, undef, undef);
my $off = 24;
while ($off + 16 <= length $pcap) {
    my ($sec, $frac, $incl) = unpack("${u32}3", substr($pcap, $off, 12));
    my $frame = substr($pcap, $off + 16, $incl);
    $off += 16 + $incl;
    $frames++;
    my $t = $sec + $frac / ($nanos ? 1e9 : 1e6);
    $first //= $t;
    $last = $t;
    my $p = 12;
    my $type = unpack('n', substr($frame, $p, 2));
    if ($type == 0x8100) { $p += 4; $type = unpack('n', substr($frame, $p, 2)) }
    next unless $type == 0x0800;
    my $ip = substr($frame, $p + 2);
    my $ihl = (ord(substr($ip, 0, 1)) & 0x0F) * 4;
    next unless ord(substr($ip, 9, 1)) == 17;
    next if unpack('n', substr($ip, 6, 2)) & 0x1FFF;
    my $src = join('.', unpack('C4', substr($ip, 12, 4)));
    my $dst = join('.', unpack('C4', substr($ip, 16, 4)));
    my $udp = substr($ip, $ihl);
    my $data = substr($udp, 8, unpack('n', substr($udp, 4, 2)) - 8);
    while (length($data) >= 16) {
        my ($svc, $mid, $len) = unpack('n n N', $data);
        last if $len < 8 || 8 + $len > length $data;
        my $msgType = ord(substr($data, 14, 1));
        my $code = ord(substr($data, 15, 1));
        my $body = substr($data, 16, $len - 8);
        $data = substr($data, 8 + $len);
        $someip++;
        if ($svc == 0xFFFF && $mid == 0x8100) {
            $sd++;
            my $entriesLen = unpack('N', substr($body, 4, 4));
            for (my $e = 0; $e + 16 <= $entriesLen; $e += 16) {
                my $entry = substr($body, 8 + $e, 16);
                my ($etype, $es, $ei, $ttl) = (ord(substr($entry, 0, 1)), unpack('n n', substr($entry, 4, 4)),
                    unpack('N', "\0" . substr($entry, 9, 3)));
                my $who = $nodeName->($src);
                if ($etype == 0x00) { $find{"$es/$ei"}{$who}++ }
                elsif ($etype == 0x01) { $offer{"$es/$ei"}{$ttl ? $who : "$who (stop)"}++ }
                elsif ($etype == 0x06) {
                    my $eg = unpack('n', substr($entry, 14, 2));
                    $subscribe{"$es/$ei"}{($ttl ? $who : "$who (stop)") . ' ' . ($group{"$es/$eg"} // "group $eg")}++;
                }
                elsif ($etype == 0x07) { if ($ttl) { $ack{"$es/$ei"}{$who}++ } else { $nack{"$es/$ei"}{$who}++ } }
            }
            next;
        }
        if ($msgType == 0x02 || $msgType == 0x22) {
            $notify{$instanceOf->($svc, $src) . ' ' . ($event{"$svc/" . ($mid & 0x7FFF)} // sprintf('event 0x%04X', $mid))}++;
        } elsif ($msgType == 0x00 || $msgType == 0x01) {
            my $name = $method{"$svc/$mid"} // $getter{"$svc/$mid"} // sprintf('method 0x%04X', $mid);
            $request{$instanceOf->($svc, $dst) . " $name"}++;
        } elsif ($msgType == 0x80 || $msgType == 0x81) {
            my $name = $method{"$svc/$mid"} // $getter{"$svc/$mid"} // sprintf('method 0x%04X', $mid);
            my $key = $instanceOf->($svc, $src) . " $name";
            $response{$key}++;
            $errors{$key}{sprintf('0x%02X', $code)}++ if $msgType == 0x81 || $code != 0;
        }
    }
}

my $span = defined $first ? sprintf('%.1f s', $last - $first) : '0 s';
print "zonal-wire report: $file, $frames frames over $span, $someip SOME/IP messages, $sd of them Service Discovery\n";
my $instanceName = sub {
    my ($s, $i) = split m{/}, $_[0];
    return sprintf('%s %s (0x%04X/0x%04X)', $service{$s} // 'service', $instanceZone{"$s/$i"} // "instance $i", $s, $i);
};
my $list = sub { my $h = shift; return join(', ', map { "$_ $h->{$_}" } sort keys %$h) || '-' };
print "\nService Discovery, per service instance (offers / subscriptions / acknowledgements / refusals):\n";
my %seen = map { $_ => 1 } (keys %offer, keys %subscribe, keys %ack, keys %nack);
for my $k (sort { $instanceName->($a) cmp $instanceName->($b) } keys %seen) {
    printf "  %-52s offer: %s | subscribe: %s | ack: %s | nack: %s\n", $instanceName->($k),
        $list->($offer{$k} // {}), $list->($subscribe{$k} // {}), $list->($ack{$k} // {}), $list->($nack{$k} // {});
}
my @never = grep { !$offer{$_} } sort { $instanceName->($a) cmp $instanceName->($b) } keys %instanceZone;
print "  never offered: ", (@never ? join(', ', map { $instanceName->($_) } @never) : 'none'), "\n";
print "\nEvents (notifications per service instance):\n";
printf "  %-60s %d\n", $_, $notify{$_} for sort keys %notify;
print "  none\n" unless %notify;
print "\nMethods and getters (requests -> responses):\n";
my %calls = map { $_ => 1 } (keys %request, keys %response);
for my $k (sort keys %calls) {
    my $err = $errors{$k} ? ' errors ' . join(', ', map { "$_ x$errors{$k}{$_}" } sort keys %{ $errors{$k} }) : '';
    printf "  %-60s %d -> %d%s\n", $k, $request{$k} // 0, $response{$k} // 0, $err;
}
print "  none\n" unless %calls;
PERL
}

case "${1:-}" in
zones) zones ;;
hpc) hpc ;;
report) report ;;
down) down ;;
*)
    echo "usage: sh tools/zonal-wire.sh zones|hpc|report|down" >&2
    exit 2
    ;;
esac
