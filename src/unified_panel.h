#pragma once
// Included by main.cpp after the drawing helpers; owns the single information panel.
std::wstring MetricValue(const char *key)
{
    const auto *metric = result.Metric(key);
    if (!metric || !metric->available || recording || busy) return L"—";
    for (const auto &info : voice::PraatMetrics)
        if (std::string(info.key) == key)
        {
            std::string raw = info.unit;
            std::wstring unit = raw == "count" || raw == "0..1" ? L"" : raw == "us" ? L"мкс"
                : raw == "ms" ? L"мс" : raw == "s" ? L"с" : raw == "syll/s" ? L"пиков/с" : Widen(raw);
            return Num(metric->value, info.digits) + L" " + unit;
        }
    return L"—";
}
void DrawSide(const RECT &card)
{
    Card(card);
    RECT r = {card.left + S(14), card.top + S(14), card.right - S(14), card.bottom - S(14)};
    Text(Rc(r.left, r.top, r.right-r.left, S(25)), L"Разбор записи", fHead, kInk);
    Text(Rc(r.left, r.top+S(27), r.right-r.left, S(20)),
         recording ? L"Praat анализирует поток; полный разбор после остановки"
         : busy ? L"Praat пересчитывает выбранный участок…"
         : result.praatAvailable ? L"Praat "+Widen(result.praatVersion)+L" · "+Num(result.end-result.begin,2)+L" с · прокрутите вниз"
         : L"Наведите на ? рядом с показателем", fSmall, kMuted);
    int modeWidth = int(r.right-r.left-S(8))/3;
    Round(Rc(r.left,r.top+S(53),r.right-r.left,S(34)),float(S(7)),kSoft.C());
    const wchar_t *modes[] = {L"Обзор",L"Ровный звук",L"Речь"};
    for (int i=0;i<3;++i)
        Btn(GOAL_OVERVIEW+i,Rc(r.left+i*(modeWidth+S(4)),r.top+S(53),modeWidth,S(34)),modes[i],Segment,
            !recording,nullptr,L"Задача меняет подсказки; измерения остаются в общей панели",int(goal)==i);
    const wchar_t *jumps[] = {L"Запись",L"Тон",L"Шум",L"Тембр",L"Речь",L"Дневник"};
    int jumpWidth=int(r.right-r.left)/6;
    for(int i=0;i<6;++i)
        Btn(JUMP_BASE+i,Rc(r.left+i*jumpWidth,r.top+S(92),jumpWidth,S(28)),jumps[i],Ghost,true,
            nullptr,L"Перейти к разделу общей панели");
    panelBody={r.left,r.top+S(128),r.right,r.bottom};
    const int left=r.left,right=r.right-S(10),width=right-left;
    const size_t firstButton=buttons.size(), firstHelp=helpSpots.size();
    int saved=SaveDC(dc);
    IntersectClipRect(dc,panelBody.left,panelBody.top,panelBody.right,panelBody.bottom);
    g->SetClip(RF(panelBody));
    int y=panelBody.top-panelScroll;
    auto paragraph=[&](const std::wstring &value,HFONT font,Rgb color) {
        y+=Paragraph({left+S(8),y,right-S(8),y+S(1600)},value,font,color)+S(9);
    };
    auto hint=[&](const std::wstring &value) { paragraph(value,fSmall,kMuted); };
    auto title=[&](const std::wstring &value) {
        y+=Paragraph({left+S(8),y,right-S(8),y+S(500)},value,fHead,kInk)+S(10);
    };
    auto pair=[&](const std::wstring &a,const std::wstring &av,const std::wstring &b,const std::wstring &bv,const char *ak,const char *bk) {
        RECT row=Rc(left,y,width,S(65)),cell;
        Grid(row,2,S(65),0,cell); Metric(cell,a,av,L""); HelpIcon(cell.right-S(28),cell.top+S(6),ak);
        Grid(row,2,S(65),1,cell); Metric(cell,b,bv,L""); HelpIcon(cell.right-S(28),cell.top+S(6),bk); y+=S(73);
    };
    auto section=[&](int index,const wchar_t *label) {
        y+=S(14); panelAnchors[index]=y-panelBody.top+panelScroll;
        Line(float(left),float(y),float(right),float(y),kLine.C()); y+=S(8);
        Text(Rc(left+S(8),y,width-S(110),S(32)),label,fHead,kInk);
        if(index<5) Btn(DETAIL_BASE+index,Rc(right-S(103),y,S(103),S(30)),panelDetails[index]?L"Свернуть":L"Все числа",Outline,
            true,nullptr,L"Дополнительные измерения этого раздела"); y+=S(39);
    };
    auto details=[&](std::initializer_list<const char *> keys) {
        for(const char *key:keys)
            for(const auto &info:voice::PraatMetrics)
                if(std::string(info.key)==key)
                {
                    Text(Rc(left+S(8),y,width-S(170),S(28)),info.title,fBody,kInk);
                    Text({right-S(145),y,right-S(30),y+S(28)},MetricValue(key),fBody,kAccent,DT_RIGHT|DT_SINGLELINE|DT_VCENTER);
                    HelpIcon(right-S(24),y+S(3),key);
                    y+=S(32);
                }
    };
    const bool ready=result.praatAvailable&&!busy&&!recording;
    if(recording)
    {
        double hz=0; bool has=LiveNote(hz);
        title(has?L"Сейчас: "+voice::NoteName(voice::Midi(hz))+L" · "+Num(hz,0)+L" Гц":L"Идёт запись");

    }
    else
    {
        const auto c=ready?coaching:voice::Coach(voice::Result{},goal);
        title(busy?L"Считаем показатели…":!result.praatAvailable&&!result.praatStatus.empty()?L"Анализ недоступен":c.title);
        paragraph(!result.praatAvailable&&!result.praatStatus.empty()?result.praatStatus:c.explanation,fBody,kMuted);
    }
    Btn(FIND_STEADY,Rc(left,y,width,S(34)),L"Найти ровный участок",Primary,ready&&coaching.segment.available,
        nullptr,L"Выделить наиболее ровный фрагмент около 2 с и пересчитать Praat"); y+=S(42);
    Btn(NORMALIZE_PEAK,Rc(left,y,width,S(32)),L"Пик −3 dBFS",Outline,ready&&coaching.canNormalize&&!playing,
        nullptr,L"Изменить общий уровень; Ctrl+Z отменяет. Шум и перегрузка не устраняются"); y+=S(40);
    Btn(REMEMBER_REFERENCE,Rc(left,y,width,S(32)),reference?L"Заменить образец этой попыткой":L"Сохранить попытку как образец",Outline,
        ready&&daily.tone&&result.clipped<.1&&result.end-result.begin>=1,nullptr,L"Запомнить измерения задачи до закрытия программы"); y+=S(41);
    if(reference) { paragraph(L"Образец: "+referenceTitle,fSmall,kAccent); hint(referenceComparison); }
    section(0,L"1. Качество записи");
    pair(L"Уровень RMS",MetricValue("rms_dbfs"),L"Пиковый уровень",MetricValue("peak_dbfs"),"rms_dbfs","peak_dbfs");
    pair(L"Запас до предела",ready&&coaching.hasLevel?Num(coaching.headroom,1)+L" дБ":L"—",L"У предела",MetricValue("clipped_percent"),"headroom","clipped_percent");
    if(panelDetails[0]) details({"duration","rms_dbfs","peak_dbfs","speaking_dbfs","level_sd","clipped_percent","intensity_mean"});
    section(1,L"2. Высота и устойчивость");
    pair(L"Средняя нота",ready&&daily.tone?voice::NoteName(daily.noteMidi):L"—",L"Разброс тона",ready&&daily.tone?Num(voice::SpreadCents(result),1)+L" ц":L"—","note","spread");
    pair(L"Диапазон",ready&&daily.tone?Num(daily.rangeSemitones,1)+L" полутона":L"—",L"Непрерывный тон",ready&&daily.tone?Num(daily.phonation,1)+L" с":L"—","range","phonation");
    if(goal==voice::Goal::Steady||panelDetails[1])
    {
        double hz=0; bool has=recording?LiveNote(hz):ready&&daily.tone;
        if(!recording&&has) hz=result.mean;
        int midi=targetMidi>=0?targetMidi:has?voice::Midi(hz):57;
        double cents=has?voice::CentsFrom(hz,midi):0;
        Round(Rc(left,y,width,S(195)),float(S(9)),kSoft.C());
        Gauge(float((left+right)/2.0),float(y+S(113)),float(S(86)),cents,has);
        Text(Rc(left,y+S(116),width,S(30)),has?voice::NoteName(voice::Midi(hz))+L" · "+Num(cents,0)+L" ц":L"Спойте удобную ноту",fHead,kInk,DT_CENTER|DT_SINGLELINE|DT_VCENTER);
        double tune=recording?LiveInTune():ready?daily.inTune:-1;
        Text(Rc(left,y+S(156),width-S(30),S(26)),tune>=0?L"В ноте "+Num(tune,0)+L" %":L"Точность появится после звучания",fSmall,kMuted,DT_CENTER|DT_SINGLELINE|DT_VCENTER);
        HelpIcon(right-S(28),y+S(158),"in_tune"); y+=S(203);
        Btn(NOTE_PREV,Rc(left,y,S(34),S(32)),L"−",Outline);
        Text(Rc(left+S(38),y,S(92),S(32)),targetMidi>=0?voice::NoteName(targetMidi):L"Любая нота",fBody,kInk,DT_CENTER|DT_SINGLELINE|DT_VCENTER);
        Btn(NOTE_NEXT,Rc(left+S(134),y,S(34),S(32)),L"+",Outline);
        Btn(NOTE_AUTO,Rc(left+S(176),y,S(78),S(32)),L"Любая",Outline,targetMidi>=0);
        Btn(NOTE_PLAY,Rc(right-S(100),y,S(100),S(32)),L"Сыграть",Primary,!recording); y+=S(41);
    }
    if(panelDetails[1])
    {
        details({"f0_mean","f0_median","f0_min","f0_max","f0_sd","f0_p05","f0_p95","voiced_percent"});
        Text(Rc(left+S(8),y,width-S(40),S(28)),L"Условный регистр: "+(ready&&daily.tone?daily.registerName:L"—"),fBody,kInk);
        HelpIcon(right-S(24),y+S(3),"register"); y+=S(34);
    }
    section(2,L"3. Периодичность и шум");
    pair(L"HNR",MetricValue("hnr_mean"),L"CPPS",MetricValue("cpps"),"hnr_mean","cpps");
    pair(L"Jitter local",MetricValue("jitter_local"),L"Shimmer local",MetricValue("shimmer_local"),"jitter_local","shimmer_local");
    if(panelDetails[2]) details({"hnr_mean","hnr_sd","gne","cpps","jitter_local","jitter_absolute","jitter_rap","jitter_ppq5","jitter_ddp","shimmer_local","shimmer_db","shimmer_apq3","shimmer_apq5","shimmer_apq11","shimmer_dda","pulse_count","period_count","period_mean","period_sd","voice_break_count","voice_break_percent"});
    section(3,L"4. Тембр и резонансы");
    pair(L"Форманта F1",MetricValue("f1"),L"Форманта F2",MetricValue("f2"),"f1","f2");
    if(panelDetails[3]) details({"f1","f2","f3","b1","b2","b3"});
    section(4,L"5. Подача речи");
    pair(L"Примерный темп",MetricValue("syllable_rate_estimate"),L"Доля пауз",MetricValue("pauses_percent"),"syllable_rate_estimate","pauses_percent");
    pair(L"Разброс интонации",ready&&daily.expressiveness>=0?Num(daily.expressiveness,1)+L" полутона":L"—",L"Разброс уровня",MetricValue("level_sd"),"intonation","level_sd");
    if(panelDetails[4]) details({"pauses_percent","pause_count","syllable_rate_estimate"});
    section(5,L"6. История попыток");
    Btn(DIARY,Rc(left,y,width,S(34)),L"Добавить измерения в дневник",Outline,ready&&daily.clarityScore>=0,nullptr,L"Сохранить измерения в локальный diary.csv"); y+=S(42);
    hint(L"Записей: "+std::to_wstring(diary.size()));
    Text(Rc(left+S(8),y,width-S(40),S(28)),L"Акустический индекс: "+(ready&&daily.clarityScore>=0?Num(daily.clarityScore,0)+L" / 100":L"—"),fBody,kInk);
    HelpIcon(right-S(24),y+S(3),"index"); y+=S(36);
    if(diary.size()>=2)
    {
        Round(Rc(left,y,width,S(110)),float(S(8)),kSoft.C());
        size_t first=diary.size()>14?diary.size()-14:0,n=diary.size()-first;
        std::vector<gp::PointF> points;
        for(size_t i=0;i<n;++i)
            points.emplace_back(float(left+S(10)+(width-S(20))*double(i)/(n-1)),float(y+S(95)-std::clamp(diary[first+i].score,0.0,100.0)/100*S(80)));
        gp::Pen pen(kAccent.C(),float(S(2))); g->DrawLines(&pen,points.data(),int(points.size())); y+=S(119);
    }
    y+=S(12);
    panelScrollMax=std::max(0,y+panelScroll-int(panelBody.bottom));
    g->ResetClip(); RestoreDC(dc,saved);
    for(size_t i=firstButton;i<buttons.size();++i)
    {
        RECT clipped{};
        if(IntersectRect(&clipped,&buttons[i].r,&panelBody)) buttons[i].r=clipped;
        else buttons[i].r={0,0,0,0};
    }
    for(size_t i=firstHelp;i<helpSpots.size();++i)
        if(helpSpots[i].r.top<panelBody.top || helpSpots[i].r.bottom>panelBody.bottom)
            helpSpots[i].r={0,0,0,0};
    int corrected=std::clamp(panelScroll,0,panelScrollMax);
    if(corrected!=panelScroll) { panelScroll=corrected; Refresh(); }
    if(panelScrollMax>0)
    {
        double visible=panelBody.bottom-panelBody.top;
        int thumb=std::max(S(24),int(visible*visible/(visible+panelScrollMax)));
        int top=panelBody.top+int((visible-thumb)*panelScroll/panelScrollMax);
        Round(Rc(r.right-S(4),top,S(4),thumb),float(S(2)),kFaint.C());
    }
}
