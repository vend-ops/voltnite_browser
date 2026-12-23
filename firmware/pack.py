from pathlib import Path
import sys,re
root=Path(__file__).resolve().parent/'site'
files=sorted(p for p in root.iterdir() if p.is_file())
assert (root/'index.html').exists()
with open(sys.argv[1],'w') as f:
    for i,p in enumerate(files):
        assert re.fullmatch(r'[a-zA-Z0-9_.-]+',p.name)
        b=p.read_bytes()
        print('static const unsigned char data%d[]={'%i,file=f)
        for j in range(0,len(b),32):print(','.join(map(str,b[j:j+32]))+',',file=f)
        print('0};',file=f)
    print('static const Asset assets[]={',file=f)
    for i,p in enumerate(files): print('{"%s",data%d,sizeof(data%d)-1},'%(p.name,i,i),file=f)
    print('{0}};',file=f)
