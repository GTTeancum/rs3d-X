# Exact counts arise from the authored synthetic job sequence/readbacks, not from a guest substitute.
import json
R=[(0,0),(0,1),(0,1),(0,2),(1,2),(2,2),(3,2),(4,2),(4,3),(4,4),(4,4),(5,4),(6,4),(7,0)]
a=[0]*24;a[0]=0x53435331
for n in range(1,len(R)+1):
 for arm in range(2):
  a[2]+=1;a[14]+=1
  for k,(r,mode) in enumerate(R[:n]):
   if k==0 or k==n-1:a[16]+=4
   a[3+arm]+=1
   if k and R[k]==R[k-1]:a[10+arm]+=1;continue
   if arm and k and R[k][0]==R[k-1][0]:a[7]+=1;a[8]+=34
   else:a[5+arm]+=1
   if arm:a[9]+=18+(4 if mode==1 else 0)+(6 if mode in (2,4) else 0)
  a[12]+=640*480;a[13]+=640*480
 a[1]+=1
for arm in range(2):
 a[3+arm]+=2;a[5+arm]+=2;a[16]+=8;a[15]+=1;a[12]+=640*480;a[13]+=640*480;a[2]+=1
 if arm:a[9]+=36
a[17]=1;a[18]=17*a[2];a[19]=a[2];a[23]=0x50415353
print(json.dumps(a))
