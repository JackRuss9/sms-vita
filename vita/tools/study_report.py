#!/usr/bin/env python3
"""Tables from a STUDY TOUR's log (ux0:data/sms/sms.log).

Each measured view ("[study] window base ...") is followed by its report (vita/src/vita_perf.cpp). Prints one line a view: frames a
second, slow frames, the CPU time of the game's, render and GL threads and the GPU's per frame, draws and vertices; then the views
from the slowest up and, for those that were measured again with the detailed timers, the objects that took the longest.

usage: study_report.py sms.log [--elf sms] [--slow N]
  --elf: the build's ELF, to name the objects' classes
"""
import argparse, bisect, re, subprocess

ap = argparse.ArgumentParser()
ap.add_argument('log')
ap.add_argument('--elf')
ap.add_argument('--slow', type=int, default=25)
a = ap.parse_args()

names, base = [], 0
if a.elf:
    for l in subprocess.run(['arm-vita-eabi-nm', '-C', '--defined-only', a.elf], capture_output=True, text=True).stdout.splitlines():
        p = l.split(' ', 2)
        if len(p) == 3:
            names.append((int(p[0], 16), p[2]))
            if p[2] == 'sms_vita_prof_now':
                base = int(p[0], 16) & ~1
    names.sort()


def name(addr, now):
    if not names:
        return '%08x' % addr
    at = addr - (now & ~1) + base
    i = bisect.bisect(names, (at, '\xff')) - 1
    return names[i][1].replace('vtable for ', '') if i >= 0 else '%08x' % addr


views, cur = [], None
num = r'([\d.]+)'
for l in open(a.log, errors='replace'):
    m = re.match(r'\[study\] window (\S+(?: without=\S+)?) stop=(\d+)/\d+ scene=(\S+) area=(\S+) view=(\d+)/\d+ at=(\S+) name=(.*)', l)
    if m:
        cur = dict(kind=m[1], stop=int(m[2]), scene=m[3], area=m[4], view=int(m[5]), at=m[6], name=m[7].strip(), threads={}, objects=[])
        views.append(cur)
        continue
    if l.startswith('[study] window'):
        cur = None
    if cur is None:
        continue
    m = re.match(r'\[vita\] frames: (\d+), over 35 ms (\d+), over 50 ms (\d+), longest ' + num, l)
    if m:
        cur.update(frames=int(m[1]), over35=int(m[2]), over50=int(m[3]), longest=float(m[4]))
    m = re.match(r'\[vita\] perf over ' + num + r' s: ' + num + r' frames/s \(resolution (\d+)%\);(.*?); all threads', l)
    if m:
        cur.update(fps=float(m[2]), res=int(m[3]), threads={k: int(v) for k, v in re.findall(r' (\S+) (\d+)%', m[4])})
    m = re.search(r'render thread .*?, ' + num + r' ms/frame; game waited ' + num, l)
    if m:
        cur.update(render=float(m[1]), waited=float(m[2]))
    m = re.search(r'GPU per frame: busy ' + num + r' ms', l)
    if m:
        cur['gpu'] = float(m[1])
    m = re.search(r'last frame: (\d+) draws, (\d+) vertices', l)
    if m:
        cur.update(draws=int(m[1]), verts=int(m[2]))
    m = re.search(r'objects per frame \(sms_vita_prof_now at 0x([0-9a-f]+)\):(.*)', l)
    if m:
        cur['objects'] = [(float(t), name(int(p, 16), int(m[1], 16)), float(n)) for p, t, n in
                          re.findall(r'0x([0-9a-f]+) ' + num + r' ms \(sound [\d.]+\) x(\d+)', m[2])]


def line(v):
    f = v.get('fps', 0)
    th = ' '.join('%s %.0f' % (k, p * 10 / f) for k, p in sorted(v['threads'].items(), key=lambda x: -x[1])[:6]) if f else ''
    return '%-16s %-5s %d  %5.1f fps %3d%%  slow %3d/%3d  max %5.0f ms  render %5.1f  GPU %5.1f  draws %4d  verts %6d | ms/frame: %s' % (
        v['scene'], v['area'], v['view'], f, v.get('res', 0), v.get('over35', 0), v.get('frames', 0), v.get('longest', 0), v.get('render', 0),
        v.get('gpu', 0), v.get('draws', 0), v.get('verts', 0), th)


basev = [v for v in views if v['kind'] == 'base']
print('%d views measured' % len(basev))
for v in basev:
    print(line(v))
print('\nThe slowest:')
for v in sorted(basev, key=lambda v: v.get('fps', 99))[:a.slow]:
    print(line(v), ' at', v['at'], v['name'])
    for d in views:
        if d['kind'] == 'detail' and (d['stop'], d['view']) == (v['stop'], v['view']):
            for t, n, c in d['objects'][:10]:
                print('      %5.1f ms x%-4.0f %s' % (t, c, n))

# COMPARE: what the frame costs without an option, against the windows with all of them before and after
runs = {}
for v in views:
    if v['kind'].startswith('compare'):
        runs.setdefault(v['stop'], []).append(v)
by = {}
for stop, vs in runs.items():
    with_all = [v for v in vs if v['kind'].endswith('=-') and v.get('fps')]
    if not with_all:
        continue

    def costs(v):
        cpu = lambda k: v['threads'].get(k, 0) * 10 / v['fps']
        return [1000 / v['fps'], v.get('render', 0), v.get('gpu', 0), cpu('Main'), cpu('T2')]
    base = [sum(c) / len(with_all) for c in zip(*map(costs, with_all))]
    for v in vs:
        if not v['kind'].endswith('=-') and v.get('fps'):
            by.setdefault(v['kind'].split('=')[1], []).append([c - b for c, b in zip(costs(v), base)] + [v['scene']])
if by:
    print('\nWithout each option, ms a frame more (mean of the stops: frame, render thread, GPU, game thread, GL thread):')
    for k, rows in sorted(by.items(), key=lambda x: -sum(r[0] for r in x[1]) / len(x[1])):
        print('%-28s' % k, ' '.join('%+6.1f' % (sum(r[i] for r in rows) / len(rows)) for i in range(5)),
              ' in %d: %s' % (len(rows), ' '.join('%s %+.1f' % (r[5], r[0]) for r in rows)))
