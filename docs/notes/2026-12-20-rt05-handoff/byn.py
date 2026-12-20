import sys
for p in sys.argv[1:]:
    F=[];N=[]
    for l in open(p):
        a=l.split()
        if a and a[0]=='F' and len(a)==11:F.append(list(map(int,a[2:])))
        if a and a[0]=='N':N.append((int(a[1]),' '.join(a[2:])))
    t=F[0][0];print(p.split('/')[-1]);B={}
    for a,b in zip(F,F[1:]):
        if a[0]-t<3e6: continue
        k=[y for x,y in N if x<=a[0]]; k=k[-1] if k else '?'
        B.setdefault(k,[]).append((a[2]==0,b[0]-a[0]>25000,b[0]-a[0]))
    for k,v in B.items():
        s=sum(x[2] for x in v)/1e6
        print('   %-32s %5.1fs paints/s %.1f unpainted %4d (%.1f%%) late ticks %d'%(k,s,sum(not x[0] for x in v)/s,sum(x[0] for x in v),100*sum(x[0] for x in v)/len(v),sum(x[1] for x in v)))
