#include <stdio.h>
#include <vector>
#include <math.h>
#include "sound.h"
static void wav(const char*n,const std::vector<int16_t>&d){ FILE*f=fopen(n,"wb"); uint32_t sr=SND_RATE,db=d.size()*2,ch=36+db; uint16_t fm=1,c=1,ba=2,bps=16; uint32_t br=sr*2;
 fwrite("RIFF",1,4,f);fwrite(&ch,4,1,f);fwrite("WAVEfmt ",1,8,f);uint32_t s16=16;fwrite(&s16,4,1,f);fwrite(&fm,2,1,f);fwrite(&c,2,1,f);fwrite(&sr,4,1,f);fwrite(&br,4,1,f);fwrite(&ba,2,1,f);fwrite(&bps,2,1,f);fwrite("data",1,4,f);fwrite(&db,4,1,f);fwrite(d.data(),2,d.size(),f);fclose(f);}
int main(){
  const char*nm[]={"whistle","fulltime","cheer"}; int ks[]={SND_WHISTLE,SND_FULLTIME,SND_CHEER};
  for(int k=0;k<3;k++){
    Synth s; s.start(ks[k]); std::vector<int16_t> d; int16_t b[256]; int n; while((n=s.fill(b,256))>0) d.insert(d.end(),b,b+n);
    double e=0; int pk=0; for(auto v:d){ e+=(double)v*v; if(abs(v)>pk)pk=abs(v);} 
    // dominant frequency by DFT 200..6000 Hz step 25
    double best=0,bf=0; for(double f=200;f<6000;f+=25){ double re=0,im=0; for(size_t i=0;i<d.size();i++){ re+=d[i]*cos(2*M_PI*f*i/SND_RATE); im+=d[i]*sin(2*M_PI*f*i/SND_RATE);} double m=re*re+im*im; if(m>best){best=m;bf=f;} }
    // window RMS profile for blow-detector view (20ms windows): max rms
    printf("%-9s dur %.2fs samples %zu peak %d (%.0f%% FS) rms %.0f dominant %.0f Hz  ends-at-zero %d\n",nm[k],d.size()/(double)SND_RATE,d.size(),pk,100.0*pk/32767,sqrt(e/d.size()),bf,(int)abs(d.back()));
    char fn[64]; snprintf(fn,sizeof fn,"/tmp/snd_%s.wav",nm[k]); wav(fn,d);
  }
}
