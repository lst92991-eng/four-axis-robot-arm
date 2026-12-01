"""用课堂正逆解输出的角度检查 90 个交点。"""

import json
import subprocess
import tomllib


def measured_config(site):
    return tomllib.loads(site.read_text(encoding='utf-8-sig'))


def sweep(args, site, tool, log):
    geometry = json.loads(subprocess.check_output([str(tool), str(site)], text=True, encoding='utf-8'))
    rows = [geometry['points'][r*9:(r+1)*9] for r in range(10)]
    points = [item for index, row in enumerate(rows) for item in (row[::-1] if index % 2 else row)]
    if args.plan:
        log('plan', waypoints=points, transfer_deg=geometry['transfer_deg'])
        for p in points:
            print(p['row'], p['col'], *p['joint_deg'])
        return

    from run_game import Bench
    cfg = measured_config(site)
    field = Bench(cfg)
    z = cfg['z']
    velocities = cfg['motion']['speed_deg_s']
    if args.case == 'grid90' and not z['touch_deg'] < z.get('hover_deg', z['travel_deg']) <= z['travel_deg']:
        raise ValueError('悬停角必须位于贴子角上方与搬运角之间')
    origin = next(p for p in points if (p['row'], p['col']) == tuple(args.start))

    def xy(target):
        _, j2, j3 = field.drive_pose()
        field.move_z(z['travel_deg'], velocities[0])
        straight = geometry['straight_deg']
        start, goal = j3 - straight, target[1] - straight
        goals = [geometry['transfer_deg'], target] if start*goal < 0 and min(abs(start), abs(goal)) > 5 else [target]
        for goal in goals:
            dj2, dj3 = abs(goal[0]-j2), abs(goal[1]-j3)
            seconds = max(dj2/velocities[1], dj3/velocities[2])
            if seconds:
                field.move_xy(*goal, dj2/seconds, dj3/seconds)
            _, j2, j3 = field.drive_pose()

    try:
        field.drive_open()
        field.magnet(False)
        source = origin
        for target in points:
            if args.case == 'pick90' and target != source:
                xy(source['joint_deg'])
                field.move_z(z['touch_deg'], velocities[0])
                field.magnet(True)
                field.hold_wait(z.get('grip_ms', 420))
            xy(target['joint_deg'])
            if args.case == 'grid90' and 'hover_deg' in z:
                field.move_z(z['hover_deg'], velocities[0])
            if args.case == 'pick90' and target != source:
                field.move_z(z.get('release_deg', z['touch_deg']), velocities[0])
                field.magnet(False)
            source = target
            with field.bus:
                log('arrived', row=target['row'], col=target['col'], axes=field.drive.states)
        if args.case == 'pick90' and source != origin:
            xy(source['joint_deg'])
            field.move_z(z['touch_deg'], velocities[0])
            field.magnet(True)
            field.hold_wait(z.get('grip_ms', 420))
            xy(origin['joint_deg'])
            field.move_z(z.get('release_deg', z['touch_deg']), velocities[0])
            field.magnet(False)
        xy(cfg['motion']['observe_deg'])
    finally:
        try:
            if not field.stop():
                raise RuntimeError('停车状态未确认')
        finally:
            try:
                field.magnet(False)
            finally:
                field.close()
