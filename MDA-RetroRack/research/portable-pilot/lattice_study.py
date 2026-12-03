"""Research-only Schur realization of mda RezFilter; no audio output."""
import math
import numpy as np


def original(i,q,g):
    t=q*(2+i+1.1*i*i)
    a=1+i*(t-1)
    return np.array([[a,-i*t],[i*a,1-i-i*i*t]]), np.array([i*g,i*i*g])


def lattice(i,q,g):
    A,B=original(i,q,g)
    tr=np.trace(A); det=(1-i)*A[0,0]
    # 1+det-tr=i*i exactly. Avoid cancellation near i=0.
    k2=det
    k1=-1+i*i/(1+det)
    if not abs(k1)<1 or not abs(k2)<1:
        return None
    s=math.sqrt((1-k1)*(1+k1))
    F=np.array([[-k1,-s],[k2*s,-k2*k1]])
    h0=B[1]; h1=(A@B)[1]
    J=np.array([h0,(-k1*h0-h1)/s])
    return F,J

if __name__=='__main__':
    worst=0.; cases=0; maxnorm=0.
    for q in (0.,.3,.6,.9,.99):
        for i in (.001,.01,.05,.1,.2,.5,.8,1.,1.05,1.1,1.2,1.29):
            c=lattice(i,q,.5)
            if c is None:continue
            F,J=c; A,B=original(i,q,.5)
            assert np.max(np.abs(np.linalg.eigvals(A)))<1
            maxnorm=max(maxnorm,np.linalg.norm(F,2))
            assert np.linalg.norm(F,2)<=1+1e-14
            # Compare entire impulse response, not only initial two samples.
            a=B.copy();z=J.copy()
            for n in range(4096):
                worst=max(worst,abs(a[1]-z[0]));a=A@a;z=F@z
            cases+=1
    print(f'Frozen impulse cases: {cases}; maximum absolute error: {worst:.9g}; maximum operator norm: {maxnorm:.9g}')
    assert worst<1e-9
    for speed in (.0001,.001,.01):
        a=np.zeros(2);z=np.zeros(2);ref=[];new=[]
        for n in range(8192):
            i=.5+.05*math.sin(n*speed);x=.001*math.sin(n*.07)
            A,B=original(i,.99,.5);F,J=lattice(i,.99,.5)
            a=A@a+B*x;z=F@z+J*x;ref.append(a[1]);new.append(z[0])
        ref=np.array(ref);new=np.array(new)
        print(f'Modulation speed {speed}: relative RMS error {np.linalg.norm(new-ref)/np.linalg.norm(ref):.9g}')
    a=np.zeros(2);z=np.zeros(2);p=0.;p2=0.
    for n in range(4000):
        i=1. if n%2 else .5;x=.001 if n==0 else 0.
        A,B=original(i,.99,.5);F,J=lattice(i,.99,.5)
        a=A@a+B*x;z=F@z+J*x;p=max(p,abs(a[1]));p2=max(p2,abs(z[0]))
    print(f'Alternating stable poles: original peak {p:.9g}, lattice peak {p2:.9g}, final lattice state norm {np.linalg.norm(z):.9g}')
    assert p>1 and p2<.001 and np.linalg.norm(z)<1e-12
    assert lattice(1.287,.99,.5) is None
    print('PASS: stationary transfer preserved, switching counterexample suppressed, unstable frozen poles rejected')
