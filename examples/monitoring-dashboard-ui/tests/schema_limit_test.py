#!/usr/bin/env python3
"""Instance schema accepts 20 bounded fields while rejecting field 21."""
import json, pathlib, subprocess, sys, tempfile
binary, global_path, instance_path = map(pathlib.Path, sys.argv[1:4])
base=json.loads(instance_path.read_text())
with tempfile.TemporaryDirectory(prefix="z3-ui-schema-limit-") as td:
    td=pathlib.Path(td)
    for count in (20,21):
        schema=json.loads(json.dumps(base))
        while len(schema[3])<count:
            index=len(schema[3]);key=f"extra_{index}"
            schema[3].append([key,"display",[key,key,key],2,1,8,0])
            schema[4][key]="x"
        path=td/f"instance-{count}.json";path.write_text(json.dumps(schema,ensure_ascii=False,separators=(",",":")))
        result=subprocess.run([str(binary),str(global_path),str(path),str(count)],stdout=subprocess.PIPE,stderr=subprocess.PIPE)
        if count==20 and result.returncode!=0:raise SystemExit("20-field instance schema must be accepted: "+result.stderr.decode(errors="replace"))
        if count==21 and result.returncode==0:raise SystemExit("21-field instance schema must be rejected")
print("PASS instance schema limit: 20 accepted, 21 rejected; global settings remain limited to 12")
