"""Build C3O5 finite two/five-frame 30 fps Type-5 capture/export patches."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
from unittest.mock import patch
from hook_branch_audit import audit as audit_hook_branches

HERE = Path(__file__).resolve().parent
import os
if not __debug__:
    raise RuntimeError('Verification requires assertions. Disable Python optimization.')
UP = Path(os.environ['Z30_WL']).resolve()
STOCK = Path(os.environ['Z30_EG']).resolve()
DISK = Path(os.environ['Z30_RESIDENT']).resolve()
RESIDENT_ID = 0x67f308e7
RESIDENT_SHA = 'be618dea203bffa5155fe1759f29284260cf781d76bf3e3f96a988bb15fbc760'
STOCK_SHA = '8a99ced2d8220729ba067587b0624bf30c81757abc5d728768134b1c7fd457fa'
PIN = '8084ccc0947abcbf7df30c7adcb9685ca7b4f7fc'
TAG = 'C3O5 v7.5 OEM IRQ 2F'
PREPARE_B = True
FRAMES = 2
NATIVE_NEF = False
PLAIN_NEF = False
C30_AUTO = False
EXPOSURE_FIX = False
NEF_OFF = 88512
NEF_ENTRIES = ("nef_on_backend","nef_bind_job","nef_reserved_wrapper","nef_reserved_node","nef_queue_receipt","nef_writer_result","nef_writer_begin","nef_raw_return","nef_wrapper_retired")

sys.path.insert(0, str(UP / 'src'))
from z30_extensions import card
from z30_extensions.assembly import assemble, constant as c, invoke as call, jump
from z30_extensions.features.menu import framework as menu
from z30_extensions.features.menu.slots import page_slots
from z30_extensions.features.menu.ui import list_top
from z30_extensions.features.research import cmos_dump as slot
from z30_extensions.plan import Plan

TITLE_SLOT, ROOT_SLOT, LABEL_SLOT, MARK_SLOT, CURRENT_SLOT = page_slots('video', 3)
PAGE_INDEX = 960
CAP = 512
CAP_TG = 1024
CAP_G0 = 1024
STATE = 88512
TG_SEQ_OFF = 37124
G0_SEQ_OFF = 37128
G0_OVF_OFF = 37132
IRQ_CONT_OFF = 37136
TG_RING_OFF = 37156
G0_RING_OFF = 61732
TWOF_OFF = 86312
EXP_OFFSET = 88484
SERIES = None


def configure_twenty(version):
    global SERIES, CAP, STATE, TG_SEQ_OFF, G0_SEQ_OFF, G0_OVF_OFF, IRQ_CONT_OFF
    global TG_RING_OFF, G0_RING_OFF, TWOF_OFF, EXP_OFFSET
    SERIES = version
    # Task records precede both IRQ rings; each extra record shifts both.
    shift = (768 - CAP) * 72
    CAP, STATE = 768, 110592
    TG_SEQ_OFF += shift
    G0_SEQ_OFF += shift
    G0_OVF_OFF += shift
    IRQ_CONT_OFF += shift
    TG_RING_OFF += shift
    G0_RING_OFF += shift
    TWOF_OFF += shift
    EXP_OFFSET = 107996


SIZES = dict(bitrate_get=96, bitrate_labels=512, bitrate_open=256, bitrate_action=320, bitrate_restore=32)


def sha(b):
    return hashlib.sha256(b).hexdigest()


def raw(data):
    return '.byte ' + ','.join(str(x) for x in data) + ';'


def br(addr):
    return f'ldr.w pc,={addr|1:#x};'


def tap(get, rec, k, post_c=None, capture_slot=None):
    extra = post_c if post_c else ''
    select = (c('r0',capture_slot)+'ldr r0,[r0];') if capture_slot else call(get)
    capture_gate=(c('r1',TWOF_OFF+4)+f'ldr r1,[r0,r1];cmp r1,#2;beq active_{k};cmp r1,#7;bne skip_{k};active_{k}:') if capture_slot else ''
    return f'''stmdb sp!,{{r0-r12,lr}};mrs r3,apsr;
        mov r4,sp;bic r6,r4,#7;mov sp,r6;sub sp,#8;str r3,[sp];
        {select}cmp r0,#0;beq skip_{k};ldr r1,[r0];cmp r1,#1;bne skip_{k};
        {capture_gate}
        mov r5,r0;
        movs r1,#{k};mov r2,r4;{call(rec)}
        {extra}
        skip_{k}:ldr r3,[sp];mov sp,r4;msr apsr_nzcvqg,r3;ldmia sp!,{{r0-r12,lr}};'''


MIPU_TASKS = (
 (49,'mipu_start',0x1011bc66,'8c4b01210279dc3b9204','mstart'),
 (51,'mipu_config',0x100c93b6,'2de9f0410d4604464ff00007','copy'),
 (52,'mipu_close',0x1011bb08,'2de9f0470646e820','copy'),
 (53,'mipu_close_tail',0x1011bc4c,'bde8f047fcf011be','mtail'),
)
MIPU_IRQS = (
 (99,'mipu0_irq',0x1011b664,'70b5f04d00242146','mipu'),
 (100,'mipu1_irq',0x1011b628,'70b5ff4d00240121','mipu'),
)

WINDOWS = (
 (8, 'dcf_writer_return', 0x1009fc34, '85f88c004ff00005', 'copy'),
 (15, 'stock_shutter_state_copy', 0x101e3396, '6a68a4f5ba706168faf7b0f8', 'bl'),
 (16, 'af_software_publication', 0x10074052, 'd4f8440190f8400085f8800f', 'copy'),
 (31, 'raw_allocation_result', 0x100b4686, 'c4f8ec01d4f8a41320688df05dfd', 'bl'),
 (33, 'main_jpeg_submit', 0x10096ee6, '2de9f041012605460021', 'copy'),
 (37, 'group0_cpu_address_operands', 0x10120328, '196801605968416099688160d968c1607047', 'return'),
 (38, 'raw_pool_return', 0x100cc8ee, 'd6f8241f4046bde8f041cdf0a2b9', 'pool'),
 (39, 'raw_postproc_input', 0x100a308a, 'd4f8ec01a860d4f80813', 'copy'),
 (46, 'group0_task_refill_mask', 0x100b0c4e, '70b5b44d0446c007a5f10605', 'refill'),
 (47, 'group0_driver_wait_return', 0x100b03bc, '064625b1a0482146', 'wait'),
 (48, 'group0_cpu_launch_descriptor', 0x100b4390, '002017f0e4f92046c9e7', 'launch'),
 (85, 'group0_cpu_start_request', 0x10120020, 'e148406801f09bbd', 'start'),
 (89, 'group0_cpu_stop_request', 0x101200a4, 'c048406801f0f4bb', 'stop'),
 (92, 'photo_backend_entry', 0x1021e980, '10b50446cef75efa', 'bl'),
 (129, 'photo_teardown_entry', 0x101178cc, '7cb5002504467c48', 'teardown'),
 (124, 'photo_task_entry', 0x10117160, '2de9f0474a4c6427', 'photo'),
 (125, 'photo_wait_0x200_before_and_after', 0x101171a2, '1e230646384802aa40f2002182f08cfe', 'bracket'),
 (127, 'photo_wait_0x2_before_and_after', 0x101171ee, '1e2306462548022102aa82f067fe', 'bracket'),
 (210, 'tg_on_request_write_readback', 0x100c18d4, 'bd480123d0f8d0221143c0f8d012c0f8d4327047', 'tg_on'),
 (211, 'tg_off_request_write_readback', 0x100c18e8, 'b8480123d0f8e0221143c0f8e012c0f8e4327047', 'tg_off'),
 (215, 'tg_timing_bank_write_readback',0x100c1a2a,'606aa851361da06aa85170bd','tg_bank'),
 (216, 'tg_sequence_control_store',0x100c1ab6,'40ea850040ea420040ea030048f80900','tg_sequence_store'),
 (222, 'native_masked_irq_classification',0x101214c8,'0546c00704d02269','native_irq_dispatch'),
 (227, 'original_fatal_stop_store',0x10121e64,'05490c20c8600146','native_fatal_stop'),
)

IRQ_WINDOWS = (
 (86, 'irq86_tg_preack', 0x101222ec, '0024dff89c93dff89483', 'irq86'),
 (87, 'irq87_tg_preack', 0x101222bc, 'f34ef24d446c761e', 'irq87'),
 (94, 'irq94_g0_preack', 0x10121a38, '04f5047401910099', 'irq94'),
 (96, 'irq96_g0_preack', 0x1012197c, 'd4f8901204f51c74', 'irq96'),
)


def irq_asm(k, name, old, end, mode, active_slot):
    is_tg = k in (86, 87, 99, 100)
    seq_off = TG_SEQ_OFF if is_tg else G0_SEQ_OFF
    ring_off = TG_RING_OFF if is_tg else G0_RING_OFF

    prefix = ''
    if mode == 'mipu':
        load_vals='movs r4,#0;movs r5,#0;'
        suffix=raw(old[:2])+c('r5',0x20380024)+raw(old[4:])+br(end)
    elif mode == 'irq87':
        prefix = (c('r6', 0x41080c02) + c('r5', 0xc1806bfc) +
                  'ldr r4,[r0,#0x44];subs r6,r6,#1;')
        load_vals = 'ldr r4,[sp,#20];movs r5,#0;'
        suffix = br(end)
    elif mode == 'irq86':
        load_vals = 'mov r4,r6;movs r5,#0;'
        suffix = 'movs r4,#0;' + c('sb', 0x41080c02) + c('r8', 0xc1806bfc) + br(end)
    elif mode == 'irq94':
        load_vals = 'ldr r4,[sp,#8];ldr r5,[sp,#4];ldr r5,[r5,#0x3c];'
        suffix = raw(old) + br(end)
    elif mode == 'irq96':
        load_vals = 'ldr r4,[sp,#52];ldr r5,[sp,#4];ldr r5,[r5,#0x44];'
        suffix = raw(old) + br(end)
    else:
        raise ValueError(mode)

    twof_hook = ''
    if mode == 'irq86':
        twof_hook = f'''
            {c('r1', 0x403)}
            cmp r4,r1;bne skip_twof_{k};
            {c('r1', TWOF_OFF)}
            add r1,r0,r1;
            ldr r6,[r1];
            cmp r6,#1;bne skip_twof_{k};
            mrrc p15,0,r2,r3,c14;
            str r2,[r1,#16];
            str r3,[r1,#20];
            dmb ishst;
            ldr r6,[r1,#8];
            adds r6,r6,#1;
            str r6,[r1,#8];
            dmb ishst;
        skip_twof_{k}:'''
    elif mode == 'irq96':
        twof_hook = f'''
            cmp r4,#0;bge skip_twof_{k};
            and.w r6,r4,r5;
            tst r6,#0x40000000;beq skip_twof_{k};
            {c('r1', TWOF_OFF)}
            add r1,r0,r1;
            ldr r6,[r1];
            cmp r6,#1;bne skip_twof_{k};
            mrrc p15,0,r2,r3,c14;
            str r2,[r1,#24];
            str r3,[r1,#28];
            dmb ishst;
            ldr r6,[r1,#12];
            adds r6,r6,#1;
            str r6,[r1,#12];
            dmb ishst;
        skip_twof_{k}:'''

    skip_zero = f'cmp r4,#0;beq irq_done_{k};' if mode == 'irq94' else ''
    return f'''{prefix}
        push {{r0-r7,r12}};
        mrs r3,apsr;
        push {{r3}};
        {load_vals}
        {skip_zero}
        {c('r0', active_slot)}
        ldr r0,[r0];
        cmp r0,#0;beq irq_done_{k};
        ldr r1,[r0];
        cmp r1,#1;bne irq_done_{k};
        {(c('r1',NEF_OFF)+'ldr r1,[r0,r1];cmp r1,#0;bne irq_done_'+str(k)+';') if NATIVE_NEF else ''}
        {twof_hook}
        ldr r1,[r0,#24];
        cmp r1,#0;bne irq_armed_{k};
        {c('r1', 0xc1f87a74)}
        ldr r1,[r1];
        tst r1,#0xc0000000;
        beq irq_done_{k};
    irq_armed_{k}:
        {c('r1', seq_off)}
        add r1,r0,r1;
        ldrex r6,[r1];
        adds r7,r6,#1;
        strex r2,r7,[r1];
        cmp r2,#0;bne irq_contend_{k};
        mrrc p15,0,r2,r3,c14;
        mrc p15,0,r12,c0,c0,5;
        {c('r7', k | (1 << 24))}
        bfi r7,r12,#16,#8;
        ubfx r1,r6,#0,#10;
        add r1,r1,r1,lsl #1;
        lsls r1,r1,#3;
        {c('r12', ring_off)}
        add r12,r0,r12;
        add r12,r12,r1;
        str r7,[r12];
        str r6,[r12,#4];
        str r2,[r12,#8];
        str r3,[r12,#12];
        str r4,[r12,#16];
        str r5,[r12,#20];
        dmb ishst;
        b irq_done_{k};
    irq_contend_{k}:
        clrex;
        {c('r1', IRQ_CONT_OFF)}
        movs r2,#1;
        str r2,[r0,r1];
    irq_done_{k}:
        pop {{r3}};
        msr apsr_nzcvqg,r3;
        pop {{r0-r7,r12}};
        {suffix}'''


def install_legacy_rate(plan,active_slot):
    rows=[]
    # 1. Type-5 frame rate table check (0x1013f180): bypass zero check when armed & type==5
    s1_site, s1_h = 0x1013f180, '94f83c0088b39749'
    s1_old = bytes.fromhex(s1_h)
    assert plan.image.words(0x1013f3e4, 1) == (0x11c57a5c,)
    s1_dest = plan.address
    s1_asm = f'''
        push {{r1,r2,r3}};
        mrs r3,apsr;
        ldrb.w r0,[r4,#0x3c];
        cmp r0,#0;bne take_13f180;
        {c('r2', active_slot)}
        ldr r2,[r2];cmp r2,#0;beq zero_13f180;
        ldr r1,[r2];cmp r1,#1;bne zero_13f180;
        {c('r1', TWOF_OFF)}
        ldr r1,[r2,r1];cmp r1,#1;bne zero_13f180;
        {c('r1', TWOF_OFF+4)}
        ldr r1,[r2,r1];cmp r1,#2;bne zero_13f180;
        ldrb r2,[r4];cmp r2,#5;bne zero_13f180;
    take_13f180:
        msr apsr_nzcvqg,r3;
        pop {{r1,r2,r3}};
        {c('r1', 0x11c57a5c)}
        {br(0x1013f188)}
    zero_13f180:
        msr apsr_nzcvqg,r3;
        pop {{r1,r2,r3}};
        {br(0x1013f1ea)}
    '''
    plan.alloc(assemble(s1_asm, s1_dest, 256))
    plan.edit(s1_site, jump(s1_site, s1_dest, len(s1_old)), 'C30 2F: type5 table override', s1_old)
    rows.append(dict(kind=201, domain='twof', name='type5_table_override', site=hex(s1_site),
                     original=s1_h, resume=hex(0x1013f188), compare_at=hex(0x1013f188),
                     trampoline=hex(s1_dest | 1), also_records=[]))

    # 2. Type-5 rate lookup (0x1013f198): return 30000 (30.000 fps) when armed & type==5
    s2_site, s2_h = 0x1013f198, '2078fff740fec8b1'
    s2_old = bytes.fromhex(s2_h)
    s2_dest = plan.address
    s2_asm = f'''
        ldrb r0,[r4];
        adr.w lr,rate_ret_13f198;orr.w lr,lr,#1;
        .byte 0x2d,0xe9,0xfc,0x5f;
        {c('lr', 0x1013f19f)}
        {br(0x1013ee22)}
    rate_ret_13f198:
        push {{r1,r2,r3}};
        mrs r3,apsr;
        ldrb r1,[r4];cmp r1,#5;bne rate_done_13f198;
        {c('r2', active_slot)}
        ldr r2,[r2];cmp r2,#0;beq rate_done_13f198;
        ldr r1,[r2];cmp r1,#1;bne rate_done_13f198;
        {c('r1', TWOF_OFF)}
        ldr r1,[r2,r1];cmp r1,#1;bne rate_done_13f198;
        {c('r1', TWOF_OFF+4)}
        ldr r1,[r2,r1];cmp r1,#2;bne rate_done_13f198;
        movw r0,#0x7530;
    rate_done_13f198:
        cmp r0,#0;beq rate_zero_13f198;
        msr apsr_nzcvqg,r3;pop {{r1,r2,r3}};
        {br(0x1013f1a0)}
    rate_zero_13f198:
        msr apsr_nzcvqg,r3;pop {{r1,r2,r3}};
        {br(0x1013f1d4)}
    '''
    plan.alloc(assemble(s2_asm, s2_dest, 256))
    plan.edit(s2_site, jump(s2_site, s2_dest, len(s2_old)), 'C30 2F: type5 30fps override', s2_old)
    rows.append(dict(kind=202, domain='twof', name='type5_30fps_override', site=hex(s2_site),
                     original=s2_h, resume=hex(0x1013f1a0), compare_at=hex(0x1013f1a0),
                     trampoline=hex(s2_dest | 1), also_records=[]))

    return rows


def install(plan, get, record, alloc_cb, burst_cb, post_cb, dma_cb, stop_cb, active_slot, nef_callbacks=None):
    rows = []
    observe_mipu = SERIES == 'v11.2'
    tasks = MIPU_TASKS + WINDOWS if observe_mipu else WINDOWS
    irqs = MIPU_IRQS + IRQ_WINDOWS if observe_mipu else IRQ_WINDOWS
    if observe_mipu:
        assert plan.image.words(0x1011ba28,1)==(0x20380024,)
    for k, name, site, h, mode in tasks:
        old = bytes.fromhex(h)
        end = site + len(old)
        post_c = None
        if k == 31:
            post_c = f'mov r0,r5;ldr r1,[r4,#16];ldr r2,[r4];{call(alloc_cb)}'
        elif k == 39:
            post_c = f'mov r0,r5;ldr r1,[r4,#16];{call(post_cb)}'
        if nef_callbacks and k==92:
            post_c=f'mov r0,r5;ldr r1,[r4];{call(nef_callbacks["nef_on_backend"])}'
        if nef_callbacks and k==8:
            post_c=f'mov r0,r5;ldr r1,[r4,#24];ldr r2,[r4,#20];ldr r3,[r4];{call(nef_callbacks["nef_writer_result"])}'
        probe = tap(get, record, k, post_c=post_c)
        stop = end
        if mode=='mstart':
            assert plan.image.words(0x1011be98,1)==(0x203800ec,)
            replay=c('r3',0x203800ec)+raw(old[2:])+br(end)
        elif mode=='mtail':
            replay=raw(old[:4])+br(0x10218876)
            stop=0x10218876
        elif mode == 'copy':
            replay = raw(old) + br(end)
        elif mode == 'return':
            replay = raw(old[:-2]) + tap(get, record, 204, post_c=f'mov r0,r5;ldr r1,[r4];ldr r2,[r4,#12];{call(dma_cb)}',capture_slot=active_slot) + raw(old[-2:])
            stop = None
        elif mode in ('tg_on','tg_off'):
            probe = ''
            if mode=='tg_on':
                # Tick directly before the OEM kick store. r4/r5 become the
                # captured tick only inside the tap and are restored on return.
                replay = ('push {r4,r5};'+c('r0',0x20063000)+raw(old[2:-6])+
                          'mrrc p15,0,r4,r5,c14;'+raw(old[-6:-2])+tap(get,record,k,capture_slot=active_slot)+
                          'pop {r4,r5};'+raw(old[-2:]))
            else:
                replay = c('r0',0x20063000) + raw(old[2:-2]) + tap(get,record,k,capture_slot=active_slot) + raw(old[-2:])
            stop = None
        elif mode in ('tg_bank','tg_sequence'):
            probe=''
            tail=2 if mode=='tg_bank' else 4
            replay=raw(old[:-tail])+tap(get,record,k,capture_slot=active_slot)+raw(old[-tail:])
            stop=None
        elif mode=='tg_sequence_store':
            probe=''
            replay=raw(old)+tap(get,record,k,capture_slot=active_slot)+br(end)
            stop=None
        elif mode=='native_irq_dispatch':
            # IRQ-safe lookup; original classifier result and bit0 branch.
            probe=tap(get,record,k,capture_slot=active_slot)
            replay=(raw(old[:4])+'bne native_bit0;'+br(0x101214d8)+
                    'native_bit0:'+raw(old[-2:])+br(end))
        elif mode=='native_fatal_stop':
            # Original raw-descriptor branch selects this site. Retain STOP
            # store and r0/r1/flags; only relocate the PC-relative LDR.
            probe=tap(get,record,k,capture_slot=active_slot)
            replay=c('r1',0x20068000)+raw(old[2:])+br(end)
        elif mode == 'pool':
            replay = raw(old[:-4]) + br(0x10199c40)
            stop = 0x10199c40
        elif mode == 'bl':
            stop = {15: 0x101dd502, 31: 0x1014214e, 92: 0x101ece44}[k]
            replay = raw(old[:-4]) + c('lr', end | 1) + br(stop)
        elif mode in ('start', 'stop'):
            stop = 0x10121b5e if k == 85 else 0x10121894
            replay = c('r0', 0xc180663c) + raw(old[2:4]) + br(stop)
        elif mode == 'teardown':
            assert plan.image.words(0x10117ac4, 1) == (0xc2a0d15c,)
            replay = raw(old[:6]) + c('r0', 0xc2a0d15c) + br(end)
        elif mode == 'photo':
            assert plan.image.words(0x10117290, 1) == (0xc18e4e70,)
            replay = raw(old[:4]) + c('r4', 0xc18e4e70) + raw(old[6:]) + br(end)
        elif mode == 'refill':
            assert plan.image.words(0x100b0f24, 1) == (0xc18c74b6,)
            replay = raw(old[:2]) + c('r5', 0xc18c74b6) + raw(old[4:]) + br(end)
        elif mode == 'wait':
            assert plan.image.words(0x100b0644, 1) == (0xc26636a4,)
            replay = raw(old[:2]) + 'cbz r5,noclear;' + c('r0', 0xc26636a4) + raw(old[6:]) + br(end) + 'noclear:' + br(0x100b03ca)
        elif mode == 'launch':
            replay = (raw(old[:2]) + 'adr.w lr,cpu_launched;orr.w lr,lr,#1;' + br(0x100cb75e) +
                      'cpu_launched:' + c('lr', 0x100b4397) + raw(old[6:8]) + br(0x100b432e))
            stop = 0x100b432e
        elif mode == 'bracket':
            assert plan.image.words(0x10117288, 1) == (0xc2a0d15c,)
            assert plan.image.read(0x1011716e, 2) == bytes.fromhex('4c34')
            probe = ''
            replay = (raw(old[:4]) + c('r0', 0xc2a0d15c) + raw(old[6:-4]) + tap(get, record, k) +
                      'adr.w lr,wait_done;orr.w lr,lr,#1;' + br(0x10199eca) +
                      'wait_done:push {r2,r3};mrs r3,apsr;adr.w r2,wait_done;orr.w r2,r2,#1;'
                      'cmp lr,r2;bne native_link;' + c('lr', end | 1) +
                      'native_link:msr apsr_nzcvqg,r3;pop {r2,r3};' + tap(get, record, k + 1) + br(end))
        else:
            raise ValueError(mode)
        dest = plan.address
        plan.alloc(assemble(probe + replay, dest, 512))
        plan.edit(site, jump(site, dest, len(old)), f'C30 observer: {name}', old)
        rows.append(dict(kind=k, domain='task', name=name, site=hex(site), original=h, resume=hex(end),
                         compare_at=hex(stop) if stop is not None else None, trampoline=hex(dest | 1),
                         also_records=[k + 1] if mode == 'bracket' else []))

    for k, name, site, h, mode in irqs:
        old = bytes.fromhex(h)
        end = site + len(old)
        dest = plan.address
        asm = irq_asm(k, name, old, end, mode, active_slot)
        plan.alloc(assemble(asm, dest, 512))
        plan.edit(site, jump(site, dest, len(old)), f'C30 IRQ preack: {name}', old)
        rows.append(dict(kind=k, domain='irq', name=name, site=hex(site), original=h, resume=hex(end),
                         compare_at=hex(end), trampoline=hex(dest | 1), also_records=[]))

    if EXPOSURE_FIX:
        # The still caller does not invoke the fixed-rate shutter helper.
        # Leave the whole native rate/exposure calculation in place.
        assert plan.image.words(0x101151c8,1)==(0xc18e4e18,)
        for kind,site,h,name in [
            (228,0x10114de2,'0446f848a4302af0affd','still_after_native_exposure'),
            (229,0x101401f6,'2de9f04105460f460020','pre_send_shutter_witness')]:
            data=bytes.fromhex(h);dest=plan.address;end=site+len(data)
            gate=tap(get,record,kind,capture_slot=active_slot)
            if kind==228:
                replay=raw(data[:2])+c('r0',0xc18e4e18)+raw(data[4:6])+c('lr',end|1)+br(0x1013f94a)
                compare=0x1013f94a
            else:
                replay=raw(data)+br(end);compare=end
            plan.alloc(assemble(gate+replay,dest,256))
            plan.edit(site,jump(site,dest,len(data)),'C30 exposure: '+name,data)
            rows.append(dict(kind=kind,domain='twof',name=name,site=hex(site),original=h,
                resume=hex(end),compare_at=hex(compare),trampoline=hex(dest|1),also_records=[]))
    else:
        rows.extend(install_legacy_rate(plan,active_slot))

    # Native selector-3 normally ignores a0 when type5 flag+3c is zero. Keep
    # that flag untouched. Only the qualified C30
    # static setup selects the nearest non-short even period (4898 lines).
    # Whole basic block includes both internal joins; no branch enters a literal.
    site=0x1013b60e;end=0x1013b622;old=plan.image.read(site,end-site);dest=plan.address
    lines=((72000000+30*490-1)//(30*490)+1)&~1
    assert lines==4898
    checked_plan=(c('r3',EXP_OFFSET)+'ldr r3,[r2,r3];cmp r3,#0;beq period_original;' if EXPOSURE_FIX else '')
    asm=f'''cmp r1,#4;add r0,r3;beq period_selected;
        cmp r1,#5;bne period_a0;
        period_selected:ldrb.w r1,[r5,#0x3c];
        push {{r2,r3,r6}};mrs r6,apsr;
        {c('r2',active_slot)}ldr r2,[r2];cmp r2,#0;beq period_original;
        ldr r3,[r2];cmp r3,#1;bne period_original;
        {checked_plan}
        {c('r3',TWOF_OFF)}add r2,r2,r3;
        ldr r3,[r2];cmp r3,#1;bne period_original;
        ldr r3,[r2,#4];cmp r3,#2;bne period_original;
        ldr r3,[r2,#156];cmp r3,#0;bne period_original;
        {c('r2',0xc18e4ebc)}cmp r5,r2;bne period_original;
        ldrb r2,[r5];cmp r2,#5;bne period_original;
        ldrh.w r2,[r5,#0xa8];movw r3,#490;cmp r2,r3;bne period_original;
        ldr.w r2,[r5,#0xa0];movw r3,#4896;cmp r2,r3;beq period_c30;
        adds r3,#2;cmp r2,r3;bne period_original;
        period_c30:msr apsr_nzcvqg,r6;pop {{r2,r3,r6}};
        movw r0,#{lines};{br(end)}
        period_original:msr apsr_nzcvqg,r6;pop {{r2,r3,r6}};
        cmp r1,#0;beq period_table;
        period_a0:ldr.w r0,[r5,#0xa0];{br(end)}
        period_table:{br(0x1013b69c)}'''
    # CBZ does not change flags. Restore the original CMP flags after deciding.
    asm=asm.replace('cmp r1,#0;beq period_table;', 'cbz r1,period_table;')
    plan.alloc(assemble(asm,dest,384))
    plan.edit(site,jump(site,dest,len(old)),'C30 static TG period source (global flags preserved)',old)
    rows.append(dict(kind=221,domain='twof',name='type5_static_period_source',site=hex(site),
        original=old.hex(),resume=hex(end),compare_at=hex(end),trampoline=hex(dest|1),also_records=[]))

    # 3. Native event-4 return; the C task must separately await the real DMA
    # witness. body-v72-01 proved this milestone can precede IRQ96.
    s3_site, s3_h = 0x101172b6, 'ff48042182f0a6fd94f82500'
    s3_old = bytes.fromhex(s3_h)
    s3_end = s3_site + len(s3_old)
    s3_dest = plan.address
    s3_asm = f'''
        stmdb sp!,{{r0-r12,lr}};mrs r3,apsr;
        mov r4,sp;bic r6,r4,#7;mov sp,r6;sub sp,#8;str r3,[sp];
        {c('r0', active_slot)}
        ldr r0,[r0];cmp r0,#0;beq skip_burst_b6;
        ldr r1,[r0];cmp r1,#1;bne skip_burst_b6;
        {c('r1', TWOF_OFF)}
        ldr r1,[r0,r1];cmp r1,#1;bne skip_burst_b6;
        ldr r1,[r4,#20];
        {call(burst_cb)}
    skip_burst_b6:
        ldr r3,[sp];mov sp,r4;msr apsr_nzcvqg,r3;ldmia sp!,{{r0-r12,lr}};
        {c('r0', 0xc2a0d15c)}
        movs r1,#4;
        adr.w lr,after_clr_b6;orr.w lr,lr,#1;
        {br(0x10199e0a)}
    after_clr_b6:
        ldrb.w r0,[r4,#0x25];
        {c('lr', 0x101172bf)}
        {br(s3_end)}
    '''
    plan.alloc(assemble(s3_asm, s3_dest, 256))
    plan.edit(s3_site, jump(s3_site, s3_dest, len(s3_old)), 'C30 2F: event4 task admission hook', s3_old)
    rows.append(dict(kind=203, domain='twof', name='twof_run_burst_hook', site=hex(s3_site),
                     original=s3_h, resume=hex(s3_end), compare_at=hex(s3_end),
                     trampoline=hex(s3_dest | 1), also_records=[]))

    # Defer only the normal single-frame-policy STOP, never driver error/abort
    # dispatch at 100b0d22 or manual/native stop paths.
    site=0x100b0c00;old=bytes.fromhex('20680021fff7affe');end=site+len(old);dest=plan.address
    gate=f'''stmdb sp!,{{r0-r12,lr}};mrs r3,apsr;
        mov r4,sp;bic r6,r4,#7;mov sp,r6;sub sp,#8;str r3,[sp];
        {c('r0',active_slot)}ldr r0,[r0];{call(stop_cb)}cmp r0,#1;beq defer_stop;
        ldr r3,[sp];mov sp,r4;msr apsr_nzcvqg,r3;ldmia sp!,{{r0-r12,lr}};
        {raw(old[:4])}{c('lr',end|1)}{br(0x100b0966)}
        defer_stop:ldr r3,[sp];mov sp,r4;msr apsr_nzcvqg,r3;ldmia sp!,{{r0-r12,lr}};
        {raw(old[:4])}{c('lr',end|1)}{br(end)}'''
    plan.alloc(assemble(gate,dest,256));plan.edit(site,jump(site,dest,len(old)),'C3O5 v7 bounded dual-frame normal completion',old)
    rows.append(dict(kind=212,domain='twof',name='normal_single_stop_gate',site=hex(site),original=old.hex(),
                     resume=hex(end),compare_at=hex(end),trampoline=hex(dest|1),also_records=[]))
    return rows


def page_feature(blob, entries, plan, f, resources, allocation_size):
    for name, size in SIZES.items():
        f[name] = plan.alloc(bytes(size))
    base = plan.alloc(blob)
    action, record, alloc_cb, burst_cb, post_cb, dma_cb, stop_cb = (
        base + entries[k] for k in ('observer_action', 'observer_record', 'twof_on_alloc_a', 'twof_run_burst', 'twof_on_post_a', 'twof_dma_program_trace','twof_defer_normal_stop')
    )
    ready = plan.alloc(bytes(4))
    active_slot = plan.alloc(bytes(4))
    if C30_AUTO:
        import c30_menu
        if SERIES: c30_menu=c30_menu.twenty(SERIES)
        action=c30_menu.bridge(plan,f,base,entries,action,active_slot)
    init = plan.address
    plan.alloc(assemble(f'''mov r3,r0;movs r0,#0;cbz r3,bad;
        ldr r2,[r3];cmp r2,#1;bne bad;ldr r2,[r3,#4];cmp r2,#24;blo bad;
        {c('r3',ready)}movs r0,#1;dmb ish;str r0,[r3];bad:bx lr;''', init, 64))
    plan.on_load(init | 1)
    page, state = allocation_size, allocation_size + 44
    if C30_AUTO:
        title=root=resources.alloc(c30_menu.NAME)
        empty=resources.alloc('')
    else: title, root, empty = (resources.alloc(s) for s in (TAG, f'C3O5 v9.2 {FRAMES}F' if NATIVE_NEF else 'C3O5 v10 5F' if PLAIN_NEF else f'C3O5 v8.1 {FRAMES}F', ''))
    texts=('Arm 5F 30fps','Disarm / Stop','Export 5 RAW + trace') if FRAMES==5 else ('Arm DUAL pilot','Disarm / Stop','Export A + B + trace')
    if NATIVE_NEF:texts=('Arm 5F 30fps','Next NEF / Stop','Save trace')
    if PLAIN_NEF:texts=('Arm 5F 30fps','Stop / Freeze','Save next NEF')
    if C30_AUTO:texts=c30_menu.ROWS
    labels = plan.alloc(struct.pack(f'<{len(texts)}I', *(resources.alloc(s) for s in texts)))
    status = ('Off', 'Armed 2F', '2F Captured', 'Saved', 'Camera busy',
              'Export failed', 'Recorder busy', 'No events', 'Not initialized', '2F Failed',
              'A unvalidated', 'Saved, B held','Saved: 2F failed',
              'A: wait DMA', 'Timing mismatch', 'A DMA failed',
              'B DMA failed', 'Bank mismatch', '30fps deadline', 'Capturing')
    if FRAMES==5:
        status=('Off','Armed 5F','5F Captured','Saved','Camera busy','Export failed','Recorder busy',
            'No events','Not initialized','5F Failed','5F review pending','Saved, 5 held','Saved: 5F failed',
            'A: wait DMA','Timing mismatch','A DMA failed','Burst DMA failed','Bank mismatch','30fps deadline','Capturing 5F')
    if NATIVE_NEF:
        status += ('A pending','NEF writing','5 NEF: review','NEF failed','Saved: 5 review',
                   'Save trace first','Saved: next B','Saved: failed','Saved: A pending',
                   'B done: next C','C done: next D','D done: next E','Saved: pending',
                   'No backend','Saved: log loss')
    if PLAIN_NEF:
        status=status[:10]+('5F: freeze','5F: save A','Log: 5F failed')+status[13:]
        status+=('Wait for A NEF','No A NEF','NEF header error','No memory','Check 5F log',
                 'A saved: next B','B saved: next C','C saved: next D','D saved: next E','5 NEF saved','Partial: stop')
    if C30_AUTO:status=c30_menu.STATUS
    statuses = plan.alloc(struct.pack(f'<{len(status)}I', *(resources.alloc(s) for s in status)))
    n = lambda key: call(f[key])
    put = lambda text, at: f"{c('r0',text)}movs r1,#{at};movs r2,#0;{n('text')}"
    codes = {
     'bitrate_get': f"push {{r4,lr}};{n('get')}cmp r0,#0;beq out;{c('r1',state)}add r0,r0,r1;out:pop {{r4,pc}};",
     'bitrate_restore': 'bx lr;',
     'bitrate_labels': f'''push {{r4-r6,lr}};{put(title,TITLE_SLOT)}{put(root,ROOT_SLOT)}movs r5,#0;
       loop:{c('r0',labels)}ldr r0,[r0,r5,lsl #2];add r1,r5,#{LABEL_SLOT};movs r2,#0;{n('text')}
       {c('r0',empty)}add r1,r5,#{MARK_SLOT};movs r2,#0;{n('text')}
       adds r5,#1;cmp r5,#{len(texts)};blo loop;
       {n('bitrate_get')}movs r4,#0;cmp r0,#0;beq put;ldr r4,[r0,#12];
       cmp r4,#{len(status)};it hs;movhs r4,#0;
       put:{c('r0',statuses)}ldr r0,[r0,r4,lsl #2];movs r1,#{CURRENT_SLOT};movs r2,#0;{n('text')}
       movs r0,#0;pop {{r4-r6,pc}};''',
     'bitrate_open': f'''push {{r4,lr}};{n('ensure')}cmp r0,#0;beq out;
       {list_top(page)}movs r0,#2;movw r1,#{PAGE_INDEX};{call(0x1045f732)}
       {n('get')}{c('r1',page)}add r0,r0,r1;IDS;ldr r1,[r1];{call(0x1045d54c)}
       out:movs r0,#0;pop {{r4,pc}};''',
     'bitrate_action': f'''push {{r4-r6,lr}};mov r4,r0;ldrh r5,[r4,#22];ldrh r0,[r4,#24];add r5,r0;
       cmp r5,#{len(texts)-1};bhi out;{n('bitrate_get')}cmp r0,#0;beq out;{c('r2',ready)}ldr r2,[r2];cmp r2,#1;bne noinit;
       mov r1,r5;{c('r2',active_slot)}{call(action)}b back;noinit:movs r2,#8;str r2,[r0,#12];back:
       mov r0,r4;{n('page_return')}out:movs r0,#0;pop {{r4-r6,pc}};''',
    }
    return dict(page_offset=page, state_offset=state, allocation_size=state + STATE, default=0,
                codes=codes, action=action, record=record, alloc_cb=alloc_cb, burst_cb=burst_cb, post_cb=post_cb, dma_cb=dma_cb, stop_cb=stop_cb,
                nef_callbacks={k:base+entries[k] for k in NEF_ENTRIES} if NATIVE_NEF else None,
                init=init, ready=ready, active_slot=active_slot)


def finish(plan, f, page, ids):
    ptr = plan.alloc(struct.pack(f'<{len(ids)}I', *ids))
    for key, text in page['codes'].items():
        plan.put(f[key], assemble(text.replace('IDS;', c('r1', ptr)), f[key], SIZES[key]))
    hooks = install(plan, f['bitrate_get'], page['record'], page['alloc_cb'], page['burst_cb'], page['post_cb'], page['dma_cb'], page['stop_cb'], page['active_slot'],page['nef_callbacks'])
    if NATIVE_NEF:
        raise ValueError("Native v9 not supported")
    branch_audit=audit_hook_branches(plan.image,hooks)
    plan.features['burst_observer'] = dict(
        page_index=PAGE_INDEX, state_offset=page['state_offset'], hooks=hooks,
        action=hex(page['action'] | 1), record=hex(page['record'] | 1),
        alloc_cb=hex(page['alloc_cb'] | 1), burst_cb=hex(page['burst_cb'] | 1),
        post_cb=hex(page['post_cb'] | 1), dma_cb=hex(page['dma_cb'] | 1),
        stop_cb=hex(page['stop_cb'] | 1),
        init=hex(page['init'] | 1), ready=hex(page['ready']), active_slot=hex(page['active_slot']),
        layout='C3O5', cap=CAP, cap_tg=CAP_TG, cap_g0=CAP_G0, default_enabled=False,
        irq_hooks=True, irq_preack_only=True, two_frame_active=True,
        type5_fps=30000, twof_offset=TWOF_OFF, raw_extent=31315200,
        native_nef=NATIVE_NEF,nef_extension_offset=NEF_OFF if NATIVE_NEF else None,
        nef_callbacks={k:hex(v|1) for k,v in page['nef_callbacks'].items()} if NATIVE_NEF else {},
        iteration=(SERIES or '10.2-exposure') if EXPOSURE_FIX else '10.1-c30' if C30_AUTO else '9.2-nef-aux3' if NATIVE_NEF else '10-plain' if PLAIN_NEF else '8.1', frame_count=FRAMES, raw_prefix='FT' if SERIES else 'F5' if FRAMES==5 else 'F2',
        fatal_latch='Original raw predicate 10121e56 -> actual STOP store at 10121e64; generic category is telemetry only',
        prepare_b=PREPARE_B, b_capture_attempt_enabled=True,
        physical_exposure_validation_required=True,
        b_trigger=f'{FRAMES-1} additional OEM static TG cycles; no repeated clock-enable kick',
        frame_boundary='TG87 bit7 after OEM static command plus TG86 frame edge; optical phase uncalibrated',
        timing_lines=4898,nominal_period_ticks=1600013,nominal_period_ms=4898*490/72000,
        event4_is_dma_fence=False, a_wait='yielding within original 30fps deadline',
        b_admission='native static controls + consistent period + fresh per-frame notifications',
        native_irq_not_dma_eof=True,
        branch_audit=branch_audit,
        arm_changes_sensor=False, capture_activation='qualified OEM full-size RAW allocation',
        tg_telemetry='RAM operands only; no added peripheral reads', dma_telemetry='native CPU store-boundary operands, latch unproven',
        success_state_reachable=False, b_release='native RAW-pool return required; native metadata caches retained by OEM' if NATIVE_NEF else 'quarantine until power cycle',
        burst_ledger=dict(offset=576,stride=72,capacity=FRAMES,queued_offset=576+72*FRAMES,notified_offset=580+72*FRAMES,
            failed_index_offset=588+72*FRAMES,target_offset=592+72*FRAMES,end_mask_offset=596+72*FRAMES),
        full_payload_bytes=FRAMES*31315200,private_lease_count=FRAMES+1,
        unsubmitted_release='before returning from allocation failure or while idle before freezing',
        c30_auto=C30_AUTO,exposure_rebase=EXPOSURE_FIX,
        export_mode='20 NEF, serial JPEG_CODEC previews for B-T' if SERIES=='v11.1' else '20 NEF, post-save JPEG_CODEC probe' if SERIES else 'automatic C3T + 5 uncompressed NEF after snapshot and stock writer' if C30_AUTO else 'native NEF + C3T/N5J only' if NATIVE_NEF else 'uncompressed NEF + C3T, one per tap' if PLAIN_NEF else 'bare RAW + C3T',
        native_nef_ready_for_camera=False if NATIVE_NEF else None,
        native_nef_remaining='Original sensor-to-NEF encoder/preview/EXIF output and full-file decode not validated' if NATIVE_NEF else None,
        native_nef_recipe='native I/M deep clones; per-frame 10142116 kind3 before DCF; serialized 1036297a fresh plans -> 1021e6cc; verified capture checkpoint before B; one explicit menu submission per retired predecessor; no re-entry from free' if NATIVE_NEF else None,
        submitted_release='Native B-E RAW returns + A_copy release; native cached I/M/J remain OEM-owned' if NATIVE_NEF else 'B onward and ready A_copy held until power cycle' if FRAMES in (5,20) else 'B held; A_copy freed after export')


def inputs():
    stock = STOCK.read_bytes()
    resident = card.load_resident(DISK / 'EG209020.BIN', DISK / 'EG209020.json')
    if sha(stock) != STOCK_SHA or resident.identity != RESIDENT_ID or sha(resident.image) != RESIDENT_SHA or resident.capabilities['init_abi'] != 1:
        raise ValueError('Pinned stock/resident mismatch')
    return stock, resident


def build(blob, entries):
    stock, resident = inputs()
    reports = {}

    def feature(p, f, r, a):
        return page_feature(blob, entries, p, f, r, a)

    def selected(source, preset, *, card, tail_base, resident, resident_id, **kw):
        assert card and preset == 'c30-observer'
        plan = Plan(source, card=True, tail_base=tail_base, resident=resident)
        from z30_extensions.features.menu import text as ui_text
        if C30_AUTO:from c30_menu import I18N
        if SERIES:
            from c30_menu import twenty
            I18N=twenty(SERIES).I18N
        with patch.dict(ui_text.TRANSLATIONS,I18N if C30_AUTO else {}), patch.multiple(slot, PAGE_INDEX=PAGE_INDEX, ROWS=2 if C30_AUTO else 3, TITLE_SLOT=TITLE_SLOT, ROOT_SLOT=ROOT_SLOT,
                            LABEL_SLOT=LABEL_SLOT, MARK_SLOT=MARK_SLOT, CURRENT_SLOT=CURRENT_SLOT,
                            prepare=feature, finish=finish, create=True):
            menu.add(plan, sound=False, cmos_dump=True, resident_id=resident_id, build_tag=TAG, feature_count=1)
        reports[tail_base] = plan.features
        return plan, dict(features=plan.features)

    with patch.object(card, 'build', selected):
        plan, report = card.build_card(stock, 'c30-observer', resident, ready_banner=False)
    package = card.pack(plan)
    back = card.parse(package)
    assert back.tail == plan.tail and back.init == plan.init and len(back.init) == 1 and back.resident_id == RESIDENT_ID
    report['card'].update(code_targets=sum(e.address < card.DRAM_END for e in back.edits),
                          ram_targets=sum(e.address >= card.RAM_LO for e in back.edits))
    report.update(features=reports[card.LINK_BASE], build=TAG, link_base=hex(card.LINK_BASE), resident_id=hex(RESIDENT_ID),
                  wl_patch_bytes=len(package), sha256=sha(package), resident_sha256=RESIDENT_SHA, stock_sha256=STOCK_SHA,
                  payload_sha256=sha(blob), upstream_commit=PIN,
                  section_formats=[1, 2, 3, 4])
    return package, report


def main():
    global PREPARE_B, TAG, FRAMES, NATIVE_NEF, STATE, PLAIN_NEF, C30_AUTO, CURRENT_SLOT, EXPOSURE_FIX
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--out', type=Path, required=True)
    ap.add_argument('--prepare-b', action='store_true', default=True, help='Compatibility flag; DUAL always prepares B')
    ap.add_argument('--frames',type=int,choices=[2,5,20],default=2)
    ap.add_argument('--series',choices=['v11.0','v11.1','v11.2'])
    ap.set_defaults(native_nef=False)
    ap.add_argument('--plain-nef',action='store_true',help='v10 uncompressed TIFF RAW12 NEF, no native B-E job')
    ap.add_argument('--c30',action='store_true')
    ap.add_argument('--exposure-fix',action='store_true',help='v10.2 C30 stock still shutter plan')
    a = ap.parse_args()
    if a.series:
        if a.frames != 20 or not a.exposure_fix: ap.error('v11 requires 20 frames and the exposure fix')
        configure_twenty(a.series)
    elif a.native_nef or a.frames != 5 or not (a.exposure_fix or a.c30):
        ap.error('Only C30 v10.2 and its v10.1 offline control are supported.')
    EXPOSURE_FIX=a.exposure_fix
    C30_AUTO=a.c30 or EXPOSURE_FIX
    if C30_AUTO:
        global MARK_SLOT
        MARK_SLOT,CURRENT_SLOT=page_slots('video',2)[-2:]
    PLAIN_NEF=a.plain_nef or C30_AUTO
    if PLAIN_NEF and (a.frames not in (5,20) or a.native_nef):ap.error('--plain-nef requires --frames 5 or 20 without --native-nef')
    PREPARE_B=a.prepare_b
    assert PREPARE_B,'DUAL pilot requires --prepare-b'
    FRAMES=a.frames
    NATIVE_NEF=a.native_nef
    assert not NATIVE_NEF or FRAMES==5
    TAG='C30 '+SERIES if SERIES else 'C30 v10.2' if EXPOSURE_FIX else 'C30 v10.1' if C30_AUTO else f'C3O5 v9.2 {FRAMES}F NEF lab' if NATIVE_NEF else 'C3O5 v10 5F NEF' if PLAIN_NEF else f'C3O5 v8.1 {FRAMES}F 30fps'
    assert subprocess.check_output(['git', '-C', str(UP), 'rev-parse', 'HEAD'], text=True).strip() == PIN
    out = a.out.resolve()
    if SERIES:
        if out != (HERE/'v11/output'/SERIES/'candidate').resolve():
            raise ValueError('Use the matching v11 output directory')
    elif PLAIN_NEF and (HERE/('v10.2' if EXPOSURE_FIX else 'v10.1' if C30_AUTO else 'v10')).resolve() not in out.parents:
        raise ValueError('Use a fresh v10 output directory')
    if NATIVE_NEF and out in ((HERE/'v9/candidate-5f-nef').resolve(),(HERE/'v9.1/candidate-5f-nef').resolve()):
        raise ValueError('Preserve the physical v9 artifact. Use build_nef_v92.ps1 instead.')
    out.mkdir(parents=True, exist_ok=True)
    build_dir=(HERE/'v11' if SERIES else HERE)/'build'
    blob = (build_dir/'observer.code').read_bytes()
    symbols={t[-1]:int(t[0],16) for row in (build_dir/'symbols.txt').read_text().splitlines()
             if len(t:=row.split())==3}
    assert struct.unpack_from('<I',blob,symbols['observer_prepare_b'])[0]==int(PREPARE_B), 'Compile-time Stage / builder mismatch'
    assert struct.unpack_from('<I',blob,symbols['observer_capture_frames'])[0]==FRAMES,'Compile-time frame count / builder mismatch'
    assert struct.unpack_from('<I',blob,symbols['observer_native_nef'])[0]==int(NATIVE_NEF),'Compile-time NEF mode / builder mismatch'
    assert ('observer_plain_nef' in symbols)==PLAIN_NEF, 'Wrong serializer build'
    assert ('observer_auto' in symbols)==C30_AUTO
    assert ('observer_exposure' in symbols)==EXPOSURE_FIX
    if SERIES:
        assert struct.unpack_from('<I',blob,symbols['observer_state_bytes'])[0] <= STATE
        assert ('C30 '+SERIES.replace('.', '')+' A;').encode() in blob, 'JPEG backend mismatch'
    entries = {t[-1]: int(t[0], 16) for row in (build_dir/'symbols.txt').read_text().splitlines()
               if len(t := row.split()) == 3 and t[-1] in ('observer_action', 'observer_record', 'twof_on_alloc_a', 'twof_run_burst','twof_on_post_a','twof_dma_program_trace','twof_defer_normal_stop',*(NEF_ENTRIES if NATIVE_NEF else ()),*(('c30_worker','c30_entry') if C30_AUTO else ()))}
    assert len(entries) == 7+2*int(C30_AUTO)+len(NEF_ENTRIES)*int(NATIVE_NEF) and all(not x & 1 and x < len(blob) for x in entries.values())
    package, report = build(blob, entries)
    (out / 'WL.PATCH').write_bytes(package)
    (out / 'build-report.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(dict(report['card'], sha256=report['sha256'], bytes=len(package))))


if __name__ == '__main__':
    main()
