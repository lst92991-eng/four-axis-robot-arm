"""用 11 月 27 日的原始巡点记录对照同一批 90 格实测目标。"""
import json
from math import cos, dist, radians, sin
from pathlib import Path
from statistics import median
from subprocess import check_output
import sys

grid = json.loads(check_output([sys.argv[1], 'tests/fixtures/classroom.toml']))
new = {(p['row'], p['col']): p['joint_deg'] for p in grid['points']}
source = Path('docs/evidence/2026-11-27/dual-elbow-grid90/grid90/result.jsonl')
old = {tuple(sample['cell']): sample for line in source.read_text(encoding='utf-8').splitlines()
       if (sample := json.loads(line))['event'] == 'point'}
assert len(new) == 90 and new.keys() == old.keys()

straight = -330.127
ratio = 0.8057443040091145
# 旧基座以 J2=-107.534° 对应 -90°。新的基座用 J2=0 对应 0°。
rotation = radians(90 - 107.534 * ratio)

def forward(joints):
    shoulder = radians(joints[0] * ratio)
    elbow = radians((joints[1] - straight) / -3)
    return (275 * (cos(shoulder) + cos(shoulder + elbow)),
            275 * (sin(shoulder) + sin(shoulder + elbow)))

targets, measured, changed = [], [], []
for cell, sample in old.items():
    x, y = sample['target_mm']
    expected = x * cos(rotation) - y * sin(rotation), x * sin(rotation) + y * cos(rotation)
    target = forward(new[cell])
    targets.append(dist(target, expected))
    feedback = [sample['axes'][node]['position'] for node in ('2', '3')]
    measured.append(dist(target, forward(feedback)))
    if (sample['axes']['3']['target'] < straight) != (new[cell][1] < straight):
        changed.append(cell)
assert max(targets) < 1e-6, max(targets)
assert max(measured) < 0.683, max(measured)
assert len(changed) == 18, changed
print(f'90 goals match; readback median {median(measured):.3f} mm, max {max(measured):.3f} mm; {len(changed)} elbow changes')
