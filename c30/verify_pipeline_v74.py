"""Exercise native B queue + unchanged static waveform with modeled inputs.

Frame notifications and pixels are test inputs. The active-A latch assumption
is explicit and is tested against the unsafe late-TG-store alternative. No
physical exposure or Nikon DMA EOF meaning is inferred by these tests.
"""
import json,struct
from pathlib import Path
import numpy as np
import verify as v
from unicorn import UC_HOOK_CODE,UC_HOOK_MEM_WRITE,UC_HOOK_MEM_READ
from unicorn.arm_const import UC_ARM_REG_PC
from validate_raw_v7 import pack

PERIOD=1_600_013
ACTIVE=1_217_814


def synthetic_raw(frame):
    y,x=np.indices((3728,5600),dtype=np.uint16)
    a=400+(x//8+y//4)%2400
    a+=np.where((x%2==0)&(y%2==0),200,np.where((x%2==1)&(y%2==1),500,0)).astype(np.uint16)
    a[(x>1000+frame*80)&(x<1400+frame*80)&(y>1400)&(y<1800)]=3600
    return pack(a,'le')
