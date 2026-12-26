#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "../ThirdParty/signalsmith-stretch.h"
#include <array>
#include <atomic>

struct Chop { int start = 0; int end = 0; };
struct Voice {
  bool active = false; int chop = -1; double pos = 0; double end = 0; float gain = 1.0f; bool reverse = false;
  signalsmith::stretch::SignalsmithStretch<float> stretch;
};

class SampleLabProcessor final : public juce::AudioProcessor {
public:
  SampleLabProcessor();
  void prepareToPlay(double sampleRate, int samplesPerBlock) override;
  void releaseResources() override {}
  bool isBusesLayoutSupported(const BusesLayout&) const override;
  void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
  juce::AudioProcessorEditor* createEditor() override;
  bool hasEditor() const override { return true; }
  const juce::String getName() const override { return "Boom Bap Sample Lab"; }
  bool acceptsMidi() const override { return true; }
  bool producesMidi() const override { return false; }
  bool isMidiEffect() const override { return false; }
  double getTailLengthSeconds() const override { return 0.0; }
  int getNumPrograms() override { return 1; }
  int getCurrentProgram() override { return 0; }
  void setCurrentProgram(int) override {}
  const juce::String getProgramName(int) override { return {}; }
  void changeProgramName(int, const juce::String&) override {}
  void getStateInformation(juce::MemoryBlock&) override;
  void setStateInformation(const void*, int) override;

  bool loadFile(const juce::File& file);
  void toggleRecording();
  bool isRecording() const { return recording.load(); }
  bool isMonitoringInput() const { return monitorInput.load(); }
  void toggleMonitorInput() { monitorInput.store(!monitorInput.load()); }
  float getInputLevel() const { return inputLevel.load(); }
  double recordingSeconds() const;
  int getSelectedChop() const { return selectedChop; }
  void selectChop(int index);
  void changeSelectedChopPitch(float deltaSemitones);
  float getChopPitch(int index) const { return (index>=0&&index<16)?chopPitch[(size_t)index]:0.0f; }
  bool getChopReverse(int index) const { return (index>=0&&index<16)?chopReverse[(size_t)index]:false; }
  void toggleSelectedChopReverse() { chopReverse[(size_t)selectedChop]=!chopReverse[(size_t)selectedChop]; }
  float getChopLevel(int index) const { return (index>=0&&index<16)?chopLevel[(size_t)index]:1.0f; }
  void setSelectedChopLevel(float v) { chopLevel[(size_t)selectedChop]=juce::jlimit(0.0f,1.5f,v); }
  void setSelection(int start,int end);
  int getSelectionStart() const { return selectionStart; }
  int getSelectionEnd() const { return selectionEnd; }
  void applySelectionToSelectedChop();
  void playSelection();
  void playFrom(int samplePos);
  void stopLoop() { loopOn=false; }
  bool isLoopOn() const { return loopOn; }
  double getPlayPosition() const { return loopPos; }
  float getInputLevelChannel(int ch) const { return ch==0?inputLevelL.load():inputLevelR.load(); }
  int getInputChannels() const { return inputChannels.load(); }
  double getDurationSeconds() const { return fileSampleRate>0?sample.getNumSamples()/fileSampleRate:0.0; }
  double getDetectedBpm() const { return detectedBpm; }
  juce::String modeText() const;
  void makeChops(int mode); // 0 safe grid, 1 soul onsets, 2 micro
  void triggerChop(int index, float velocity = 1.0f);
  void toggleLoop();
  juce::String exportChops();
  juce::String analysisText() const;
  juce::String suggestionText() const;
  void applySuggestion(int index);
  juce::String exportBassMidi();
  juce::String keyText() const;
  const juce::AudioBuffer<float>& getSample() const { return sample; }
  const std::array<Chop,16>& getChops() const { return chops; }
  juce::String fileName;
  juce::AudioProcessorValueTreeState apvts;
  std::atomic<double> hostBpm { 85.0 };
private:
  static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout();
  void analyse();
  juce::AudioBuffer<float> sample;
  double fileSampleRate = 44100.0;
  double hostSampleRate = 44100.0;
  std::array<Chop,16> chops {};
  std::array<Voice,16> voices;
  bool loopOn = false;
  double loopPos = 0;
  signalsmith::stretch::SignalsmithStretch<float> loopStretch;
  int detectedRoot = -1; // 0 C
  bool detectedMinor = true;
  double detectedBpm = 0;
  juce::CriticalSection lock;
  std::atomic<bool> recording { false };
  std::atomic<bool> monitorInput { true };
  std::atomic<float> inputLevel { 0.0f };
  juce::AudioBuffer<float> recordBuffer;
  int recordPos = 0;
  int selectedChop = 0;
  std::array<float,16> chopPitch {};
  std::array<bool,16> chopReverse {};
  std::array<float,16> chopLevel {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1};
  int selectionStart = 0; int selectionEnd = 0;
  int loopStart = 0; int loopEnd = 0;
  std::atomic<float> inputLevelL {0.0f}; std::atomic<float> inputLevelR {0.0f};
  std::atomic<int> inputChannels {0};
  float totalSemitones(int chopIndex) const;
  double speedFactor() const;
  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SampleLabProcessor)
};
