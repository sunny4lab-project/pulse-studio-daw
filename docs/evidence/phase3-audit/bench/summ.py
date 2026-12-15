import json,sys,os,statistics as st,glob
root=sys.argv[1]
rows={}
for f in glob.glob(os.path.join(root,'*','PulseStudio-benchmark.json')):
    d=os.path.basename(os.path.dirname(f)); s,b,r=d.split('-')
    j=json.load(open(f)); c=j['callbackPercentOfDeadline']; blk=j['config']['block']; us=1e6*blk/j['config']['rate']
    rows.setdefault((s,b),[]).append(dict(mean=c['mean']*us/100,p99=c['p99']*us/100,p999=c['p99_9']*us/100,max=c['max']*us/100,miss=c['overDeadline'],cpu=j['processCpuPercentOfAudioTime'],rss=j['residentMemory']['endKb'],sbl=j.get('sandboxLateBlocks',0),cls=j['deadlineClassification']))
names={'s1':'48 ch / 32, plain','s2':'48 ch / 64, 1 insert, Broadcast mix, 4 IEM','s3':'128 ch / 256, Broadcast mix','s4':'16 ch / 64, 1 crash-safe insert each','s5':'32 ch / 128, AI, Broadcast mix'}
print('| Scenario | Callback mean us (median of 3) | p99 us | p99.9 us | Max us | Misses (3 runs) | Process CPU % | End RSS KiB | Late helper blocks |')
print('|---|---:|---:|---:|---:|---:|---:|---:|---:|')
for s in ['s1','s2','s3','s4','s5']:
    a=rows.get((s,'A'),[]);b=rows.get((s,'B'),[])
    if not a or not b: continue
    m=lambda L,k: st.median([x[k] for x in L])
    t=lambda L,k: sum(x[k] for x in L)
    print(f"| {names[s]} | {m(a,'mean'):.1f} → {m(b,'mean'):.1f} | {m(a,'p99'):.1f} → {m(b,'p99'):.1f} | {m(a,'p999'):.1f} → {m(b,'p999'):.1f} | {m(a,'max'):.0f} → {m(b,'max'):.0f} | {t(a,'miss')} → {t(b,'miss')} | {m(a,'cpu'):.2f} → {m(b,'cpu'):.2f} | {m(a,'rss'):.0f} → {m(b,'rss'):.0f} | {t(a,'sbl')} → {t(b,'sbl')} |")
