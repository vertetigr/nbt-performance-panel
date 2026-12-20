"""Stationary, read-only S55 check over a direct link-local ENET connection."""
import ipaddress
import socket
import struct
import time

PROFILE = {bytes.fromhex(k) for k in ('00001A841D2801','0000260B1D28FE')}
CALID = b'5054EDBD'
READS = {bytes.fromhex(q) for q in ('010D','22F101','0900','0904')}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def gateway(value):
    ip=ipaddress.IPv4Address(value)
    require(ip.is_link_local and 0<int(str(ip).split('.')[2])<255 and
            not str(ip).endswith(('.0','.255')), 'Expected a direct ENET gateway in 169.254.x.x')
    return str(ip)


def read(sock, code):
    cmd=bytes.fromhex(code)
    require(cmd in READS,'Unexpected diagnostic request')
    body=b'\xf4\x12'+cmd
    time.sleep(.12)
    sock.sendall(struct.pack('>IH',len(body),1)+body)
    end=time.monotonic()+3

    def receive(n):
        buf=bytearray()
        while len(buf)<n:
            left=end-time.monotonic()
            if left<=0:
                raise TimeoutError('ENET response timed out')
            sock.settimeout(left)
            part=sock.recv(n-len(buf))
            require(part,'ENET connection lost')
            buf.extend(part)
        return bytes(buf)

    for _ in range(12):
        size,kind=struct.unpack('>IH',receive(6))
        require(0<size<=4096,'Invalid ENET frame')
        data=receive(size)
        if kind!=1 or data[:2]!=b'\x12\xf4':
            continue
        if data[2:]==bytes([127,cmd[0],120]):
            continue
        prefix=bytes([cmd[0]+64])+cmd[1:]
        require(data[2:].startswith(prefix),'DME did not accept '+code)
        return data[2+len(prefix):]
    raise ValueError('Missing DME reply')


def check(reader,full=True):
    def stopped():
        require(reader('010D')==bytes(1),'Zero speed required / Нужна нулевая скорость')
    stopped()
    if not full:
        return
    svk=reader('22F101')
    require(svk[:2]==b'\x01\x01' and len(svk)==17+8*int.from_bytes(svk[2:4],'big'),
            'Unknown DME software list')
    sw=[svk[i+1:i+8] for i in range(17,len(svk),8) if svk[i]==8]
    require(len(sw)==2 and set(sw)==PROFILE,'S55 SWFL mismatch / Другая версия DME')
    support=reader('0900')
    require(len(support)==4 and support[0]&16,'CALID unavailable')
    ident=reader('0904')
    require(len(ident)==17 and ident[0]==1 and ident[1:].rstrip(b'\0 ')==CALID,
            'S55 CALID mismatch / Другая калибровка')
    stopped()


def stationary(address,full=True):
    with socket.create_connection((gateway(address),6801),timeout=4) as sock:
        check(lambda q:read(sock,q),full)
