"""Build standalone WL.PATCH for Route B (C20 60F + R2+R3 Dual-Core MIPU + 2-Slot Pool 8+9 + 0x113 JPEG_CODEC)."""
from pathlib import Path
import json
import os
import struct
import subprocess
import sys
from unittest.mock import patch

root = Path(__file__).resolve().parent
lab = Path(r"D:\project\Z30\c30-two-frame-a2")
sys.path[:0] = [str(root.parent/"c20_v25"),str(lab / "v11.2"), str(lab), str(root)]
import build_observer as b  # noqa: E402
import c30_menu as ui  # noqa: E402
import c30_r2r3_menu as r2r3_ui  # noqa: E402
from z30_extensions.assembly import assemble, constant as c, invoke, jump  # noqa: E402
from z30_extensions.patch import Edit  # noqa: E402

out = root / "candidate"

from z30_extensions.features.card.ready_banner import hook_draw_call, ENTRY as DRAW_ENTRY
HOOK_A_ADDR = 0x100A30E2
HOOK_A_ORIG = bytes.fromhex("d5f87403c8b1002007f0eafc")
HOOK_A_RET = 0x100A30EE
HOOK_D_ADDR = 0x1009DF34
HOOK_D_ORIG = bytes.fromhex("c64900200cf094fb")
HOOK_D_RET = 0x1009DF3C

EVF_CFG_ADDR = 0x1009A330  # 12 B: ldr r1,[pc,#0x338]; movs r0,#0; ldr r2,[pc,#0x338]; subs r1,#4; bl 0x100aa5ce
EVF_CFG_ORIG = bytes.fromhex("ce490020ce4a091f10f049f9")
EVF_CFG_RET = 0x1009A33C

UI_CONT_ADDR = 0x1045A7F8  # 8 B call-free post-BL block of ui_get_rel (0x1045a7f2, covers all 21 UI/Display callers!)
UI_CONT_ORIG = bytes.fromhex("0446624800888005")
UI_CONT_RET = 0x1045A800

CAP_CONT_ADDR = 0x10222508  # 26 B call-free unified S+H+ decision block before bx lr @ 0x10222522
CAP_CONT_ORIG = bytes.fromhex("0bd0012a03d0022a01d0032a05d1497f052902d0062900d00120")
CAP_CONT_RET = 0x10222522

def verify_orig_bytes():
    eg = Path(os.getenv(
        "Z30_EG",
        r"D:\project\Z30patch\zmod-recovery-20261117\runs\verified-redraw-v4\recovery\EG209020.BIN",
    )).read_bytes()
    base = 0x10020000
    for name, addr, expected in (
        ("HOOK_A", HOOK_A_ADDR, HOOK_A_ORIG),
        ("HOOK_D", HOOK_D_ADDR, HOOK_D_ORIG),
        ("EVF_CFG", EVF_CFG_ADDR, EVF_CFG_ORIG),
        ("UI_CONT", UI_CONT_ADDR, UI_CONT_ORIG),
        ("CAP_CONT", CAP_CONT_ADDR, CAP_CONT_ORIG),
        ("OEM EVF dual entry",0x1009df20,bytes.fromhex("98f1b9fee8b1706ed8b1")),
        ("after OFF",0x101172fc,bytes.fromhex("ee4940ea0504ee48f022")),
        ("OFF literals",0x101176b8,bytes.fromhex("784e8ec168cfa0c2")),
    ):
        actual = eg[addr - base : addr - base + len(expected)]
        assert actual == expected, f"{name} mismatch @ {addr:#x}: {actual.hex()} != {expected.hex()}"


