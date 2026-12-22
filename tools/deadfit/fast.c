/* fast.c: fast annealer for the deadfit models (op324). Same sort, energy and moves as solve.c, vectorised (AVX2).
 *   python -m ziglang cc -O3 -march=x86_64_v3 -o fast.exe fast.c      (any clang or gcc; VC6 cannot build it)
 *   fast MODEL DOM SEED SECS OUT START        SECS 0: only score START and the fits after it
 * What reached 131 of 131 (two stages, about 90 s each on 14 processes with different seeds):
 *   1. GMAX=3200001 BIG=3200002 RND=1 T=3 T1=0.25     only the groups in front of the first pivot; larger keys are one value;
 *      random starts that already have the groups of the RND list right
 *   2. LOCK=3200001 LW=12 T=2 T1=0.25                 all groups, from a stage 1 fit, the first part held by its weight
 *   3. REF=landed fit LX=0 AL=0.05 T=0.1 T1=0.01      optional: stay at 0 wrong and move back towards the landed fit
 * env: T, T1 start and end temperature; AL, LX, LM energy terms; WD, WM dynamic weights; XW=addr:weight,... */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <immintrin.h>
#define MAXN 8192
static double ev_(const char*n,double d){char*v=getenv(n);return v?atof(v):d;}
#define MAXG 200
#define MAXC 512
#define SH 13
#define ID(v) ((v)&(MAXN-1))
typedef unsigned long long u64;
static int N,G,C,key0[MAXN],go[MAXG],gof[MAXN],np,pa[20000],pb[20000];static unsigned char good[MAXN];
static int cn[MAXC],*ca[MAXC],nk[MAXC],*kd[MAXC],opt[MAXC],*pl[MAXC],npl[MAXC];
static int uk[400000],nuk,rk0[MAXN],*gcum,gk[MAXG];
static int a_[MAXN+32],pos[MAXC],crk[MAXC],on[MAXC],ord[MAXC],bpos[MAXC],bk[MAXC],bon[MAXC];
#define a (a_+8)
static int gmn[MAXG+1][2],nwrong;static char wr[MAXG];static double W[MAXG],AL=0.12,LX=0.002;static float lg2_[MAXN+1];
static u64 s;static inline unsigned rnd(void){s^=s<<13;s^=s>>7;s^=s<<17;return (unsigned)((s*0x2545F4914F6CDD1DULL)>>36);}
static inline double urnd(void){return rnd()/268435456.0;}
static int cmpi(const void*x,const void*y){int p=*(int*)x,q=*(int*)y;return (p>q)-(p<q);}
static int rankof(int k){return (int*)bsearch(&k,uk,nuk,4,cmpi)-uk;}
static int act[MAXG];static double W0[MAXG];static double part,lim=1e18;
static int gsv[MAXG+1],pr1[4]={0x52b763,0x52be86,0x52be65},pr2[4]={0x52b768,0x52be8b,0x52be81};
static inline void put(int i){int d=ID(a[i]),g=gof[d];int*m=&gmn[g][good[d]];if(i<*m){if(i<gmn[g][0]&&i<gmn[g][1])gsv[g]=d;if(good[d]&&*m>=1<<29&&gmn[g][0]<i)part+=W[g];*m=i;}}
static inline unsigned ge8(const int*p,__m256i v){return 255&~_mm256_movemask_ps(_mm256_castsi256_ps(_mm256_cmpgt_epi32(v,_mm256_loadu_si256((const __m256i*)p))));}
static inline unsigned lt8(const int*p,__m256i v){return _mm256_movemask_ps(_mm256_castsi256_ps(_mm256_cmpgt_epi32(v,_mm256_loadu_si256((const __m256i*)p))));}
static int gord[MAXG];
/* a group is settled once its good member is placed with everything in front of it already placed (ranges are visited left to right) */
static inline int open_(int kl,int kh){int i=gcum[kl],e=gcum[kh+1];for(;i<e;i++)if(gmn[gord[i]][1]>=1<<29)return 1;return 0;}
static void gsort(int lo0,int hi0)
{
	int S[2000][4],sp=1;S[0][0]=lo0;S[0][1]=hi0;S[0][2]=0;S[0][3]=nuk-1;
	while(sp){
		int lo,hi,kl,kh,i,t,p,p0,ph,lg,hg;sp--;lo=S[sp][0];hi=S[sp][1];kl=S[sp][2];kh=S[sp][3];
		if(part>lim)return;
		if(kh<0){for(i=lo;i<=hi;i++)put(i);continue;} /* the finished middle of a partition */
	again:
		if(hi<lo||!open_(kl,kh))continue;
		if(hi-lo<8){int h=hi;
			while(h>lo){int mx=lo,q,kv=a[lo]>>SH;for(q=lo+1;q<=h;q++){int k=a[q]>>SH;if(k>kv){mx=q;kv=k;}}t=a[mx];a[mx]=a[h];a[h]=t;h--;}
			for(i=lo;i<=hi;i++)put(i);continue;}
		t=lo+(hi-lo+1)/2;p=a[t];a[t]=a[lo];a[lo]=p;p>>=SH;p0=p<<SH;ph=(p+1)<<SH;lg=lo;hg=hi+1;
		if(hi-lo<32){
			for(;;){do lg++;while(lg<=hi&&a[lg]<ph);do hg--;while(hg>lo&&a[hg]>=p0);if(hg<lg)break;t=a[lg];a[lg]=a[hg];a[hg]=t;}
		}else{
			/* masks are loaded once; a swap only makes them stale at or beyond the other side's last stop, hence the clamps */
			__m256i vh=_mm256_set1_epi32(ph),vl=_mm256_set1_epi32(p0);int lb=lo+1,rb=hi-7;unsigned lm=ge8(a+lb,vh),rm=lt8(a+rb,vl);
			for(;;){int pl_=lg,x;
				while(!lm&&lb+8<=hi){lb+=8;lm=ge8(a+lb,vh);}
				x=lm?lb+__builtin_ctz(lm):hg;lm&=lm-1;lg=x<hg?x:hg;
				while(!rm&&rb-1>lo){rb-=8;rm=lt8(a+rb,vl);}
				if(rm){int z=31-__builtin_clz(rm);rm^=1u<<z;x=rb+z;}else x=pl_;
				hg=x>pl_?x:pl_;
				if(hg<lg)break;
				t=a[lg];a[lg]=a[hg];a[hg]=t;
			}
		}
		t=a[lo];a[lo]=a[hg];a[hg]=t;
		S[sp][0]=lg;S[sp][1]=hi;S[sp][2]=p;S[sp][3]=kh;sp++;S[sp][0]=hg;S[sp][1]=lg-1;S[sp][2]=p;S[sp][3]=-1;sp++;hi=hg-1;kh=p;goto again;
	}
}
static int pi1[3]={-1,-1,-1},pi2[3];
static void reord(void){int i,j;for(i=1;i<C;i++){int v=ord[i];for(j=i-1;j>=0&&(pos[ord[j]]>pos[v]||(pos[ord[j]]==pos[v]&&ord[j]>v));j--)ord[j+1]=ord[j];ord[j+1]=v;}}
static int build(void){int i,n=0,prev=0;for(i=0;i<C;i++){int c=ord[i],u=pos[c];if(!on[c])continue;if(u>prev){memcpy(a+n,rk0+prev,(u-prev)*4);n+=u-prev;prev=u;}a[n++]=(crk[c]<<SH)|(N+c);}memcpy(a+n,rk0+prev,(N-prev)*4);return n+N-prev;}
static int ro[MAXC],rk_[MAXC],rp[MAXC];static double dl,LM;
static double energy(void){part=0;dl=0;int i,n;double e=0;reord();n=build();for(i=0;i<=G;i++)gmn[i][0]=gmn[i][1]=1<<29;gsort(0,n-1);if(part>lim)return 1e18;nwrong=0;
	for(i=0;i<G;i++){int b=gmn[i][0],g=gmn[i][1];if(!act[i])continue;wr[i]=b<g;if(b<g){nwrong++;e+=W[i]*(1+AL*lg2_[g-b>MAXN?MAXN:g-b]);}}
	for(i=0;i<3;i++)if(pi1[i]>=0&&act[pi1[i]]&&act[pi2[i]]&&!wr[pi1[i]]&&!wr[pi2[i]]&&gsv[pi1[i]]>gsv[pi2[i]]){wr[pi2[i]]=1;nwrong++;e+=W[pi2[i]]*1.2;}
	for(i=0;i<C;i++){e+=LX*(opt[i]&&on[i]);if(on[i]!=ro[i])dl+=1;else if(on[i])dl+=(crk[i]!=rk_[i])+0.3*(pos[i]!=rp[i]);}return e+LM*dl;}
