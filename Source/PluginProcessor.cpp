#include "PluginProcessor.h"
#include <cmath>
#include <algorithm>

static const char* noteNames[] = {"Do","Do#","Re","Mib","Mi","Fa","Fa#","Sol","Lab","La","Sib","Si"};

class Editor final : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer {
public:
  explicit Editor(SampleLabProcessor& p) : AudioProcessorEditor(&p), proc(p) {
    setResizable(true, true);
    setResizeLimits(760, 700, 1100, 900);
    setSize(820, 740);
    title.setText("BOOM BAP SAMPLE LAB", juce::dontSendNotification);
    title.setFont(juce::FontOptions(28.0f, juce::Font::bold));
    title.setColour(juce::Label::textColourId, juce::Colour(0xffffcf00));
    addAndMakeVisible(title);
    info.setText("V3 EFFETTO FX - Sound con sorgente BlackHole, poi REC. Pitch / repitch / sync BPM, 16 chop", juce::dontSendNotification);
    info.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(info);
    load.setButtonText("CARICA SAMPLE MP3/WAV");
    load.onClick = [this] {
      chooser = std::make_unique<juce::FileChooser>("Scegli sample", juce::File::getSpecialLocation(juce::File::userHomeDirectory), "*.mp3;*.wav;*.aif;*.aiff;*.m4a");
      chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this](const juce::FileChooser& fc){ auto f=fc.getResult(); if(f.existsAsFile()){ proc.loadFile(f); refresh(); }});
    };
    addAndMakeVisible(load);
    loop.setButtonText("PLAY / STOP LOOP");
    loop.onClick = [this]{ proc.toggleLoop(); };
    addAndMakeVisible(loop);
    rec.setButtonText("REC da BlackHole");
    rec.onClick = [this]{ proc.toggleRecording(); refresh(); };
    addAndMakeVisible(rec);
    monitor.setButtonText("MONITOR IN ON");
    monitor.onClick = [this]{ proc.toggleMonitorInput(); refresh(); };
    addAndMakeVisible(monitor);
    const char* modeNames[] = {"PITCH semitoni", "REPITCH vinile", "SYNC BPM Maschine"};
    for (int i=0;i<3;++i){ playMode[i].setButtonText(modeNames[i]); playMode[i].setClickingTogglesState(true);
      playMode[i].onClick=[this,i]{ if(auto* pr=proc.apvts.getParameter("mode")) pr->setValueNotifyingHost(i/2.0f); refresh(); };
      addAndMakeVisible(playMode[i]); }
    fine.setSliderStyle(juce::Slider::LinearHorizontal);
    fine.setTextBoxStyle(juce::Slider::TextBoxRight, false, 70, 24);
    addAndMakeVisible(fine);
    fineLabel.setText("PITCH FINE (cents)", juce::dontSendNotification);
    fineLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(fineLabel);
    chopMinus.setButtonText("CHOP -1 semitono");
    chopMinus.onClick=[this]{ proc.changeSelectedChopPitch(-1.0f); refresh(); };
    addAndMakeVisible(chopMinus);
    chopPlus.setButtonText("CHOP +1 semitono");
    chopPlus.onClick=[this]{ proc.changeSelectedChopPitch(1.0f); refresh(); };
    addAndMakeVisible(chopPlus);
    chopLabel.setColour(juce::Label::textColourId, juce::Colour(0xffffcf00));
    chopLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(chopLabel);
    pitch.setSliderStyle(juce::Slider::LinearHorizontal);
    pitch.setTextBoxStyle(juce::Slider::TextBoxRight, false, 70, 24);
    addAndMakeVisible(pitch);
    pitchLabel.setText("PITCH semitoni (durata uguale)", juce::dontSendNotification);
    pitchLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(pitchLabel);
    const char* modes[] = {"CHOP SICURI", "CHOP SOUL", "CHOP MICRO"};
    for (int i=0;i<3;++i){ mode[i].setButtonText(modes[i]); mode[i].onClick=[this,i]{ proc.makeChops(i); refresh(); }; addAndMakeVisible(mode[i]); }
    for (int i=0;i<16;++i){ pads[i].setButtonText("PAD " + juce::String(i+1)); pads[i].onClick=[this,i]{ proc.selectChop(i); proc.triggerChop(i); refresh(); }; addAndMakeVisible(pads[i]); }
    exportBtn.setButtonText("ESPORTA 16 CHOP WAV PER I PAD MK2");
    exportBtn.onClick=[this]{ status.setText(proc.exportChops(), juce::dontSendNotification); };
    addAndMakeVisible(exportBtn);
    status.setColour(juce::Label::textColourId, juce::Colour(0xff00c2ff));
    status.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(status);
    analysis.setColour(juce::Label::textColourId, juce::Colours::white);
    analysis.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(analysis);
    suggestion.setColour(juce::Label::textColourId, juce::Colour(0xffffcf00));
    suggestion.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(suggestion);
    const char* sug[] = {"1 LOOP PULITO", "2 FLIP SOUL", "3 MICRO CHOP"};
    for (int i=0;i<3;++i){ apply[i].setButtonText(sug[i]); apply[i].onClick=[this,i]{ proc.applySuggestion(i); refresh(); }; addAndMakeVisible(apply[i]); }
    bassBtn.setButtonText("ESPORTA MIDI BASSO");
    bassBtn.onClick=[this]{ status.setText(proc.exportBassMidi(), juce::dontSendNotification); };
    addAndMakeVisible(bassBtn);
    pitchAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, "pitch", pitch);
    fineAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, "fine", fine);
    refresh(); startTimerHz(5);
  }
  bool isInterestedInFileDrag(const juce::StringArray&) override { return true; }
  void filesDropped(const juce::StringArray& files, int, int) override {
    if (!files.isEmpty()) { proc.loadFile(juce::File(files[0])); refresh(); }
  }
  void paint(juce::Graphics& g) override {
    g.fillAll(juce::Colour(0xff151515));
    g.setColour(juce::Colour(0xffe63946)); g.fillRect(0,0,getWidth(),8);
    g.setColour(juce::Colours::white); g.drawRect(getLocalBounds(),3);
    auto wave = waveRect;
    g.setColour(juce::Colour(0xff222222)); g.fillRect(wave);
    const auto& s = proc.getSample();
    if (s.getNumSamples()>0) {
      g.setColour(juce::Colour(0xffffcf00));
      for(int x=0;x<wave.getWidth();++x){
        int start=(int)((double)x/wave.getWidth()*s.getNumSamples());
        int len=juce::jmax(1,s.getNumSamples()/wave.getWidth());
        float peak=0; for(int ch=0;ch<s.getNumChannels();++ch) peak=juce::jmax(peak,s.getMagnitude(ch,start,juce::jmin(len,s.getNumSamples()-start)));
        int h=juce::jmax(2,(int)(peak*wave.getHeight()));
        g.drawVerticalLine(wave.getX()+x, wave.getCentreY()-h/2, wave.getCentreY()+h/2);
      }
      g.setColour(juce::Colour(0xff00c2ff));
      for(auto& c: proc.getChops()){ int x=wave.getX()+(int)((double)c.start/s.getNumSamples()*wave.getWidth()); g.drawVerticalLine(x,wave.getY(),wave.getBottom()); }
    } else {
      g.setColour(juce::Colours::white); g.drawText("TRASCINA QUI IL SAMPLE oppure premi REC da BlackHole", wave, juce::Justification::centred);
    }
    auto meter = meterRect;
    g.setColour(juce::Colour(0xff333333)); g.fillRect(meter);
    float lvl = juce::jlimit(0.0f, 1.0f, proc.getInputLevel());
    g.setColour(proc.isRecording() ? juce::Colours::red : juce::Colour(0xff00c2ff));
    g.fillRect(meter.withWidth((int)(meter.getWidth()*lvl)));
    g.setColour(juce::Colours::white);
    g.drawText(proc.isRecording() ? ("REC " + juce::String(proc.recordingSeconds(),1) + "s - premi STOP per analizzare") : "Livello ingresso BlackHole",
               meter, juce::Justification::centred);
  }
  void resized() override {
    auto r=getLocalBounds().reduced(16);
    title.setBounds(r.removeFromTop(34));
    info.setBounds(r.removeFromTop(20));
    waveRect=r.removeFromTop(58);
    meterRect=r.removeFromTop(18);
    auto row=r.removeFromTop(38);
    int quarter=row.getWidth()/4;
    load.setBounds(row.removeFromLeft(quarter).reduced(3));
    rec.setBounds(row.removeFromLeft(quarter).reduced(3));
    monitor.setBounds(row.removeFromLeft(quarter).reduced(3));
    loop.setBounds(row.reduced(3));
    auto pm=r.removeFromTop(34); for(int i=0;i<3;++i) playMode[i].setBounds(pm.removeFromLeft(pm.getWidth()/(3-i)).reduced(3));
    pitchLabel.setBounds(r.removeFromTop(18)); pitch.setBounds(r.removeFromTop(28));
    fineLabel.setBounds(r.removeFromTop(18)); fine.setBounds(r.removeFromTop(28));
    analysis.setBounds(r.removeFromTop(42));
    suggestion.setBounds(r.removeFromTop(40));
    auto sg=r.removeFromTop(34); for(int i=0;i<3;++i) apply[i].setBounds(sg.removeFromLeft(sg.getWidth()/(3-i)).reduced(3));
    auto m=r.removeFromTop(34); for(int i=0;i<3;++i) mode[i].setBounds(m.removeFromLeft(m.getWidth()/(3-i)).reduced(3));
    auto cp=r.removeFromTop(34);
    chopMinus.setBounds(cp.removeFromLeft(cp.getWidth()/4).reduced(3));
    chopPlus.setBounds(cp.removeFromRight(cp.getWidth()/3).reduced(3));
    chopLabel.setBounds(cp.reduced(3));
    auto ex=r.removeFromBottom(38);
    status.setBounds(r.removeFromBottom(28));
    auto grid=r;
    int cellW=grid.getWidth()/4;
    int cellH=juce::jmax(28, grid.getHeight()/4);
    for(int i=0;i<16;++i){
      int col=i%4,row2=i/4;
      pads[i].setBounds(grid.getX()+col*cellW, grid.getY()+row2*cellH, cellW, cellH);
      pads[i].setBounds(pads[i].getBounds().reduced(3));
    }
    exportBtn.setBounds(ex.removeFromLeft(ex.getWidth()*2/3).reduced(3));
    bassBtn.setBounds(ex.reduced(3));
  }
