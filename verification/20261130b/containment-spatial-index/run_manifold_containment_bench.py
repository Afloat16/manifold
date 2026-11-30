from pathlib import Path
import json,os,subprocess,statistics,time,hashlib
root=Path.cwd();out=root/'manifold-containment-runs';out.mkdir(exist_ok=True)
module=root/'manifold-containment/build/bindings/python'
libraries={'A':root/'numeric_new/manifold-baseline','B':root/'manifold-containment/build/src'}
records=[]
for i,label in enumerate('ABBAABBA'):
 path=out/f'{i:02d}-{label}.json';env={**os.environ,'PYTHONPATH':str(module),'LD_LIBRARY_PATH':str(libraries[label]),'TMPDIR':str(root/'lerobot-tmp')}
 start=time.time()
 with (out/f'{i:02d}-{label}.log').open('w') as log:
  subprocess.run(['taskset','-c','3',str(root/'numeric_new/manifold-py/bin/python'),str(root/'benchmark_manifold_containment.py'),str(path),label],env=env,stdout=log,stderr=subprocess.STDOUT,check=True)
 j=json.loads(path.read_text())
 actual=list(j['libraries'])
 assert len(actual)==1 and Path(actual[0]).parent==libraries[label],actual
 records.append({'file':path.name,'lane':label,'elapsed_seconds':time.time()-start,'libraries':j['libraries']})
 (out/'runs.json').write_text(json.dumps(records,indent=2)+'\n')
 print(json.dumps(records[-1]),flush=True)
runs=[json.loads((out/r['file']).read_text()) for r in records]
rows=[]
for i,case in enumerate(runs[0]['cases']):
 for run in runs:
  assert run['cases'][i]['component_polygons']==case['component_polygons'],case['name']
  assert run['cases'][i]['component_areas']==case['component_areas'],case['name']
  assert run['cases'][i]['input_sha256']==case['input_sha256'],case['name']
 row={k:case[k] for k in ['name','input_vertices','input_contours','components','input_sha256','output_sha256']}
 for label,key in [('A','base'),('B','candidate')]:
  v=[r['cases'][i]['median_thread_cpu_ns']/1e6 for r in runs if r['label']==label]
  row[key+'_cpu_ms']=statistics.median(v);row[key+'_range_ms']=[min(v),max(v)]
 row['speedup']=row['base_cpu_ms']/row['candidate_cpu_ms'];rows.append(row)
summary={'order':'ABBAABBA','fresh_processes':8,'cpu':3,'warmups':2,'samples_per_case':9,'all_component_order_coordinates_areas_exactly_equal':True,'rows':rows,'libraries':records[0]['libraries']|records[1]['libraries']}
(out/'summary.json').write_text(json.dumps(summary,indent=2)+'\n')
for r in rows:print(r['name'],r['base_cpu_ms'],r['candidate_cpu_ms'],r['speedup'],flush=True)
