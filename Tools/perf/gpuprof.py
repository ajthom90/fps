#!/usr/bin/env python3
"""Pull the ProfileGPU tables out of a game log.  gpuprof.py game.log [index] [--min 0.1] [--depth N]"""
import re, sys
def blocks(path):
    out=[]; cur=None
    for line in open(path, errors='replace'):
        if 'LogRHI: Display:' not in line:
            continue
        t=line.split('LogRHI: Display:',1)[1].rstrip('\n')
        if 'GPU Profile for Frame' in t:
            cur={'title':t.strip(),'rows':[]}; out.append(cur); continue
        if cur is None: continue
        if 'Frame Time' in t and ':' in t and 'ms' in t and 'ft' not in cur:
            cur['ft']=float(re.search(r'([\d.]+)ms',t).group(1))
        cells=[c for c in re.split('[┃│┊]',t)]
        if len(cells)>=16 and 'ms' in cells[7]:
            try:
                ex=float(cells[7].replace('ms','')); inc=float(cells[14].replace('ms',''))
                name=cells[15]; depth=(len(name)-len(name.lstrip(' ')))
                cur['rows'].append(dict(ex=ex,inc=inc,draws=int(cells[1]),idraws=int(cells[8]),dispatch=int(cells[2]),name=name.strip(),raw=name.rstrip()))
            except ValueError: pass
    return out
if __name__=='__main__':
    b=blocks(sys.argv[1])
    args=[a for a in sys.argv[2:] if not a.startswith('--')]
    mn=float(sys.argv[sys.argv.index('--min')+1]) if '--min' in sys.argv else 0.1
    if not args:
        for i,x in enumerate(b): print(i,x['title'],x.get('ft'),len(x['rows']))
    else:
        x=b[int(args[0])]; print(x['title'],'frame',x.get('ft'),'ms')
        for r in x['rows']:
            if r['inc']>=mn: print(f"{r['inc']:7.2f} incl {r['ex']:7.2f} excl  draws {r['idraws']:5d}  {r['raw']}")
