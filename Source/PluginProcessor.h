#pragma once
#include "FactoryPresets.h"
#include "VortexEngine.h"
#include <juce_audio_processors/juce_audio_processors.h>

class VortexProcessor : public juce::AudioProcessor
{
public:
    VortexProcessor();
    ~VortexProcessor() override = default;

    // ---- AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "VORTEX"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- Nombres de parametros
    static juce::String slotId (int slot, const juce::String& what) { return "s" + juce::String (slot + 1) + "_" + what; }
    static juce::String paramId (int slot, int p) { return slotId (slot, "p" + juce::String (p + 1)); }

    // ---- Cadena (solo hilo de mensajes)
    std::vector<int> getOrder() const;
    void setOrder (const std::vector<int>& order);
    int slotType (int slot) const;
    int addModule (int type);          // devuelve el slot o -1 si no hay sitio
    int duplicateModule (int slot);
    void removeModule (int slot);
    void moveModule (int fromPos, int toPos);
    void setBypass (int slot, bool bypass);
    bool isBypassed (int slot) const;
    uint32_t structureHash() const;    // cambia cuando cambia el orden o el tipo de algun modulo

    // ---- Presets
    juce::String currentPresetName { "Init" };
    void loadFactoryPreset (int index);
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::File& file);
    static juce::File userPresetDir();
    juce::Array<juce::File> listUserPresets() const;
    void randomize();

    juce::AudioProcessorValueTreeState apvts;
    vortex::Engine engine;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void setParamReal (const juce::String& id, float realValue);
    void applyPresetData (const vortex::FactoryPreset& fp);
    void sanitizeOrder (std::vector<int>& order) const;
    void restoreOrderFromState();

    struct SlotAtoms
    {
        std::atomic<float>* type = nullptr;
        std::atomic<float>* bypass = nullptr;
        std::atomic<float>* mix = nullptr;
        std::atomic<float>* p[vortex::kParamsPerModule] = {};
    };
    std::array<SlotAtoms, vortex::kMaxSlots> atoms;
    std::atomic<float> *inputAtom = nullptr, *outputAtom = nullptr, *dryWetAtom = nullptr,
                       *qualityAtom = nullptr, *syncAtom = nullptr;

    // orden de la cadena empaquetado: 4 bits por posicion (bits 0..31) y cantidad en bits 32..35
    std::atomic<uint64_t> packedOrder { 0 };
    std::array<float, vortex::kChunk> monoScratch {};
    juce::Random rnd;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VortexProcessor)
};
