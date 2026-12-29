import importlib.util,json,pathlib
root=pathlib.Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('split',root/'tools/split_v1_component.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
a=json.loads((root/'examples/v1-component.json').read_text());original=json.dumps(a)
rows=m.split(a,columns=3,width=2,height=2)
assert len(rows)==6 and len({r['id'] for r in rows})==6 and json.dumps(a)==original
assert [r['options']['plugin_config']['values']['field'] for r in rows]==['usage_percent','core0_percent','core1_percent','temperature_c','used_percent','download_mbps']
assert all(r['options']['plugin_config']['schema_version']==2 and not r['entity_id'].startswith('z3-bind:') for r in rows)
assert [r['entity_id'] for r in rows[:3]]==['pc.cpu']*3
assert rows[-1]['col']==4 and rows[-1]['row']==2
for bad in ['usage_percent,,core0_percent','usage_percent,usage_percent','x'*64,'bad field']:
 a['options']['plugin_config']['values']['metric0_field']=bad
 try:m.split(a)
 except ValueError:pass
 else:raise AssertionError('invalid legacy configuration accepted')
print('PASS offline migration: split all fields, same-resource independent cards, explicit grid, invalid inputs rejected')
