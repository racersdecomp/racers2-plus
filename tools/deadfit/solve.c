/* solve MODEL DOM SEED SECS OUT [START] ; env LAM=weight per change against the START/ours, T0, T1 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#define MAXN 8192
#define MAXG 200
#define MAXC 512
#define SH 13
static int N,G,C,key0[MAXN],gn[MAXG],*gm[MAXG],*gw[MAXG],go[MAXG];
static int cn[MAXC],*ca[MAXC],pos[MAXC],bpos[MAXC],ourk[MAXC],opos[MAXC],nk[MAXC],*kd[MAXC],bk[MAXC],bbk[MAXC];
static int crk[MAXC];
static int uk[200000],nuk,rk0[MAXN],*gcum;
static int a[MAXN],id[MAXN],rnk[MAXN],np,*pl[MAXC],npl[MAXC],pa[20000],pb[20000],nwrong,wrong[MAXG];
static double AL=0.12,LAM=0,W[MAXG];
static int opt[MAXC],on[MAXC],bon[MAXC],KMIN=0,KMAX=999,non,NB_;static double LX=0;static long nacc;static int curw,cs2,bnon=9999;static int getenv_w,cs,cok[MAXG],cn_;static float lg2[MAXN+1];
static unsigned s0,s1;
static unsigned rnd(void){unsigned t=s0^(s0<<13);t^=t>>17;t^=t<<5;s0=t;s1=s1*69069+1;return (t+s1)>>4;}
static double urnd(void){return rnd()/268435456.0;}
static int cmpi(const void*x,const void*y){return *(int*)x-*(int*)y;}
static int rankof(int k){return (int*)bsearch(&k,uk,nuk,4,cmpi)-uk;}
#define HASG(lo,hi) (gcum[(hi)+1]-gcum[lo])

#define ID(v) ((v)&(MAXN-1))
#define MAXD 700
typedef struct{int lo,hi,kl,kh,d,p,pid,l,r;}Node;
static Node nd[MAXN*6]; static int nnd,B[MAXD][MAXN],FIN[MAXN],ix[MAXC][MAXD],gord[MAXG];
static double eg[MAXG],seg[MAXG]; static char swr[MAXG],gmark[MAXG];
static int tl[MAXN],th[MAXN],nt,ga[MAXG],nga;
static void grpe(int i)
{
	int b=1<<30,g=1<<30,j;
	for(j=0;j<gn[i];j++){int r=rnk[gm[i][j]];if(gw[i][j]){if(r<g)g=r;}else if(r<b)b=r;}
	wrong[i]=b<g;eg[i]=b<g?W[i]*(1+AL*lg2[g-b]):0;
}
/* sort of a[lo..hi] from base node nb (or -1); rec: record the base */
static void gsort(int lo0,int hi0,int kl0,int kh0,int d0,int nb0,int rec)
{
	static int S[7][2048]; int sp=1;
	S[0][0]=lo0;S[1][0]=hi0;S[2][0]=kl0;S[3][0]=kh0;S[4][0]=d0;S[5][0]=nb0;S[6][0]=-1;
	while(sp){
		int lo,hi,kl,kh,t,p,pl_,ph,dd,nb,me=-1,i,pid,l1,r1; int *lg,*hg,*l,*end;
		sp--;lo=S[0][sp];hi=S[1][sp];kl=S[2][sp];kh=S[3][sp];dd=S[4][sp];nb=S[5][sp];
		if(hi<lo||!HASG(kl,kh))continue;
		if(hi==lo&&!rec){rnk[ID(a[lo])]=lo;continue;}
		if(rec){
			me=nnd++;nd[me].lo=lo;nd[me].hi=hi;nd[me].kl=kl;nd[me].kh=kh;nd[me].d=dd;nd[me].l=nd[me].r=-1;nd[me].p=-1;
			if(S[6][sp]>=0){if(S[6][sp]&1)nd[S[6][sp]>>1].r=me;else nd[S[6][sp]>>1].l=me;}
			if(dd>=MAXD){puts("deep");exit(1);}
			memcpy(B[dd]+lo,a+lo,(hi-lo+1)*4);
			for(i=lo;i<=hi;i++)if(ID(a[i])>=N)ix[ID(a[i])-N][dd]=i;
			if(hi==lo){rnk[ID(a[lo])]=lo;continue;}
		}else if(nb>=0&&!memcmp(B[dd]+lo,a+lo,(hi-lo+1)*4)){for(i=lo;i<=hi;i++)rnk[ID(FIN[i])]=i;continue;}
		if(hi-lo<8){int h=hi;
			while(h>lo){int mx=lo,q,kv=a[lo]>>SH;for(q=lo+1;q<=h;q++)if((a[q]>>SH)>kv){mx=q;kv=a[q]>>SH;}t=a[mx];a[mx]=a[h];a[h]=t;h--;}
			for(i=lo;i<=hi;i++)rnk[ID(a[i])]=i;
			continue;
		}
		t=lo+(hi-lo+1)/2;p=a[t];a[t]=a[lo];a[lo]=p;pid=ID(p);p>>=SH;pl_=p<<SH;ph=(p+1)<<SH;
		l=a+lo;lg=l;end=a+hi;hg=end+1;
		for(;;){
			do lg++;while(lg<=end&&*lg<ph);
			do hg--;while(hg>l&&*hg>=pl_);
			if(hg<lg)break;
			t=*lg;*lg=*hg;*hg=t;
		}
		t=*l;*l=*hg;*hg=t;
		for(i=hg-a;i<lg-a;i++)rnk[ID(a[i])]=i;
		l1=hg-a-1;r1=lg-a;
		if(rec){nd[me].p=p;nd[me].pid=pid;}
		else if(nb>=0&&nd[nb].p>=0){}
		else nb=-1;
		S[0][sp]=lo;S[1][sp]=l1;S[2][sp]=kl;S[3][sp]=p;S[4][sp]=dd+1;S[6][sp]=rec?me*2:-1;S[5][sp]=nb>=0&&nd[nb].l>=0&&nd[nd[nb].l].lo==lo&&nd[nd[nb].l].hi==l1?nd[nb].l:-1;sp++;
		S[0][sp]=r1;S[1][sp]=hi;S[2][sp]=p;S[3][sp]=kh;S[4][sp]=dd+1;S[6][sp]=rec?me*2+1:-1;S[5][sp]=nb>=0&&nd[nb].r>=0&&nd[nd[nb].r].lo==r1&&nd[nd[nb].r].hi==hi?nd[nb].r:-1;sp++;
	}
}
static int build(void)
{
	static int head[MAXN],nxt[MAXC],used[MAXC]; int i,j,n=0,nu=0,prev=0;
	for(i=C-1;i>=0;i--){if(!on[i])continue;nxt[i]=head[pos[i]]-1;if(nxt[i]<0)used[nu++]=pos[i];head[pos[i]]=i+1;}
	for(i=1;i<nu;i++){int v=used[i];for(j=i-1;j>=0&&used[j]>v;j--)used[j+1]=used[j];used[j+1]=v;}
	for(i=0;i<nu;i++){int u=used[i];
		memcpy(a+n,rk0+prev,(u-prev)*4);n+=u-prev;
		for(j=head[u]-1;j>=0;j=nxt[j])a[n++]=(crk[j]<<SH)|(N+j);
		head[u]=0;prev=u;}
	memcpy(a+n,rk0+prev,(N-prev)*4);n+=N-prev;
	return n;
}
static double lam(void){double e=0;int i;non=0;for(i=0;i<C;i++)non+=opt[i]&&on[i];e=LX*non;if(non<KMIN)e+=0.5*(KMIN-non);if(non>KMAX)e+=0.5*(non-KMAX);if(LAM>0)for(i=0;i<C;i++)e+=LAM*((crk[i]!=ourk[i])+0.4*(pos[i]!=opos[i]));return e;}
static double total(void){double e=lam();int i;nwrong=0;for(i=0;i<G;i++){e+=eg[i];nwrong+=wrong[i];}return e;}
static double energy(void) /* full, records the base */
{
	int n=build(),i;NB_=n;nnd=0;gsort(0,n-1,0,nuk-1,0,-1,1);memcpy(FIN,a,n*4);
	for(i=0;i<G;i++)if(W[i]>0||cs2)grpe(i);nt=nga=0;return total();
}
static void touch(int nb){int i,k;tl[nt]=nd[nb].lo;th[nt++]=nd[nb].hi;for(k=gcum[nd[nb].kl];k<gcum[nd[nb].kh+1];k++){i=gord[k];if(!gmark[i]){gmark[i]=1;seg[i]=eg[i];swr[i]=wrong[i];ga[nga++]=i;}}}
static int oldk[MAXC];
static void walk(int nb,int*c,int nc)
{
	Node*q=nd+nb;int i,mat=0,k;
	if(nb<0||!nc)return;
	if(q->hi-q->lo<8)mat=1;
	else for(i=0;i<nc;i++){int o=oldk[c[i]],w=crk[c[i]],p=q->p;if(q->pid==N+c[i]||(o<p)!=(w<p)||(o>p)!=(w>p))mat=1;}
	if(mat){
		touch(nb);memcpy(a+q->lo,B[q->d]+q->lo,(q->hi-q->lo+1)*4);
		for(i=0;i<nc;i++){k=ix[c[i]][q->d];a[k]=(crk[c[i]]<<SH)|(N+c[i]);}
		gsort(q->lo,q->hi,q->kl,q->kh,q->d,nb,0);
	}else{int L[2],R[2],nl=0,nr=0;
		for(i=0;i<nc;i++){int left=q->l>=0,o=oldk[c[i]];
			if(o<q->p)L[nl++]=c[i];else if(o>q->p)R[nr++]=c[i];
			else{ /* equal to the pivot: may be on either side or in the gap */
				if(q->l>=0){k=ix[c[i]][q->d+1];if(k>=nd[q->l].lo&&k<=nd[q->l].hi&&ID(B[q->d+1][k])==N+c[i]){L[nl++]=c[i];continue;}}
				if(q->r>=0){k=ix[c[i]][q->d+1];if(k>=nd[q->r].lo&&k<=nd[q->r].hi&&ID(B[q->d+1][k])==N+c[i])R[nr++]=c[i];}
			}}
		walk(q->l,L,nl);walk(q->r,R,nr);
	}
}
static void walkc(int*np_,int*c,int nc)
{
	int nb=*np_,i,mat=0,k,me;Node*q=nd+nb;
	if(nb<0||!nc)return;
	if(q->hi-q->lo<8)mat=1;
	else for(i=0;i<nc;i++){int o=oldk[c[i]],w=crk[c[i]],p=q->p;if(q->pid==N+c[i]||(o<p)!=(w<p)||(o>p)!=(w>p))mat=1;}
	if(mat){int lo=q->lo,hi=q->hi,d=q->d;
		memcpy(a+lo,B[d]+lo,(hi-lo+1)*4);
		for(i=0;i<nc;i++){k=ix[c[i]][d];a[k]=(crk[c[i]]<<SH)|(N+c[i]);}
		me=nnd;gsort(lo,hi,q->kl,q->kh,d,-1,1);memcpy(FIN+lo,a+lo,(hi-lo+1)*4);*np_=me;
	}else{int L[2],R[2],nl=0,nr=0;
		for(i=0;i<nc;i++){int o=oldk[c[i]];
			if(o<q->p)L[nl++]=c[i];else if(o>q->p)R[nr++]=c[i];
			else{
				if(q->l>=0){k=ix[c[i]][q->d+1];if(k>=nd[q->l].lo&&k<=nd[q->l].hi&&ID(B[q->d+1][k])==N+c[i]){L[nl++]=c[i];continue;}}
				if(q->r>=0){k=ix[c[i]][q->d+1];if(k>=nd[q->r].lo&&k<=nd[q->r].hi&&ID(B[q->d+1][k])==N+c[i])R[nr++]=c[i];}
			}}
		for(i=0;i<nc;i++)B[q->d][ix[c[i]][q->d]]=(crk[c[i]]<<SH)|(N+c[i]);
		walkc(&q->l,L,nl);walkc(&q->r,R,nr);
	}
}
static double trial(int*c,int nc,int moved)
{
	int i,n;nt=nga=0;
	if(moved){n=build();touch(0);gsort(0,n-1,0,nuk-1,0,n==NB_?0:-1,0);}else walk(0,c,nc);
	for(i=0;i<nga;i++)grpe(ga[i]);
	return total();
}
static void undo(void){int i,j;for(i=0;i<nt;i++)for(j=tl[i];j<=th[i];j++)rnk[ID(FIN[j])]=j;for(i=0;i<nga;i++){eg[ga[i]]=seg[ga[i]];wrong[ga[i]]=swr[ga[i]];gmark[ga[i]]=0;}nga=nt=0;}
static void commit(int*c,int nc,int moved){int i,z=0;for(i=0;i<nga;i++)gmark[ga[i]]=0;nga=nt=0;if(moved||nnd>MAXN*3)energy();else walkc(&z,c,nc);if(z)energy();}
static int legal(int c){int i;for(i=0;i<npl[c];i++){int k=pl[c][i];if(pos[pa[k]]>pos[pb[k]])return 0;}return 1;}
static int inkd(int c,int k){int lo=0,hi=nk[c]-1;while(lo<=hi){int m=(lo+hi)/2;if(kd[c][m]==k)return 1;if(kd[c][m]<k)lo=m+1;else hi=m-1;}return 0;}
int main(int argc,char**argv)
{
	FILE*f=fopen(argv[1],"r"),*d=fopen(argv[2],"r"); int i,j,k,r; long it=0,ev=0; double e,be,e2,secs=atof(argv[4]),T0=1.2,T1=0.12,T; clock_t t0; char*v; int chk=getenv("CHK")!=0;int zz[MAXC],rr[MAXC],bw=999,z2,t;
	s0=atoi(argv[3])*7919+13;s1=s0*31+7;
	if((v=getenv("LX"))!=0)LX=atof(v);if((v=getenv("KMIN"))!=0)KMIN=atoi(v);if((v=getenv("KMAX"))!=0)KMAX=atoi(v);if((v=getenv("LAM"))!=0)LAM=atof(v); if((v=getenv("T0"))!=0)T0=atof(v); if((v=getenv("T1"))!=0)T1=atof(v); if((v=getenv("AL"))!=0)AL=atof(v);
	cs2=getenv("ALLG")!=0;fscanf(f,"%d %d %d",&N,&G,&C);
	for(i=0;i<N;i++){fscanf(f,"%d",&key0[i]);uk[nuk++]=key0[i];}
	for(i=0;i<G;i++){W[i]=1;fscanf(f,"%d %d",&go[i],&gn[i]);gm[i]=(int*)malloc(gn[i]*4);gw[i]=(int*)malloc(gn[i]*4);for(j=0;j<gn[i];j++)fscanf(f,"%d %d %d",&gm[i][j],&gw[i][j],&k);}
	for(i=0;i<C;i++){fscanf(f,"%d %d %d",&zz[i],&rr[i],&cn[i]);ca[i]=(int*)malloc(cn[i]*4);for(j=0;j<cn[i];j++)fscanf(f,"%d",&ca[i][j]);}
	fscanf(f,"%d",&np);for(i=0;i<np;i++)fscanf(f,"%d %d",&pa[i],&pb[i]);fclose(f);
	for(i=0;i<C;i++){pl[i]=(int*)malloc(4*400);for(j=0;j<np;j++)if(pa[j]==i||pb[j]==i)pl[i][npl[i]++]=j;}
	for(i=0;i<C;i++){int lo,hi,rl,rh;fscanf(d,"%d %d %d %d %d",&lo,&hi,&rl,&rh,&opt[i]);on[i]=!opt[i];kd[i]=(int*)malloc(4*4000);
		for(z2=lo;z2<=hi;z2+=16)for(r=rl;r<=rh;r++)if(lo==hi||r*6<=z2-2)kd[i][nk[i]++]=z2*100000+r;
		ourk[i]=((zz[i]+15)/16*16)*100000+rr[i];for(j=0;j<nk[i];j++)uk[nuk++]=kd[i][j];uk[nuk++]=ourk[i];}
	fclose(d);
	qsort(uk,nuk,4,cmpi);for(i=j=1;i<nuk;i++)if(uk[i]!=uk[j-1])uk[j++]=uk[i];nuk=j;
	for(i=1;i<=MAXN;i++)lg2[i]=(float)(log(i)/log(2));
	for(i=0;i<N;i++)rk0[i]=(rankof(key0[i])<<SH)|i;
	for(i=0;i<C;i++){for(j=0;j<nk[i];j++)kd[i][j]=rankof(kd[i][j]);ourk[i]=rankof(ourk[i]);crk[i]=ourk[i];}

	for(i=0;i<C;i++){int m=0,b=-1;for(k=0;k<np;k++)if(pb[k]==i&&pos[pa[k]]>m)m=pos[pa[k]];for(k=0;k<cn[i];k++)if(ca[i][k]>=m&&(b<0||ca[i][k]<b))b=ca[i][k];pos[i]=b;}
	if(argc>6){char buf[4096];int p,z;f=fopen(argv[6],"r");fgets(buf,4096,f);while(fscanf(f,"%d %d %d %d",&i,&p,&z,&r)==4){pos[i]=p;if(z){crk[i]=rankof(z*100000+r);on[i]=1;}else on[i]=0;}fclose(f);}
	if((v=getenv("REF"))!=0){char buf[4096];int p,z;f=fopen(v,"r");fgets(buf,4096,f);while(fscanf(f,"%d %d %d %d",&i,&p,&z,&r)==4)opos[i]=p;fclose(f);}else memcpy(opos,pos,sizeof pos);
	if((v=getenv("WTS"))!=0){char*q=v;double base=strtod(q,&q);for(i=0;i<G;i++)W[i]=base;while(*q==','){int ad=strtol(q+1,&q,16);double w=1;if(*q==':')w=strtod(q+1,&q);for(i=0;i<G;i++)if(go[i]==ad)W[i]=w;}}
	if(argc<=6){int w=0;while(w<KMIN){i=rnd()%C;if(opt[i]&&!on[i]){on[i]=1;w++;}}}
	gcum=(int*)calloc(nuk+2,4);for(i=0;i<G;i++)if(W[i]>0||cs2)gcum[rankof(key0[gm[i][0]])+1]++;for(i=1;i<=nuk;i++)gcum[i]+=gcum[i-1];{int *u=(int*)calloc(nuk+2,4);for(i=0;i<G;i++)if(W[i]>0||cs2){k=rankof(key0[gm[i][0]]);gord[gcum[k]+u[k]++]=i;}}
	e=energy();printf("start wrong %d e %.2f\n",nwrong,e);if(secs<=0){for(i=0;i<G;i++)if(wrong[i])printf("%06x ",go[i]);puts("");return 0;}
	cs=getenv("CHAINSTAT")!=0;getenv_w=getenv("WTS")!=0;be=1e9;t0=clock();T=T0;
	if(getenv("SAMP")){int ns=0,ok[MAXG];memset(ok,0,sizeof ok);
		while((double)(clock()-t0)/CLOCKS_PER_SEC<secs){
			for(i=0;i<C*4;i++){int c=rnd()%C,o=pos[c];pos[c]=ca[c][rnd()%cn[c]];if(!legal(c))pos[c]=o;crk[c]=kd[c][rnd()%nk[c]];}
			{int w;for(w=0;w<40;w++){int x=rnd()%C,y=rnd()%C;if(opt[x]&&opt[y]&&on[x]!=on[y]){on[x]=!on[x];on[y]=!on[y];}}}
			energy();ns++;for(i=0;i<G;i++)ok[i]+=!wrong[i];
			{int m=0,dd=0,K=rankof(1600000);while(m>=0&&dd<9&&nd[m].p>=0){printf("%d:%d,",uk[nd[m].p],nd[m].l>=0?nd[nd[m].l].hi:0);dd++;if(nd[m].p==K)break;m=nd[m].p>K?nd[m].l:nd[m].r;}
			putchar(' ');for(i=0;i<G;i++)putchar(wrong[i]?'0':'1');putchar('\n');}}
		printf("N %d\n",ns);for(i=0;i<G;i++)printf("%06x %d %d %d\n",go[i],ok[i],gn[i],key0[gm[i][0]]);return 0;}
	{double wd=getenv("WDYN")?atof(getenv("WDYN")):0;long wm=getenv("WM")?atol(getenv("WM")):2000,nextw=wm;double W0[MAXG];memcpy(W0,W,sizeof W);
	for(;;it++){
		int mvd=0,cc[2],c=rnd()%C,q,op=pos[c],ok=crk[c],c2=-1,op2,ok2,oo=on[c],oo2=0;
		if(cs&&(it&15)==0){cn_++;for(i=0;i<G;i++)cok[i]+=!wrong[i];}
		if((it&63)==0){double el=(double)(clock()-t0)/CLOCKS_PER_SEC;if(el>=secs||(bw==0&&LAM==0)||(getenv_w&&!cs&&wd==0&&be<1e-9)||(wd>0&&bw==0&&secs<9000&&getenv("STOP0")))break;T=T0*pow(T1/T0,el/secs);{static double nx=10;static long lev,lw,ln;lw+=curw;ln++;if(el>nx){nx+=secs/6;if(getenv("TRACE"))fprintf(stderr,"%s: %.0fs T %.2f ev %ld acc %ld meanwrong %.1f best %d non %d\n",argv[3],el,T,ev,nacc,(double)lw/ln,bw,non);lw=ln=0;nacc=0;}}
			if(wd>0&&ev>=nextw){nextw+=wm;for(i=0;i<G;i++)if(W0[i]>0){if(wrong[i])W[i]+=wd;else W[i]=W0[i]+(W[i]-W0[i])*0.97;}e=energy();}}
		{int mt=rnd()%16;
		if(mt<7){ /* new key: half of them near the old one */
			if(!on[c])on[c]=1; if(rnd()&1)crk[c]=kd[c][rnd()%nk[c]];else{int x;for(q=0;q<nk[c]&&kd[c][q]<ok;q++);x=q+(int)(rnd()%9)-4;if(x<0)x=0;if(x>=nk[c])x=nk[c]-1;crk[c]=kd[c][x];}
		}else if(mt<10){ /* swap keys / exchange presence */
			c2=rnd()%C;if(c2==c)c2=-1;else{op2=pos[c2];ok2=crk[c2];oo2=on[c2];
				if(on[c]!=on[c2]&&opt[c]&&opt[c2]){on[c]=oo2;on[c2]=oo;if(oo&&inkd(c2,ok))crk[c2]=ok;if(oo2&&inkd(c,ok2))crk[c]=ok2;}
				else if(on[c]&&on[c2]&&inkd(c,ok2)&&inkd(c2,ok)){crk[c]=ok2;crk[c2]=ok;}
				else c2=-1;}
		}else if(mt<12){ /* neighbour place */
			for(q=0;q<cn[c]&&ca[c][q]<op;q++);q+=(rnd()&1)?1:-1;if(q>=0&&q<cn[c])pos[c]=ca[c][q];if(!on[c])on[c]=opt[c];
		}else if(mt<13)pos[c]=ca[c][rnd()%cn[c]];
		else if(mt<14){if(opt[c])on[c]=!on[c];}
		else{ /* two new keys */
			c2=rnd()%C;if(c2==c||!on[c2]||!on[c])c2=-1;else{op2=pos[c2];ok2=crk[c2];oo2=on[c2];crk[c2]=kd[c2][rnd()%nk[c2]];crk[c]=kd[c][rnd()%nk[c]];}
		}
		if(!on[c]&&!oo){pos[c]=op;crk[c]=ok;if(c2<0)continue;}
		(void)t;(void)j;}
		if(legal(c)&&(c2<0||legal(c2))&&(pos[c]!=op||crk[c]!=ok||c2>=0||on[c]!=oo)){
			cc[0]=c;cc[1]=c2;oldk[c]=ok;if(c2>=0)oldk[c2]=ok2;if(on[c]!=oo||pos[c]!=op||(c2>=0&&(pos[c2]!=op2||on[c2]!=oo2)))mvd=1;else mvd=0;e2=trial(cc,c2>=0?2:1,mvd);ev++;if(chk&&ev<20000){double x=e2;int w=nwrong;int sv=0;static int sr[MAXN];undo();e2=0;{double y;static Node sn[MAXN*2];y=energy();if(fabs(x-y)>1e-6||w!=nwrong){printf("MISMATCH ev %ld moved %d %f %f\n",ev,mvd,x,y);return 1;}e2=y;}}
			if(e2<=e||urnd()<exp((e-e2)/T)){int w=nwrong;nacc++;curw=w;if(!chk)commit(cc,c2>=0?2:1,mvd);else if(ev%2){/*exercise*/}nwrong=w;e=e2;if(getenv("WDYN")==0&&getenv_w?e<be:(nwrong<bw||(nwrong==bw&&non<bnon))){bw=nwrong;bnon=non;be=e;memcpy(bpos,pos,sizeof pos);memcpy(bbk,crk,sizeof crk);memcpy(bon,on,sizeof on);}continue;}if(!chk)undo();else{int xp=pos[c],xk=crk[c],yp=0,yk=0,xo=on[c],yo=0;on[c]=oo;if(c2>=0){yo=on[c2];on[c2]=oo2;yp=pos[c2];yk=crk[c2];pos[c2]=op2;crk[c2]=ok2;}pos[c]=op;crk[c]=ok;energy();pos[c]=xp;crk[c]=xk;on[c]=xo;if(c2>=0){on[c2]=yo;pos[c2]=yp;crk[c2]=yk;}}
		}
		if(c2>=0){pos[c2]=op2;crk[c2]=ok2;on[c2]=oo2;}pos[c]=op;crk[c]=ok;on[c]=oo;
	}
	if(cs){printf("N %d\n",cn_);for(i=0;i<G;i++)printf("%06x %d %d %d\n",go[i],cok[i],gn[i],key0[gm[i][0]]);}
	}
	if(cs){}
	memcpy(pos,bpos,sizeof pos);memcpy(crk,bbk,sizeof crk);memcpy(on,bon,sizeof on);energy();
	for(i=k=j=0;i<C;i++){k+=crk[i]!=ourk[i];j+=pos[i]!=opos[i];}
	printf("seed %s evals %ld wrong %d e %.2f keys changed %d places %d optional %d\n",argv[3],ev,nwrong,be,k,j,non);
	f=fopen(argv[5],"w");fprintf(f,"# wrong %d:",nwrong);for(i=0;i<G;i++)if(wrong[i])fprintf(f," %06x",go[i]);fprintf(f,"\n");
	for(i=0;i<C;i++)fprintf(f,"%d %d %d %d\n",i,pos[i],on[i]?uk[crk[i]]/100000:0,on[i]?uk[crk[i]]%100000:0);fclose(f);
	if((v=getenv("PATHK"))!=0){int k=rankof(atoi(v)),m=0;while(m>=0){printf("[%d..%d] keys %d..%d pivot %d (%s) split %d|%d\n",nd[m].lo,nd[m].hi,uk[nd[m].kl],uk[nd[m].kh],nd[m].p>=0?uk[nd[m].p]:-1,nd[m].pid>=N?"stand-in":"item",nd[m].l>=0?nd[nd[m].l].hi:-1,nd[m].r>=0?nd[nd[m].r].lo:-1);if(nd[m].p<0)break;if(nd[m].p==k){printf("  equal\n");m=nd[m].r;}else m=nd[m].p>k?nd[m].l:nd[m].r;}}
	return 0;
}
