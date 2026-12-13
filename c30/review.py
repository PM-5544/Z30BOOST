"""Read-only Z30BOOST v10.2 burst and TIFF/LibRaw cross-check."""
import argparse
import csv
import json
from pathlib import Path
import numpy as np
import rawpy
import validate_raw_v7 as raw
from DECODER import decode

def need(ok,text):
    if not ok:raise ValueError(text)
def verify_exposure(capture):
    """Require a matching native line plan and pre-send witness before A."""
    events=capture['events']
    p,=[e for e in events if 'exposure_plan' in e]
    q,=[e for e in events if 'shutter_packet' in e]
    first=next(e['frame_boundary'] for e in events if 'frame_boundary' in e)
    a,b=p['exposure_plan'],q['shutter_packet']
    need(p['seq']<q['seq'] and p['tick']<=q['tick']<first['tick'],'exposure order')
    need(a['rejection']==0 and a['alternate']==0 and a['line_cycles']==490 and a['overhead_ns']==5640 and
        a['source_b8']==1980 and a['source_delta']==a['applied_delta'] and
        4<=a['source_delta']<=4894 and a['applied_lines']==4898,'C30 line identity')
    need(b['matched_once'] and b['applied_lines']==4898 and b['fine_bc']==a['fine_bc'] and
        b['expected']==b['formatted_b8']==b['request_b8']==a['applied_b8'],'C30 shutter packet mismatch')
    return dict(plan=a,packet=b,nominal_integration_us=a['source_delta']*490/72+5.64,
                physical_integration_measured=False)


def review(directory, stock, group):
    need(len(group)==3 and group.isdigit(), 'Use a three-digit group')
    cap=decode((directory/f'C3T{group}.BIN').read_bytes())
    need(cap['build']=='0x2026122b' and cap['lossless'], 'Expected a lossless v10.2 trace')
    ev=cap['events']
    receipt,=[e for e in ev if e['event']=='dcf_writer_return']
    number=(int(receipt['dcf_key'],16)>>5)&16383
    need(stock.stem==f'DSC_{number:04d}' and receipt['writer_status']==0, 'DCF receipt mismatch')
    exposure=verify_exposure(cap)
    edges=[e['frame_boundary']['tick'] for e in ev if 'frame_boundary' in e]
    ends=[e['burst_frame']['end_candidate_tick'] for e in ev
          if e.get('burst_frame',{}).get('step')=='readout_end_candidate']
    need(len(edges)==len(ends)==5 and cap['nominal_counter_hz']==48000000,'Capture shape')
    ack=next(e['tick'] for e in cap['g0_irqs'] if e['irq']==94 and e['raw_status_int']&8 and e['tick']>ends[-1])
    snap,=[e for e in ev if e['event']=='raw_snapshot']
    need(all(x<y<z for x,y,z in zip(edges,ends,edges[1:]+[ack])) and
         ack<snap['tick']<receipt['tick'] and not any('native_fatal_stop' in e for e in ev),'Stop order')
    with rawpy.imread(str(stock)) as f:
        reference=f.raw_image.copy()
    frames=[]
    seen=[]
    for letter in 'ABCDE':
        path=directory/f'F5{letter}{group}.NEF'
        tags,=raw.nef_metadata(path)
        need([tags[str(t)] for t in (256,257,258,259,278,279)]==
             [[5600],[3728],[12],[1],[3728],[raw.EXTENT]] and tags['cfa_name']=='RGGB','RAW IFD')
        off,=tags['273']
        need(off%512==0 and off+raw.EXTENT==path.stat().st_size,'Strip bounds')
        with path.open('rb') as stream:
            stream.seek(off)
            mosaic=raw.unpack(stream.read(),'be')
        with rawpy.imread(str(path)) as f:
            sizes=f.sizes
            need(np.array_equal(mosaic,f.raw_image),'TIFF/LibRaw disagreement')
            need((sizes.crop_left_margin,sizes.crop_top_margin,sizes.crop_width,sizes.crop_height)
                 ==(16,8,5568,3712),'Crop')
        if letter=='A':
            need(np.array_equal(reference,mosaic),'Stock A disagreement')
        need(not any(np.array_equal(mosaic,x) for x in seen),'Repeated mosaic')
        seen.append(mosaic)
        frames.append(dict(frame=letter,peak=int(mosaic.max()),clipped=int((mosaic==4095).sum())))
    return dict(exposure=exposure,ticks=edges,mean_fps=192000000/(edges[-1]-edges[0]),frames=frames)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory',type=Path,help='Folder containing C3T and F5 files')
    parser.add_argument('stock',type=Path,help='Matching stock A NEF')
    parser.add_argument('--group',default='000')
    args=parser.parse_args()
    print(json.dumps(review(args.directory,args.stock,args.group),indent=2))
