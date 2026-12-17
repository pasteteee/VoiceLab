#include "../src/coach.h"
#include "../src/editor.h"
#include <iostream>
#include <stdexcept>

int checks = 0;
void Check(bool value, const char *label)
{
    ++checks;
    if (!value) throw std::runtime_error(label);
}
voice::Result Contour(double seconds = 4)
{
    voice::Result r;
    r.praatAvailable = true;
    r.praatVersion = "6.1.38";
    r.end = seconds;
    r.mean = 220;
    r.rmsDb = -20;
    r.voiced = 100;
    r.jitter = .2; r.shimmer = 2;
    r.hasHnr = true; r.hnrDb = 20;
    r.metrics = {{"peak_dbfs",-6,true},{"rms_dbfs",-20,true},{"pauses_percent",10,true},
        {"pause_count",2,true},{"syllable_rate_estimate",4,true},{"level_sd",1,true},
        {"speaking_dbfs",-20,true},{"hnr_mean",20,true},{"cpps",12,true},{"gne",.7,true},
        {"f1",500,true},{"f2",1500,true},{"f3",2500,true}};
    for (int i=0;i<int(seconds*100);++i)
    {
        voice::Frame f;
        f.time = .005+i*.01; f.hz=220; f.db=-20; f.confidence=.9;
        r.frames.push_back(f);
    }
    return r;
}
int main()
{
    try
    {
        auto r=Contour();
        for (size_t i=0;i<200;++i)
        {
            r.frames[i].hz=200+20*std::sin(double(i)*.2);
            r.frames[i].db=-25+4*std::sin(double(i)*.1);
        }
        auto segment=voice::FindSteadySegment(r);
        Check(segment.available,"candidate found");
        Check(segment.begin>=1.95&&segment.end<=4,"selects steady half rather than changing half");
        Check(segment.end-segment.begin>=1.9&&segment.spreadCents<.01,"real two-second stable selection");
        auto shifted=r; shifted.begin=10; shifted.end=14;
        for(auto &f:shifted.frames) f.time+=10;
        auto absolute=voice::FindSteadySegment(shifted);
        Check(absolute.begin>=11.95&&absolute.end<=14,"absolute selection time survives existing selection");
        auto gapped=Contour();
        for(size_t i=0;i<gapped.frames.size();++i) if(i%5==0) gapped.frames[i].hz=0;
        Check(!voice::FindSteadySegment(gapped).available,"rejects insufficient voiced coverage");
        auto clipped=Contour(); clipped.clipped=1;
        Check(!voice::FindSteadySegment(clipped).available,"no stable recommendation on clipped audio");
        Check(!voice::FindSteadySegment(Contour(.5)).available,"no fabricated long window");
        auto failed=Contour(); failed.praatAvailable=false;
        Check(!voice::FindSteadySegment(failed).available,"requires actual Praat analysis");
        auto c=voice::Coach(Contour(),voice::Goal::Steady);
        Check(c.canNormalize&&std::abs(c.gainToMinus3-3)<1e-9&&c.headroom==6,"action derives gain from measured peak");
        Check(c.title.find(L"ровно")!=std::wstring::npos,"steady contour gets task-specific conclusion");
        c=voice::Coach(clipped,voice::Goal::Speech);
        Check(!c.canNormalize&&c.title.find(L"перегрузку")!=std::wstring::npos,"clipping takes priority; no fake repair");
        auto quiet=Contour(); quiet.rmsDb=-50;
        Check(voice::Coach(quiet,voice::Goal::Speech).title==L"Запись тихая","recording problem precedes speech advice");
        quiet.rmsDb=-90;
        Check(!voice::FindSteadySegment(quiet).available,"inaudible contour cannot get an automatic selection");
        Check(voice::Coach(Contour(4),voice::Goal::Speech).title.find(L"длинный")!=std::wstring::npos,"short vowel cannot assess speech delivery");
        Check(voice::Coach(Contour(12),voice::Goal::Speech).title==L"Репетируйте подачу речи","speech goal uses appropriate material");
        auto silence=Contour(); silence.mean=0; silence.rmsDb=-240;
        silence.metrics[0].value=-240;
        for(auto &f:silence.frames) f.hz=0;
        c=voice::Coach(silence,voice::Goal::Overview);
        Check(!c.hasLevel&&!c.canNormalize&&!c.segment.available,"silence cannot earn a useful-signal action");
        Check(voice::CompareAttempts(clipped,r,voice::Goal::Steady).find(L"недоступно")!=std::wstring::npos,"clipped comparisons are refused");
        auto version=Contour(); version.praatVersion="other";
        Check(voice::CompareAttempts(version,r,voice::Goal::Steady).find(L"недоступно")!=std::wstring::npos,"version mismatch is refused");
        auto comparison=voice::CompareAttempts(Contour(),r,voice::Goal::Steady);
        Check(comparison.find(L"Jitter")!=std::wstring::npos&&comparison.find(L"HNR")!=std::wstring::npos,"comparison provides actual acoustic differences");
        Check(comparison.find(L"hnr_mean")==std::wstring::npos,"comparison uses understandable names");
        Check(voice::CompareAttempts(Contour(),r,voice::Goal::Speech).find(L"от 10")!=std::wstring::npos,"speech comparison requires two long recordings");
        voice::Audio audio; audio.samples={.1,-.2,.3,-.5};
        double gain=voice::edit::Normalize(audio,0,4.0/audio.rate,-3);
        Check(std::abs(gain-std::pow(10.,-3./20)/.5)<1e-10,"normalization applies measured gain");
        Check(std::abs(std::abs(audio.samples[3])-std::pow(10.,-3./20))<1e-10,"normalized peak reaches -3 dBFS");
        std::cout<<checks<<" coaching checks passed\n";
        return 0;
    }
    catch(const std::exception &error) { std::cerr<<error.what()<<'\n'; return 1; }
}
