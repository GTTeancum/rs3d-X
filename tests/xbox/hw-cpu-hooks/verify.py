from pathlib import Path
import os,subprocess,tempfile
h=Path(__file__).resolve().parent;s=(h.parents[2]/'src/xbox/modern_device.c').read_text();a=s.index('void modern_Submit(const ModernVert');b=s.index('static bool read_picture(',a)
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'actual.inl').write_text(s[a:b]);
 for opt in (0,2):
  for legacy in (0,1):
   subprocess.run([os.environ.get('CC','cc'),'-Wall','-Wextra','-Wno-misleading-indentation','-Werror','-std=c11','-O'+str(opt),'-DLEGACY='+str(legacy),'-DNXDK','-DRS3D_XBOX_HW_PROFILE=1','-I'+str(h.parents[2]/'src'),'-I'+str(p),str(h/'proof.c'),'-o',str(p/'fixture')],check=True);subprocess.run([str(p/'fixture')],check=True)
