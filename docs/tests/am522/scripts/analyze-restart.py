import struct
from pathlib import Path
from collections import defaultdict, Counter

data = Path('detached/io.pcap').read_bytes()
offset = 24
streams = defaultdict(list)
first = None
while offset < len(data):
    sec, usec, size, _ = struct.unpack_from('<IIII',data,offset)
    offset += 16
    frame = data[offset:offset+size]
    offset += size
    stamp = sec*1000000 + usec
    if first is None:
        first = stamp
    t = stamp - first
    src = frame[29]
    tr = 14 + (frame[14]&15)*4
    if frame[23] == 6:
        payload = frame[tr+4*(frame[tr+12]>>4):]
        if payload or frame[tr+13]&7:
            print(t,src,hex(frame[tr+13]),payload[:2].hex(),payload[40:46].hex())
    else:
        payload = frame[tr+8:]
        cid, sequence = struct.unpack_from('<II',payload,6)
        assembly = payload[24 if src==10 else 20:]
        streams[src,cid].append((t,sequence,assembly))
print('origin_us', first)
for key, rows in streams.items():
    gaps = sum((b[1]-a[1])%2**32!=1 for a,b in zip(rows,rows[1:]))
    print(key,len(rows),rows[0][0],rows[-1][0],gaps,[(x.hex(),n) for x,n in Counter(r[2] for r in rows).most_common(3)])
