from pathlib import Path
import os,json,subprocess
root=Path.cwd();repo=root/'manifold-containment';py=root/'numeric_new/manifold-py/bin/python';env={**os.environ,'TMPDIR':str(root/'lerobot-tmp'),'PYTHONPATH':str(repo/'build/bindings/python'),'LD_LIBRARY_PATH':str(repo/'build/src')}
diff=subprocess.check_output(['git','diff','-U0','--','src/boolean2_offset.cpp','test/cross_section_complex_test.cpp'],cwd=repo,text=True)
subprocess.run([str(py),str(root/'numeric_new/manifold-py/bin/clang-format-diff.py'),'-p1','-i','-binary',str(root/'numeric_new/manifold-py/bin/clang-format')],cwd=repo,text=True,input=diff,check=True)
subprocess.run(['git','diff','--check'],cwd=repo,check=True)
tasks=[('build-final',['taskset','-c','3',str(root/'numeric_new/manifold-py/bin/cmake'),'--build','build','-j','1']),('native-final',['taskset','-c','3','./build/test/manifold_test','--gtest_filter=CrossSection.*:CrossSectionComplex.*:CrossSectionOffsetCorpus.*:Boolean2.*:CBIND.*-CBIND.meshgl_options_short_size_aborts']),('python-final',['taskset','-c','3',str(py),'-m','pytest','-q','bindings/python/tests'])]
results=[]
for label,cmd in tasks:
 with (root/f'manifold-containment-{label}.log').open('w') as log:
  r=subprocess.run(cmd,cwd=repo,env=env,stdout=log,stderr=subprocess.STDOUT)
 results.append({'stage':label,'command':cmd,'exit_code':r.returncode});print(results[-1],flush=True)
 (root/'manifold-containment-validation-final.json').write_text(json.dumps(results,indent=2)+'\n')
 if r.returncode:raise SystemExit(r.returncode)
subprocess.run([str(py),str(root/'run_manifold_containment_bench.py')],cwd=root,check=True)
