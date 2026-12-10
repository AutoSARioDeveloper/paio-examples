#!/usr/bin/env python3
"""vxlan.py - the Vehicle Computer's end of the ZonalBackbone wire, in the PARA vECU container.

The PARA vECU image has no iproute2, so this talks rtnetlink itself (Linux only, needs NET_ADMIN,
which the PARA vECU container has):

    python3 tools/vxlan.py addr                         the IPv4 address of the default-route interface
    python3 tools/vxlan.py up <link> <vni> <peer> <cidr> a VXLAN link to <peer> over the default-route
                                                        interface, the address <cidr> on it, up, and
                                                        224.0.0.0/4 (SOME/IP Service Discovery) routed
                                                        through it
    python3 tools/vxlan.py down <link>                  removes the link

tools/zonal-wire.sh calls it; run that script, not this one.
"""
import fcntl
import socket
import struct
import sys

NETLINK_ROUTE = 0
RTM_NEWLINK, RTM_DELLINK, RTM_NEWADDR, RTM_NEWROUTE = 16, 17, 20, 24
NLM_F_REQUEST, NLM_F_ACK, NLM_F_REPLACE, NLM_F_EXCL, NLM_F_CREATE = 0x1, 0x4, 0x100, 0x200, 0x400
NLMSG_ERROR = 2
IFLA_IFNAME, IFLA_MTU, IFLA_LINKINFO = 3, 4, 18
IFLA_INFO_KIND, IFLA_INFO_DATA = 1, 2
IFLA_VXLAN_ID, IFLA_VXLAN_GROUP, IFLA_VXLAN_LINK, IFLA_VXLAN_PORT = 1, 2, 3, 15
IFA_ADDRESS, IFA_LOCAL = 1, 2
RTA_DST, RTA_OIF = 1, 4
IFF_UP = 0x1
SIOCGIFADDR = 0x8915
VXLAN_UDP_PORT = 4789
EEXIST, ENODEV = 17, 19


def attr(kind, data):
    length = 4 + len(data)
    return struct.pack('=HH', length, kind) + data + b'\0' * ((4 - length % 4) % 4)


def ifinfo(index=0, flags=0, change=0):
    return struct.pack('=BBHiII', socket.AF_UNSPEC, 0, 0, index, flags, change)


class Netlink:
    def __init__(self):
        self.sock = socket.socket(socket.AF_NETLINK, socket.SOCK_RAW, NETLINK_ROUTE)
        self.sock.bind((0, 0))
        self.seq = 0

    def request(self, kind, flags, body):
        """Sends one request and waits for its acknowledgement; raises OSError on a refusal."""
        self.seq += 1
        header = struct.pack('=IHHII', 16 + len(body), kind, flags | NLM_F_REQUEST | NLM_F_ACK, self.seq, 0)
        self.sock.send(header + body)
        while True:
            data = self.sock.recv(65536)
            offset = 0
            while offset < len(data):
                length, msg_type, _flags, seq, _pid = struct.unpack_from('=IHHII', data, offset)
                if msg_type == NLMSG_ERROR and seq == self.seq:
                    error = struct.unpack_from('=i', data, offset + 16)[0]
                    if error != 0:
                        raise OSError(-error, f'rtnetlink request {kind} refused: errno {-error}')
                    return
                offset += (length + 3) & ~3


def uplink():
    """The interface of the default route (eth0 in a Docker container)."""
    with open('/proc/net/route') as routes:
        for line in routes.readlines()[1:]:
            fields = line.split()
            if len(fields) > 2 and fields[1] == '00000000':
                return fields[0]
    raise SystemExit('vxlan.py: no default route')


def address_of(name):
    probe = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    packed = fcntl.ioctl(probe.fileno(), SIOCGIFADDR, struct.pack('256s', name.encode()[:15]))
    return socket.inet_ntoa(packed[20:24])


def index_of(name):
    try:
        return socket.if_nametoindex(name)
    except OSError:
        return None


def up(name, vni, peer, cidr):
    addr, prefix = cidr.split('/')
    link = Netlink()
    if index_of(name) is None:
        vxlan = (attr(IFLA_VXLAN_ID, struct.pack('=I', vni))
                 + attr(IFLA_VXLAN_GROUP, socket.inet_aton(peer))
                 + attr(IFLA_VXLAN_LINK, struct.pack('=I', index_of(uplink())))
                 + attr(IFLA_VXLAN_PORT, struct.pack('!H', VXLAN_UDP_PORT)))
        info = attr(IFLA_INFO_KIND, b'vxlan\0') + attr(IFLA_INFO_DATA, vxlan)
        link.request(RTM_NEWLINK, NLM_F_CREATE | NLM_F_EXCL,
                     ifinfo() + attr(IFLA_IFNAME, name.encode() + b'\0') + attr(IFLA_MTU, struct.pack('=I', 1500))
                     + attr(IFLA_LINKINFO, info))
    index = index_of(name)
    link.request(RTM_NEWLINK, 0, ifinfo(index, IFF_UP, IFF_UP))
    try:
        link.request(RTM_NEWADDR, NLM_F_CREATE | NLM_F_EXCL,
                     struct.pack('=BBBBI', socket.AF_INET, int(prefix), 0, 0, index)
                     + attr(IFA_LOCAL, socket.inet_aton(addr)) + attr(IFA_ADDRESS, socket.inet_aton(addr)))
    except OSError as error:
        if error.errno != EEXIST:
            raise
    # 224.0.0.0/4 through the link: table main, protocol boot, scope link, unicast
    route = struct.pack('=BBBBBBBBI', socket.AF_INET, 4, 0, 0, 254, 3, 253, 1, 0)
    link.request(RTM_NEWROUTE, NLM_F_CREATE | NLM_F_REPLACE,
                 route + attr(RTA_DST, socket.inet_aton('224.0.0.0')) + attr(RTA_OIF, struct.pack('=I', index)))
    print(f'{name}: VXLAN {vni} to {peer} over {uplink()}, {cidr}, multicast routed through it')


def down(name):
    index = index_of(name)
    if index is None:
        return
    Netlink().request(RTM_DELLINK, 0, ifinfo(index))
    print(f'{name}: removed')


def main(argv):
    if len(argv) == 2 and argv[1] == 'addr':
        print(address_of(uplink()))
    elif len(argv) == 6 and argv[1] == 'up':
        up(argv[2], int(argv[3]), argv[4], argv[5])
    elif len(argv) == 3 and argv[1] == 'down':
        down(argv[2])
    else:
        raise SystemExit(__doc__)


if __name__ == '__main__':
    main(sys.argv)
