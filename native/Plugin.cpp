#include <JuceHeader.h>
#include <atomic>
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
  add("resonance","Tame Harshness",0,100,0);
  result.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"power",1},"Power",true));
  return result;
 }
 vf::DSP dsp;
public:
 std::atomic<float> peakTameDb{0};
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
  settings.resonance=get("resonance");
  auto active=getTotalNumInputChannels();
  for(int i=active;i<buffer.getNumChannels();++i)buffer.clear(i,0,buffer.getNumSamples());
  dsp.process(buffer.getArrayOfWritePointers(),active,buffer.getNumSamples(),settings);
  peakTameDb.store(dsp.peakResonanceReductionDb(),std::memory_order_relaxed);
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
class SlateLook final : public juce::LookAndFeel_V4 {
public:
 static constexpr juce::uint32 background=0xff101115, panel=0xff191b22, border=0xff282b36;
 static constexpr juce::uint32 light=0xfff1f0f8, muted=0xffa6a8ba, violet=0xffaba0eb;
 SlateLook(){
  auto scheme=getCurrentColourScheme();
  scheme.setUIColour(ColourScheme::UIColour::windowBackground,juce::Colour(background));
  scheme.setUIColour(ColourScheme::UIColour::widgetBackground,juce::Colour(panel));
  scheme.setUIColour(ColourScheme::UIColour::defaultText,juce::Colour(light));
  scheme.setUIColour(ColourScheme::UIColour::highlightedFill,juce::Colour(violet));
  setColourScheme(scheme);
  setColour(juce::ComboBox::backgroundColourId,juce::Colour(panel));
  setColour(juce::ComboBox::outlineColourId,juce::Colour(border));
  setColour(juce::ComboBox::textColourId,juce::Colour(light));
  setColour(juce::TextButton::buttonColourId,juce::Colour(panel));
  setColour(juce::TextButton::textColourOffId,juce::Colour(muted));
  setColour(juce::ToggleButton::textColourId,juce::Colour(muted));
  setColour(juce::ToggleButton::tickColourId,juce::Colour(violet));
 }
 void drawRotarySlider(juce::Graphics& g,int x,int y,int w,int h,float value,
                       float start,float end,juce::Slider& slider)override{
  const float radius=juce::jmin(35.f,float(w)/2.f-7.f,float(h)/2.f-6.f);
  if(radius<=0) return;
  const auto centre=juce::Point<float>(float(x)+float(w)/2.f,float(y)+float(h)/2.f);
  const auto angle=start+value*(end-start);
  auto arc=[&](float a,float b,juce::Colour shade,float width){
   if(b-a<.001f) return;
   juce::Path p; p.addCentredArc(centre.x,centre.y,radius,radius,0,a,b,true);
   g.setColour(shade);g.strokePath(p,juce::PathStrokeType(width,juce::PathStrokeType::curved,
                                                        juce::PathStrokeType::rounded));
  };
  const auto body=juce::Rectangle<float>(0,0,2*(radius-7.f),2*(radius-7.f)).withCentre(centre);
  g.setColour(juce::Colour(0xff20222b));g.fillEllipse(body);
  g.setColour(juce::Colour(border));g.drawEllipse(body,1.f);
  arc(start,end,juce::Colour(0xff353847),2.4f);
  arc(start,angle,juce::Colour(violet),slider.isMouseOverOrDragging()?3.5f:2.8f);
  const auto tip=juce::Point<float>(centre.x+std::sin(angle)*(radius-13.f),
                                  centre.y-std::cos(angle)*(radius-13.f));
  g.setColour(juce::Colour(light));g.fillEllipse(juce::Rectangle<float>(4.f,4.f).withCentre(tip));
 }
};
// Shows the strongest linked band's instantaneous attenuation, not vocal output level.
class ReductionMeter final : public juce::Component, public juce::SettableTooltipClient {
 float peak=0.f;
 bool enabled=false;
public:
 ReductionMeter(){
  setTitle("Tame Harshness reduction");
  setDescription("Strongest adaptive band cut in decibels, linked across stereo");
  setTooltip("Shows the strongest current cut in one frequency band, not a volume drop across the full vocal.");
 }
 void update(float db,bool isEnabled){
  const auto next=isEnabled?juce::jlimit(0.f,7.f,std::isfinite(db)?db:0.f):0.f;
  if(std::abs(next-peak)<.035f&&isEnabled==enabled) return;
  peak=next;enabled=isEnabled;repaint();
 }
 void paint(juce::Graphics& g)override{
  auto bounds=getLocalBounds().reduced(1,1);
  const auto active=enabled&&peak>=.1f;
  auto textBounds=bounds.removeFromLeft(juce::jmin(102,bounds.getWidth()/2));
  const auto label=active?juce::String("-")+juce::String(peak,1)+" dB cut":enabled?"Listening":"Reduction off";
  g.setFont(juce::Font(juce::FontOptions(10.f)));
  g.setColour(juce::Colour(active?SlateLook::violet:SlateLook::muted));
  g.drawFittedText(label,textBounds,juce::Justification::centredLeft,1);
  auto rail=bounds.toFloat().reduced(4.f,1.f);
  rail=rail.withSizeKeepingCentre(rail.getWidth(),4.f);
  g.setColour(juce::Colour(0xff343747));
  g.fillRoundedRectangle(rail,2.f);
  if(active){
   g.setColour(juce::Colour(SlateLook::violet));
   g.fillRoundedRectangle(rail.withLeft(rail.getRight()-rail.getWidth()*peak/7.f),2.f);
  }
 }
};
class FinishEditor final : public juce::AudioProcessorEditor, private juce::Timer {
 using State=juce::AudioProcessorValueTreeState;
 VocalFinish& processor;
 SlateLook theme;
 juce::Label brand,title,subtitle,badge;
 ReductionMeter reduction;
 juce::TooltipWindow tooltips{this,700};
 juce::ComboBox presets;
 juce::TextButton reset{"Reset"};
 juce::ToggleButton power{"Power"};
 std::array<juce::Slider,10> knobs;
 std::array<juce::Label,10> labels;
 std::vector<std::unique_ptr<State::SliderAttachment>> attaches;
 std::unique_ptr<State::ButtonAttachment> powerAttach;
 juce::Rectangle<int> macroPanel, footerPanel;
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
 void text(juce::Label& label,const char* value,float size,juce::uint32 colour,bool heavy=false){
  label.setText(value,juce::dontSendNotification);
  label.setColour(juce::Label::textColourId,juce::Colour(colour));
  label.setFont(juce::Font(juce::FontOptions(size,heavy?juce::Font::bold:juce::Font::plain)));
  addAndMakeVisible(label);
 }
public:
 explicit FinishEditor(VocalFinish& p):AudioProcessorEditor(p),processor(p){
  setLookAndFeel(&theme);
  text(brand,"EDREN AUDIO",11.f,SlateLook::violet,true);
  text(title,"Vocal Finish",35.f,SlateLook::light,true);
  text(subtitle,"Vocal shaping",12.f,SlateLook::muted);
  text(badge,"VST3  /  ALPHA",10.f,SlateLook::violet,true);
  addAndMakeVisible(reduction);
  badge.setJustificationType(juce::Justification::centred);
  for(int i=0;i<int(vf::presetNames.size());++i)presets.addItem(vf::presetNames[size_t(i)],i+1);
  presets.setTextWhenNothingSelected("Choose a preset");
  presets.onChange=[this]{if(presets.getSelectedId()>0)apply(presets.getSelectedId()-1);};
  reset.onClick=[this]{apply(0);setValue("mix",100);setValue("output",0);setValue("resonance",0);setValue("power",1);
   presets.setSelectedId(1,juce::dontSendNotification);};
  addAndMakeVisible(presets);addAndMakeVisible(reset);addAndMakeVisible(power);
  powerAttach=std::make_unique<State::ButtonAttachment>(processor.params,"power",power);
  for(size_t i=0;i<knobs.size();++i){
   const auto macro=i<vf::ids.size();
   const auto id=macro?vf::ids[i]:i==7?"mix":i==8?"output":"resonance";
   const auto name=macro?vf::names[i]:i==7?"Mix":i==8?"Output":"Tame Harshness";
   auto& knob=knobs[i];auto& label=labels[i];
   knob.setName(name);knob.setSliderStyle(macro?juce::Slider::RotaryVerticalDrag:juce::Slider::LinearHorizontal);
   knob.setTextBoxStyle(macro?juce::Slider::TextBoxBelow:juce::Slider::TextBoxRight,false,56,21);
   knob.setTextValueSuffix(i==8?" dB":" %");
   if(i==9)knob.setTooltip("Softens sharp ringing when it sticks out. Leave at 0% to turn it off.");
   knob.setColour(juce::Slider::trackColourId,juce::Colour(SlateLook::violet));
   knob.setColour(juce::Slider::thumbColourId,juce::Colour(SlateLook::light));
   knob.setColour(juce::Slider::backgroundColourId,juce::Colour(0xff353847));
   knob.setColour(juce::Slider::textBoxTextColourId,juce::Colour(SlateLook::light));
   knob.setColour(juce::Slider::textBoxBackgroundColourId,juce::Colour(SlateLook::panel));
   knob.setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);
   text(label,name,12.f,SlateLook::muted,true);
   label.setJustificationType(macro?juce::Justification::centred:juce::Justification::centredLeft);
   addAndMakeVisible(knob);
   attaches.push_back(std::make_unique<State::SliderAttachment>(processor.params,id,knob));
  }
  setResizable(true,true);
  setResizeLimits(580,310,1040,480);
  setSize(748,336);
  startTimerHz(24);
  timerCallback();
 }
 ~FinishEditor()override{stopTimer();setLookAndFeel(nullptr);}
 void timerCallback()override{
  const auto cut=processor.peakTameDb.load(std::memory_order_relaxed);
  auto value=[this](const char* id){return processor.params.getRawParameterValue(id)->load(std::memory_order_relaxed);};
  reduction.update(cut,value("power")>.5f&&value("resonance")>0.f&&value("mix")>0.f);
 }
 void paint(juce::Graphics& g)override{
  g.fillAll(juce::Colour(SlateLook::background));
  auto card=[&](juce::Rectangle<int> bounds){
   g.setColour(juce::Colour(SlateLook::panel));g.fillRoundedRectangle(bounds.toFloat(),11.f);
   g.setColour(juce::Colour(SlateLook::border));g.drawRoundedRectangle(bounds.toFloat().reduced(.5f),11.f,1.f);
  };
  card(macroPanel);card(footerPanel);card(badge.getBounds());
  g.setColour(juce::Colour(SlateLook::border));
  g.drawVerticalLine(footerPanel.getCentreX(),float(footerPanel.getY()+10),float(footerPanel.getBottom()-10));
 }
 void resized()override{
  auto r=getLocalBounds().reduced(20,14);
  auto head=r.removeFromTop(88);
  auto sideHead=head.removeFromRight(120);
  badge.setBounds(sideHead.removeFromTop(24).removeFromRight(100));

  brand.setBounds(head.removeFromTop(20));title.setBounds(head.removeFromTop(38));
  subtitle.setBounds(head.removeFromTop(19));
  auto actions=r.removeFromTop(34).reduced(0,3);
  presets.setBounds(actions.removeFromLeft(211));actions.removeFromLeft(8);
  reset.setBounds(actions.removeFromLeft(65));power.setBounds(actions.removeFromRight(68));
  auto tame=actions.reduced(8,1);
  const auto tameLeft=tame.getX(),tameRight=tame.getRight();
  labels[9].setBounds(tame.removeFromLeft(103));knobs[9].setBounds(tame);
  auto meter=r.removeFromTop(19);
  reduction.setBounds(tameLeft,meter.getY(),tameRight-tameLeft,meter.getHeight());
  r.removeFromTop(6);
  footerPanel=r.removeFromBottom(47);
  r.removeFromBottom(10);
  macroPanel=r;
  auto row=macroPanel.reduced(7,8);
  for(size_t i=0;i<7;++i){
   auto col=row.removeFromLeft(row.getWidth()/int(7-i));
   labels[i].setBounds(col.removeFromTop(22));
   knobs[i].setBounds(col.reduced(4,1));
  }
  auto footer=footerPanel.reduced(13,5);
  for(size_t i=7;i<9;++i){
   auto side=footer.removeFromLeft(footer.getWidth()/int(9-i)).reduced(9,0);
   labels[i].setBounds(side.removeFromLeft(48));knobs[i].setBounds(side);
  }
 }
};
juce::AudioProcessorEditor* VocalFinish::createEditor(){return new FinishEditor(*this);}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new VocalFinish();}