def emit_r2r3_hooks(plan, f, base, entries, active_slot):
    hook_mipu = base + entries["hook_mipu"]
    hook_evf_update = base + entries["hook_evf_update"]

    # No stock BL can return inside the new window. Keep the original
    # register setup for Q1 and observe its return at 30E2.
    asm_a=(
        "push {r1-r12,lr};mrs r9,apsr;mov r10,sp;bic r11,r10,#7;mov sp,r11;"
        "mov r6,r0;mov r7,r4;mov r8,r5;"
        f"{invoke(f['bitrate_get'])}mov r1,r6;mov r2,r8;mov r3,r7;{invoke(hook_mipu)}"
        "mov sp,r10;msr apsr_nzcvqg,r9;pop {r1-r12,lr};"
        "cbnz r0,stock_other;"+b.br(0x100a311c)
        +"stock_other:movs r0,#0;"+c('lr',HOOK_A_RET|1)+b.br(0x100aaac2))
    tramp_a=plan.alloc(assemble(asm_a,plan.address,144))
    patch_a=jump(HOOK_A_ADDR,tramp_a,len(HOOK_A_ORIG))
    plan.edit(HOOK_A_ADDR,patch_a,"F60: stock Q1 return",HOOK_A_ORIG)
    asm_d=(c("r1",0xc23469bc)+"movs r0,#0;"
           "push {r1-r12,lr};mrs r9,apsr;mov r10,sp;bic r11,r10,#7;mov sp,r11;"
           f"{invoke(f['bitrate_get'])}movs r1,#0;{c('r2',0xc23469bc)}{invoke(hook_evf_update)}"
           "mov sp,r10;msr apsr_nzcvqg,r9;pop {r1-r12,lr};"
           +c('lr',HOOK_D_RET|1)+b.br(HOOK_D_RET))
    tramp_d=plan.alloc(assemble(asm_d,plan.address,144))
    patch_d=jump(HOOK_D_ADDR,tramp_d,len(HOOK_D_ORIG))
    plan.edit(HOOK_D_ADDR,patch_d,"F60: EVF update",HOOK_D_ORIG)

    site=0x101172fc
    old=bytes.fromhex("ee4940ea0504ee48f022")
    asm=(
        "stmdb sp!,{r0-r12,lr};mrs r3,apsr;mov r4,sp;bic r6,r4,#7;mov sp,r6;sub sp,#8;str r3,[sp];"
        f"{c('r0',active_slot)}ldr r0,[r0];cmp r0,#0;beq restore_off;ldr r1,[r4];"
        f"{invoke(base+entries['after_tg_off'])}"
        "restore_off:ldr r3,[sp];mov sp,r4;msr apsr_nzcvqg,r3;ldmia sp!,{r0-r12,lr};"
        f"{c('r1',0xc18e4e78)}orr.w r4,r0,r5;{c('r0',0xc2a0cf68)}movs r2,#0xf0;{b.br(site+10)}"
    )
    dest=plan.alloc(assemble(asm,plan.address,160))
    plan.edit(site,jump(site,dest,len(old)),"Wait after OEM TG OFF",old)

    def obs_pre(fn_sym, label):
        return (
            "stmdb sp!,{r0-r12,lr};mrs r3,apsr;mov r4,sp;bic r6,r4,#7;mov sp,r6;sub sp,#8;str r3,[sp];"
            f"{c('r0',active_slot)}ldr r0,[r0];cmp r0,#0;beq {label};ldr r1,[r4];"
            f"{invoke(base+entries[fn_sym])}"
            f"{label}:ldr r3,[sp];mov sp,r4;msr apsr_nzcvqg,r3;ldmia sp!,{{r0-r12,lr}};"
        )

    # EVF_CFG_CALL: 0x1009a330 (12 B) -> observe 0x100aa5ce(0, 0xc23469bc, 0x10098f61)
    asm_cfg = (
        obs_pre("obs_evf_cfg_enter", "c_skip1")
        + f"movs r0,#0;{c('r1',0xC23469BC)}{c('r2',0x10098F61)}"
        + f"{invoke(0x100AA5CF)}"
        + f"{b.br(EVF_CFG_RET)}"
    )
    t_cfg = plan.alloc(assemble(asm_cfg, plan.address, 256))
    plan.edit(EVF_CFG_ADDR, jump(EVF_CFG_ADDR, t_cfg, len(EVF_CFG_ORIG)), "D41: obs EVF_CFG", EVF_CFG_ORIG)

    def result_tap(site, kind, before, replay):
        old=bytes.fromhex(before)
        assert plan.image.read(site,len(old))==old
        asm=("stmdb sp!,{r0-r12,lr};mrs r3,apsr;mov r4,sp;bic r6,r4,#7;mov sp,r6;sub sp,#8;str r3,[sp];"
             f"{c('r0',active_slot)}ldr r0,[r0];cmp r0,#0;beq result_out;"
             f"ldr r1,[r4];ldr r2,[r4,#52];movs r3,#{kind};{invoke(base+entries['obs_oem_result'])}"
             "result_out:ldr r3,[sp];mov sp,r4;msr apsr_nzcvqg,r3;ldmia sp!,{r0-r12,lr};"
             +replay+b.br(site+len(old)))
        dest=plan.alloc(assemble(asm,plan.address,160))
        label=f"F60: observe OEM result {kind}"
        plan.edit(site,jump(site,dest,len(old)),label,old)
        return dict(name=label,addr=hex(site),bytes=len(old),tramp=hex(dest),ret=hex(site+len(old)))
    dispatch_1=result_tap(0x100efa74,1,"feb5d24a0446ce4d",
        "push {r1-r7,lr};"+c('r2',0x114ea154)+"mov r4,r0;"+c('r5',0xc18a6380))
    dispatch_2=result_tap(0x100efb4c,2,"0eb578b39b4b9849",
        "push {r1-r3,lr};cbnz r0,dispatch_nonzero;"+b.br(0x100efbb0)
        +"dispatch_nonzero:"+c('r3',0x114ea154)+c('r1',0xc18a6380))
    def display_tap(site,kind,before,replay):
        old=bytes.fromhex(before)
        assert plan.image.read(site,len(old))==old
        get_state=invoke(f["bitrate_get"]) if kind else c("r0",active_slot)+"ldr r0,[r0];"
        draw=("mov r0,r5;"+invoke(base+entries["view_service"])) if kind else ""
        asm=("stmdb sp!,{r0-r12,lr};mrs r3,apsr;mov r4,sp;bic r6,r4,#7;mov sp,r6;sub sp,#8;str r3,[sp];"
             f"{get_state}cmp r0,#0;beq d_out;mov r5,r0;"
             f"ldr r1,[r4];movs r2,#{kind};{invoke(base+entries['obs_display'])}{draw}"
             "d_out:ldr r3,[sp];mov sp,r4;msr apsr_nzcvqg,r3;ldmia sp!,{r0-r12,lr};"
             +replay)
        dest=plan.alloc(assemble(asm,plan.address,160))
        label=f"V66: observe display {kind}"
        if kind==1:
            entry=hook_draw_call(plan,dest,label)
            assert entry
            return dict(name=label,addr=hex(DRAW_ENTRY),bytes=10,tramp=hex(entry),ret="stock_wrapper")
        plan.edit(site,jump(site,dest,len(old)),label,old)
        return dict(name=label,addr=hex(site),bytes=len(old),tramp=hex(dest),ret=hex(site+len(old)))
    gpu=display_tap(0x1055d112,0,"70b50c46054625f031f8",
        "push {r4,r5,r6,lr};mov r4,r1;mov r5,r0;"+c("lr",0x1055d11d)+b.br(0x1058217e))
    icon=display_tap(0x103bc4d0,1,"bbf0e4fb17b000bd",
        invoke(0x10477c9d)+"add sp,#0x5c;pop {pc};")
    # Never displace an interior BL return. Wait is the final instruction;
    # the 0x1009a4ba clear and 0x1009a4c2 resume BL stay in the stock ROM.
    def watch(addr,raw,asm,name):
        old=bytes.fromhex(raw)
        assert plan.image.read(addr,len(old))==old
        stub=plan.alloc(assemble(asm+b.br(addr+len(old)),plan.address,320))
        plan.edit(addr,jump(addr,stub,len(old)),"F60: "+name,old)
        return dict(name=name,addr=hex(addr),bytes=len(old),tramp=hex(stub),ret=hex(addr+len(old)))
    wait=watch(0x1009a4aa,"6f48002243462021fff00afd",
        obs_pre('obs_wait_in','wait1')+c('r0',0xc2345a08)+"movs r2,#0;mov r3,r8;movs r1,#0x20;"
        +invoke(0x10199ecb)+obs_pre('obs_wait_out','wait2')+c('lr',0x1009a4b7),'wait20')
    start=watch(0x100aa62c,'70b5c0eb0014c64a04ebc014',obs_pre('obs_resume_in','resume1')
        +"push {r4,r5,r6,lr};rsb r4,r0,r0,lsl #4;"+c('r2',0xc236bb98)
        +"add.w r4,r4,r0,lsl #7;",'resume_start')
    end=watch(0x1009a4c6,'022c4ff010064ff01405',obs_pre('obs_resume_out','resume2')
        +"cmp r4,#2;mov.w r6,#0x10;mov.w r5,#0x14;",'resume_return')
    evf_cb=watch(0x10098f60,'2de9f041704c0e46734a',
        "stmdb sp!,{r0-r12,lr};mrs r3,apsr;mov r4,sp;bic r6,r4,#7;mov sp,r6;sub sp,#8;str r3,[sp];"
        f"{c('r0',active_slot)}ldr r0,[r0];cmp r0,#0;beq cb_skip;ldr r1,[r4];ldr r2,[r4,#4];"
        f"{invoke(base+entries['obs_evf_cb'])}"
        "cb_skip:ldr r3,[sp];mov sp,r4;msr apsr_nzcvqg,r3;ldmia sp!,{r0-r12,lr};"
        "push.w {r4,r5,r6,r7,r8,lr};"+c('r4',0xc1885e30)+"mov r6,r1;"+c('r2',0x42182033),'evf_dft_cb')
    de2a=watch(0x1009de2a,'2de9fe4305464ff00008',obs_pre('obs_de2a','de2a_skip')
        +"push.w {r1,r2,r3,r4,r5,r6,r7,r8,sb,lr};mov r5,r0;mov.w r8,#0;",'evf_de2a')

    # V93: ui_get_rel (0x1045a7f2) -> return H+ (3) for all 21 UI/Display callers when C20 is armed in S mode!
    asm_ui_cont = (
        "mov r4,r0;cmp r4,#0;bne gr_done;"
        f"{c('r0', active_slot)}ldr r0,[r0];cmp r0,#0;beq gr_done;"
        f"{invoke(base + entries['hook_ui_is_cont'])}"
        "cmp r0,#0;beq gr_done;movs r4,#3;"
        f"gr_done:{c('r0', 0xC181B4B4)}ldrh r0,[r0];lsls r0,r0,#0x16;{b.br(UI_CONT_RET)}"
    )
    t_ui_cont = plan.alloc(assemble(asm_ui_cont, plan.address, 128))
    plan.edit(UI_CONT_ADDR, jump(UI_CONT_ADDR, t_ui_cont, len(UI_CONT_ORIG)), "V93: ui_get_rel S->H+ all display", UI_CONT_ORIG)

    asm_cap_cont = (
        "push {r4,lr};mov r4,r1;"
        f"{c('r0', active_slot)}ldr r0,[r0];cmp r0,#0;beq cc_stock;"
        "mov r1,r2;ldrb r2,[r4,#0x1d];"
        f"{invoke(base + entries['hook_cap_is_cont'])}"
        "pop {r4,pc};"
        "cc_stock:cmp r2,#1;blo cc_ret0;cmp r2,#3;bhi cc_ret0;"
        "ldrb r1,[r4,#0x1d];cmp r1,#5;beq cc_ret0;cmp r1,#6;beq cc_ret0;"
        "movs r0,#1;pop {r4,pc};"
        "cc_ret0:movs r0,#0;pop {r4,pc};"
    )
    t_cap_cont = plan.alloc(assemble(asm_cap_cont, plan.address, 128))
    plan.edit(CAP_CONT_ADDR, jump(CAP_CONT_ADDR, t_cap_cont, len(CAP_CONT_ORIG)), "V92: cap_is_cont unified S->H+ & suppress hijack", CAP_CONT_ORIG)

    return [wait,start,end,evf_cb,de2a,gpu,icon,dispatch_1,dispatch_2,
        {"name":"after_tg_off","addr":hex(site),"bytes":10,"tramp":hex(dest),"ret":hex(site+10)},
        {"name": "mipu_enq", "addr": hex(HOOK_A_ADDR), "bytes": len(patch_a), "tramp": hex(tramp_a), "ret": hex(HOOK_A_RET)},
        {"name": "evf_update", "addr": hex(HOOK_D_ADDR), "bytes": len(patch_d), "tramp": hex(tramp_d), "ret": hex(HOOK_D_RET)},
        {"name": "evf_cfg", "addr": hex(EVF_CFG_ADDR), "bytes": len(EVF_CFG_ORIG), "tramp": hex(t_cfg), "ret": hex(EVF_CFG_RET)},
        {"name": "ui_is_cont", "addr": hex(UI_CONT_ADDR), "bytes": len(UI_CONT_ORIG), "tramp": hex(t_ui_cont), "ret": hex(UI_CONT_RET)},
        {"name": "cap_is_cont", "addr": hex(CAP_CONT_ADDR), "bytes": len(CAP_CONT_ORIG), "tramp": hex(t_cap_cont), "ret": hex(CAP_CONT_RET)},
    ]


