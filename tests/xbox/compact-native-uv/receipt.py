# Number of actual expected production calls and checks for the synthetic fixture.
import json
r=[0]*32;r[0]=0x43555631;r[1]=9;r[2]=18;r[3]=14;r[4]=15;r[5]=r[6]=18*640*480;r[7]=19
r[9]=(2+2*9)*4;r[10]=(r[3]+r[4])*4;r[11]=r[12]=8*6+4095*4+6;r[13]=1;r[14]=r[15]=640*480;r[16]=18;r[17]=2;r[18]=3
r[19:24]=[40,32,4095*4*40,4095*4*32,1];r[24:28]=[16,16*4*59,16*4*59*8,1];r[31]=0x50415353
print(json.dumps(r))
