// Offline tests for the Heist space reverbs. No host or audio device required.
#include "../src/fx.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <vector>
#include <cassert>
#include <sys/stat.h>
static void wav(const char* path, const std::vector<float>& l, const std::vector<float>& r, int sr) {
  FILE* f = fopen(path, "wb"); assert(f);
  auto u16 = [&](uint16_t v) { fputc(v & 255, f); fputc(v >> 8, f); };
  auto u32 = [&](uint32_t v) { u16(v & 65535); u16(v >> 16); };
  fwrite("RIFF",1,4,f); u32(36 + l.size()*4); fwrite("WAVEfmt ",1,8,f); u32(16);
  u16(1); u16(2); u32(sr); u32(sr*4); u16(4); u16(16);
  fwrite("data",1,4,f); u32(l.size()*4);
  for (size_t i=0;i<l.size();++i) for (float x : {l[i],r[i]}) {
    int v = (int)(std::clamp(x,-1.f,1.f)*32767); u16((uint16_t)v);
  }
  fclose(f);
}
int main() {
  const int types[] = {FX_SPACE_PLATE, FX_SPACE_HALL, FX_SPACE_AMBIENT};
  const int rates[] = {44100,48000,88200,96000,192000};
  for (int type : types) for (int sr : rates) {
    auto* fx = FxCreate(type, sr); assert(fx);
    const auto& def = FxInfo(type); float p[kFxParams] = {};
    for(int j=0;j<def.nParams;++j) p[j]=def.p[j].def;
    p[0]=2000; p[1]=.5f; p[2]=0; p[4]=0; p[5]=p[6]=1; p[8]=.25f;
    int frames=sr*4; std::vector<float> l(frames), r(frames);
    l[0]=r[0]=1;
    auto begin=std::chrono::steady_clock::now();
    for(int i=0;i<frames;i+=127) fx->process(l.data()+i,r.data()+i,std::min(127,frames-i),p,120);
    double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
    double el=0, er=0, cross=0;
    for(int i=0;i<frames;++i) {
      assert(std::isfinite(l[i]) && std::isfinite(r[i]));
      assert(std::fabs(l[i])<8 && std::fabs(r[i])<8);
      assert(l[i]==0 || std::fabs(l[i])>=1e-20f);
      el+=l[i]*l[i]; er+=r[i]*r[i]; cross+=l[i]*r[i];
    }
    assert(el>1e-6 && er>1e-6);
    double corr=cross/std::sqrt(el*er); assert(std::fabs(corr)<.99);
    double tail=0; for(int i=frames-1;i>=0;--i) { tail+=l[i]*l[i]+r[i]*r[i]; l[i]=(float)tail; }
    double total=l[0]; int t5=-1,t35=-1;
    for(int i=0;i<frames;++i) {
      double db=10*std::log10(std::max(1e-30,(double)l[i]/total));
      if(t5<0 && db<=-5) t5=i;
      if(t35<0 && db<=-35) t35=i;
    }
    double rt=t5>=0 && t35>t5 ? 2.*(t35-t5)/sr : 0;
    assert(rt>.9 && rt<3.6);
    fx->reset();
    // Continuous automation, freeze and silence at irregular block sizes.
    float a[257],b[257]; double energy=0;
    for(int n=0;n<1500;++n) {
      for(int j=0;j<257;++j) a[j]=b[j]=n<30 ? .1f*std::sin((n*257+j)*.071f) : 0;
      p[1]=(n%100)/99.f; p[3]=(n%73)/72.f; p[8]=(n%19)/18.f;
      p[10]=(n>=50 && n<1200) ? 1 : 0;
      fx->process(a,b,257,p,120);
      for(int j=0;j<257;++j) {
        assert(std::isfinite(a[j]) && std::isfinite(b[j]));
        assert(std::fabs(a[j])<8 && std::fabs(b[j])<8);
        energy+=a[j]*a[j]+b[j]*b[j];
      }
    }
    assert(energy>1e-6);
    printf("%s %d Hz RT60 %.2fs corr %.3f CPU %.2f%%\n",def.name,sr,rt,corr,ms/4000*100);
    delete fx;
  }
  // Check that independent low/high decay controls affect the measured bands.
  for (int type : types) {
    constexpr int sr=48000, frames=sr*8;
    auto* fx=FxCreate(type,sr); const auto& d=FxInfo(type); float p[kFxParams]={};
    for(int j=0;j<d.nParams;++j) p[j]=d.p[j].def;
    p[0]=2000; p[2]=0; p[4]=0; p[5]=2; p[6]=.4f; p[8]=0;
    std::vector<float> l(frames), r(frames), low(frames), high(frames);
    l[0]=r[0]=1;
    for(int i=0;i<frames;i+=128) fx->process(l.data()+i,r.data()+i,std::min(128,frames-i),p,120);
    float lp=0, hp=0;
    for(int i=0;i<frames;++i) {
      float x=.5f*(l[i]+r[i]);
      lp+=.0322f*(x-lp); hp+=.445f*(x-hp);
      low[i]=lp; high[i]=x-hp;
    }
    auto estimate = [&](std::vector<float>& band) {
      double total=0;
      for(int i=frames-1;i>=0;--i) { total+=(double)band[i]*band[i]; band[i]=(float)total; }
      double e=band[0]; int a=-1,b=-1;
      for(int i=0;i<frames;++i) {
        double db=10*std::log10(std::max(1e-30,(double)band[i]/e));
        if(a<0 && db<=-5) a=i;
        if(b<0 && db<=-25) b=i;
      }
      return a>=0 && b>a ? 3.*(b-a)/sr : 0.;
    };
    double lo=estimate(low), hi=estimate(high);
    printf("%s band RT60 low %.2fs high %.2fs\n",d.name,lo,hi);
    assert(lo>hi*1.35);
    delete fx;
  }
  // Render examples at 48 kHz with the same dry inputs for comparison.
  mkdir("build/mac/reverb_examples",0755);
  for(int type:types) for(int source=0;source<4;++source) {
    int sr=48000, frames=sr*6; std::vector<float> l(frames),r(frames);
    uint32_t seed=19;
    for(int i=0;i<sr;++i) {
      double t=(double)i/sr; float x=0;
      if(source==0) x=i==0 ? .8f : 0;
      if(source==1) { seed=1664525*seed+1013904223; x=.5f*((int32_t)seed/2147483648.f)*std::exp(-t*24); }
      if(source==2) x=.15f*(std::sin(6.2831853*220*t)+std::sin(6.2831853*261.63*t)+std::sin(6.2831853*329.63*t))*std::min(1.,t*30)*std::min(1.,(1-t)*30);
      if(source==3) x=.7f*std::sin(6.2831853*(55*t+1.5*(1-std::exp(-t*40))))*std::exp(-t*12);
      l[i]=r[i]=x;
    }
    auto* fx=FxCreate(type,sr); const auto& d=FxInfo(type); float p[kFxParams]={};
    for(int j=0;j<d.nParams;++j) p[j]=d.p[j].def;
    for(int i=0;i<frames;i+=256) fx->process(l.data()+i,r.data()+i,std::min(256,frames-i),p,120);
    char path[160]; snprintf(path,sizeof(path),"build/mac/reverb_examples/%s-%d.wav",d.name,source);
    wav(path,l,r,sr); delete fx;
  }
}
