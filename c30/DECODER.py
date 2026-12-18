"""Validate and decode C3O5 hardware-witness + 2-frame 30fps traces."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zlib

NAMES = {
    8: 'dcf_writer_return', 15: 'shutter_state', 16: 'af_software_publication', 31: 'raw_allocation',
    33: 'main_jpeg_submit', 37: 'group0_cpu_address_operands', 38: 'raw_pool_return', 39: 'raw_postproc',
    46: 'group0_task_refill_mask', 47: 'group0_driver_wait_return', 48: 'group0_cpu_launch_descriptor',
    85: 'group0_cpu_start_request', 89: 'group0_cpu_stop_request', 92: 'photo_backend_entry',
    124: 'photo_task_entry', 125: 'photo_wait_enter', 126: 'photo_wait_return',
    127: 'photo_wait_0x2_enter', 128: 'photo_wait_0x2_return', 129: 'photo_teardown_entry',
    200: 'twof_result',
    201: 'buffer_lease', 202: 'frame_state', 203: 'mode_snapshot',
    204: 'dma_hardware_readback', 205: 'raw_snapshot', 206: 'buffer_retained',
    210: 'tg_on_request_readback', 211: 'tg_off_request_readback',
    212:'normal_single_stop_deferred',213:'scheduled_b_kick',214:'pair_hardware_candidates',
    215:'tg_timing_bank_readback',216:'tg_sequence_control_readback',
    217:'capture_request_snapshot',218:'a_dma_admission_wait',
    219:'static_frame_boundary_candidate',220:'native_group0_status_snapshot',
    222:'native_masked_irq_classification',
    223:'burst_buffer_lease',224:'burst_frame_progress',225:'burst_queue_programming',226:'burst_configuration',
    227:'original_fatal_stop_store',228:'still_exposure_plan',229:'shutter_packet_pre_send',230:'pool_reserve_rejected',
}
TWOF_STAGES = {
    0: 'TWOF_IDLE', 1: 'TWOF_ARMED', 2: 'TWOF_ALLOCATED', 3: 'TWOF_CAPTURED',
    10: 'TWOF_FAIL_ALLOC', 11: 'TWOF_FAIL_TG1', 12: 'TWOF_FAIL_DMA_A',
    13: 'TWOF_FAIL_TG2', 14: 'TWOF_FAIL_DMA_B',
    4: 'TWOF_A_SNAPSHOT_UNVALIDATED', 5: 'TWOF_B_PREPARED_NO_EXPOSURE',
    15: 'TWOF_FAIL_BANK',16: 'TWOF_FAIL_MODE',17: 'TWOF_FAIL_LIFETIME',
    6:'TWOF_PAIR_PENDING_FULL_DATA_VALIDATION',18:'TWOF_FAIL_DEADLINE',19:'TWOF_FAIL_TRIGGER',
    20:'TWOF_FAIL_TIMING',
    7:'TWOF_TWO_BOUNDARIES_DRAIN_PENDING',
}
MIPU_NAMES = {49:'mipu_start',51:'mipu_config',52:'mipu_close',53:'mipu_close_tail'}
IRQ_NAMES = {
    99:'mipu0_irq',100:'mipu1_irq',
    86: 'irq86_tg_preack',
    87: 'irq87_tg_preack',
    94: 'irq94_g0_preack',
    96: 'irq96_g0_preack',
}
WAIT_MASKS = {125: 0x200, 126: 0x200, 127: 2, 128: 2}
DISPATCH_BITS = {0x100f0409: 0x200, 0x100f00bf: 0x20, 0x100f01c3: 0x40, 0x100f02a9: 0x8000}
LEASES = {31, 38, 39, 48, 92}


def decode_irq_list(raw_bytes, valid_irqs, expected_start_seq, check_seq_contiguous=True):
    items = []
    for idx, (tag, seq, lo, hi, raw0, raw1) in enumerate(struct.iter_unpack('<6I', raw_bytes)):
        cpu = (tag >> 16) & 255
        irq = tag & 65535
        domain = tag >> 24
        if irq not in valid_irqs or domain != 1 or cpu > 1:
            raise ValueError(f'Invalid IRQ record tag {tag:#x} at {idx}')
        items.append(dict(
            irq=irq,
            event=IRQ_NAMES[irq],
            seq=seq,
            clock_domain=f'arm_counter_cpu{cpu}',
            tick=lo | (hi << 32),
            raw_status=hex(raw0),
            raw_status_int=raw0,
            mask_shadow=hex(raw1) if irq in (94, 96) else None,
        ))
    items.sort(key=lambda x: x['seq'])
    if check_seq_contiguous and items:
        seqs = [x['seq'] for x in items]
        if seqs != list(range(expected_start_seq, expected_start_seq + len(items))):
            raise ValueError(f'IRQ sequence discontinuity: got {seqs[:5]}..{seqs[-5:]} expected start {expected_start_seq}')
    return items


def decode(data):
    if len(data) < 64 + 16:
        raise ValueError('Truncated header')
    (magic, version, header, stride, count, cap, loader, fw, build, dropped, overflow, contention,
     overwrite, flags, hz, crc) = struct.unpack_from('<16I', data)
    is_v11 = build in (0x20261240, 0x20261241, 0x20261252)
    if version not in (5,7) or (magic, header, stride, cap, loader, fw, hz) != (0x354f3343, 64, 72, 768 if is_v11 else 512, 0x67f308e7, 0x120, 48000000):
        raise ValueError('Header identity or layout mismatch')
    if count > cap:
        raise ValueError('Task count exceeds capacity')
    irq_hdr_off = header + count * stride
    if len(data) < irq_hdr_off + 16:
        raise ValueError('Missing IRQ header')
    tg_count, tg_seq_total, g0_count, g0_seq_total = struct.unpack_from('<4I', data, irq_hdr_off)
    if tg_count > 1024 or g0_count > 1024 or tg_count != min(tg_seq_total, 1024) or g0_count != min(g0_seq_total, 1024):
        raise ValueError('Invalid IRQ ring counts')
    if not (count or tg_count or g0_count):
        raise ValueError('Empty trace')
    expected_len = irq_hdr_off + 16 + tg_count * 24 + g0_count * 24
    if len(data) != expected_len:
        raise ValueError(f'Length mismatch: {len(data)} != {expected_len}')
    if overwrite or (flags & ~3) or (overflow and count != cap) or dropped != min(overflow + contention, 0xffffffff):
        raise ValueError('Inconsistent recorder health')
    if zlib.crc32(data[:60] + data[64:]) != crc:
        raise ValueError('CRC mismatch')

    events = []
    live = {}
    last_generation = 0
    window = 0
    names = NAMES | MIPU_NAMES if build == 0x20261252 else NAMES
    last_tick = {}
    health = []
    twof_results = []
    for seq, tag, lo, hi, session, generation, *v in struct.iter_unpack('<18I', data[header:irq_hdr_off]):
        cpu = (tag >> 16) & 255
        kind = tag & 65535
        domain = tag >> 24
        if seq != len(events) or kind not in names or domain != 1 or cpu > 1:
            raise ValueError('Sequence, event type, CPU or clock domain mismatch')
        tick = lo | (hi << 32)
        if tick < last_tick.get(cpu, 0):
            health.append({'seq': seq, 'issue': 'counter reversed on CPU'})
        last_tick[cpu] = tick
        if kind == 15:
            if v[0] & ~0xc0000000 or v[1] & ~0xc0000000 or v[0] == v[1]:
                raise ValueError('Invalid software shutter state')
            window += bool(v[1] & 0x40000000 and not v[0] & 0x40000000)
        if session != window:
            raise ValueError('Unexpected full-press observation index')
        event = dict(seq=seq, event=names[kind], session_window=session, generation=generation or None,
                     clock_domain=f'arm_counter_cpu{cpu}', tick=tick, lr=hex(v[11]), operands=v[:11])
        if kind in LEASES:
            identity = tuple(v[2:6])
            event.update(image=hex(v[0]), image_metadata=hex(v[1]), handle=hex(v[2]),
                         owner=v[3], backing=hex(v[4]), descriptor=hex(v[5]), stride=v[6], width=v[7], height=v[8])
            if generation:
                if kind == 31:
                    if generation != last_generation + 1 or any(x[0] == identity[0] or x[2] == identity[2] for x in live.values()):
                        raise ValueError('Duplicate generation or overlapping live identity')
                    live[generation] = identity
                    last_generation = generation
                elif live.get(generation) != identity:
                    raise ValueError('Generation missing, retired, or lease identity changed')
                elif kind == 38:
                    del live[generation]
        elif generation:
            raise ValueError('Unqualified event carries RAW generation')
        if kind == 33 and is_v11:
            event['jpeg_request']=dict(width=v[2],height=v[3],Y=hex(v[5]),C=hex(v[6]),
                destination=hex(v[7]),capacity=v[8],lane=v[9],quality=v[10])
        if kind == 37:
            if (v[0], v[1]) not in ((0x20069850, 0), (0x20069860, 1)):
                raise ValueError('Unknown CPU address-table slot')
            event.update(cpu_programming_bank=v[1], cpu_address_table=[hex(a) for a in v[4:8]])
        elif kind == 201:
            event['leases']=dict(handle_a=hex(v[0]),backing_a=hex(v[1]),handle_b=hex(v[2]),
                                 backing_b=hex(v[3]),handle_a_copy=hex(v[4]),backing_a_copy=hex(v[5]),
                                 extent=v[6],allocated_bytes=v[7],dma_width=v[8],dma_height=v[9],stride=v[10])
        elif kind == 202:
            event['transition']=dict(before=TWOF_STAGES.get(v[0]),after=TWOF_STAGES.get(v[1]),reason=v[2],
                                     a_irq_candidate=bool(v[3]),b_submitted=bool(v[4]),a_snapshot=bool(v[5]))
        elif kind == 203:
            event['mode']=dict(point=v[0],saved=v[1],observed=v[2],selector_saved=v[3],selector_observed=v[4],prepare_b=bool(v[5]))
        elif kind == 204:
            event['mmio']=dict(address=hex(v[0]),bank=v[1],readback=[hex(x) for x in v[2:6]],
                               mode=v[6],a=hex(v[7]),b=hex(v[8]),b_submitted=bool(v[9]),
                               stride_20069808=v[10],format_20069500=hex(v[11]))
            if v[11]&0x80000000:
                event['event']='dma_program_operands'
                event['dma_program']=dict(address=hex(v[0]),bank=v[1],written_operands=[hex(x) for x in v[2:6]],
                                          source='RAM operands at native CPU store boundary',hardware_latch_confirmed=False,
                                          stride_from_handle=v[10],format_from_handle=v[11]&255)
                del event['mmio']
        elif kind == 205:
            event['snapshot']=dict(frame='A' if v[0]==0 else 'B',source=hex(v[1]),destination=hex(v[2]),
                                   bytes=v[3],dma_width=v[4],dma_height=v[5],stride=v[6],
                                   copy_ticks=v[7],copy_ms=v[7]*1000/hz,validation='pending offline full-data review')
        elif kind in (210,211):
            event['tg_request']=dict(address=hex(v[0]),readback=hex(v[1]),kick=v[2],
                                     previous=hex(v[3]),written=hex(v[4]),mode=v[5],
                                     pre_kick_tick=v[6]|(v[7]<<32),native_caller=hex(v[8]))
            if v[9]==1:
                t=event['tg_request'];t['request_written']=t.pop('readback');t['kick_written']=t.pop('kick')
                t['source']='native store operands; no peripheral readback'
        elif kind==213:
            due=v[1]|(v[2]<<32);actual=v[3]|(v[4]<<32)
            event['b_kick']=dict(due_tick=due,pre_store_tick=actual,lateness_ticks=actual-due if actual else None,
                                 lateness_ms=(actual-due)/48000 if actual else None,nominal_period_ticks=v[5],
                                 request_readback=hex(v[6]),kick_readback=v[7],abort_latched=bool(v[8]))
            if v[9]==1:
                t=event['b_kick'];t['request_written']=t.pop('request_readback');t['kick_written']=t.pop('kick_readback')
                t['source']='scheduled store operands; no peripheral readback'
        elif kind==214:
            event['pair_candidates']=dict(stage='pending full-data validation',still_control_interval_ticks=v[1],
                                          still_control_interval_ms=v[1]/48000,request_interval_ticks=v[2],
                                          request_interval_ms=v[2]/48000,b_readout_ticks=v[3],
                                          backing_a=hex(v[4]),backing_b=hex(v[5]),expected_extent_each=v[6],
                                          dma_width=v[8],dma_height=v[9],stride=v[10])
        elif kind==215:
            event['tg_timing_bank']=dict(base=hex(v[0]),
                                        registers=[dict(address=hex(v[0]+4*i),value=hex(v[i+1])) for i in range(7)],
                                        stage=v[8],mode=v[9])
            if v[10]==1:
                event['event']='tg_timing_bank_operands'
                event['tg_timing_bank']['source']='native RAM descriptor, not hardware readback'
        elif kind==216:
            event['tg_sequence']=dict(control_address=hex(v[0]),control_readback=hex(v[1]),
                                     kick_address=hex(v[2]),kick_readback=v[3],kick_written=v[4],
                                     mode=v[5],b_submitted=bool(v[6]),stage=v[7])
            if v[9]==1:
                t=event['tg_sequence'];t['control_written']=t.pop('control_readback');t['kick_written']=t.pop('kick_readback')
                t['source']='native RAM descriptor and store operands';event['event']='tg_sequence_operands'
            elif v[9]==2:
                event['tg_sequence']=dict(control_address=hex(v[0]),control_written=hex(v[1]),
                                          source='native control-word store operands',
                                          apply_strobe_observed=False,mode=v[5],b_submitted=bool(v[6]),stage=v[7])
                event['event']='tg_sequence_control_store'
        elif kind==217:
            event['request_snapshot']=dict(point=v[0],type=v[1],fixed_period_flag=v[2],
                compiled_period=v[3],line_cycles=v[4],native_period_operands=v[5:7],
                native_period_mask=v[7],healthy_irq_count=v[8],original_photo_status=hex(v[9]),
                selected_a_kick_tick=v[10]|(v[11]<<32),source='RAM and previously observed native store operands')
        elif kind==218:
            event['a_wait']=dict(reason=v[0],healthy_irq_count=v[1],irq_tick=v[2]|(v[3]<<32),
                deadline_tick=v[4]|(v[5]<<32),wait_ticks=v[6]|(v[7]<<32),
                wait_ms=(v[6]|(v[7]<<32))/48000,a_candidate=bool(v[8]),b_submitted=bool(v[9]),
                stage=TWOF_STAGES.get(v[10]))
        elif kind==219:
            frame_tick=v[1]|(v[2]<<32);irq_tick=v[3]|(v[4]<<32);delta=v[5]|(v[6]<<32)
            event['frame_boundary']=dict(frame=chr(65+v[0]) if v[0]<26 else str(v[0]),tick=frame_tick,
                source='TG87 bit7 plus nearby TG86 after static command; optical phase uncalibrated',
                notification_tick=irq_tick,notification_delay_ms=(irq_tick-frame_tick)/48000,
                interval_ticks=delta if v[0] else None,interval_ms=delta/48000 if v[0] else None,
                nominal_period_ticks=v[7],native_period_lines=v[8],native_line_cycles=v[9],
                b_submitted=bool(v[10]),stage=TWOF_STAGES.get(v[11]),
                exposure_accepted=False,dma_eof_accepted=False)
        elif kind==220:
            event['native_status']=dict(point=v[0],registers=['0x20069870','0x20069874','0x20069878','0x2006987c'],
                values=[v[2],v[3],hex(v[4]),hex(v[5])],first_two_read_width='native getter keeps low bytes',
                expected_backings=[hex(v[6]),hex(v[7])],b_submitted=bool(v[8]),stage=TWOF_STAGES.get(v[9]),
                source='OEM 100cb880 -> 1012035c actual peripheral reads',payload_semantics='unconfirmed')
        elif kind==223:
            event['burst_lease']=dict(index=v[0],frame=chr(65+v[0]) if v[0]<(20 if is_v11 else 5) else 'A_copy',
                action={1:'allocated',2:'native_free_returned',3:'held_until_power_cycle'}.get(v[1],str(v[1])),
                handle=hex(v[2]),backing=hex(v[3]),extent=v[4],allocation_bytes=v[5],
                width=v[6],height=v[7],stride=v[8],submitted=bool(v[9]&1),notified=bool(v[9]&2),target=v[10],stage=TWOF_STAGES.get(v[11]))
        elif kind==224:
            event['burst_frame']=dict(index=v[0],frame=chr(65+v[0]),
                step={2:'boundary_notification',3:'readout_end_candidate',4:'failed'}.get(v[1],str(v[1])),
                handle=hex(v[2]),backing=hex(v[3]),edge_tick=v[4]|(v[5]<<32),
                notification_tick=v[6]|(v[7]<<32),end_candidate_tick=v[8]|(v[9]<<32),
                submitted=bool(v[10]),notified=bool(v[11]),full_data_accepted=False)
        elif kind==225:
            begin=v[3]|(v[4]<<32);end=v[5]|(v[6]<<32)
            event['burst_queue']=dict(index=v[0],frame=chr(65+v[0]),handle=hex(v[1]),backing=hex(v[2]),
                begin_tick=begin,end_tick=end,duration_ms=(end-begin)/48000,
                cpu_store_operands=[hex(x) for x in v[7:11]],return_code=v[11],hardware_latch_confirmed=False)
        elif kind==226:
            event['burst_configuration']=dict(target_frames=v[0],period_ticks=v[1],period_lines=v[2],
                line_cycles=v[3],expected_raw_bytes=v[4],leases=v[5],reserved_bytes=v[6],
                first_to_last_nominal_ticks=v[7],width=v[10],height=v[11],source='compiled target; not a physical capture verdict')
            if is_v11:
                event['burst_configuration'].update(pool0_after_A=v[8], pool0_after_all=v[9])
            else:
                event['burst_configuration']['original_fatal_stop_witness_enabled']=bool(v[8]&1)
        elif kind==222:
            event['native_irq']=dict(generic_flags=hex(v[0]),native_id=hex(v[1]),
                descriptor=hex(v[2]),masked_ports=[hex(x) for x in v[3:11]],
                fatal_category=bool(v[0]&0xc),source='Original 10121da2 result; original ISR masks, no added MMIO reads')
            event['native_irq'].update(generic_category_c=bool(v[0]&0xc),
                fatal_category_semantics='legacy generic class bit; NOT the original fatal STOP decision',
                masked_descriptor_stop_bits=bool((v[8]&0x38)or(v[9]&8)))
        elif kind==228:
            event['exposure_plan']=dict(rejection=v[0],source_lines=v[1],source_b8=v[2],fine_bc=v[3],
                applied_lines=v[4],applied_b8=v[5],line_cycles=v[6],overhead_ns=v[7],apex_den=v[8],
                apex_tv=v[9],alternate=v[10],source_delta=v[1]-2*v[2],applied_delta=v[4]-2*v[5])
        elif kind==229:
            event['shutter_packet']=dict(expected=v[0],formatted_b8=v[1],companion=v[2],
                applied_lines=v[3],request_b8=v[4],fine_bc=v[5],matched_once=bool(v[6]),sensor_latch_verified=False)
        elif kind==227:
            event['native_fatal_stop']=dict(native_id=hex(v[0]),raw_descriptor=hex(v[1]),
                raw_ports=[hex(x) for x in v[2:10]],descriptor_valid=bool(v[10]),stop_operand=hex(v[11]),
                source='Original raw predicate selected 10121e64; native STOP store retained',fatal_stop_selected=True)
        elif kind in (85, 89):
            expected_address = 0x20068008 if kind == 85 else 0x2006800c
            if v[0] != expected_address or v[1] != 0x400:
                raise ValueError(f'Incorrect Group 0 CPU command operands at {seq}: {v[:2]}')
            event['stop_state'] = 'cpu_request_only' if kind == 89 else None
        elif kind == 200:
            stage = TWOF_STAGES.get(v[0], f'UNKNOWN_{v[0]}')
            tf = dict(
                stage=v[0],
                stage_name=stage,
                backing_a=hex(v[1]),
                backing_b=hex(v[2]),
                backing_a_copy=hex(v[3]),
                tg1_to_tg2_ms=round(v[4] * 1000 / hz, 3),
                tg1_to_irq96_a_ms=round(v[5] * 1000 / hz, 3),
                tg1_to_launch_b_ms=round(v[6] * 1000 / hz, 3),
                tg2_to_irq96_b_ms=round(v[7] * 1000 / hz, 3),
                crc_a=hex(v[8]),
                crc_b=hex(v[9]),
                diff_words=v[10],
            )
            event['two_frame'] = tf
            twof_results.append(tf)
        if kind in (124, 129):
            bit = DISPATCH_BITS.get(v[11], 0)
            if not bit or not v[7] & bit:
                raise ValueError('Photo task dispatch mask does not match caller')
            event.update(dispatch_mask=hex(v[7]), dispatch_bit=hex(bit))
            if kind == 129:
                event['teardown_mode'] = v[0]
        if kind in WAIT_MASKS:
            before = kind in (125, 127)
            valid = not before and v[0] == 1
            if (v[1] != WAIT_MASKS[kind] or v[4] != 0xc18e4ebc or v[7] > 255 or v[8] != valid
                    or not 0xc1800000 <= v[2] <= 0xc79ffffc or v[2] & 3
                    or (before and (v[0] != 0xc2a0d15c or v[3] != 30))
                    or (not before and (v[0] not in (0, 1) or v[3] != 0))
                    or (not valid and v[9])):
                raise ValueError('Invalid photo wait operand snapshot')
            event['photo_wait'] = dict(mask=v[1], selector_snapshot=v[7], stack_output=hex(v[2]),
                                       timeout_arg=v[3] if before else None, returned=None if before else v[0],
                                       software_output=v[9] if valid else None)
        if kind == 8:
            event.update(dcf_key=hex(v[2]), writer_status=v[3])
        events.append(event)

    tg_off = irq_hdr_off + 16
    g0_off = tg_off + tg_count * 24
    tg_start_seq = max(0, tg_seq_total - tg_count)
    g0_start_seq = max(0, g0_seq_total - g0_count)
    tg_irqs = decode_irq_list(data[tg_off:g0_off], {86,87,99,100} if build==0x20261252 else {86,87}, tg_start_seq)
    g0_irqs = decode_irq_list(data[g0_off:], {94, 96}, g0_start_seq)

    starts = [e for e in events if e['event'] == 'group0_cpu_start_request']
    stops = [e for e in events if e['event'] == 'group0_cpu_stop_request']
    irq86_all = [x for x in tg_irqs if x['irq'] == 86]
    irq96_b30 = [x for x in g0_irqs if x['irq'] == 96 and (x['raw_status_int'] & (1 << 30))]
    irq94_b4 = [x for x in g0_irqs if x['irq'] == 94 and (x['raw_status_int'] & (1 << 4))]

    summary = dict(
        start_count=len(starts),
        stop_count=len(stops),
        tg_irq_count=tg_count,
        tg_seq_total=tg_seq_total,
        tg_wrapped=tg_seq_total > 1024,
        g0_irq_count=g0_count,
        g0_seq_total=g0_seq_total,
        g0_wrapped=g0_seq_total > 1024,
        irq86_count=len(irq86_all),
        irq96_bit30_count=len(irq96_b30),
        irq94_bit4_count=len(irq94_b4),
        irq86_intervals_ms=[round((b['tick'] - a['tick']) * 1000 / hz, 3) for a, b in zip(irq86_all, irq86_all[1:])],
        start_to_stop_ms=[round((b['tick'] - a['tick']) * 1000 / hz, 3) for a, b in zip(starts, stops)],
    )
    if starts and irq96_b30:
        per_start = []
        for s in starts:
            nxt = next((x for x in irq96_b30 if x['tick'] >= s['tick']), None)
            if nxt:
                per_start.append(round((nxt['tick'] - s['tick']) * 1000 / hz, 3))
        summary['start_to_next_irq96_bit30_ms'] = per_start
    if stops and irq94_b4:
        per_stop = []
        for s in stops:
            nxt = next((x for x in irq94_b4 if x['tick'] >= s['tick']), None)
            if nxt:
                per_stop.append(round((nxt['tick'] - s['tick']) * 1000 / hz, 3))
        summary['stop_to_next_irq94_bit4_ms'] = per_stop

    irq_contended = bool(flags & 2)
    return dict(
        format='C3O5',
        wire_version=version,
        capture_accepted=False,
        acceptance='Independent exposure, full DMA, all-row RAW validation and cadence remain required',
        sha256=hashlib.sha256(data).hexdigest(),
        crc32=f'{crc:08x}',
        bytes=len(data),
        loader=hex(loader),
        firmware='C1.20',
        build=hex(build),
        nominal_counter_hz=hz,
        count=count,
        lossless=not (dropped or (flags & 3) or health or tg_seq_total > 1024 or g0_seq_total > 1024),
        dropped=dropped,
        overflow=overflow,
        contention=contention,
        irq_contended=irq_contended,
        g0_wrapped=g0_seq_total > 1024,
        overwrite=overwrite,
        qualification_flags=flags,
        health=health,
        open_software_generations=sorted(live),
        two_frame_results=twof_results,
        hardware_witness_summary=summary,
        events=events,
        tg_irqs=tg_irqs,
        g0_irqs=g0_irqs,
    )


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('bin', type=Path)
    p.add_argument('--out', type=Path)
    a = p.parse_args()
    try:
        text = json.dumps(decode(a.bin.read_bytes()), indent=2) + '\n'
    except ValueError as e:
        p.error(str(e))
    if a.out:
        with a.out.open('w', encoding='utf-8') as f:
            f.write(text)
    else:
        print(text, end='')


if __name__ == '__main__':
    main()
