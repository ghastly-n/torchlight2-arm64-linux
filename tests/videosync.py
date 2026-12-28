# videosync.py TRACE LOG REFERENCE.f32(48000 Hz stereo) : how far the sound is behind the picture's clock, second by second
import sys,struct,numpy as np
d=open(sys.argv[1],'rb').read(); i=0; T=[]; A=[]
while i+16<=len(d):
    t,n=struct.unpack('<2d',d[i:i+16]); n=int(n); i+=16; a=np.frombuffer(d[i:i+n*8],'<f4'); i+=n*8
    if len(a)<n*2: break
    T.append((t,sum(len(x) for x in A))); A.append(a.reshape(-1,2).mean(1))
a=np.concatenate(A); r=np.fromfile(sys.argv[3],'<f4').reshape(-1,2).mean(1); C=[tuple(map(float,l.split()[1:3])) for l in open(sys.argv[2],errors='replace') if l.startswith('CLOCK')]
off=np.median([c-t for t,c in C]); st=np.array([x[1] for x in T]); tt=np.array([x[0] for x in T]); W=48000
nz=np.nonzero(np.abs(a)>1e-5)[0]; print('first sound at clock %.3f'%(np.interp(nz[0],st,tt)+off))
for s in range(int(nz[0]),len(a)-W,W*2):
    x=a[s:s+W]
    if x.std()<1e-4: continue
    clk=np.interp(s,st,tt)+off; lo=max(0,int((clk-2)*48000)); y=r[lo:lo+W+4*48000]
    if len(y)<W: break
    N=1<<int(np.ceil(np.log2(len(y)+W))); c=np.fft.irfft(np.fft.rfft(y,N)*np.conj(np.fft.rfft(x,N)),N)[:len(y)-W+1]; e=np.convolve(y*y,np.ones(1),'same'); cs=np.concatenate([[0],np.cumsum(y*y)]); nrm=np.sqrt((cs[W:]-cs[:-W])*(x@x))+1e-9; q=c/nrm[:len(c)]; j=int(q.argmax()); print('clock %5.1f s: sound is %+.0f ms behind (match %.2f)'%(clk,(clk-(lo+j)/48000)*1000,q[j]))
