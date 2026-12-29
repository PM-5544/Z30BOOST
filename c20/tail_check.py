from pathlib import Path
import test_sustain as t
import json
# Both versions run OEM OFF body with same inputs, without any active shot.
def tail(orig):
 e=t.make_env()
 m=e.u
 if orig:
  m.mem_write(0x101172fc,bytes.fromhex('ee4940ea0504ee48f022'))
 m.reg_write(t.SP,t.PHOTO_STACK)
 for i,k in enumerate(t.REGS_ORDER[:13]):m.reg_write(k,0x13560000+i)
 m.emu_start(0x101172f5,0x10117306,count=10000)
 return [hex(m.reg_read(k)) for k in t.REGS_ORDER]+[hex(e.word(a)) for a in [0x200632e0,0x200632e4]]
a=tail(True);b=tail(False)
print(a,b)
assert a==b
Path('tail_check.json').write_text(json.dumps([a,b]))
