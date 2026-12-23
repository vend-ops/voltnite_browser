from pathlib import Path
from subprocess import run
def check(args):
    return run(['build/reader',*args],capture_output=True,text=True,timeout=120)
a,b,c,d=['build/'+n+'.ppm' for n in ['home','read','end','back']]
cycle=['240,656','240,603','240,603']
p=check([a,cycle[0],b,cycle[1],c,cycle[2],d])
assert p.returncode==0,p
assert p.stdout.splitlines()==['PAGE '+i+'.html' for i in ['index','reader','end','index']]
images=[Path(i).read_bytes().split(b'\n',3)[3] for i in (a,b,c,d)]
assert images[0]==images[3] and len(set(images))==3
assert all(len(i)==480*800*3 for i in images)
def rgb(i,x,y):
    pos=(y*480+x)*3
    return tuple(i[pos:pos+3])
assert rgb(images[0],300,250)[0]>200
assert rgb(images[0],90,655)[0]>220
assert check(['0,0']).returncode==2
assert check(['240,656','240,690']).stdout.endswith('PAGE index.html\n')
p=check(cycle*25)
assert p.returncode==0 and p.stdout.count('PAGE ')==76
print('PASS: 480x800 RGB565, JPEG, CSS, JS navigation, back, missed tap and 25 cycles')
