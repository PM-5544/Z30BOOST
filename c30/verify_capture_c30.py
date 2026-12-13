"""Run the stock acquisition and safety tests, with the selected C30 ARM image."""
import json
from pathlib import Path
import verify as v
import sys
fixed='--exposure-fix' in sys.argv
root=Path(__file__).resolve().parent/('v10.2' if fixed else 'v10.1')
candidate=root/'candidate'
out=root/'acquisition'
out.mkdir(exist_ok=True)
blob=(candidate/'WL.PATCH').read_bytes()
parsed=v.b.card.parse(blob)
stock,resident=v.b.inputs()
r=json.loads((candidate/'build-report.json').read_text())
assert r['features']['burst_observer']['iteration']==('10.2-exposure' if fixed else '10.1-c30')
runtime=v.checks(blob,parsed,r,stock,resident,0xd0010000,out,bulk=False)
(out/'result.json').write_text(json.dumps(dict(passed=True,scope='Unicorn acquisition and STOP only; no CMOS or SD claims',runtime=runtime),indent=2)+'\n')
print(json.dumps(dict(passed=True,windows=runtime['paired_native_windows'],sensor_success=False)))
