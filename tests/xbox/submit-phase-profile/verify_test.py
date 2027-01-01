import importlib.util
from pathlib import Path
sp=importlib.util.spec_from_file_location('phase_verify',Path(__file__).with_name('verify.py'));v=importlib.util.module_from_spec(sp);sp.loader.exec_module(v)
s='''TEST real mission frame 1 tick 5 level 11 mode 0
TEST NV2A PROFILE tick 20 span 10 flips 30 submits 30 draws 9 packets 7 tris 8 7
TEST SUBMIT SAMPLE tick 20 eligible/chosen/good/drop 30 1 1 0 input/output/runs/packets/vertices 3 2 1 1 6 fences/stamps 1 10
TEST SUBMIT CLOCK tick 20 invalid 0 kernelMs 3 qpcHz 3375000 total 150 pre/state/clip/check/fence/pack/FIFO 10 15 65 9 11 20 20
TEST NV2A PROFILE tick 30 span 10 flips 30 submits 30 draws 9 packets 7 tris 8 7
TEST SUBMIT SAMPLE tick 30 eligible/chosen/good/drop 30 0 0 0 input/output/runs/packets/vertices 0 0 0 0 0 fences/stamps 0 0
TEST SUBMIT CLOCK tick 30 invalid 0 kernelMs 0 qpcHz 3375000 total 0 pre/state/clip/check/fence/pack/FIFO 0 0 0 0 0 0 0
TEST real mission frame 300 tick 40 level 11 mode 0'''
ans=v.report(s);assert ans['eligible']==60 and ans['sampled']==1 and ans['raw_ticks']==150 and ans['phase_ticks']['clipStage']==65
for a,b in [('300 tick 40','299 tick 40'),('level 11 mode 0','level 11 mode 1'),('30 span 10','30 span 9'),('invalid 0','invalid 1'),('30 1 1 0','30 1 0 1'),('3 2 1 1 6','3 2 1 1 5'),('flips 30 submits 30','flips 30 submits 31'),('3 2 1 1 6','3 2 8 1 6'),('fences/stamps 1 10','fences/stamps 1 11'),('total 150','total 149'),('qpcHz 3375000 total 0','qpcHz 3375100 total 0'),('0 0 0 0 fences/stamps 0 0','0 0 0 3 fences/stamps 0 0')]:
 try:v.report(s.replace(a,b));raise AssertionError((a,b))
 except ValueError:pass
print('PASS parser reconciles raw ticks and separate clocks and rejects missing, discontinuous, invalid, dropped, impossible or contradictory records')