private:
  void timerCallback() override {
      analysis.setText(proc.analysisText(), juce::dontSendNotification);
      suggestion.setText(proc.suggestionText(), juce::dontSendNotification);
      rec.setButtonText(proc.isRecording() ? "STOP e analizza" : "REC da BlackHole");
      monitor.setButtonText(proc.isMonitoringInput() ? "MONITOR IN ON" : "MONITOR IN OFF");
      int m=(int)std::round(proc.apvts.getRawParameterValue("mode")->load());
      for(int i=0;i<3;++i) playMode[i].setToggleState(i==m, juce::dontSendNotification);
      int sel=proc.getSelectedChop();
      chopLabel.setText("Chop selezionato: PAD "+juce::String(sel+1)+"  pitch extra "+juce::String(proc.getChopPitch(sel),0)+" semitoni", juce::dontSendNotification);
      for(int i=0;i<16;++i){ float cp2=proc.getChopPitch(i);
        pads[i].setButtonText("PAD "+juce::String(i+1)+(cp2!=0.0f ? juce::String(" (")+(cp2>0?"+":"")+juce::String(cp2,0)+")" : juce::String())); }
      repaint();
    }
  void refresh(){ status.setText(proc.fileName.isEmpty()?"Carica un sample per iniziare":proc.fileName, juce::dontSendNotification); repaint(); }
  SampleLabProcessor& proc;
  juce::Label title,info,pitchLabel,fineLabel,chopLabel,status,analysis,suggestion;
  juce::TextButton load,loop,rec,monitor,playMode[3],mode[3],pads[16],exportBtn,apply[3],bassBtn,chopMinus,chopPlus;
  juce::Slider pitch,fine;
  std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> pitchAttach,fineAttach;
  std::unique_ptr<juce::FileChooser> chooser;
  juce::Rectangle<int> waveRect, meterRect;
};

