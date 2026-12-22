#include "media.h"
#include "loopedges.h"
#include <QDataStream>
#include <QTemporaryDir>
#include <QFile>
#include <algorithm>
#include <cmath>
#include <complex>
#include <iostream>
#include <numbers>

using Signal = std::vector<float>;
constexpr double tau = 2 * std::numbers::pi;

static Media fixture(const QString& path,int rate,int channels,const Signal& samples) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) throw std::runtime_error("Cannot create fixture");
    QDataStream out(&file);
    out.setByteOrder(QDataStream::LittleEndian);
    int bytes=int(samples.size()*sizeof(float));
    out.writeRawData("RIFF",4);
    out<<quint32(36+bytes);
    out.writeRawData("WAVEfmt ",8);
    out<<quint32(16)<<quint16(3)<<quint16(channels)<<quint32(rate)<<quint32(rate*channels*4)
       <<quint16(channels*4)<<quint16(32);
    out.writeRawData("data",4);
    out<<quint32(bytes);
    out.writeRawData(reinterpret_cast<const char*>(samples.data()),bytes);
    file.close();
    return inspect(path);
}

static Signal render(const Clip& clip,int rate,int channels=1) {
    Signal signal;
    audioBlocks(clip,rate,channels,{},[&](const float* data,int count){
        signal.insert(signal.end(),data,data+count*channels);
    });
    for (float x : signal) if (!std::isfinite(x)) throw std::runtime_error("Invalid sample");
    return signal;
}

// Measure phase drift relative to the requested frequency over the steady portion.
// The residual includes modulation, noise and harmonics, not just harmonic distortion.
static std::pair<double,double> analyse(const Signal& samples,int rate,double target) {
    int first=rate/5, last=int(samples.size())-first, width=rate/10;
    if (last-first<2*width) throw std::runtime_error("Signal too short");
    auto phase=[&](int index) {
        std::complex<double> sum{};
        for (int i=0;i<width;++i)
            sum+=double(samples[index+i])*std::polar(1-std::cos(tau*i/width),-tau*target*(index+i)/rate);
        return std::arg(sum);
    };
    double drift=0, prev=phase(first);
    int step=width/2;
    int i=first;
    while (i+step+width<=last) {
        i+=step;
        double next=phase(i);
        drift+=std::remainder(next-prev,tau);
        prev=next;
    }
    double hz=target+drift*rate/(tau*(i-first));
    double cc=0,ss=0,cs=0,xc=0,xs=0,xx=0;
    auto rotation=std::polar(1.,tau*hz/rate);
    std::complex<double> z=1;
    for (int j=first;j<last;++j,z*=rotation) {
        double c=z.real(),s=z.imag(),x=samples[j];
        cc+=c*c; ss+=s*s; cs+=c*s; xc+=x*c; xs+=x*s; xx+=x*x;
    }
    double fitted=(xc*xc*ss+xs*xs*cc-2*xc*xs*cs)/(cc*ss-cs*cs);
    if (xx<=0) throw std::runtime_error("Missing signal");
    return {1200*std::log2(hz/target),10*std::log10(std::max(1e-15,1-fitted/xx))};
}

static bool checkLoopEdges() {
    for (int frames : {1, 48, 335, 336, 480, 4097, 177600, 240001}) {
        Signal original(2 * frames);
        for (int i=0; i<frames; ++i) {
            original[2*i] = 0.2f + 0.05f * std::sin(i * 0.01f);
            original[2*i+1] = -original[2*i];
        }
        for (bool fadeIn : {true, false}) {
            Signal reference;
            for (int block : {240, 37, 8192}) {
                LoopEdges edges(fadeIn);
                Signal output;
                auto collect = [&](const float* p, int n) { output.insert(output.end(),p,p+2*n); };
                for (int i=0; i<frames; i+=block)
                    edges.push(original.data()+2*i,std::min(block,frames-i),collect);
                edges.finish(collect);
                if (output.size()!=original.size() || output.back()!=0 || output[output.size()-2]!=0) return false;
                if (fadeIn && output.front()!=0) return false;
                if (!fadeIn && frames>1 && output.front()!=original.front()) return false;
                if (!reference.empty() && output!=reference) return false;
                for (int i=0; i<frames; ++i) {
                    if (output[2*i]!=-output[2*i+1]) return false;
                    if (i>=96 && i<frames-96 && output[2*i]!=original[2*i]) return false;
                }
                reference=output;
            }
        }
    }
    return true;
}

