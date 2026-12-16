from pathlib import Path
import struct,math,collections,statistics
for f in sorted(Path('.').glob('*/io.pcap')):
 d=f.read_bytes()
 pos=24
 events=[]
 frames={'O2T':[], 'T2O':[]}
 while pos<len(d):
  sec,usec,n,_=struct.unpack_from('<4I',d,pos)
  b=d[pos+16:pos+16+n]
  pos+=16+n
  ip=14
  tr=ip+4*(b[ip]&15)
  if b[ip+9]==6:
   p=b[tr+4*(b[tr+12]>>4):]
   print("tcp",sec+usec/1e6,b[29],hex(b[tr+13]),len(p),p[:2].hex())
   if len(p)>=44 and p[:2]==b'\x6f\0':
    events.append((hex(p[40]),p[42] if p[40]>127 else None))
   continue
  p=b[tr+8:]
  direction='O2T' if b[29]==10 else 'T2O'
  assert p[2:4]==b'\x02\x80'
  frames[direction].append((sec*1000000+usec,int.from_bytes(p[10:14],'little'),p[24 if direction=='O2T' else 20:]))
 print(f,events)
 for k,rows in frames.items():
  delta=sorted((b[0]-a[0])/1000 for a,b in zip(rows,rows[1:]))
  gaps=sum((b[1]-a[1])%2**32!=1 for a,b in zip(rows,rows[1:]))
  print(k,len(rows),gaps,statistics.median(delta),*[delta[math.ceil(q*len(delta))-1] for q in (.99,.999,1)],'min',delta[0])
  expected=bytes.fromhex('12 34 00 00 a0 3f 00 00 20 c0 00 28 6b ee c0 1d fe ff 01 80 c7 cf 60 ea')
  ok=[r[2]==(bytes([0 if k=="O2T" else 255])+expected) for r in rows]
  print('time',rows[0][0]/1e6,rows[-1][0]/1e6,'duration', (rows[-1][0]-rows[0][0])/1e6,'over 11 ms',sum(v>11 for v in delta))
  first=ok.index(True) if any(ok) else len(rows)
  print('startup',first,'bad after',ok[first:].count(False),'payload',[(v.hex(),n) for v,n in collections.Counter(x[2] for x in rows).most_common(3)])

import datetime
folder=Path('detached')
start=float((folder/'start').read_text())
end=float((folder/'end').read_text())
print('measured seconds', end-start)
print('mpstat header', (folder/'mpstat.log').read_text().splitlines()[0])
cpu=collections.defaultdict(list)
for line in (folder/'mpstat.log').read_text().splitlines():
    tokens=line.split()
    if len(tokens)<12 or tokens[1] not in ['all',*map(str,range(8))]:
        continue
    if not tokens[0][0].isdigit():
        continue
    h,m,s=map(int,tokens[0].split(':'))
    if (start-18000)%86400 < h*3600+m*60+s <= (end-18000)%86400:
        cpu[tokens[1]].append(100-float(tokens[-1]))
for name, samples in cpu.items():
    print(name,len(samples),round(statistics.mean(samples),3),min(samples),max(samples))
