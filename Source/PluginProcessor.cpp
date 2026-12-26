#include "PluginProcessor.h"
#include <cmath>
#include <algorithm>

static const char* noteNames[] = {"Do","Do#","Re","Mib","Mi","Fa","Fa#","Sol","Lab","La","Sib","Si"};

static juce::Colour padColour(int i){
  static const juce::uint32 cols[16]={0xffe63946,0xffffcf00,0xff00c2ff,0xff7bff62,0xffff7b00,0xffc77dff,0xff00e5a0,0xffff4d8d,
                                      0xfff4d35e,0xff4cc9f0,0xff90e05a,0xffff9770,0xffb8f135,0xff64dfdf,0xffffd166,0xffe0aaff};
  return juce::Colour(cols[i&15]);
}
class Editor final : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer {
public:
  explicit Editor(SampleLabProcessor& p) : AudioProcessorEditor(&p), proc(p) {
    setResizable(true,true); setResizeLimits(820,620,1200,900); setSize(900,700);
    auto setupLabel=[this](juce::Label& l,juce::Colour c,float size,bool bold=false){
      l.setColour(juce::Label::textColourId,c); l.setFont(juce::FontOptions(size,bold?juce::Font::bold:juce::Font::plain));
      l.setJustificationType(juce::Justification::centredLeft); addAndMakeVisible(l); };
    title.setText("BOOM BAP SAMPLE LAB  V4",juce::dontSendNotification); setupLabel(title,juce::Colour(0xffffcf00),30,true);
    info.setText("Campiona in Maschine, trascina qui il WAV e flippa sui 16 pad MK2",juce::dontSendNotification); setupLabel(info,juce::Colour(0xfff5f0e6),15,true);
    setupLabel(chips,juce::Colours::white,15,true); chips.setJustificationType(juce::Justification::centred);
    setupLabel(status,juce::Colour(0xff00c2ff),14,true); status.setJustificationType(juce::Justification::centred);
    setupLabel(suggestion,juce::Colour(0xffffcf00),13); suggestion.setJustificationType(juce::Justification::centred);
    setupLabel(chopLabel,juce::Colour(0xffffcf00),15,true); chopLabel.setJustificationType(juce::Justification::centred);
    setupLabel(pitchLabel,juce::Colours::white,14,true); pitchLabel.setText("KEY  semitoni (durata uguale)",juce::dontSendNotification);
    setupLabel(fineLabel,juce::Colours::white,14,true); fineLabel.setText("KEY FINE  cents",juce::dontSendNotification);
    setupLabel(levelLabel,juce::Colours::white,14,true); levelLabel.setText("Livello pad",juce::dontSendNotification);
    auto btn=[this](juce::TextButton& b,const juce::String& t){ b.setButtonText(t); b.setColour(juce::TextButton::buttonColourId,juce::Colour(0xff263238));
      b.setColour(juce::TextButton::textColourOffId,juce::Colours::white); addAndMakeVisible(b); };
    btn(load,"CARICA WAV / MP3"); load.onClick=[this]{ chooser=std::make_unique<juce::FileChooser>("Scegli sample da Maschine",juce::File::getSpecialLocation(juce::File::userHomeDirectory),"*.wav;*.mp3;*.aif;*.aiff;*.m4a");
      chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[this](const juce::FileChooser& fc){auto f=fc.getResult(); if(f.existsAsFile()){ if(proc.loadFile(f)) resetView(); refresh(); }}); };
    btn(loop,"PLAY / STOP"); loop.onClick=[this]{ proc.toggleLoop(); refresh(); };
    btn(playSel,"PLAY SELEZIONE"); playSel.onClick=[this]{ proc.playSelection(); refresh(); };
    btn(zoomOut,"ZOOM -"); zoomOut.onClick=[this]{ zoom(1.6); };
    btn(zoomIn,"ZOOM +"); zoomIn.onClick=[this]{ zoom(0.62); };
    btn(zoomFit,"TUTTO"); zoomFit.onClick=[this]{ resetView(); repaint(); };
    const char* sug[]={"FIND: LOOP PULITO","FLIP SOUL","MICRO CHOP"};
    for(int i=0;i<3;++i){ btn(apply[i],sug[i]); apply[i].onClick=[this,i]{ proc.applySuggestion(i); if(i==1) proc.triggerChop(proc.getSelectedChop()); else proc.playSelection(); refresh(); }; }
    const char* modes[]={"SLICE GRIGLIA","SLICE ONSET","SLICE MICRO"};
    for(int i=0;i<3;++i){ btn(mode[i],modes[i]); mode[i].onClick=[this,i]{ proc.makeChops(i); refresh(); }; }
    const char* pm[]={"KEY / PITCH","REPITCH VINILE","SYNC BPM MASCHINE"};
    for(int i=0;i<3;++i){ btn(playMode[i],pm[i]); playMode[i].setClickingTogglesState(true);
      playMode[i].setColour(juce::TextButton::buttonOnColourId,juce::Colour(0xffe63946));
      playMode[i].onClick=[this,i]{ if(auto* pr=proc.apvts.getParameter("mode")) pr->setValueNotifyingHost(i/2.0f); refresh(); }; }
    for(auto* sl:{&pitch,&fine,&padLevel}){ sl->setSliderStyle(juce::Slider::LinearHorizontal); sl->setTextBoxStyle(juce::Slider::TextBoxRight,false,64,24); addAndMakeVisible(*sl); }
    padLevel.setRange(0.0,1.5,0.01); padLevel.setValue(1.0,juce::dontSendNotification);
    padLevel.onValueChange=[this]{ proc.setSelectedChopLevel((float)padLevel.getValue()); };
    btn(chopMinus,"PAD PITCH -1"); chopMinus.onClick=[this]{ proc.changeSelectedChopPitch(-1.0f); refresh(); };
    btn(chopPlus,"PAD PITCH +1"); chopPlus.onClick=[this]{ proc.changeSelectedChopPitch(1.0f); refresh(); };
    btn(reverseBtn,"REVERSE PAD"); reverseBtn.setClickingTogglesState(true); reverseBtn.setColour(juce::TextButton::buttonOnColourId,juce::Colour(0xff7b2cbf));
    reverseBtn.onClick=[this]{ proc.toggleSelectedChopReverse(); proc.triggerChop(proc.getSelectedChop()); refresh(); };
    btn(useSel,"SELEZIONE -> PAD"); useSel.onClick=[this]{ proc.applySelectionToSelectedChop(); proc.triggerChop(proc.getSelectedChop()); refresh(); };
    for(int i=0;i<16;++i){ btn(pads[i],"PAD "+juce::String(i+1)); pads[i].setClickingTogglesState(true);
      pads[i].setColour(juce::TextButton::buttonColourId,padColour(i).withAlpha(0.72f));
      pads[i].setColour(juce::TextButton::buttonOnColourId,padColour(i));
      pads[i].setColour(juce::TextButton::textColourOffId,juce::Colours::black);
      pads[i].setColour(juce::TextButton::textColourOnId,juce::Colours::black);
      pads[i].onClick=[this,i]{ proc.selectChop(i); proc.triggerChop(i); syncPadControls(); refresh(); }; }
    btn(exportBtn,"ESPORTA 16 WAV PER MK2"); exportBtn.onClick=[this]{ status.setText(proc.exportChops(),juce::dontSendNotification); };
    btn(bassBtn,"MIDI BASSO"); bassBtn.onClick=[this]{ status.setText(proc.exportBassMidi(),juce::dontSendNotification); };
    btn(rec,"REC ingresso"); rec.onClick=[this]{ proc.toggleRecording(); refresh(); };
    btn(monitor,"MONITOR ON"); monitor.onClick=[this]{ proc.toggleMonitorInput(); refresh(); };
    pitchAttach=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts,"pitch",pitch);
    fineAttach=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts,"fine",fine);
    refresh(); startTimerHz(12);
  }
  bool isInterestedInFileDrag(const juce::StringArray&) override { return true; }
  void fileDragEnter(const juce::StringArray&,int,int) override { dragOver=true; repaint(); }
  void fileDragExit(const juce::StringArray&) override { dragOver=false; repaint(); }
  void filesDropped(const juce::StringArray& files,int,int) override { dragOver=false; if(!files.isEmpty()&&proc.loadFile(juce::File(files[0]))) resetView(); refresh(); }
  void paint(juce::Graphics& g) override {
    g.fillAll(juce::Colour(0xff111111));
    g.setColour(juce::Colour(0xffe63946)); g.fillRect(0,0,getWidth(),7);
    g.setColour(juce::Colour(0xffffcf00)); g.fillRect(0,7,getWidth(),3);
    auto wave=waveRect;
    g.setColour(dragOver?juce::Colour(0xff2a3d2a):juce::Colour(0xff1d1d1d)); g.fillRoundedRectangle(wave.toFloat(),8.0f);
    const auto& s=proc.getSample(); int total=s.getNumSamples();
    if(total>0){
      int v0=(int)(viewStart*total), v1=juce::jmax(v0+1,(int)(viewEnd*total));
      auto xFor=[&](int pos){ return wave.getX()+(int)((double)(pos-v0)/(v1-v0)*wave.getWidth()); };
      for(int i=0;i<16;++i){ auto c=proc.getChops()[(size_t)i]; int x0=xFor(c.start),x1=xFor(c.end);
        g.setColour(padColour(i).withAlpha(i==proc.getSelectedChop()?0.34f:0.16f));
        g.fillRect(juce::jmax(wave.getX(),x0),wave.getY(),juce::jmin(wave.getRight(),x1)-juce::jmax(wave.getX(),x0),wave.getHeight());
        g.setColour(padColour(i)); if(x0>=wave.getX()&&x0<wave.getRight()) g.drawVerticalLine(x0,(float)wave.getY(),(float)wave.getBottom());
        if(x1-x0>34&&x0>=wave.getX()) g.drawText(juce::String(i+1),x0+3,wave.getY()+3,28,18,juce::Justification::centredLeft);
      }
      int sel0=xFor(proc.getSelectionStart()),sel1=xFor(proc.getSelectionEnd());
      g.setColour(juce::Colours::white.withAlpha(0.20f)); g.fillRect(sel0,wave.getY(),juce::jmax(1,sel1-sel0),wave.getHeight());
      g.setColour(juce::Colours::white); g.drawVerticalLine(sel0,(float)wave.getY(),(float)wave.getBottom()); g.drawVerticalLine(sel1,(float)wave.getY(),(float)wave.getBottom());
      g.setColour(juce::Colour(0xfff5f0e6));
      for(int x=0;x<wave.getWidth();++x){ int start=v0+(int)((double)x/wave.getWidth()*(v1-v0)); int len=juce::jmax(1,(v1-v0)/wave.getWidth());
        float peak=0; for(int ch=0;ch<s.getNumChannels();++ch) peak=juce::jmax(peak,s.getMagnitude(ch,start,juce::jmin(len,total-start)));
        int h=juce::jmax(2,(int)(peak*(wave.getHeight()-24))); g.drawVerticalLine(wave.getX()+x,(float)(wave.getCentreY()-h/2),(float)(wave.getCentreY()+h/2)); }
      if(proc.isLoopOn()){ int px=xFor((int)proc.getPlayPosition()); g.setColour(juce::Colour(0xffe63946)); g.drawVerticalLine(px,(float)wave.getY(),(float)wave.getBottom()); }
      g.setColour(juce::Colours::white.withAlpha(0.75f));
      g.drawText("Click: play da li   |   Trascina: seleziona regione   |   Rotella: zoom",wave.removeFromBottom(20),juce::Justification::centred);
    } else {
      g.setColour(juce::Colour(0xffffcf00)); g.setFont(juce::FontOptions(26.0f,juce::Font::bold));
      g.drawText("TRASCINA QUI IL WAV REGISTRATO IN MASCHINE",wave.withHeight(44).withY(wave.getCentreY()-44),juce::Justification::centred);
      g.setColour(juce::Colours::white); g.setFont(juce::FontOptions(16.0f));
      g.drawText("WAV / MP3 / AIFF  -  poi FIND o FLIP, pitch, sync BPM e 16 pad",wave.withHeight(30).withY(wave.getCentreY()),juce::Justification::centred);
    }
    g.setColour(dragOver?juce::Colour(0xff7bff62):juce::Colour(0xffffcf00)); g.drawRoundedRectangle(wave.toFloat(),8.0f,2.5f);
    // input diagnosis meter L/R
    auto m=meterRect; g.setColour(juce::Colour(0xff262626)); g.fillRoundedRectangle(m.toFloat(),4.0f);
    int half=m.getWidth()/2;
    for(int ch=0;ch<2;++ch){ float lvl=juce::jlimit(0.0f,1.0f,proc.getInputLevelChannel(ch));
      g.setColour(proc.isRecording()?juce::Colours::red:juce::Colour(0xff00c2ff));
      g.fillRect(m.getX()+ch*half,m.getY(),(int)(half*lvl),m.getHeight()); }
    g.setColour(juce::Colours::white); g.setFont(juce::FontOptions(12.0f));
    g.drawText(proc.isRecording()?("REC "+juce::String(proc.recordingSeconds(),1)+"s"):("Ingresso secondario: "+juce::String(proc.getInputChannels())+" canali  L | R"),m,juce::Justification::centred);
  }
  void resized() override {
    auto r=getLocalBounds().reduced(14); r.removeFromTop(4);
    auto head=r.removeFromTop(52); title.setBounds(head.removeFromTop(32)); info.setBounds(head);
    chips.setBounds(r.removeFromTop(24));
    waveRect=r.removeFromTop(juce::jmax(150,r.getHeight()/4));
    auto row=r.removeFromTop(38);
    load.setBounds(row.removeFromLeft(170).reduced(3)); loop.setBounds(row.removeFromLeft(130).reduced(3));
    playSel.setBounds(row.removeFromLeft(150).reduced(3)); useSel.setBounds(row.removeFromLeft(160).reduced(3));
    zoomOut.setBounds(row.removeFromLeft(82).reduced(3)); zoomIn.setBounds(row.removeFromLeft(82).reduced(3)); zoomFit.setBounds(row.reduced(3));
    auto sug=r.removeFromTop(38); for(int i=0;i<3;++i) apply[i].setBounds(sug.removeFromLeft(sug.getWidth()/(3-i)).reduced(3));
    auto sl=r.removeFromTop(36); for(int i=0;i<3;++i) mode[i].setBounds(sl.removeFromLeft(sl.getWidth()/(3-i)).reduced(3));
    auto pm=r.removeFromTop(38); for(int i=0;i<3;++i) playMode[i].setBounds(pm.removeFromLeft(pm.getWidth()/(3-i)).reduced(3));
    auto sliders=r.removeFromTop(58); auto left=sliders.removeFromLeft(sliders.getWidth()/2);
    pitchLabel.setBounds(left.removeFromTop(20)); pitch.setBounds(left);
    fineLabel.setBounds(sliders.removeFromTop(20)); fine.setBounds(sliders);
    suggestion.setBounds(r.removeFromTop(30));
    auto padEdit=r.removeFromTop(38);
    chopLabel.setBounds(padEdit.removeFromLeft(230).reduced(3));
    chopMinus.setBounds(padEdit.removeFromLeft(130).reduced(3)); chopPlus.setBounds(padEdit.removeFromLeft(130).reduced(3));
    reverseBtn.setBounds(padEdit.removeFromLeft(140).reduced(3));
    levelLabel.setBounds(padEdit.removeFromLeft(82)); padLevel.setBounds(padEdit.reduced(3));
    auto bottom=r.removeFromBottom(72);
    status.setBounds(bottom.removeFromTop(24));
    auto ex=bottom.removeFromTop(38); exportBtn.setBounds(ex.removeFromLeft(ex.getWidth()*2/3).reduced(3)); bassBtn.setBounds(ex.reduced(3));
    meterRect=r.removeFromBottom(22);
    auto recRow=r.removeFromBottom(30); rec.setBounds(recRow.removeFromLeft(150).reduced(3)); monitor.setBounds(recRow.removeFromLeft(140).reduced(3));
    auto grid=r; int cw=grid.getWidth()/4, chh=juce::jmax(30,grid.getHeight()/4);
    for(int i=0;i<16;++i) pads[i].setBounds(juce::Rectangle<int>(grid.getX()+(i%4)*cw,grid.getY()+(i/4)*chh,cw,chh).reduced(3));
  }
  void mouseDown(const juce::MouseEvent& e) override {
    if(!waveRect.contains(e.getPosition())||proc.getSample().getNumSamples()<=0) return;
    dragStartX=e.x; draggingWave=true; moved=false;
  }
  void mouseDrag(const juce::MouseEvent& e) override {
    if(!draggingWave) return;
    if(std::abs(e.x-dragStartX)>5) moved=true;
    if(moved){ proc.setSelection(xToSample(dragStartX),xToSample(e.x)); repaint(); }
  }
  void mouseUp(const juce::MouseEvent& e) override {
    if(!draggingWave) return; draggingWave=false;
    if(!moved){ int pos=xToSample(e.x); proc.setSelection(pos,juce::jmin(proc.getSample().getNumSamples(),pos+1)); proc.playFrom(pos); }
    else proc.playSelection();
    refresh();
  }
  void mouseWheelMove(const juce::MouseEvent& e,const juce::MouseWheelDetails& w) override {
    if(waveRect.contains(e.getPosition())) zoom(w.deltaY>0?0.8:1.25);
  }
