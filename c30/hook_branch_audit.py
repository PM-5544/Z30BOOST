"""Audit direct incoming edges in the containing routines of new TG/STOP hooks.

Includes 16-bit B/conditional B/CBZ/CBNZ and 32-bit direct branches/calls.
Indirect branches and table-driven targets still require separate review.
"""
from capstone import Cs,CS_ARCH_ARM,CS_MODE_THUMB,CS_GRP_JUMP,CS_GRP_CALL
from capstone.arm_const import ARM_OP_IMM

BOUNDS={49:(0x1011bc66,0x1011bc80),51:(0x100c93b6,0x100c9912),
        52:(0x1011bb08,0x1011bc54),53:(0x1011bb08,0x1011bc54),
        99:(0x1011b664,0x1011b69c),100:(0x1011b628,0x1011b664),228:(0x10114dc8,0x10114e4a),229:(0x101401f6,0x10140220),
        210:(0x100c18d4,0x100c18e8),211:(0x100c18e8,0x100c18fc),
        215:(0x100c19c0,0x100c1a36),216:(0x100c1a36,0x100c1ad8),
        212:(0x100b0b44,0x100b0c4e),221:(0x1013b5ec,0x1013b6bc),
        230:(0x1021e6cc,0x1021e6fc),231:(0x101884be,0x101884f0),
        232:(0x101884be,0x101884f0),233:(0x1021e612,0x1021e6cc),
        234:(0x10141d7a,0x10141e00),235:(0x1009fbb8,0x1009fc7e),236:(0x1021e6fc,0x1021e726),
        222:(0x101214b8,0x10121570),227:(0x10121e56,0x10121e78)}


def audit(image,hooks):
    md=Cs(CS_ARCH_ARM,CS_MODE_THUMB);md.detail=True;checked=[];violations=[]
    for h in hooks:
        if h['kind'] not in BOUNDS:continue
        start,end=BOUNDS[h['kind']];site=int(h['site'],16);resume=site+len(bytes.fromhex(h['original']))
        instructions=list(md.disasm(image.read(start,end-start),start))
        if not instructions or instructions[-1].address+instructions[-1].size!=end:
            raise ValueError(f'Incomplete bounded disassembly for {h["name"]}')
        checked.append(dict(kind=h['kind'],site=hex(site),end=hex(resume),routine=[hex(start),hex(end)]))
        for i in instructions:
            if not (i.group(CS_GRP_JUMP) or i.group(CS_GRP_CALL) or i.mnemonic in ('cbz','cbnz')):continue
            for op in i.operands:
                if op.type==ARM_OP_IMM and site<op.imm<resume and not site<=i.address<resume:
                    violations.append(dict(kind=h['kind'],source=hex(i.address),mnemonic=i.mnemonic,
                                           target=hex(op.imm),hook_site=hex(site),hook_end=hex(resume)))
    result=dict(checked=checked,violations=violations,scope='bounded direct ARM/Thumb edges including short conditional branches')
    if violations:raise ValueError('External branch into overwritten hook interior: '+str(violations))
    return result
