cmake_minimum_required(VERSION 3.22)
project(BoomBapSampleLab VERSION 0.4.0)
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.8 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
juce_add_plugin(BoomBapSampleLab
  COMPANY_NAME "DanielTools"
  BUNDLE_ID com.danieltools.boombapsamplelab
  PLUGIN_MANUFACTURER_CODE DnTl
  PLUGIN_CODE BbSl
  FORMATS AU VST3
  PRODUCT_NAME "Boom Bap Sample Lab"
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  VST3_CATEGORIES Fx
  AU_MAIN_TYPE kAudioUnitType_Effect
  COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(BoomBapSampleLab PRIVATE Source/PluginProcessor.cpp)
target_include_directories(BoomBapSampleLab PRIVATE ThirdParty)
target_compile_definitions(BoomBapSampleLab PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(BoomBapSampleLab PRIVATE juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