SampleLabProcessor::SampleLabProcessor()
 : AudioProcessor(BusesProperties().withInput("Input BlackHole", juce::AudioChannelSet::stereo(), true).withOutput("Output", juce::AudioChannelSet::stereo(), true)),
   apvts(*this,nullptr,"State",makeLayout()) {
  for(auto& c:chops){c.start=0;c.end=0;}
}
juce::AudioProcessorValueTreeState::ParameterLayout SampleLabProcessor::makeLayout(){
  return { std::make_unique<juce::AudioParameterFloat>("pitch","Pitch semitoni",juce::NormalisableRange<float>(-12.0f,12.0f,1.0f),0.0f),
           std::make_unique<juce::AudioParameterFloat>("fine","Pitch fine cents",juce::NormalisableRange<float>(-100.0f,100.0f,1.0f),0.0f),
           std::make_unique<juce::AudioParameterChoice>("mode","Modo",juce::StringArray{"Pitch","Repitch","Sync BPM"},0),
           std::make_unique<juce::AudioParameterFloat>("gain","Volume",juce::NormalisableRange<float>(-24.0f,12.0f,0.1f),0.0f) };
}
void SampleLabProcessor::prepareToPlay(double sr,int){
  hostSampleRate=sr;
  loopStretch.presetDefault(2,(float)sr);
  for(auto& v:voices) v.stretch.presetDefault(2,(float)sr);
  recordBuffer.setSize(2,(int)(sr*180.0)); recordBuffer.clear(); recordPos=0;
}
bool SampleLabProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
  auto in=l.getMainInputChannelSet(); auto out=l.getMainOutputChannelSet();
  bool inOk = in==juce::AudioChannelSet::stereo() || in==juce::AudioChannelSet::mono();
  bool outOk = out==juce::AudioChannelSet::stereo() || out==juce::AudioChannelSet::mono();
  return inOk && outOk;
}
float SampleLabProcessor::totalSemitones(int chopIndex) const {
  float v=apvts.getRawParameterValue("pitch")->load() + apvts.getRawParameterValue("fine")->load()/100.0f;
  if(chopIndex>=0&&chopIndex<16) v+=chopPitch[(size_t)chopIndex];
  return v;
}
double SampleLabProcessor::speedFactor() const {
  int m=(int)std::round(apvts.getRawParameterValue("mode")->load());
  if(m==1) return std::pow(2.0,totalSemitones(-1)/12.0);            // repitch: speed+pitch
  if(m==2 && detectedBpm>20.0) return juce::jlimit(0.5,2.0,hostBpm.load()/detectedBpm); // sync
  return 1.0;
}
juce::String SampleLabProcessor::modeText() const {
  int m=(int)std::round(apvts.getRawParameterValue("mode")->load());
  if(m==1) return "REPITCH vinile x"+juce::String(speedFactor(),3);
  if(m==2) return "SYNC BPM "+juce::String(detectedBpm,1)+" -> "+juce::String(hostBpm.load(),1)+" Maschine";
  return "PITCH durata uguale";
}
void SampleLabProcessor::selectChop(int index){ if(index>=0&&index<16) selectedChop=index; }
void SampleLabProcessor::changeSelectedChopPitch(float d){
  chopPitch[(size_t)selectedChop]=juce::jlimit(-12.0f,12.0f,chopPitch[(size_t)selectedChop]+d);
}
double SampleLabProcessor::recordingSeconds() const {
  return hostSampleRate>0 ? recordPos/hostSampleRate : 0.0;
}
void SampleLabProcessor::toggleRecording(){
  if(!recording.load()){
    recordPos=0; recordBuffer.clear(); loopOn=false; recording.store(true); return;
  }
  recording.store(false);
  const juce::ScopedLock sl(lock);
  int total=recordPos; if(total<2048) return;
  float thresh=0.002f; int first=0,last=total-1;
  auto peakAt=[&](int i){ return juce::jmax(std::abs(recordBuffer.getSample(0,i)),std::abs(recordBuffer.getSample(1,i))); };
  while(first<total && peakAt(first)<thresh) ++first;
  while(last>first && peakAt(last)<thresh) --last;
  int pad=(int)(hostSampleRate*0.05);
  first=juce::jmax(0,first-pad); last=juce::jmin(total-1,last+pad);
  int len=juce::jmax(1,last-first+1);
  sample.setSize(2,len);
  for(int ch=0;ch<2;++ch) sample.copyFrom(ch,0,recordBuffer,ch,first,len);
  fileSampleRate=hostSampleRate; fileName="Registrazione BlackHole";
  for(auto& cp:chopPitch) cp=0.0f;
  analyse(); makeChops(1);
}
bool SampleLabProcessor::loadFile(const juce::File& file){
  juce::AudioFormatManager fm; fm.registerBasicFormats();
  std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(file));
  if(!reader) return false;
  juce::AudioBuffer<float> buf((int)reader->numChannels,(int)reader->lengthInSamples);
  reader->read(&buf,0,(int)reader->lengthInSamples,0,true,true);
  const juce::ScopedLock sl(lock);
  sample=std::move(buf); fileSampleRate=reader->sampleRate; fileName=file.getFileName();
  analyse(); makeChops(1);
  return true;
}
void SampleLabProcessor::analyse(){
  detectedRoot=-1; detectedBpm=0;
  if(sample.getNumSamples()<4096) return;
  // Chroma with Goertzel on notes C2..C6, Krumhansl major/minor profiles.
  double chroma[12]={};
  int frames=juce::jmin(40, sample.getNumSamples()/8192);
  for(int f=0;f<frames;++f){
    int start=f*sample.getNumSamples()/juce::jmax(1,frames);
    for(int midi=36;midi<=84;++midi){
      double freq=440.0*std::pow(2.0,(midi-69)/12.0);
      double w=2.0*juce::MathConstants<double>::pi*freq/fileSampleRate;
      double coeff=2.0*std::cos(w), s0=0,s1=0,s2=0;
      int n=juce::jmin(8192,sample.getNumSamples()-start);
      for(int i=0;i<n;++i){ double x=sample.getSample(0,start+i); s0=x+coeff*s1-s2; s2=s1; s1=s0; }
      double power=s1*s1+s2*s2-coeff*s1*s2;
      chroma[midi%12]+=std::sqrt(juce::jmax(0.0,power));
    }
  }
  static const double majorP[12]={6.35,2.23,3.48,2.33,4.38,4.09,2.52,5.19,2.39,3.66,2.29,2.88};
  static const double minorP[12]={6.33,2.68,3.52,5.38,2.60,3.53,2.54,4.75,3.98,2.69,3.34,3.17};
  double best=-1e100;
  for(int root=0;root<12;++root) for(int minor=0;minor<2;++minor){
    double score=0; for(int i=0;i<12;++i) score+=chroma[(root+i)%12]*(minor?minorP[i]:majorP[i]);
    if(score>best){best=score;detectedRoot=root;detectedMinor=minor!=0;}
  }
  // Rough BPM from onset-energy autocorrelation, folded to 70..140.
  int hop=512; int n=sample.getNumSamples()/hop; std::vector<float> env(n,0), nov(n,0);
  for(int i=0;i<n;++i){ float e=0; for(int j=0;j<hop;++j){float x=sample.getSample(0,i*hop+j); e+=x*x;} env[i]=std::sqrt(e/hop); }
  for(int i=1;i<n;++i) nov[i]=juce::jmax(0.0f,env[i]-env[i-1]);
  double bestScore=-1; int bestLag=0;
  for(int lag=(int)(fileSampleRate*60.0/140.0/hop); lag<=(int)(fileSampleRate*60.0/70.0/hop) && lag<n; ++lag){
    double sc=0; for(int i=lag;i<n;++i) sc+=nov[i]*nov[i-lag];
    if(sc>bestScore){bestScore=sc;bestLag=lag;}
  }
  if(bestLag>0) detectedBpm=60.0*fileSampleRate/(bestLag*hop);
}
void SampleLabProcessor::makeChops(int mode){
  int total=sample.getNumSamples(); if(total<=0) return;
  std::vector<int> points;
  if(mode==1){
    int hop=256; int n=total/hop; std::vector<float> env(n,0);
    for(int i=0;i<n;++i){float e=0;for(int j=0;j<hop;++j){float x=sample.getSample(0,i*hop+j);e+=x*x;}env[i]=std::sqrt(e/hop);}
    std::vector<std::pair<float,int>> peaks;
    int minDist=(int)(fileSampleRate*0.18/hop);
    for(int i=2;i<n-2;++i){ float d=env[i]-env[i-1]; if(d>0.01f && d>=env[i+1]-env[i]) peaks.push_back({d,i}); }
    std::sort(peaks.begin(),peaks.end(),[](auto&a,auto&b){return a.first>b.first;});
    std::vector<int> chosen;
    for(auto&p:peaks){ bool ok=true; for(int c:chosen) if(std::abs(c-p.second)<minDist) ok=false; if(ok) chosen.push_back(p.second); if((int)chosen.size()>=15) break; }
    std::sort(chosen.begin(),chosen.end()); points.push_back(0); for(int c:chosen) points.push_back(c*hop);
  }
  while((int)points.size()<16){
    int idx=(int)points.size(); points.push_back((int)((double)idx/16.0*total));
    std::sort(points.begin(),points.end()); points.erase(std::unique(points.begin(),points.end()),points.end());
    if((int)points.size()>=16) break;
    // force grid fill if duplicates prevented progress
    if(idx>30) break;
  }
  if((int)points.size()>16) points.resize(16);
  if((int)points.size()<16){ points.clear(); for(int i=0;i<16;++i) points.push_back((int)((double)i/16.0*total)); }
  for(int i=0;i<16;++i){
    int s=points[i]; int e=(i<15?points[i+1]:total);
    if(mode==2) e=juce::jmin(e,s+(int)(fileSampleRate*0.35));
    chops[i]={s,juce::jmax(s+1,e)};
  }
}
void SampleLabProcessor::triggerChop(int index,float velocity){
  if(index<0||index>=16||sample.getNumSamples()<=0) return;
  const juce::ScopedLock sl(lock);
  auto& v=voices[index]; v.active=true; v.chop=index; v.pos=chops[index].start; v.end=chops[index].end; v.gain=velocity;
  v.stretch.reset(); v.stretch.setTransposeSemitones(totalSemitones(index));
}
void SampleLabProcessor::toggleLoop(){ loopOn=!loopOn; loopPos=0; loopStretch.reset(); loopStretch.setTransposeSemitones(totalSemitones(-1)); }
juce::String SampleLabProcessor::keyText() const {
  if(detectedRoot<0) return "Key da verificare";
  int semis=(int)std::round(totalSemitones(-1));
  int root=((detectedRoot+semis)%12+12)%12; int fifth=(root+7)%12;
  return juce::String(noteNames[root])+(detectedMinor?" minore":" maggiore")+"  |  Basso: "+noteNames[root]+" / quinta "+noteNames[fifth];
}
juce::String SampleLabProcessor::analysisText() const {
  if(sample.getNumSamples()<=0) return "Nessun sample caricato";
  double secs=sample.getNumSamples()/fileSampleRate;
  return "Originale: "+juce::String(detectedRoot>=0?noteNames[detectedRoot]:"?")+(detectedMinor?" min":" mag")+
         "  ->  Ora: "+keyText()+"\nBPM stimato sample: "+juce::String(detectedBpm,1)+
         "  |  BPM Maschine: "+juce::String(hostBpm.load(),1)+"  |  Durata: "+juce::String(secs,1)+"s\nModo: "+modeText();
}

