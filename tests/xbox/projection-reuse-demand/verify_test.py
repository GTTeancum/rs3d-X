#!/usr/bin/env python3
# A prior inside row and a clipped fan with three output rows are distinct.
from pathlib import Path
import subprocess,sys,tempfile
tool=Path(__file__).with_name("verify.py")
row="""TEST NV2A PROFILE tick 300 span 1992 flips 30 ok
TEST PROJECTION SAMPLE tick 300 calls/chosen/good/drop/nested/sat 30 1 1 0 0 0 runs/resets/state 3 3 0
TEST PROJECTION ROUTE tick 300 screen/inside/empty/cut 2 3 1 2 world hist0/1/2/3 2 2 1 1 inside hist0/1/2/3 1 0 1 1
TEST PROJECTION CORNERS tick 300 world/raw/compatible/exact/conflict/all3fallback/collisions 18 10 7 5 0 0 2
TEST PROJECTION POSITION tick 300 raw/compatible/exact/conflict/all3fallback/collisions/payload 11 8 6 0 0 2 0 hist0/1/2/3 1 0 0 2
"""
def main():
    n=0
    with tempfile.TemporaryDirectory() as d:
        f=Path(d)/"numeric.log"
        def go(text,ok):
            nonlocal n;n+=1;f.write_text(text)
            p=subprocess.run([sys.executable,str(tool),str(f),"--min-tick","200","--min-world","1"],capture_output=True)
            if (p.returncode==0)!=ok:sys.exit(f"unexpected verifier result {n}: {p.stdout!r} {p.stderr!r}")
        go(row,True);go(row+row,True)
        go(row.replace("flips 30","flips 29"),False);go(row.replace("30 1 1 0 0 0","30 1 0 1 0 0"),False)
        go(row.replace("18 10 7 5 0 0 2","18 10 7 5 1 0 2"),False)
        go(row.replace("11 8 6 0 0 2 0","11 8 6 0 0 2 1"),False)
        go(row.replace("11 8 6 0 0 2 0","11 8 6 0 1 2 0"),False)
        go(row.replace("2 2 1 1 inside","3 1 1 1 inside"),False)
        go("\n".join(row.splitlines()[:-1]),False)
        go(row+row.replace("30 1 1 0 0 0","30 2 2 0 0 0"),False)
    print(f"PASS {n} numeric projection-demand parser cases")
if __name__=="__main__":main()
