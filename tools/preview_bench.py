"""Replay trusted v11.0 B-T files on Linux. No camera or input writes."""
import argparse
import ctypes as ct
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from time import perf_counter_ns

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'c30'))
from DECODER import decode


def bench(folder, stock, group, tmp):
    trace = decode((folder/f'C3T{group}.BIN').read_bytes())
    if trace['build'] != '0x20261240' or not trace['lossless']:
        raise ValueError('Expected v11.0 and a lossless log')
    ticks = [e['frame_boundary']['tick'] for e in trace['events'] if 'frame_boundary' in e]
    key, = [int(e['dcf_key'],16) for e in trace['events'] if e['event']=='dcf_writer_return']
    with stock.open('rb') as src:
        header = src.read(384*1024)
    if len(header)!=384*1024 or len(ticks)!=20:
        raise ValueError('Incomplete inputs')
    lib = tmp/'preview.so'
    subprocess.run(['gcc','-O2','-fPIC','-shared',str(ROOT/'tools/preview_bench.c'),'-o',str(lib)],check=True)
    measure = ct.CDLL(str(lib)).measure
    measure.argtypes = [ct.c_char_p,ct.c_char_p]+[ct.c_uint]*4+[ct.POINTER(ct.c_uint64)]
    rows = []
    for i in range(1,20):
        frame = chr(65+i)
        data = (folder/f'FT{frame}{group}.NEF').read_bytes()
        times = (ct.c_uint64*4)()
        offset = measure(header,data,len(data),key,i,ticks[i]-ticks[0],times)
        if offset < 0:
            raise ValueError(f'{frame}: regenerated prefix differs')
        # Isolate the payload in an anonymous host file. The camera embeds
        # it in larger writes and has no independent thumbnail flush.
        payload = data[offset:offset+57600]
        with tempfile.TemporaryFile(dir=tmp) as out:
            t0 = perf_counter_ns()
            n = os.write(out.fileno(),payload)
            t1 = perf_counter_ns()
            os.fdatasync(out.fileno())
            t2 = perf_counter_ns()
            if n!=57600 or os.pread(out.fileno(),n,0)!=payload:
                raise IOError('Thumbnail readback')
        rows.append(dict(frame=frame,offset=offset,thumb_ns=times[0],small_ns=times[1],
                         medium_ns=times[2],main_ns=times[3],write_ns=t1-t0,sync_ns=t2-t1))
    return dict(scope='Linux host only; v11.0 B-T, prefix byte match, isolated 57600 B temporary file',
                rounds=1,frames=rows)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder',type=Path)
    parser.add_argument('stock',type=Path)
    parser.add_argument('--group',default='000')
    args = parser.parse_args()
    if len(args.group)!=3 or not args.group.isdigit():
        parser.error('Use a three-digit group')
    with tempfile.TemporaryDirectory() as tmp:
        print(json.dumps(bench(args.folder,args.stock,args.group,Path(tmp)),indent=2))