def build():
    verify_orig_bytes()
    os.chdir(root)
    subprocess.run(["wsl", "--exec", "bash", "build.sh"], check=True)
    assert subprocess.check_output(["git", "-C", str(b.UP), "rev-parse", "HEAD"], text=True).strip() == b.PIN

    blob = (root / "patch.code").read_bytes()
    entries = {t[2]: int(t[0], 16) for line in (root / "symbols.txt").read_text().splitlines() if len(t := line.split()) == 3}
    req_syms = (
        "observer_action",
        "observer_record",
        "twof_on_alloc_a",
        "twof_run_burst",
        "twof_on_post_a",
        "twof_dma_program_trace",
        "twof_defer_normal_stop",
        "c30_entry",
        "c30_worker",
        "jpg_entry",
        "jpeg_worker", "jpg2_entry", "jpg2_worker", "sd_worker", "sd_entry", "view_entry", "view_worker", "ipu_scale_cb",
        "hook_mipu",
        "hook_evf_update",
        "hook_ui_is_cont",
        "hook_cap_is_cont",
        "obs_evf_cfg_enter","obs_wait_in","obs_wait_out","obs_resume_in","obs_resume_out",
        "obs_evf_cb","obs_de2a",
        "obs_display",
        "view_service",
        "obs_oem_result",
        "usb_cmd",
        "observer_capture_frames",
        "observer_state_bytes",
        "observer_exp_b8_off",
        "observer_tg_lines_off",
    )
    for k in req_syms:
        assert k in entries, f"Missing symbol {k}"

    frames = struct.unpack_from("<I", blob, entries["observer_capture_frames"])[0]
    state_bytes = struct.unpack_from("<I", blob, entries["observer_state_bytes"])[0]
    exp_b8_off = struct.unpack_from("<I", blob, entries["observer_exp_b8_off"])[0]
    tg_lines_off = struct.unpack_from("<I", blob, entries["observer_tg_lines_off"])[0]
    assert frames == 25, f"Expected 25 ring frames, got {frames}"
    assert state_bytes <= 163840

    hook_meta_holder = {}
    orig_install = b.install

    def custom_install(plan, get, record, alloc_cb, burst_cb, post_cb, dma_cb, stop_cb, active_slot, nef_callbacks=None):
        rows = orig_install(plan, get, record, alloc_cb, burst_cb, post_cb, dma_cb, stop_cb, active_slot, nef_callbacks)
        # Patch type5_static_period_source's checked_plan exp_b8 offset from 107996 to our actual exp_b8_off
        site = 0x1013B60E
        end = 0x1013B622
        old = plan.image.read(site, end - site)
        lines = ((72000000 + 20 * 490 - 1) // (20 * 490) + 1) & ~1
        assert lines == 7348
        asm = f'''cmp r1,#4;add r0,r3;beq period_selected;
            cmp r1,#5;bne period_a0;
            period_selected:ldrb.w r1,[r5,#0x3c];
            push {{r2,r3,r6}};mrs r6,apsr;
            {c('r2',active_slot)}ldr r2,[r2];cmp r2,#0;beq period_original;
            ldr r3,[r2];cmp r3,#1;bne period_original;
            {c('r3',exp_b8_off)}ldr r3,[r2,r3];cmp r3,#0;beq period_original;
            {c('r3',tg_lines_off)}ldr r3,[r2,r3];cmp r3,#0;beq period_original;
            push {{r3}};
            {c('r3',b.TWOF_OFF)}add r2,r2,r3;
            ldr r3,[r2];cmp r3,#1;bne period_fail_pop;
            ldr r3,[r2,#4];cmp r3,#2;bne period_fail_pop;
            {c('r2',0xc18e4ebc)}cmp r5,r2;bne period_fail_pop;
            ldrb r2,[r5];cmp r2,#5;bne period_fail_pop;
            ldrh.w r2,[r5,#0xa8];movw r3,#490;cmp r2,r3;bne period_fail_pop;
            ldr.w r2,[r5,#0xa0];movw r3,#4896;cmp r2,r3;beq period_c30;
            movw r3,#{lines};cmp r2,r3;bne period_fail_pop;
            period_c30:pop {{r0}};msr apsr_nzcvqg,r6;pop {{r2,r3,r6}};
            {b.br(end)}
            period_fail_pop:pop {{r3}};
            period_original:msr apsr_nzcvqg,r6;pop {{r2,r3,r6}};
            cbz r1,period_table;
            period_a0:ldr.w r0,[r5,#0xa0];{b.br(end)}
            period_table:{b.br(0x1013b69c)}'''
        new_dest = plan.alloc(assemble(asm, plan.address, 384))
        rom_off = site - 0x10020000
        new_rep = jump(site, new_dest, len(old))
        plan.edits = [
            Edit(ed.offset, ed.expected, new_rep, ed.name) if getattr(ed, "offset", None) == rom_off else ed
            for ed in plan.edits
        ]
        for r in rows:
            if r["name"] == "type5_static_period_source":
                r["trampoline"] = hex(new_dest | 1)
                r["note"] = f"exp_b8_off={exp_b8_off} tg_lines_off={tg_lines_off}"
        return rows

    def finish(plan, f, page, ids):
        ptr = plan.alloc(struct.pack(f"<{len(ids)}I", *ids))
        for key, text in page["codes"].items():
            plan.put(f[key], assemble(text.replace("IDS;", c("r1", ptr)), f[key], b.SIZES[key]))
        base = int(page["record"]) - entries["observer_record"]
        with patch.object(b, "install", custom_install):
            # Temporarily run orig_install with our custom_install hook for period source
            hooks = custom_install(
                plan,
                f["bitrate_get"],
                page["record"],
                page["alloc_cb"],
                page["burst_cb"],
                page["post_cb"],
                page["dma_cb"],
                page["stop_cb"],
                page["active_slot"],
                None,
            )
        r2r3_hooks = emit_r2r3_hooks(plan, f, base, entries,page["active_slot"])
        hook_audit = b.audit_hook_branches(plan.image, hooks)
        hooks.extend(r2r3_hooks)
        hook_meta_holder["hooks"] = hooks
        # WL.DEV-gated 0x9FFB USB debug extension via DEBUG_STATE_CELL (+0x60)
        assert r2r3_ui.LAST_TABLE is not None, "worker table missing"
        usb_idle = plan.alloc(assemble("movs r0,#0;bx lr;", plan.address, 16))
        usb_cmd_fn = base + entries["usb_cmd"]
        asm_usb = (
            "push {r4-r8,lr};sub sp,#56;mov r4,r1;"
            "ldr r0,[r4];subs r0,#12;lsrs r0,r0,#2;"
            "movs r1,#0;movs r2,#0;movs r3,#0;"
            "cmp r0,#1;blo u_go;ldr r1,[r4,#12];"
            "cmp r0,#2;blo u_go;ldr r2,[r4,#16];"
            "cmp r0,#3;blo u_go;ldr r3,[r4,#20];"
            "u_go:"
            "add r5,sp,#24;str r1,[sp,#8];str r2,[sp,#12];str r3,[sp,#16];str r5,[sp,#20];"
            "movs r0,#0;str r0,[r5,#0];str r0,[r5,#4];str r0,[r5,#8];str r0,[r5,#12];"
            "str r0,[r5,#16];str r0,[r5,#20];str r0,[r5,#24];str r0,[r5,#28];"
            f"{invoke(f['bitrate_get'])}"
            f"add r1,sp,#8;{c('r2', page['active_slot'])}{c('r3', r2r3_ui.LAST_TABLE)}"
            f"{invoke(usb_cmd_fn)}mov r6,r0;"
            f"{invoke(0x1045AD3D)}mov r7,r0;"
            "add r5,sp,#24;ldmia r5!,{r0,r1,r2,r3};stmia r7!,{r0,r1,r2,r3};"
            "ldmia r5!,{r0,r1,r2,r3};stmia r7!,{r0,r1,r2,r3};"
            "subs r7,#32;mov r0,r7;movs r1,#32;"
            f"{invoke(0x10204B0D)}"
            "mov r0,r4;mov r1,r7;movs r2,#32;mvn r3,#0;"
            f"{invoke(0x1045AF5B)}"
            "cmp r0,#0;bne u_resp;movw r6,#0x2007;"
            "u_resp:movs r0,#0;str r0,[sp];mov r2,r0;mov r3,r0;mov r1,r6;mov r0,r4;"
            f"{invoke(0x1045AEB5)}"
            "movs r0,#0;add sp,#56;pop {r4-r8,pc};"
        )
        usb_tramp = plan.alloc(assemble(asm_usb, plan.address, 256))
        usb_rec = plan.alloc(struct.pack("<7I", 0x9FFB, 1, 0, 0, usb_tramp | 1, usb_idle | 1, usb_idle | 1))
        usb_lookup = plan.alloc(assemble(
            f"movw r1,#0x9ffb;cmp r0,r1;bne u_no;{c('r0', usb_rec)}bx lr;u_no:movs r0,#0;bx lr;",
            plan.address, 32))
        orig_init = plan.init_functions[-1]
        assert (orig_init & ~1) == (page["init"] & ~1), (hex(orig_init), hex(page["init"]))
        # Wrap observer init so DEBUG_STATE_CELL->ext_handler is hooked automatically on load
        # while keeping len(plan.init_functions) == 2.
        usb_init = plan.alloc(assemble(
            f"push {{r4-r6,lr}};mov r4,r0;mov r5,r1;mov r6,r2;"
            f"{c('r0', 0xC1832D40)}ldr r0,[r0];cmp r0,#0;beq ui_skip;"
            f"{c('r1', usb_lookup | 1)}str r1,[r0,#0x60];"
            f"ui_skip:mov r0,r4;mov r1,r5;mov r2,r6;{invoke(page['init'] | 1)}pop {{r4-r6,pc}};",
            plan.address, 64))
        plan.init_functions[-1] = usb_init | 1
        plan.features["usb_debug"] = dict(
            opcode="0x9ffb",
            lookup=hex(usb_lookup | 1),
            tramp=hex(usb_tramp | 1),
            record=hex(usb_rec),
            init_wrap=hex(usb_init | 1),
        )
        plan.features["burst_observer"] = dict(
            iteration="C20-60F-3worker",
            page_index=b.PAGE_INDEX,
            hooks=hooks,
            hook_audit=hook_audit,
            state_offset=page["state_offset"],
            state_bytes=state_bytes,
            exp_b8_offset=exp_b8_off,
            tg_lines_offset=tg_lines_off,
            frame_count=frames,
            init=hex(page["init"] | 1),
            ready=hex(page["ready"]),
            action=hex(page["action"] | 1),
            code=hex(base),
            record=hex(page["record"]),
            alloc_cb=hex(page["alloc_cb"] | 1),
            burst_cb=hex(page["burst_cb"] | 1),
            post_cb=hex(page["post_cb"] | 1),
            dma_cb=hex(page["dma_cb"] | 1),
            stop_cb=hex(page["stop_cb"] | 1),
            active_slot=hex(page["active_slot"]),
        )

    t_s, r_s, l_s, m_s, c_s = b.page_slots("video", len(r2r3_ui.ROWS))
    assert (t_s, r_s, l_s, m_s, c_s) == (224, 225, 226, 228, 230)
    stock, resident = b.inputs()
    reports = {}

    def feature(p, f, r, a):
        return b.page_feature(blob, entries, p, f, r, a)

    def selected(source, preset, *, card, tail_base, resident, resident_id, **kw):
        assert card and preset == "c30-observer"
        plan = b.Plan(source, card=True, tail_base=tail_base, resident=resident)
        from z30_extensions.features.menu import text as ui_text
        with (
            patch.dict(ui_text.TRANSLATIONS, r2r3_ui.I18N),
            patch.multiple(
                b.slot,
                PAGE_INDEX=b.PAGE_INDEX,
                ROWS=len(r2r3_ui.ROWS),
                TITLE_SLOT=t_s,
                ROOT_SLOT=r_s,
                LABEL_SLOT=l_s,
                MARK_SLOT=m_s,
                CURRENT_SLOT=c_s,
                prepare=feature,
                finish=finish,
                create=True,
            ),
        ):
            b.menu.add(plan, sound=False, cmos_dump=True, resident_id=resident_id, build_tag="C20 V97 L25", feature_count=1)
        reports[tail_base] = plan.features
        return plan, dict(features=plan.features)

    with (
        patch.multiple(ui, NAME=r2r3_ui.NAME, ROWS=r2r3_ui.ROWS, STATUS=r2r3_ui.STATUS, I18N=r2r3_ui.I18N, bridge=r2r3_ui.bridge),
        patch.multiple(
            b,
            OBS_OFF_FAILURE=True,
            C30_AUTO=True,
            EXPOSURE_FIX=True,
            FRAMES=26,
            TAG="C20 V97 L25",
            STATE=163840,
            TITLE_SLOT=t_s,
            ROOT_SLOT=r_s,
            LABEL_SLOT=l_s,
            MARK_SLOT=m_s,
            CURRENT_SLOT=c_s,
        ),
        patch.object(b.card, "build", selected),
    ):
        plan, report = b.card.build_card(stock, "c30-observer", resident, ready_banner=False)

    package = b.card.pack(plan)
    back = b.card.parse(package)
    f0 = reports[b.card.LINK_BASE]
    expected_init = [(int(p,16)&~1)-b.card.LINK_BASE for p in
                     (f0['menu_framework']['boot_ensure'], f0['usb_debug']['init_wrap'])]
    assert back.tail == plan.tail and back.init == plan.init == expected_init
    assert back.resident_id==resident.identity==0x6926a9df
    report["features"] = reports[b.card.LINK_BASE]

    report["wl_patch_bytes"] = len(package)
    report["build"] = "C20 V97 L25: Menu/Playback-safe ST_FLUSHING (zero hang/reboot) + TAIL_SLOTS=2 pipelined SUSTAIN + per-burst MKDIR subfolder + fast SD flush + 0.35ms IDMAC1 3-bank 1-vsync flash + 5s/100F"
    report["resident_id"] = hex(b.RESIDENT_ID)
    report["link_base"] = hex(b.card.LINK_BASE)

    p960 = report["features"]["menu_framework"]["pages"]["960"]
    assert p960["count"] == 2 and len(p960["label_rectangles"]) == 2, p960
    for i in range(2):
        assert p960["label_rectangles"][i][2] < p960["value_rectangles"][i][0]

    from investigation.edges import audit_package
    report["direct_branch_audit"]=audit_package(back)
    out.mkdir(exist_ok=True)
    (out / "WL.PATCH").write_bytes(package)
    report["hooks_installed"] = report["features"]["burst_observer"]["hooks"]
    (root / "build-report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(f"Built {out / 'WL.PATCH'}: {len(package)} bytes, state={state_bytes}B")


if __name__ == "__main__":
    build()