int main() {
    if (!checkLoopEdges()) return 10;
    QTemporaryDir temp("quality-XXXXXX");
    if (!temp.isValid()) return 2;
    struct Case { double speed; int cents; };
    const std::vector<Case> cases={{1,0},{0.5,0},{0.75,0},{1.05,0},{1.37,0},{2,0},
        {1,-1200},{1,-700},{1,-99},{1,-1},{1,1},{1,50},{1,99},{1,700},{1,1200},
        {0.5,1299},{2,-1299},{0.83,-317},{1.75,523}};
    std::cout<<"rate,hz,speed,cents,frame_error,pitch_error_cents,residual_db,peak,tail_ms\n";
    bool failed=false;
    for (int rate : {44100,48000}) for (double hz : {110.,440.,997.,6000.}) {
        Signal input(rate*3);
        for (int i=0;i<int(input.size());++i) input[i]=float(0.999*std::sin(tau*hz*i/rate));
        auto m=fixture(temp.filePath("tone.wav"),rate,1,input);
        auto sweep=cases;
        if (hz==440 && rate==48000) {
            // Exercise every individual control step at the playback rate.
            auto add=[&](double speed,int cents) {
                for (const auto& c : sweep) if (c.speed==speed && c.cents==cents) return;
                sweep.push_back({speed,cents});
            };
            for (int percent=50;percent<=200;percent+=5) add(percent/100.,0);
            for (int semitone=-12;semitone<=12;++semitone) add(1,semitone*100);
            for (int cent=-99;cent<=99;++cent) add(1,cent);
        }
        for (auto [speed,cents] : sweep) {
            auto y=render({m,0,3,speed,cents/100.},rate);
            if (speed==1 && cents==0 && input!=y) return 3;
            auto [error,residual]=analyse(y,rate,hz*std::exp2(cents/1200.));
            double peak=0;
            for (auto x : y) peak=std::max(peak,std::abs(double(x)));
            int tail=0;
            for (auto it=y.rbegin();it!=y.rend() && std::abs(*it)<0.001;++it) ++tail;
            auto frames=static_cast<long long>(y.size())-std::llround(input.size()/speed);
            if (std::abs(frames)>1 || !std::isfinite(error) || std::abs(error)>0.5 ||
                residual > -24 || peak>1 || peak<0.9 || tail>0.001*rate) failed=true;
            std::cout<<rate<<','<<hz<<','<<speed<<','<<cents<<','<<frames<<','<<error
                     <<','<<residual<<','<<peak<<','<<1000.*tail/rate<<'\n';
        }
    }
    for (int rate : {44100,48000}) {
        Signal stereo(rate*2);
        for (int i=0;i<rate;++i) {
            stereo[i*2]=float(0.98*std::sin(tau*997*i/rate));
            stereo[i*2+1]=-stereo[i*2]/2;
        }
        auto m=fixture(temp.filePath("stereo.wav"),rate,2,stereo);
        if (render({m,0,1},rate,2)!=stereo) return 6;
        for (auto [speed,cents] : cases) {
            auto playback=render({m,0,1,speed,cents/100.},48000,2);
            if (std::abs(static_cast<long long>(playback.size()/2)-std::llround(48000/speed))>1) return 7;
            for (int frames : {rate/20,rate/10,rate/3,rate}) {
                auto y=render({m,0,double(frames)/rate,speed,cents/100.},rate,2);
                auto delta=static_cast<long long>(y.size()/2)-std::llround(frames/speed);
                if (std::abs(delta)>1) {
                    std::cerr<<"Stereo frame error "<<delta<<" for "<<rate<<' '<<speed<<' '<<cents<<' '<<frames<<'\n';
                    failed=true;
                }
                for (size_t i=0;i<y.size();i+=2)
                    if (std::abs(y[i])>1 || std::abs(y[i]+2*y[i+1])>0.0001f) return 4;
            }
        }
        Signal silence(rate);
        auto quiet=fixture(temp.filePath("quiet.wav"),rate,1,silence);
        auto out=render({quiet,0,1,0.5,12.99},rate);
        if (out!=Signal(2*rate)) return 5;
        // A 16 kHz tone raised an octave would alias into the audible band.
        Signal high(rate);
        for (int i=0;i<rate;++i) high[i]=float(0.9*std::sin(tau*16000*i/rate));
        auto ultrasonic=fixture(temp.filePath("alias.wav"),rate,1,high);
        auto band=render({ultrasonic,0,1,2,12},rate);
        double power=0;
        for (size_t i=rate/10;i<band.size()-rate/10;++i) power+=band[i]*band[i];
        double db=10*std::log10(power/(band.size()-rate/5));
        std::cerr<<"Aliasing test at "<<rate<<" Hz: "<<db<<" dBFS\n";
        if (db>-70) failed=true;
        Signal burst(rate);
        for (int i=rate/4;i<rate/2;++i) burst[i]=((i/11)%2) ? -0.999f : 0.999f;
        auto loud=fixture(temp.filePath("burst.wav"),rate,1,burst);
        for (auto [speed,cents] : cases) {
            auto y=render({loud,0,1,speed,cents/100.},rate);
            if (std::any_of(y.begin(),y.end(),[](float x){ return std::abs(x)>1; })) return 8;
            if (!std::any_of(y.begin(),y.end(),[](float x){ return std::abs(x)>0.1f; })) return 9;
        }
    }
    return failed ? 1 : 0;
}
