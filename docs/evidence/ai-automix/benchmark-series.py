import subprocess, json, os, sys, itertools
CAND="/home/claude/src/pulse-studio-daw/build/PulseStudio_artefacts/Release/Pulse Studio"
BASE="/tmp/baseline/Pulse Studio"
out=[]
def run(label,binary,args):
    d=f"/tmp/perf/w"; os.makedirs(d,exist_ok=True)
    jf=os.path.join(d,"PulseStudio-benchmark.json")
    if os.path.exists(jf): os.remove(jf)
    p=subprocess.run([binary,"--benchmark"]+args,cwd=d,env=dict(os.environ,DISPLAY=":99"),capture_output=True,text=True,timeout=1800)
    try: j=json.load(open(jf))
    except Exception as e: j={"error":str(e)}
    j["label"]=label; j["args"]=args; out.append(j)
    c=j.get("callbackPercentOfDeadline",{})
    print(label,args,"mean %.2f p99 %.2f p99.9 %.2f max %.2f over %s cpu %.2f sys %s inv %s rss %s"%(c.get("mean",0),c.get("p99",0),c.get("p99_9",0),c.get("max",0),c.get("overDeadline"),j.get("processCpuPercentOfAudioTime",0),j.get("systemCpuPercentAllCores"),j.get("contextSwitches",{}).get("involuntary") if isinstance(j.get("contextSwitches"),dict) else None,j.get("residentMemory",{}).get("endKb")),flush=True)
    json.dump(out,open("/tmp/perf/results.json","w"),indent=1)
common=["--channels=32","--block=256","--plugins=1"]
# 1. Unpaced, alternating, 60 s audio: baseline, AI off, AI on
for r in range(4):
    run("baseline",BASE,common+["--seconds=60"])
    run("ai-off",CAND,common+["--seconds=60"])
    run("ai-on",CAND,common+["--seconds=60","--ai"])
# 2. Long unpaced stress, 600 s audio each
for r in range(2):
    run("ai-off-long",CAND,common+["--seconds=600"])
    run("ai-on-long",CAND,common+["--seconds=600","--ai"])
# 3. Paced like a device (real-time), AI thread at true 15 Hz
for r in range(3):
    run("ai-off-paced",CAND,common+["--seconds=60","--paced"])
    run("ai-on-paced",CAND,common+["--seconds=60","--paced","--ai"])
for r in range(2):
    run("ai-off-paced-64",CAND,["--channels=32","--block=64","--plugins=1","--seconds=30","--paced"])
    run("ai-on-paced-64",CAND,["--channels=32","--block=64","--plugins=1","--seconds=30","--paced","--ai"])
