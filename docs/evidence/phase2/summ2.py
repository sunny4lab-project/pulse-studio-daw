import json,sys,glob,os
for f in sorted(glob.glob(os.path.join(sys.argv[1],'*.json'))):
    j=json.load(open(f));c=j['callbackPercentOfDeadline'];cfg=j['config'];k=j.get('deadlineClassification',{});p=j.get('schedulingProbe')
    extra=f" cls(cpu={k.get('cpuBound')},pre={k.get('preempted')},mix={k.get('mixed')},alloc={k.get('blocksWithAllocation')},late={k.get('lateStarts')},maxcpu={k.get('maxThreadCpuUs',0):.0f}us)" if k else ""
    if p: extra+=f" probe(late1ms={p['late1ms']},max={p['maxLateUs']/1000:.2f}ms,overDuringStall={p['overDeadlineDuringStall']}) thread={j['callbackThread']}"
    mean_us=c['mean']/100*cfg['block']/cfg['rate']*1e6
    print(f"{os.path.basename(f):24s} blk={cfg['block']:4d} ch={cfg['channels']:3d} mean={c['mean']:6.2f}({mean_us:6.1f}us) p95={c['p95']:6.2f} p99={c['p99']:6.2f} p999={c['p99_9']:7.2f} max={c['max']:8.2f} over={c['overDeadline']:3d} cpu={j['processCpuPercentOfAudioTime']:5.1f} rss={j['residentMemory']['afterWarmupKb']/1024:.1f}->{j['residentMemory']['endKb']/1024:.1f}MB{extra}")
