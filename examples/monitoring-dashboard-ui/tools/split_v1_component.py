#!/usr/bin/env python3
"""Offline V1 four-slot component -> V2 independent metric component drafts.
Never writes an existing layout. Review coordinates and collisions before import.
"""
import argparse
import json
import re
from pathlib import Path

FIELDS = ("usage_percent", "temperature_c", "used_percent", "download_mbps")
CHARTS = (0, 0, 2, 1)
ID = "monitoring-dashboard-ui"


def split(component, global_values=None, *, columns=3, width=1, height=1,
          origin_col=0, origin_row=0):
    if component.get("target") != "zero3-ui:" + ID:
        raise ValueError("not a legacy V1 monitoring component")
    binding = component.get("entity_id", "")
    if not binding.startswith("z3-bind:"):
        raise ValueError("legacy four-resource binding required")
    ids = binding[8:].split("|")
    if len(ids) != 4 or len(set(ids)) != 4 or any(not x or len(x.encode()) > 179 or any(ord(c)<32 or ord(c)==127 for c in x) for x in ids):
        raise ValueError("expected four distinct valid resource IDs")
    opts = component.get("options", {}).get("plugin_config", {})
    if opts and opts.get("schema_version") != 1:
        raise ValueError("expected legacy instance schema 1")
    values = opts.get("values", {})
    g = global_values or {}
    prefix = component.get("id", "")
    if not isinstance(prefix,str) or not re.fullmatch(r"[A-Za-z0-9_.-]{1,54}",prefix):
        raise ValueError("legacy component ID must be 1..54 safe characters")
    if any(type(n) is not int or n < 1 for n in (columns,width,height)) or min(origin_col,origin_row)<0:
        raise ValueError("invalid grid dimensions")
    result=[]
    for slot, rid in enumerate(ids):
        fields=values.get(f"metric{slot}_field", FIELDS[slot])
        if not isinstance(fields,str):
            raise ValueError("legacy field must be a string")
        keys=[x.strip() for x in fields.split(",")]
        if not 1<=len(keys)<=3 or len(set(keys))!=len(keys) or any(not re.fullmatch(r"[A-Za-z0-9_.-]{1,63}",x) for x in keys):
            raise ValueError(f"invalid or ambiguous legacy slot {slot} fields")
        chart=values.get(f"metric{slot}_chart",g.get(f"metric{slot}_chart",CHARTS[slot]))
        refresh=values.get("refresh_ms",g.get("refresh_ms",5000))
        points=values.get("history_points",g.get("history_points",60))
        for val,lo,hi in ((chart,0,5),(refresh,1000,30000),(points,24,120)):
            if type(val) is not int or not lo<=val<=hi:raise ValueError("legacy setting outside supported range")
        for j,field in enumerate(keys):
            n=len(result)
            title=field[:48]
            result.append({"id":f"{prefix}-{slot+1}-{j+1}","type":"feature","enabled":component.get("enabled",True),
                "col":origin_col+(n%columns)*width,"row":origin_row+(n//columns)*height,"w":width,"h":height,
                "name":title,"target":"zero3-ui:"+ID,"entity_id":rid,
                "options":{"plugin_config":{"schema_version":2,"values":{"title":title,"field":field,"chart":chart,"refresh_ms":refresh,"history_points":points}}}})
    return result


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("component",type=Path);p.add_argument("--global-settings",type=Path)
    for k,d in (("columns",3),("width",1),("height",1),("origin-col",0),("origin-row",0)):
        p.add_argument("--"+k,type=int,default=d)
    a=p.parse_args();g=json.loads(a.global_settings.read_text()) if a.global_settings else {}
    print(json.dumps(split(json.loads(a.component.read_text()),g.get("values",g),columns=a.columns,width=a.width,height=a.height,origin_col=a.origin_col,origin_row=a.origin_row),ensure_ascii=False,indent=2))

if __name__=="__main__":main()