static int legal(int c){int i;for(i=0;i<npl[c];i++){int k=pl[c][i];if(pos[pa[k]]>pos[pb[k]])return 0;}return 1;}
static int inkd(int c,int k){int lo=0,hi=nk[c]-1;while(lo<=hi){int m=(lo+hi)/2;if(kd[c][m]==k)return 1;if(kd[c][m]<k)lo=m+1;else hi=m-1;}return 0;}
static void load(char*fn){FILE*f=fopen(fn,"r");char buf[4096];int i,p,z,r;fgets(buf,4096,f);while(fscanf(f,"%d %d %d %d",&i,&p,&z,&r)==4){pos[i]=p;if(z){int big=(int)ev_("BIG",0),K=z*100000+r;if(big&&K>big)crk[i]=kd[i][nk[i]-1];else crk[i]=rankof(K);on[i]=1;}else on[i]=0;}fclose(f);}
static void save(char*fn,int w){FILE*f=fopen(fn,"w");int i;fprintf(f,"# wrong %d:",w);for(i=0;i<G;i++)if(wr[i])fprintf(f," %06x",go[i]);fprintf(f,"\n");
	for(i=0;i<C;i++)fprintf(f,"%d %d %d %d\n",i,pos[i],on[i]?uk[crk[i]]/100000:0,on[i]?uk[crk[i]]%100000:0);fclose(f);}