private:
  int xToSample(int x) const { int total=proc.getSample().getNumSamples(); double f=juce::jlimit(0.0,1.0,(double)(x-waveRect.getX())/juce::jmax(1,waveRect.getWidth()));
    return (int)((viewStart+f*(viewEnd-viewStart))*total); }
  void resetView(){ viewStart=0.0; viewEnd=1.0; }
  void zoom(double factor){ double c=(viewStart+viewEnd)/2.0, half=juce::jlimit(0.01,0.5,(viewEnd-viewStart)/2.0*factor);
    viewStart=juce::jmax(0.0,c-half); viewEnd=juce::jmin(1.0,c+half); repaint(); }
  void syncPadControls(){ padLevel.setValue(proc.getChopLevel(proc.getSelectedChop()),juce::dontSendNotification);
    reverseBtn.setToggleState(proc.getChopReverse(proc.getSelectedChop()),juce::dontSendNotification); }
  void timerCallback() override {
    chips.setText(proc.analysisText().replaceCharacter('\n',' '),juce::dontSendNotification);
    suggestion.setText(proc.suggestionText().replaceCharacter('\n',' '),juce::dontSendNotification);
    rec.setButtonText(proc.isRecording()?"STOP e analizza":"REC ingresso");
    monitor.setButtonText(proc.isMonitoringInput()?"MONITOR ON":"MONITOR OFF");
    int m=(int)std::round(proc.apvts.getRawParameterValue("mode")->load());
    for(int i=0;i<3;++i) playMode[i].setToggleState(i==m,juce::dontSendNotification);
    int sel=proc.getSelectedChop();
    chopLabel.setText("PAD "+juce::String(sel+1)+"  pitch "+juce::String(proc.getChopPitch(sel),0)+(proc.getChopReverse(sel)?"  REV":""),juce::dontSendNotification);
    for(int i=0;i<16;++i){ pads[i].setToggleState(i==sel,juce::dontSendNotification);
      float cp=proc.getChopPitch(i);
      pads[i].setButtonText("PAD "+juce::String(i+1)+(cp!=0.0f?juce::String(" ")+(cp>0?"+":"")+juce::String(cp,0):juce::String())+(proc.getChopReverse(i)?" R":"")); }
    repaint();
  }
  void refresh(){ status.setText(proc.fileName.isEmpty()?"Trascina un WAV da Maschine per iniziare":proc.fileName,juce::dontSendNotification); syncPadControls(); repaint(); }
  SampleLabProcessor& proc;
  juce::Label title,info,chips,status,suggestion,chopLabel,pitchLabel,fineLabel,levelLabel;
  juce::TextButton load,loop,playSel,useSel,zoomOut,zoomIn,zoomFit,apply[3],mode[3],playMode[3],pads[16],exportBtn,bassBtn,rec,monitor,chopMinus,chopPlus,reverseBtn;
  juce::Slider pitch,fine,padLevel;
  std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> pitchAttach,fineAttach;
  std::unique_ptr<juce::FileChooser> chooser;
  juce::Rectangle<int> waveRect,meterRect;
  double viewStart=0.0,viewEnd=1.0; bool dragOver=false,draggingWave=false,moved=false; int dragStartX=0;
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
void SampleLabProcessor::setSelection(int start,int end){
  int total=sample.getNumSamples(); if(total<=0) return;
  selectionStart=juce::jlimit(0,total-1,juce::jmin(start,end));
  selectionEnd=juce::jlimit(selectionStart+1,total,juce::jmax(start,end));
}
void SampleLabProcessor::applySelectionToSelectedChop(){
  if(selectionEnd>selectionStart) chops[(size_t)selectedChop]={selectionStart,selectionEnd};
}
void SampleLabProcessor::playSelection(){
  if(sample.getNumSamples()<=0) return;
  loopStart=selectionStart; loopEnd=selectionEnd>selectionStart?selectionEnd:sample.getNumSamples();
  loopPos=loopStart; loopOn=true; loopStretch.reset(); loopStretch.setTransposeSemitones(totalSemitones(-1));
}
void SampleLabProcessor::playFrom(int samplePos){
  if(sample.getNumSamples()<=0) return;
  loopStart=0; loopEnd=sample.getNumSamples();
  loopPos=juce::jlimit(0,sample.getNumSamples()-1,samplePos);
  loopOn=true; loopStretch.reset(); loopStretch.setTransposeSemitones(totalSemitones(-1));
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
  for(auto& cp:chopPitch) cp=0.0f; for(auto& r:chopReverse) r=false; for(auto& l:chopLevel) l=1.0f; selectionStart=0; selectionEnd=sample.getNumSamples(); loopStart=0; loopEnd=sample.getNumSamples();
  analyse(); makeChops(1);
}
bool SampleLabProcessor::loadFile(const juce::File& file){
  juce::AudioFormatManager fm; fm.registerBasicFormats();
  std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(file));
  if(!reader) return false;
  juce::AudioBuffer<float> buf((int)reader->numChannels,(int)reader->lengthInSamples);
  reader->read(&buf,0,(int)reader->lengthInSamples,0,true,true);
  const juce::ScopedLock sl(lock);
  sample=std::move(buf); fileSampleRate=reader->sampleRate; fileName=file.getFileName(); for(auto& cp:chopPitch) cp=0.0f; for(auto& r:chopReverse) r=false; for(auto& l:chopLevel) l=1.0f; selectionStart=0; selectionEnd=sample.getNumSamples(); loopStart=0; loopEnd=sample.getNumSamples();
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
  auto& v=voices[index]; v.active=true; v.chop=index; v.reverse=chopReverse[(size_t)index]; v.pos=v.reverse?chops[index].end-1:chops[index].start; v.end=v.reverse?chops[index].start:chops[index].end; v.gain=velocity*chopLevel[(size_t)index];
  v.stretch.reset(); v.stretch.setTransposeSemitones(totalSemitones(index));
}
void SampleLabProcessor::toggleLoop(){ loopOn=!loopOn; loopStart=0; loopEnd=sample.getNumSamples(); loopPos=0; loopStretch.reset(); loopStretch.setTransposeSemitones(totalSemitones(-1)); }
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
    if(chopReverse[(size_t)i]) in.reverse(0,len);
    in.applyGain(chopLevel[(size_t)i]);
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
    inputChannels.store(inBus.getNumChannels());
    float pl=inBus.getNumChannels()>0?inBus.getMagnitude(0,0,inBus.getNumSamples()):0.0f;
    float pr=inBus.getNumChannels()>1?inBus.getMagnitude(1,0,inBus.getNumSamples()):pl;
    inputLevelL.store(juce::jmax(pl,inputLevelL.load()*0.85f));
    inputLevelR.store(juce::jmax(pr,inputLevelR.load()*0.85f));
    peak=juce::jmax(pl,pr);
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
  auto render=[&](signalsmith::stretch::SignalsmithStretch<float>& st,double& pos,double end,float vgain,int chopIndex,bool reverse=false){
    float semis=totalSemitones(chopIndex);
    if(playMode==1){ // repitch vinile: resample, tono e velocita insieme
      double step=ratio*std::pow(2.0,semis/12.0);
      for(int i=0;i<n;++i){
        if(reverse ? pos<=end : pos>=end) break;
        int idx=(int)pos; int idx2=reverse?juce::jmax((int)end,idx-1):juce::jmin((int)end-1,idx+1); float frac=(float)std::abs(pos-idx);
        for(int ch=0;ch<buffer.getNumChannels();++ch){
          int src=juce::jmin(ch,sample.getNumChannels()-1);
          float v=sample.getSample(src,juce::jmin(idx,sample.getNumSamples()-1))*(1.0f-frac)
                 +sample.getSample(src,juce::jmin(idx2,sample.getNumSamples()-1))*frac;
          buffer.addSample(ch,i,v*vgain*gain);
        }
        pos+=reverse?-step:step;
      }
      return;
    }
    // Pitch (speed=1) and Sync BPM (speed=host/detected): stretch preserves pitch.
    int inFrames=juce::jlimit(1,n*4,(int)std::round(n*speed));
    juce::AudioBuffer<float> in(2,inFrames), out(2,n); in.clear(); out.clear();
    for(int i=0;i<inFrames;++i){
      if(reverse ? pos<=end : pos>=end) break;
      int idx=juce::jlimit(0,sample.getNumSamples()-1,(int)pos);
      for(int ch=0;ch<2;++ch){ int src=juce::jmin(ch,sample.getNumChannels()-1); in.setSample(ch,i,sample.getSample(src,idx)); }
      pos+=reverse?-ratio:ratio;
    }
    const float* ins[2]={in.getReadPointer(0),in.getReadPointer(1)}; float* outs[2]={out.getWritePointer(0),out.getWritePointer(1)};
    st.setTransposeSemitones(semis);
    st.process(ins,inFrames,outs,n);
    for(int ch=0;ch<buffer.getNumChannels();++ch) buffer.addFrom(ch,0,out,juce::jmin(ch,1),0,n,vgain*gain);
  };
  if(loopOn){ int le=loopEnd>loopStart?loopEnd:sample.getNumSamples(); render(loopStretch,loopPos,le,1.0f,-1); if(loopPos>=le){ loopPos=loopStart; loopStretch.reset(); } }
  for(auto& v:voices) if(v.active){ render(v.stretch,v.pos,v.end,v.gain,v.chop,v.reverse); if(v.reverse ? v.pos<=v.end : v.pos>=v.end) v.active=false; }
}
juce::AudioProcessorEditor* SampleLabProcessor::createEditor(){ return new Editor(*this); }
void SampleLabProcessor::getStateInformation(juce::MemoryBlock& dest){ if(auto xml=apvts.copyState().createXml()) copyXmlToBinary(*xml,dest); }
void SampleLabProcessor::setStateInformation(const void* data,int size){ if(auto xml=getXmlFromBinary(data,size)) apvts.replaceState(juce::ValueTree::fromXml(*xml)); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){ return new SampleLabProcessor(); }
