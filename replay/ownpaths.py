# ownpaths.py <recording> <out folder>: the recording with every saved file inside this run's own folder
import json, os, sys
o = os.path.abspath(sys.argv[2])
for line in open(sys.argv[1], encoding="utf-8"):
    if line.strip():
        a = json.loads(line)
        if "path" in a: a["path"] = os.path.join(o, a["path"].replace("\\", "/").split("/")[-1])
        print(json.dumps(a))
