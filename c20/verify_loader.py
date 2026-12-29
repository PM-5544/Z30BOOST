import test_sustain as t
v=t.v
functions={k:int(x,16) for k,x in t.resident.report['features']['card_loader']['functions'].items()}
cam=v.Camera(t.resident.image,functions,{v.LOG:t.blob})
for _ in range(v.loader.START):assert cam.tick()
assert cam.cell() & v.loader.DONE
status=((cam.cell() & ~v.loader.DONE)>>8)&255
assert cam.files[r"A:\Z30\WL.LOG"].startswith(b"WL.PATCH S=01 B=")
base=cam.cell()&0xffff0000
assert status==1,(status,cam.cell())
for ed in t.pkg.edits:
 a=t.b.card.target_address(ed.address,len(ed.expected))
 target=t.b.card.relocate(ed.replacement,ed.relocs,base-t.pkg.link_base)
 assert cam.read_mem(a,len(target))==target,hex(a)
print('loader S=01',hex(base),len(t.pkg.edits),'edits match')

from pathlib import Path
assert t.pkg.resident_id==t.resident.identity==0x6926A9DF
assert len(t.pkg.init)==2 and cam.read_mem(base+int(t.info['ready'],16)-t.pkg.link_base,4)==bytes([1,0,0,0])
assert t.info["state_offset"]%8==0
for name,old in [('R47-050',Path('../c20_return47/candidate/WL.PATCH').read_bytes())]:
    reject=v.Camera(t.resident.image,functions,{v.LOG:old})
    for _ in range(v.loader.START):assert reject.tick()
    assert (reject.cell()>>8)&15==5
    assert reject.files[r"A:\Z30\WL.LOG"].startswith(b"WL.PATCH S=05 B=00000000")
    print('rejected',name,'S=05; new INIT ABI 2 and ready OK')
