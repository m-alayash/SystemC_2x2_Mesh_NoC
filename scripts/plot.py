#!/usr/bin/env python3
import csv,sys
from pathlib import Path
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
rows=list(csv.DictReader(open(sys.argv[1],newline='')))
out=Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
for metric,title,filename in [('avg_latency','Average packet latency (cycles)','latency.png'),('throughput','Delivered packets per cycle','throughput.png'),('rejected','Rejected injection attempts','rejections.png')]:
    fig,ax=plt.subplots(figsize=(7,4))
    for pattern in ['uniform','hotspot']:
        data=sorted([r for r in rows if r['pattern']==pattern],key=lambda r:float(r['rate']))
        ax.plot([float(r['rate']) for r in data],[float(r[metric]) for r in data],marker='o',label=pattern)
    ax.set(xlabel='Injection probability per node per cycle',ylabel=title,title=title)
    ax.grid(alpha=.25);ax.legend();fig.tight_layout();fig.savefig(out/filename,dpi=160);plt.close(fig)