static double bd=1e9;
static double now(void){struct timespec t;timespec_get(&t,TIME_UTC);return t.tv_sec+t.tv_nsec*1e-9;}
int main(int argc,char**argv)
{
	FILE*f=fopen(argv[1],"r"),*d=fopen(argv[2],"r");int i,j,k,r,z2,x,bw=999,cw;double secs=atof(argv[4]),T0=ev_("T",0.3),T1=ev_("T1",0),T,e,e2,t0,wd=ev_("WD",0);long wm=(long)ev_("WM",4000);long long ev=0,acc=0;static int zz[MAXC],rr[MAXC];double sw=0;long nsw=0;static long gw[MAXG];
	AL=ev_("AL",0.12);LX=ev_("LX",0.002);s=88172645463325252ULL+atoi(argv[3])*7919ULL;for(i=0;i<50;i++)rnd();
	fscanf(f,"%d %d %d",&N,&G,&C);for(i=0;i<N;i++){fscanf(f,"%d",key0+i);uk[nuk++]=key0[i];}
	for(i=0;i<MAXN;i++)gof[i]=G;
	for(i=0;i<G;i++){int n;fscanf(f,"%d %d",&go[i],&n);W[i]=1;for(j=0;j<n;j++){int m,w,l;fscanf(f,"%d %d %d",&m,&w,&l);if(gof[m]!=G)puts("item in two groups");gof[m]=i;good[m]=w!=0;gk[i]=key0[m];}}
	for(i=0;i<C;i++){fscanf(f,"%d %d %d",zz+i,rr+i,cn+i);ca[i]=malloc(cn[i]*4+4);for(j=0;j<cn[i];j++)fscanf(f,"%d",&ca[i][j]);}
	fscanf(f,"%d",&np);for(i=0;i<np;i++)fscanf(f,"%d %d",pa+i,pb+i);fclose(f);
	for(i=0;i<C;i++){pl[i]=malloc(1600);for(j=0;j<np;j++)if(pa[j]==i||pb[j]==i)pl[i][npl[i]++]=j;}
	for(i=0;i<C;i++){int lo,hi,rl,rh;fscanf(d,"%d %d %d %d %d",&lo,&hi,&rl,&rh,&opt[i]);kd[i]=malloc(16000);
		for(z2=lo;z2<=hi;z2+=16)for(r=rl;r<=rh;r++)if(lo==hi||r*6<=z2-2)kd[i][nk[i]++]=z2*100000+r;
		{int big=(int)ev_("BIG",0);if(big&&nk[i]>1){for(j=k=0;j<nk[i];j++)if(kd[i][j]<=big||(k==0||kd[i][k-1]<=big))kd[i][k++]=kd[i][j];nk[i]=k;}}
		for(j=0;j<nk[i];j++)uk[nuk++]=kd[i][j];uk[nuk++]=((zz[i]+15)/16*16)*100000+rr[i];}
	fclose(d);qsort(uk,nuk,4,cmpi);for(i=j=1;i<nuk;i++)if(uk[i]!=uk[j-1])uk[j++]=uk[i];nuk=j;
	for(i=1;i<=MAXN;i++)lg2_[i]=log(i)/log(2);
	for(i=0;i<N;i++)rk0[i]=(rankof(key0[i])<<SH)|i;for(i=0;i<C;i++)for(j=0;j<nk[i];j++)kd[i][j]=rankof(kd[i][j]);
	gcum=calloc(nuk+2,4);{int mx=(int)ev_("GMAX",2e9);for(i=0;i<G;i++){act[i]=gk[i]<=mx;if(act[i])gcum[rankof(gk[i])+1]++;else for(j=0;j<N;j++)if(gof[j]==i)gof[j]=G;}}for(i=1;i<=nuk;i++)gcum[i]+=gcum[i-1];
	{int*u=calloc(nuk+2,4);for(i=0;i<G;i++){if(!act[i])continue;k=rankof(gk[i]);gord[gcum[k]+u[k]++]=i;}free(u);}
	for(i=0;i<G;i++)for(j=0;j<3;j++){if(go[i]==pr1[j])pi1[j]=i;if(go[i]==pr2[j])pi2[j]=i;}
	for(i=0;i<C;i++)ord[i]=i;
	if(getenv("REF")){LM=ev_("LM",0.2);load(getenv("REF"));}memcpy(ro,on,sizeof on);memcpy(rk_,crk,sizeof crk);memcpy(rp,pos,sizeof pos);
	load(argv[6]);e=energy();
	if(secs<=0){for(k=6;k<argc;k++){load(argv[k]);energy();printf("%s wrong %d:",argv[k],nwrong);for(i=0;i<G;i++)if(wr[i])printf(" %06x",go[i]);puts("");}return 0;}
	{int lk=(int)ev_("LOCK",0);double lw=ev_("LW",1);for(i=0;i<G;i++)W0[i]=W[i]=gk[i]<=lk?lw:1;{char*v=getenv("XW");while(v&&*v){int ad=strtol(v,&v,16);double w=strtod(v+1,&v);for(i=0;i<G;i++)if(go[i]==ad)W0[i]=W[i]=w;if(*v==',')v++;}}}if(getenv("RND")){int tries=0,q,ok_;do{tries++;for(q=0;q<C*6;q++){int c=rnd()%C,o=pos[c];pos[c]=ca[c][rnd()%cn[c]];if(!legal(c))pos[c]=o;crk[c]=kd[c][rnd()%nk[c]];if(opt[c])on[c]=rnd()&1;}energy();ok_=1;for(i=0;i<G;i++)if((go[i]==0x4aefe0||go[i]==0x4038e0||go[i]==0x403910||go[i]==0x473140||go[i]==0x44ca30||go[i]==0x4038d0)&&wr[i])ok_=0;}while(!ok_);printf("tries %d start %d\n",tries,nwrong);}
	e=energy();cw=nwrong;bw=999;t0=now();T=T0;
	for(;;ev++){
		if(LM>0&&rnd()%4==0){int c=rnd()%C,op=pos[c],ok=crk[c],oo=on[c];int w=rnd()%3;if(w!=1)pos[c]=rp[c];if(w!=0){on[c]=ro[c];if(ro[c])crk[c]=rk_[c];}if(legal(c)){char swr[MAXG];memcpy(swr,wr,G);lim=e-T*log(urnd()+1e-12);e2=energy();{double L=lim;lim=1e18;if(e2<=L){e=e2;cw=nwrong;goto took;}}memcpy(wr,swr,G);}pos[c]=op;crk[c]=ok;on[c]=oo;continue;}
		int c=rnd()%C,c2=-1,op=pos[c],ok=crk[c],oo=on[c],op2=0,ok2=0,oo2=0,q,mt=rnd()%16;
		if((ev&1023)==0){double el=now()-t0;if(el>=secs||(bw==0&&LM==0))break;if(T1>0)T=T0*pow(T1/T0,el/secs);}
		if((ev&255)==0){sw+=cw;nsw++;for(i=0;i<G;i++)gw[i]+=wr[i];}
		if(wd>0&&ev%wm==0){for(i=0;i<G;i++){if(wr[i])W[i]+=wd;else W[i]=W0[i]+(W[i]-W0[i])*0.97;}e=energy();}
		if(mt<7){on[c]=1;if(rnd()&1)crk[c]=kd[c][rnd()%nk[c]];else{for(q=0;q<nk[c]&&kd[c][q]<ok;q++);x=q+(int)(rnd()%9)-4;if(x<0)x=0;if(x>=nk[c])x=nk[c]-1;crk[c]=kd[c][x];}}
		else if(mt<10){c2=rnd()%C;if(c2==c)continue;op2=pos[c2];ok2=crk[c2];oo2=on[c2];
			if(oo!=oo2&&opt[c]&&opt[c2]){on[c]=oo2;on[c2]=oo;if(oo&&inkd(c2,ok))crk[c2]=ok;if(oo2&&inkd(c,ok2))crk[c]=ok2;}
			else if(oo&&oo2&&ok!=ok2&&inkd(c,ok2)&&inkd(c2,ok)){crk[c]=ok2;crk[c2]=ok;}else continue;}
		else if(mt<12){for(q=0;q<cn[c]&&ca[c][q]<op;q++);q+=(rnd()&1)?1:-1;if(q<0||q>=cn[c])continue;pos[c]=ca[c][q];if(!oo)on[c]=1;}
		else if(mt<13)pos[c]=ca[c][rnd()%cn[c]];
		else if(mt<14){if(!opt[c])continue;on[c]=!oo;}
		else{c2=rnd()%C;if(c2==c||!oo||!on[c2])continue;op2=pos[c2];ok2=crk[c2];oo2=1;crk[c2]=kd[c2][rnd()%nk[c2]];crk[c]=kd[c][rnd()%nk[c]];}
		if((!on[c]&&!oo&&c2<0)||(c2<0&&pos[c]==op&&crk[c]==ok&&on[c]==oo)||!legal(c)){pos[c]=op;crk[c]=ok;on[c]=oo;if(c2>=0){crk[c2]=ok2;on[c2]=oo2;}continue;}
		{char swr[MAXG];memcpy(swr,wr,G);lim=e-T*log(urnd()+1e-12);e2=energy();{double L=lim;lim=1e18;
		if(e2<=L){acc++;e=e2;cw=nwrong;took:if(LM>0?cw==0&&dl<bd-1e-9:cw<=bw){int better=cw<bw;bd=dl;bw=cw;int nb=better;memcpy(bpos,pos,sizeof pos);memcpy(bk,crk,sizeof crk);memcpy(bon,on,sizeof on);if(nb&&bw<=1){printf("seed %s %.0fs wrong %d:",argv[3],now()-t0,bw);for(i=0;i<G;i++)if(wr[i])printf(" %06x",go[i]);puts("");fflush(stdout);}}continue;}
		memcpy(wr,swr,G);}}
		pos[c]=op;crk[c]=ok;on[c]=oo;if(c2>=0){pos[c2]=op2;crk[c2]=ok2;on[c2]=oo2;}
	}
	memcpy(pos,bpos,sizeof pos);memcpy(crk,bk,sizeof crk);memcpy(on,bon,sizeof on);lim=1e18;energy();save(argv[5],nwrong);
	printf("diff score %.1f ",bd);printf("seed %s T %.2f ev %lld (%.0f/s) acc %.3f mean wrong %.1f best %d top:",argv[3],T0,ev,ev/(now()-t0),(double)acc/ev,sw/nsw,bw);
	for(j=0;j<8;j++){int m=0;for(i=1;i<G;i++)if(gw[i]>gw[m])m=i;printf(" %06x %.2f",go[m],(double)gw[m]/nsw);gw[m]=-1;}puts("");
	return 0;
}
