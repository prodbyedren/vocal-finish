#include <JuceHeader.h>
#include "VocalDSP.h"

class VocalFinish final : public juce::AudioProcessor {
 using State=juce::AudioProcessorValueTreeState;
 static State::ParameterLayout layout(){
  State::ParameterLayout result;
  const auto add=[&](const char* id,const char* name,float low,float high,float def){
   result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id,1},name,
     juce::NormalisableRange<float>(low,high,.1f),def));
  };
  for(size_t i=0;i<vf::ids.size();++i)add(vf::ids[i],vf::names[i],0,100,vf::presets[0][i]);
  add("mix","Mix",0,100,100);
  add("output","Output",-18,12,0);
  result.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"power",1},"Power",true));
  return result;
 }
 vf::DSP dsp;
public:
 State params{*this,nullptr,"VocalFinishState",layout()};
 VocalFinish() : AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true)
                                                 .withOutput("Output",juce::AudioChannelSet::stereo(),true)) {}
 const juce::String getName()const override{return "Vocal Finish";}
 bool acceptsMidi()const override{return false;}
 bool producesMidi()const override{return false;}
 bool isMidiEffect()const override{return false;}
 double getTailLengthSeconds()const override{return 5.;}
 int getNumPrograms()override{return 1;}
 int getCurrentProgram()override{return 0;}
 void setCurrentProgram(int)override{}
 const juce::String getProgramName(int)override{return {};}
 void changeProgramName(int,const juce::String&)override{}
 bool isBusesLayoutSupported(const BusesLayout& b)const override{
  const auto in=b.getMainInputChannelSet(),out=b.getMainOutputChannelSet();
  return (out==juce::AudioChannelSet::mono()||out==juce::AudioChannelSet::stereo())&&(in==out);
 }
 void prepareToPlay(double rate,int)override{dsp.prepare(rate);}
 void releaseResources()override{}
 void processBlock(juce::AudioBuffer<float>& buffer,juce::MidiBuffer&)override{
  juce::ScopedNoDenormals noDenormals;
  vf::Settings settings;
  const auto get=[this](const char* id){return params.getRawParameterValue(id)->load(std::memory_order_relaxed);};
  for(size_t i=0;i<vf::ids.size();++i)settings.macros[i]=get(vf::ids[i]);
  settings.mix=get("mix");settings.output=get("output");settings.enabled=get("power")>.5f;
  auto active=getTotalNumInputChannels();
  for(int i=active;i<buffer.getNumChannels();++i)buffer.clear(i,0,buffer.getNumSamples());
  dsp.process(buffer.getArrayOfWritePointers(),active,buffer.getNumSamples(),settings);
 }
 bool hasEditor()const override{return true;}
 juce::AudioProcessorEditor* createEditor()override;
 void getStateInformation(juce::MemoryBlock& out)override{
  if(auto xml=params.copyState().createXml())copyXmlToBinary(*xml,out);
 }
 void setStateInformation(const void* data,int size)override{
  if(auto xml=getXmlFromBinary(data,size);xml&&xml->hasTagName(params.state.getType()))
   params.replaceState(juce::ValueTree::fromXml(*xml));
 }
};
class FinishEditor final : public juce::AudioProcessorEditor {
 using State=juce::AudioProcessorValueTreeState;
 VocalFinish& processor;
 juce::Label title,subtitle;
 juce::ComboBox presets;
 juce::TextButton reset{"Reset"};
 juce::ToggleButton power{"Power"};
 std::array<juce::Slider,9> knobs;
 std::array<juce::Label,9> labels;
 std::vector<std::unique_ptr<State::SliderAttachment>> attaches;
 std::unique_ptr<State::ButtonAttachment> powerAttach;
 void setValue(const char* id,float value){
  if(auto* p=processor.params.getParameter(id)){
   p->beginChangeGesture();
   p->setValueNotifyingHost(p->convertTo0to1(value));
   p->endChangeGesture();
  }
 }
 void apply(int preset){
  for(size_t i=0;i<vf::ids.size();++i)setValue(vf::ids[i],vf::presets[size_t(preset)][i]);
 }
public:
 explicit FinishEditor(VocalFinish& p):AudioProcessorEditor(p),processor(p){
  title.setText("V O C A L   F I N I S H",juce::dontSendNotification);
  title.setFont(juce::Font(25.f,juce::Font::bold));
  subtitle.setText("E D R E N   A U D I O   /   V S T 3   A L P H A",juce::dontSendNotification);
  subtitle.setColour(juce::Label::textColourId,juce::Colour(0xffc4c6c7));
  addAndMakeVisible(title);addAndMakeVisible(subtitle);
  for(int i=0;i<int(vf::presetNames.size());++i)presets.addItem(vf::presetNames[size_t(i)],i+1);
  presets.setTextWhenNothingSelected("Choose a preset");
  presets.onChange=[this]{if(presets.getSelectedId()>0)apply(presets.getSelectedId()-1);};
  reset.onClick=[this]{apply(0);setValue("mix",100);setValue("output",0);setValue("power",1);
   presets.setSelectedId(1,juce::dontSendNotification);};
  addAndMakeVisible(presets);addAndMakeVisible(reset);addAndMakeVisible(power);
  powerAttach=std::make_unique<State::ButtonAttachment>(processor.params,"power",power);
  for(size_t i=0;i<knobs.size();++i){
   const auto macro=i<vf::ids.size();
   const auto id=macro?vf::ids[i]:i==7?"mix":"output";
   const auto name=macro?vf::names[i]:i==7?"Mix":"Output";
   auto& knob=knobs[i];auto& label=labels[i];
   knob.setName(name);knob.setSliderStyle(i<7?juce::Slider::RotaryVerticalDrag:juce::Slider::LinearHorizontal);
   knob.setTextBoxStyle(i<7?juce::Slider::TextBoxBelow:juce::Slider::TextBoxRight,false,54,20);
   knob.setTextValueSuffix(i==8?" dB":" %");
   knob.setColour(juce::Slider::rotarySliderFillColourId,juce::Colour(0xffd8bc86));
   knob.setColour(juce::Slider::trackColourId,juce::Colour(0xffd8bc86));
   knob.setColour(juce::Slider::textBoxOutlineColourId,juce::Colour(0xff55595c));
   label.setText(juce::String(name).toUpperCase(),juce::dontSendNotification);
   label.setJustificationType(i<7?juce::Justification::centred:juce::Justification::centredLeft);
   addAndMakeVisible(knob);addAndMakeVisible(label);
   attaches.push_back(std::make_unique<State::SliderAttachment>(processor.params,id,knob));
  }
  setSize(720,285);
 }
 void paint(juce::Graphics& g)override{
  auto r=getLocalBounds().toFloat();
  g.setGradientFill(juce::ColourGradient(juce::Colour(0xff53575a),0,0,juce::Colour(0xff242729),0,r.getBottom(),false));
  g.fillAll();
  g.setColour(juce::Colour(0xff151719));g.drawRoundedRectangle(r.reduced(4),8,2);
  g.setColour(juce::Colour(0xff777b7d));g.drawHorizontalLine(69,20,r.getRight()-20);
 }
 void resized()override{
  auto r=getLocalBounds().reduced(21);
  auto head=r.removeFromTop(50);
  title.setBounds(head.removeFromTop(27));subtitle.setBounds(head.removeFromTop(18));
  auto actions=r.removeFromTop(39).reduced(2,6);
  presets.setBounds(actions.removeFromLeft(235));actions.removeFromLeft(10);
  reset.setBounds(actions.removeFromLeft(60));power.setBounds(actions.removeFromRight(65));
  auto row=r.removeFromTop(112);const auto w=row.getWidth()/7;
  for(size_t i=0;i<7;++i){auto col=row.removeFromLeft(w).reduced(5,0);
   labels[i].setBounds(col.removeFromTop(24));knobs[i].setBounds(col);}
  auto footer=r.reduced(8,1);
  for(size_t i=7;i<9;++i){auto side=footer.removeFromLeft(footer.getWidth()/int(9-i)).reduced(7,0);
   labels[i].setBounds(side.removeFromLeft(57));knobs[i].setBounds(side);}
 }
};
juce::AudioProcessorEditor* VocalFinish::createEditor(){return new FinishEditor(*this);}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new VocalFinish();}
