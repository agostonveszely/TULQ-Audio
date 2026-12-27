#include "Panel.h"
juce::AudioProcessorEditor *tulq::Processor::createEditor() { return new Panel(*this); }
juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new tulq::Processor(); }
