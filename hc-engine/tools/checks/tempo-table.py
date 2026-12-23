import sys,collections
D=collections.OrderedDict()
for f in sys.argv[1:]:
    for l in open(f):
        if '|' not in l: print(l);continue
        p=l.strip().split('|');b=float(p[1]);D.setdefault(p[0],[]).append((b,)+tuple(abs(float(x)-b)<b*.015 for x in p[2:5])+(float(p[4]),))
        if 'KEYDIFF' in l:print(l)
print('style | n | v1 | job5 | new | job5 right->new wrong | v1 right->new wrong | new misses');T=[0]*6
for s,r in D.items():
    q=[len(r)]+[sum(x[i] for x in r) for i in(1,2,3)]+[sum(x[2] and not x[3] for x in r),sum(x[1] and not x[3] for x in r)]
    T=[a+b for a,b in zip(T,q)];print(s,*q,' '.join(f'{x[0]:.0f}>{x[4]:.0f}' for x in r if not x[3])[:230],sep=' | ')
print('ALL',*T,sep=' | ')
