from pathlib import Path
import struct
import sys
p=Path(sys.argv[1] if len(sys.argv) > 1 else 'synthetic-prof.bin').read_bytes()
assert p[:4]==b'PZB1'
magic,ver,build,hz,nzone,nrec,words,hw,timer_ns,pair_ns,door_ns,*reserved=struct.unpack_from('<16I',p)
assert (ver,build,hz,nrec,hw,timer_ns,pair_ns,door_ns)==(1,0,268111856,1,0,1316,2634,0)
assert reserved==[0]*5 and words==1+nzone
record_offset=64+48*nzone
assert len(p)==record_offset+4*words
zones={}
for i in range(nzone):
 off=64+48*i
 zid,flags,overlay,addr=struct.unpack_from('<HBBI',p,off)
 name=p[off+8:off+48].split(b'\0',1)[0].decode('ascii')
 assert zid not in zones
 zones[zid]=(i,flags,overlay,addr,name)
assert zones[0][1:]==(0,3,0x12345678,'synthetic_tree')
assert zones[1][2:]==(0,0x10203040,'synthetic_sample')
assert zones[1][1] == 4 # PZF_SAMPLE
record=struct.unpack_from('<%dI'%words,p,record_offset)
assert record[0]==1200
assert record[1+zones[0][0]]==200
assert record[1+zones[1][0]]==1
print(f'PASS independent parser: {len(p)} bytes, {nzone} zones, record offset {record_offset}, 1200 iteration ticks, 200 tree ticks, 1 sampled call')
