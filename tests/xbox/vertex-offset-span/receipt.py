"""Print exact expected 24 little-endian uint32 words; all eight failure words must be zero."""
expected=[0x56535031,26,6,20,104,16,12,12,12,0,32,2,4,1228800,1228800,1,16434,16434,0,0,0,0,0,0x50415353]
if __name__=='__main__':print(expected)