juce::String SampleLabProcessor::suggestionText() const {
  if(sample.getNumSamples()<=0 || detectedRoot<0) return "Carica un sample: ti propongo 3 strade da ascoltare.";
  auto keyAt=[&](int semis){ int r=((detectedRoot+semis)%12+12)%12; return juce::String(noteNames[r])+(detectedMinor?" min":" mag")+" basso "+noteNames[r]; };
  return "1 LOOP PULITO: pitch -2 -> "+keyAt(-2)+" | 2 FLIP SOUL: pitch 0 -> "+keyAt(0)+"\n3 MICRO CHOP: pitch +2 -> "+keyAt(2)+" | Premi una proposta, ascolta PAD, poi esporta.";
}
void SampleLabProcessor::applySuggestion(int index){
  int semis = index==0 ? -2 : (index==2 ? 2 : 0);
  if(auto* p=apvts.getParameter("pitch")) p->setValueNotifyingHost((semis+12.0f)/24.0f);
  makeChops(index==0?0:(index==1?1:2));
}
juce::String SampleLabProcessor::exportBassMidi(){
  if(detectedRoot<0) return "Carica prima un sample";
  int semis=(int)std::round(totalSemitones(-1));
  int root=36+((detectedRoot+semis)%12+12)%12;
  juce::MidiMessageSequence seq; int tpq=960;
  auto add=[&](int note,double beat,double len,int vel){ seq.addEvent(juce::MidiMessage::noteOn(1,note,(juce::uint8)vel),beat*tpq); seq.addEvent(juce::MidiMessage::noteOff(1,note), (beat+len)*tpq); };
  add(root,0,0.75,110); add(root,1.75,0.5,96); add(root+7,3.5,0.5,92); add(root,4,0.75,108); add(root+12,5.75,0.35,88); add(root+7,6.5,0.5,94); add(root,7.5,0.5,100);
  seq.updateMatchedPairs();
  juce::MidiFile mf; mf.setTicksPerQuarterNote(tpq); mf.addTrack(seq);
  auto file=juce::File::getSpecialLocation(juce::File::userDesktopDirectory).getChildFile("BoomBap-Basso.mid");
  juce::FileOutputStream os(file); if(!os.openedOk()) return "Non riesco a scrivere il MIDI sul Desktop";
  mf.writeTo(os); file.revealToUser();
  return "MIDI basso esportato sul Desktop: trascinalo nel pattern Maschine";
}
juce::String SampleLabProcessor::exportChops(){
  if(sample.getNumSamples()<=0) return "Carica prima un sample";
  auto dir=juce::File::getSpecialLocation(juce::File::userDesktopDirectory).getChildFile("BoomBapChops-"+juce::Time::getCurrentTime().formatted("%Y%m%d-%H%M%S"));
  dir.createDirectory();
  int playMode=(int)std::round(apvts.getRawParameterValue("mode")->load());
  double speed=speedFactor();
  for(int i=0;i<16;++i){
    int len=chops[i].end-chops[i].start; if(len<=0) continue;
    float semis=totalSemitones(i);
    int outLen = playMode==0 ? len : juce::jmax(1,(int)std::round(len/speed));
    juce::AudioBuffer<float> in(2,len), out(2,outLen);
    for(int ch=0;ch<2;++ch){ int src=juce::jmin(ch,sample.getNumChannels()-1); in.copyFrom(ch,0,sample,src,chops[i].start,len); }
    if(playMode==1){ // repitch: resample, pitch follows speed
      double step=std::pow(2.0,semis/12.0);
      outLen=juce::jmax(1,(int)std::round(len/step)); out.setSize(2,outLen);
      for(int ch=0;ch<2;++ch) for(int j=0;j<outLen;++j){
        double pos=j*step; int idx=juce::jmin(len-1,(int)pos); int idx2=juce::jmin(len-1,idx+1); float frac=(float)(pos-idx);
        out.setSample(ch,j,in.getSample(ch,idx)*(1.0f-frac)+in.getSample(ch,idx2)*frac);
      }
    } else {
      signalsmith::stretch::SignalsmithStretch<float> st; st.presetDefault(2,(float)fileSampleRate); st.setTransposeSemitones(semis);
      const float* ins[2]={in.getReadPointer(0),in.getReadPointer(1)}; float* outs[2]={out.getWritePointer(0),out.getWritePointer(1)};
      st.process(ins,len,outs,outLen);
    }
    len=outLen;
    // anti-click fades
    int fade=juce::jmin(256,len/2);
    for(int ch=0;ch<2;++ch) for(int j=0;j<fade;++j){ float g=(float)j/fade; out.setSample(ch,j,out.getSample(ch,j)*g); out.setSample(ch,len-1-j,out.getSample(ch,len-1-j)*g); }
    auto file=dir.getChildFile("PAD"+juce::String(i+1).paddedLeft('0',2)+"-chop.wav");
    juce::WavAudioFormat wav; std::unique_ptr<juce::FileOutputStream> os(file.createOutputStream());
    if(os){ std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(os.release(),fileSampleRate,2,24,{},0)); if(w) w->writeFromAudioSampleBuffer(out,0,len); }
  }
  dir.revealToUser();
  return "16 chop esportati sul Desktop: trascina PAD01..PAD16 sui pad MK2";
}
void SampleLabProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi){
  juce::ScopedNoDenormals noDenormals;
  // Capture optional stereo input (BlackHole routed into this Sound in Maschine).
  {
    auto inBus=getBusBuffer(buffer,true,0);
    float peak=0.0f;
    for(int ch=0;ch<inBus.getNumChannels();++ch) peak=juce::jmax(peak,inBus.getMagnitude(ch,0,inBus.getNumSamples()));
    inputLevel.store(juce::jmax(peak,inputLevel.load()*0.85f));
    if(recording.load() && recordBuffer.getNumSamples()>0){
      int n=inBus.getNumSamples();
      int room=recordBuffer.getNumSamples()-recordPos;
      int toCopy=juce::jmin(n,room);
      if(toCopy>0){
        for(int ch=0;ch<2;++ch){
          int src=juce::jmin(ch,juce::jmax(0,inBus.getNumChannels()-1));
          if(inBus.getNumChannels()>0) recordBuffer.copyFrom(ch,recordPos,inBus,src,0,toCopy);
        }
        recordPos+=toCopy;
      }
      if(recordPos>=recordBuffer.getNumSamples()) recording.store(false);
    }
  }
  if(!monitorInput.load()) buffer.clear();
  if(auto* ph=getPlayHead()) if(auto pos=ph->getPosition()) if(auto b=pos->getBpm()) hostBpm.store(*b);
  for(auto meta:midi){ auto m=meta.getMessage(); if(m.isNoteOn()){ int idx=m.getNoteNumber()-36; if(idx<0||idx>=16) idx=m.getNoteNumber()-60; if(idx>=0&&idx<16) triggerChop(idx,m.getFloatVelocity()); } }
  const juce::ScopedLock sl(lock);
  if(sample.getNumSamples()<=0) return;
  int n=buffer.getNumSamples(); double ratio=fileSampleRate/hostSampleRate;
  float gain=juce::Decibels::decibelsToGain(apvts.getRawParameterValue("gain")->load());
  int playMode=(int)std::round(apvts.getRawParameterValue("mode")->load());
  double speed=speedFactor();
  auto render=[&](signalsmith::stretch::SignalsmithStretch<float>& st,double& pos,double end,float vgain,int chopIndex){
    float semis=totalSemitones(chopIndex);
    if(playMode==1){ // repitch vinile: resample, tono e velocita insieme
      double step=ratio*std::pow(2.0,semis/12.0);
      for(int i=0;i<n;++i){
        if(pos>=end) break;
        int idx=(int)pos; int idx2=juce::jmin((int)end-1,idx+1); float frac=(float)(pos-idx);
        for(int ch=0;ch<buffer.getNumChannels();++ch){
          int src=juce::jmin(ch,sample.getNumChannels()-1);
          float v=sample.getSample(src,juce::jmin(idx,sample.getNumSamples()-1))*(1.0f-frac)
                 +sample.getSample(src,juce::jmin(idx2,sample.getNumSamples()-1))*frac;
          buffer.addSample(ch,i,v*vgain*gain);
        }
        pos+=step;
      }
      return;
    }
    // Pitch (speed=1) and Sync BPM (speed=host/detected): stretch preserves pitch.
    int inFrames=juce::jlimit(1,n*4,(int)std::round(n*speed));
    juce::AudioBuffer<float> in(2,inFrames), out(2,n); in.clear(); out.clear();
    for(int i=0;i<inFrames;++i){
      if(pos>=end) break;
      int idx=(int)pos;
      for(int ch=0;ch<2;++ch){ int src=juce::jmin(ch,sample.getNumChannels()-1); in.setSample(ch,i,sample.getSample(src,juce::jmin(idx,sample.getNumSamples()-1))); }
      pos+=ratio;
    }
    const float* ins[2]={in.getReadPointer(0),in.getReadPointer(1)}; float* outs[2]={out.getWritePointer(0),out.getWritePointer(1)};
    st.setTransposeSemitones(semis);
    st.process(ins,inFrames,outs,n);
    for(int ch=0;ch<buffer.getNumChannels();++ch) buffer.addFrom(ch,0,out,juce::jmin(ch,1),0,n,vgain*gain);
  };
  if(loopOn){ render(loopStretch,loopPos,sample.getNumSamples(),1.0f,-1); if(loopPos>=sample.getNumSamples()){ loopPos=0; loopStretch.reset(); } }
  for(auto& v:voices) if(v.active){ render(v.stretch,v.pos,v.end,v.gain,v.chop); if(v.pos>=v.end) v.active=false; }
}
juce::AudioProcessorEditor* SampleLabProcessor::createEditor(){ return new Editor(*this); }
void SampleLabProcessor::getStateInformation(juce::MemoryBlock& dest){ if(auto xml=apvts.copyState().createXml()) copyXmlToBinary(*xml,dest); }
void SampleLabProcessor::setStateInformation(const void* data,int size){ if(auto xml=getXmlFromBinary(data,size)) apvts.replaceState(juce::ValueTree::fromXml(*xml)); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){ return new SampleLabProcessor(); }
