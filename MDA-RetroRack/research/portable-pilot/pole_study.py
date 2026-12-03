"""Frozen-state and periodically switched original mda RezFilter pole analysis.
No audio output is produced. Python standard library only.
"""
import math
import cmath


def matrix(q, i):
    t = q * (2 + i + 1.1 * i * i)
    a = 1 + i * (t - 1)
    return ((a, -i*t), (i*a, 1-i-i*i*t))


def multiply(a, b):
    return tuple(tuple(sum(a[j][k]*b[k][l] for k in range(2)) for l in range(2)) for j in range(2))


def radius(a):
    tr = a[0][0]+a[1][1]
    det = a[0][0]*a[1][1]-a[0][1]*a[1][0]
    d = cmath.sqrt(tr*tr-4*det)
    return max(abs((tr+d)/2), abs((tr-d)/2))


def jury(q, i):
    t = q * (2+i+1.1*i*i)
    return (i*i, (2-i)**2 + 2*i*(1-i)*t, i*(2-i-(1-i)*t))


def boundary(q):
    lo, hi = 1., 1.3
    assert jury(q, lo)[1] > 0 and jury(q, hi)[1] < 0
    for _ in range(60):
        mid = (lo+hi)/2
        if jury(q, mid)[1] > 0:
            lo = mid
        else:
            hi = mid
    return (lo+hi)/2


def render(q, coefficients, steps):
    b0, b1 = 1.e-5, 0.
    for n in range(steps):
        i = coefficients[n % len(coefficients)]
        t = q * (2+i+1.1*i*i)
        b0 += i * (-b0 + t*(b0-b1))
        b1 += i * (b0-b1)
    return math.hypot(b0, b1)


if __name__ == '__main__':
    print('q,critical_i,fmax_at_normalized_res,max_pole_radius_at_fmax')
    for r in (.1,.25,.5,.75,1.):
        q = .99*r**.3
        i = .99+.3*r
        print(f'{q:.9f},{boundary(q):.9f},{i:.9f},{radius(matrix(q,i)):.9f}')
    count=0
    for r in range(101):
        q=.99*(r/100)**.3
        for k in range(1,1300):
            i=k/1000
            # Avoid floating-point ambiguity near a mathematical unit pole.
            rho=radius(matrix(q,i))
            j=min(jury(q,i))
            if abs(rho-1)>1.e-9 and abs(j)>1.e-9:
                assert (rho<1)==(j>0), (q,i,rho,j)
                count+=1
    print(f'Jury versus independent eigenvalue calculation: {count} points agree')
    q=.99
    stable=matrix(q,.5); stable2=matrix(q,1.)
    p=radius(multiply(stable2,stable))
    print(f'Frozen radii i=.5: {radius(stable):.9f}, i=1: {radius(stable2):.9f}')
    print(f'Alternating pair radius: {p:.9f}')
    for i in (.5,1.,1.287):
        print(f'Zero-input state norm after 100 samples at i={i}: {render(q,[i],100):.9g}')
    v=render(q,[.5,1.],4000)
    print(f'Zero-input state norm after 4000 alternating samples: {v:.9g}')
    assert radius(stable)<1 and radius(stable2)<1 and p>1 and v>1.
    assert render(q,[1.287],100)>1.e30
    print('PASS: frozen instability and stable-matrix switching counterexample reproduced')
