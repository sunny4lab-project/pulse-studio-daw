import csv,json,pathlib,statistics as st
data=[]
for d in ['pre','post','paired']:
 for p in sorted(pathlib.Path(d).glob('*.json')):
  j=json.loads(p.read_text())
  c=j['config']; t=j['callbackPercentOfDeadline']; m=j['residentMemory']; k=j['deadlineClassification']
  v='before' if d=='pre' or p.name.startswith('before') else 'final'
  r=dict(build=v,scenario=str(p),channels=c['channels'],block=c['block'],mixes=c['monitorMixes'],ai=c['aiAutoMix'],plugins=c['pluginsPerChannel'],sandbox=c['sandboxed'],paced=c['paced'],callbacks=j['callbacks'])
  r.update({x+'_us':round(t[x]*1e4*c['block']/c['rate'],3) for x in ['mean','p95','p99','p99_9','max']})
  r.update(misses=t['overDeadline'],**k,stallOverlap=j.get('schedulingProbe',{}).get('overDeadlineDuringStall',''),lateHelper=j['sandboxLateBlocks'],cpuPctAudio=round(j['processCpuPercentOfAudioTime'],3),**m,finite=j['outputFinite'])
  data.append(r)
with open('matrix.csv','w') as f:
 w=csv.DictWriter(f,fieldnames=data[0].keys(),lineterminator="\n");w.writeheader();w.writerows(data)
for v in ['before','final']:
 a=[r for r in data if r['build']==v and not r['scenario'].startswith('paired')]
 if not a: continue
 print(v,len(a),{x:sum(r[x] for r in a) for x in ['callbacks','misses','cpuBound','preempted','mixed','cpuUnknown','blocksWithAllocation','gatedSilentBlocks','lateHelper']})
 print('finite',all(r['finite'] for r in a),'max growth',max(r['growthKb'] for r in a),'maxrss',max(r['endKb'] for r in a))
 for r in a:
  if r['paced'] or r['sandbox'] or (r['channels']==128 and r['block']==16):
   print(*[r[x] for x in ['scenario','mean_us','p95_us','p99_us','p99_9_us','max_us','misses','cpuBound','preempted','mixed','stallOverlap','cpuPctAudio','afterWarmupKb','growthKb']])
 for key in sorted({(r['channels'],r['block'],r['mixes']) for r in data if r['scenario'].startswith('paired')}):
  b=[r for r in data if r['scenario'].startswith('paired') and r['build']==v and (r['channels'],r['block'],r['mixes'])==key]
  if b:print(key,len(b),*[round(st.median(r[x] for r in b),2) for x in ['mean_us','cpuPctAudio','afterWarmupKb','endKb','growthKb']],sum(r['misses'] for r in b))
