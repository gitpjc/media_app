#pragma once
#include "stems.h"
extern "C" {
#include <libavutil/tx.h>
}
#include <algorithm>

namespace stems::alignment {
// Compare short windows instead of decoding whole songs into memory.
// Positive lag means the candidate plays early and needs leading silence.
constexpr int rate=8000, length=131072;
struct Transform {
    AVTXContext* ctx=nullptr;
    av_tx_fn run=nullptr;
    explicit Transform(bool inverse) {
        if (av_tx_init(&ctx,&run,AV_TX_FLOAT_FFT,inverse,length,nullptr,AV_TX_UNALIGNED)<0)
            error("Cannot initialise timing analysis.");
    }
    ~Transform() { av_tx_uninit(&ctx); }
};
using Buffer=std::vector<AVComplexFloat>;
struct Estimate { double delay=0,score=0; };
inline Estimate correlate(const Media& a,const Media& b,double start,double end,std::stop_token stop) {
    Transform forward(false),inverse(true);
    Buffer input(length),left(length),right(length);
    auto analyse=[&](const Media& media,Buffer& spectrum) {
        std::fill(input.begin(),input.end(),AVComplexFloat{});
        int n=0;
        float prev=0;
        audioBlocks({media,start,end},rate,1,stop,[&](const float* p,int frames){
            for (int i=0;i<frames && n<length/2;++i) {
                input[n++].re=p[i]-0.92f*prev;
                prev=p[i];
            }
        });
        double energy=0;
        for (int i=0;i<n;++i) energy+=input[i].re*input[i].re;
        forward.run(forward.ctx,spectrum.data(),input.data(),sizeof(AVComplexFloat));
        return energy;
    };
    double e1=analyse(a,left),e2=analyse(b,right);
    if (stop.stop_requested() || std::min(e1,e2)<1e-5) return {};
    for (int i=0;i<length;++i) {
        auto x=left[i],y=right[i];
        input[i]={x.re*y.re+x.im*y.im,x.im*y.re-x.re*y.im};
    }
    inverse.run(inverse.ctx,left.data(),input.data(),sizeof(AVComplexFloat));
    int radius=int(rate*std::min(5.,(end-start)*0.55));
    auto peak=[&](int lag){return std::abs(left[(lag+length)%length].re);};
    int best=0;
    for (int lag=-radius;lag<=radius;++lag) if (peak(lag)>peak(best)) best=lag;
    float other=0;
    for (int lag=-radius;lag<=radius;++lag)
        if (std::abs(lag-best)>rate/100) other=std::max(other,peak(lag));
    double score=peak(best)/(length*std::sqrt(e1*e2));
    if (peak(best)<1.12*other || score<0.16) return {};
    return {1000.*best/rate,score};
}

inline void matchLevels(Track& reference,Track& candidate,std::stop_token stop);
inline void analyse(Track& candidate,Track* partner,const Media& original,std::stop_token stop) {
    auto& b=candidate.media;
    auto& a=partner ? partner->media : original;
    double span=std::min(a.duration,b.duration);
    double window=std::min(8.,span);
    int windows=span<=8 ? 1 : 3;
    std::vector<double> delays;
    for (int i=0;i<windows && !stop.stop_requested();++i) {
        double start=(span-window)*(0.12+0.38*i);
        auto estimate=correlate(a,b,start,start+window,stop);
        if (estimate.score>0) delays.push_back(estimate.delay+(partner ? partner->offsetMs : 0));
    }
    if (partner && delays.empty() && !stop.stop_requested()) {
        double start=(span-window)/2;
        auto fallback=correlate(original,b,start,start+window,stop);
        if (fallback.score>0.3) delays.push_back(fallback.delay);
    }
    std::sort(delays.begin(),delays.end());
    candidate.uncertain=delays.empty() || delays.back()-delays.front()>2 ||
        (windows>1 && delays.size()<2);
    candidate.offsetMs=candidate.uncertain ? 0 : delays[delays.size()/2];
    if (partner && !stop.stop_requested()) matchLevels(*partner,candidate,stop);
}

// Stereo RMS over common time windows. Only attenuate the louder side.
inline void matchLevels(Track& reference,Track& candidate,std::stop_token stop) {
    double span=std::min(reference.media.duration,candidate.media.duration);
    double window=std::min(8.,span);
    int windows=span<=8 ? 1 : 3;
    double from=std::max(reference.offsetMs,candidate.offsetMs)/1000;
    double until=std::min(reference.media.duration+reference.offsetMs/1000,
                          candidate.media.duration+candidate.offsetMs/1000);
    auto energy=[&](const Track& track) {
        double sum=0;
        for (int i=0;i<windows && !stop.stop_requested();++i) {
            double at=(span-window)*(0.12+0.38*i);
            double start=std::max(from,at)-track.offsetMs/1000;
            double end=std::min(until,at+window)-track.offsetMs/1000;
            if (end<=std::max(0.,start)) continue;
            audioBlocks({track.media,std::max(0.,start),end},24000,2,stop,[&](const float* p,int n){
                for (int j=0;j<2*n;++j) sum+=p[j]*p[j];
            });
        }
        return sum;
    };
    double x=energy(reference),y=energy(candidate);
    reference.matchGain=candidate.matchGain=1;
    if (std::min(x,y)>1e-5) {
        reference.matchGain=float(std::min(1.,std::sqrt(y/x)));
        candidate.matchGain=float(std::min(1.,std::sqrt(x/y)));
    }
}
}
