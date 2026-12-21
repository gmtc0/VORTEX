#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace vortex;

namespace
{
uint64_t packOrder (const std::vector<int>& o)
{
    const int n = (int) std::min<size_t> ((size_t) kMaxSlots, o.size());
    uint64_t v = 0;
    for (int i = 0; i < n; ++i) v |= (uint64_t) (o[(size_t) i] & 15) << (4 * i);
    v |= (uint64_t) n << 32;
    return v;
}

std::vector<int> unpackOrder (uint64_t v)
{
    const int n = (int) ((v >> 32) & 15);
    std::vector<int> o;
    for (int i = 0; i < std::min (n, kMaxSlots); ++i) o.push_back ((int) ((v >> (4 * i)) & 15));
    return o;
}
} // namespace

// ============================================================================ parametros
juce::AudioProcessorValueTreeState::ParameterLayout VortexProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "input", 1 }, "Input",
                                                       NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
                                                       AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output",
                                                       NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                                                       AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "drywet", 1 }, "Dry/Wet",
                                                       NormalisableRange<float> (0.0f, 1.0f, 0.001f), 1.0f));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "quality", 1 }, "Quality",
                                                        StringArray { "Eco", "Normal", "High" }, 1));
    StringArray syncs;
    for (int i = 0; i < kNumSyncModes; ++i) syncs.add (syncName (i));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "sync", 1 }, "Sync", syncs, 3));

    for (int s = 0; s < kMaxSlots; ++s)
    {
        const String n = "Slot " + String (s + 1) + " ";
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { slotId (s, "type"), 1 }, n + "Type",
                                                            StringArray { "Empty", "Grain", "Portal", "Morph", "Fracture" }, 0,
                                                            AudioParameterChoiceAttributes().withAutomatable (false)));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { slotId (s, "bypass"), 1 }, n + "Bypass", false));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { slotId (s, "mix"), 1 }, n + "Mix",
                                                           NormalisableRange<float> (0.0f, 1.0f, 0.001f), 1.0f));
        for (int p = 0; p < kParamsPerModule; ++p)
            layout.add (std::make_unique<AudioParameterFloat> (ParameterID { paramId (s, p), 1 },
                                                               n + "Param " + String (p + 1),
                                                               NormalisableRange<float> (0.0f, 1.0f, 0.0001f), 0.5f));
    }
    return layout;
}

VortexProcessor::VortexProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VORTEX", createLayout())
{
    inputAtom = apvts.getRawParameterValue ("input");
    outputAtom = apvts.getRawParameterValue ("output");
    dryWetAtom = apvts.getRawParameterValue ("drywet");
    qualityAtom = apvts.getRawParameterValue ("quality");
    syncAtom = apvts.getRawParameterValue ("sync");
    for (int s = 0; s < kMaxSlots; ++s)
    {
        atoms[(size_t) s].type = apvts.getRawParameterValue (slotId (s, "type"));
        atoms[(size_t) s].bypass = apvts.getRawParameterValue (slotId (s, "bypass"));
        atoms[(size_t) s].mix = apvts.getRawParameterValue (slotId (s, "mix"));
        for (int p = 0; p < kParamsPerModule; ++p)
            atoms[(size_t) s].p[p] = apvts.getRawParameterValue (paramId (s, p));
    }
    rnd.setSeedRandomly();
    loadFactoryPreset (1); // "Astral Collapse": muestra la cadena desde el primer momento
}

bool VortexProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto& out = l.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono())
           && out == l.getMainInputChannelSet();
}

void VortexProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
}

// ============================================================================ audio
void VortexProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);
    if (buffer.getNumChannels() < 1 || n < 1) return;

    // --- fotografia de los parametros para este bloque
    ChainConfig cfg;
    const auto order = unpackOrder (packedOrder.load (std::memory_order_acquire));
    cfg.count = (int) order.size();
    for (int k = 0; k < cfg.count; ++k) cfg.order[k] = order[(size_t) k];
    for (int s = 0; s < kMaxSlots; ++s)
    {
        const auto& a = atoms[(size_t) s];
        auto& sp = cfg.slots[s];
        sp.type = (int) a.type->load();
        sp.bypass = a.bypass->load() > 0.5f;
        sp.mix = a.mix->load();
        for (int p = 0; p < kParamsPerModule; ++p) sp.p[p] = a.p[p]->load();
    }
    GlobalParams gp;
    gp.inputDb = inputAtom->load();
    gp.outputDb = outputAtom->load();
    gp.dryWet = dryWetAtom->load();
    gp.quality = (int) qualityAtom->load();
    gp.sync = (int) syncAtom->load();

    Transport tp;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) tp.bpm = *bpm;
            if (auto ppq = pos->getPpqPosition()) { tp.ppq = *ppq; tp.ppqValid = true; }
            tp.playing = pos->getIsPlaying();
        }

    float* L = buffer.getWritePointer (0);
    if (buffer.getNumChannels() >= 2)
    {
        engine.process (L, buffer.getWritePointer (1), n, cfg, gp, tp);
    }
    else // mono: se procesa como estereo y se devuelve la suma
    {
        int done = 0;
        while (done < n)
        {
            const int c = std::min (kChunk, n - done);
            std::copy (L + done, L + done + c, monoScratch.begin());
            engine.process (L + done, monoScratch.data(), c, cfg, gp, tp);
            for (int i = 0; i < c; ++i) L[done + i] = 0.5f * (L[done + i] + monoScratch[(size_t) i]);
            if (tp.playing && tp.ppqValid) tp.ppq += (double) c / getSampleRate() * tp.bpm / 60.0;
            done += c;
        }
    }
}

// ============================================================================ cadena
std::vector<int> VortexProcessor::getOrder() const { return unpackOrder (packedOrder.load()); }

void VortexProcessor::setOrder (const std::vector<int>& order)
{
    packedOrder.store (packOrder (order), std::memory_order_release);
}

int VortexProcessor::slotType (int slot) const
{
    return (slot >= 0 && slot < kMaxSlots) ? (int) atoms[(size_t) slot].type->load() : (int) Empty;
}

bool VortexProcessor::isBypassed (int slot) const
{
    return slot >= 0 && slot < kMaxSlots && atoms[(size_t) slot].bypass->load() > 0.5f;
}

void VortexProcessor::setParamReal (const juce::String& id, float v)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (v));
}

void VortexProcessor::setBypass (int slot, bool b) { setParamReal (slotId (slot, "bypass"), b ? 1.0f : 0.0f); }

uint32_t VortexProcessor::structureHash() const
{
    uint64_t h = packedOrder.load();
    for (int s = 0; s < kMaxSlots; ++s) h = h * 1315423911u + (uint64_t) slotType (s) + 1u;
    return (uint32_t) (h ^ (h >> 32));
}

int VortexProcessor::addModule (int type)
{
    auto order = getOrder();
    if ((int) order.size() >= kMaxSlots) return -1;
    int free = -1;
    for (int s = 0; s < kMaxSlots && free < 0; ++s)
        if (std::find (order.begin(), order.end(), s) == order.end()) free = s;
    if (free < 0) return -1;

    float d[kParamsPerModule];
    defaultParams (type, d);
    setParamReal (slotId (free, "type"), (float) type);
    setParamReal (slotId (free, "bypass"), 0.0f);
    setParamReal (slotId (free, "mix"), 1.0f);
    for (int p = 0; p < kParamsPerModule; ++p) setParamReal (paramId (free, p), d[p]);
    order.push_back (free);
    setOrder (order);
    return free;
}

int VortexProcessor::duplicateModule (int slot)
{
    auto order = getOrder();
    const auto it = std::find (order.begin(), order.end(), slot);
    if (it == order.end() || (int) order.size() >= kMaxSlots) return -1;
    int free = -1;
    for (int s = 0; s < kMaxSlots && free < 0; ++s)
        if (std::find (order.begin(), order.end(), s) == order.end()) free = s;
    if (free < 0) return -1;

    const auto& a = atoms[(size_t) slot];
    setParamReal (slotId (free, "type"), a.type->load());
    setParamReal (slotId (free, "bypass"), a.bypass->load());
    setParamReal (slotId (free, "mix"), a.mix->load());
    for (int p = 0; p < kParamsPerModule; ++p) setParamReal (paramId (free, p), a.p[p]->load());
    order.insert (it + 1, free);
    setOrder (order);
    return free;
}

void VortexProcessor::removeModule (int slot)
{
    auto order = getOrder();
    order.erase (std::remove (order.begin(), order.end(), slot), order.end());
    setOrder (order);
    setParamReal (slotId (slot, "type"), (float) Empty);
}

void VortexProcessor::moveModule (int fromPos, int toPos)
{
    auto order = getOrder();
    if (fromPos < 0 || fromPos >= (int) order.size()) return;
    toPos = juce::jlimit (0, (int) order.size() - 1, toPos);
    if (fromPos == toPos) return;
    const int v = order[(size_t) fromPos];
    order.erase (order.begin() + fromPos);
    order.insert (order.begin() + toPos, v);
    setOrder (order);
}

void VortexProcessor::sanitizeOrder (std::vector<int>& order) const
{
    std::vector<int> clean;
    for (int s : order)
        if (s >= 0 && s < kMaxSlots && slotType (s) != Empty && std::find (clean.begin(), clean.end(), s) == clean.end())
            clean.push_back (s);
    for (int s = 0; s < kMaxSlots; ++s)
        if (slotType (s) != Empty && std::find (clean.begin(), clean.end(), s) == clean.end())
            clean.push_back (s);
    order = clean;
}

void VortexProcessor::restoreOrderFromState()
{
    std::vector<int> order;
    const auto str = apvts.state.getProperty ("order").toString();
    for (auto& t : juce::StringArray::fromTokens (str, ",", ""))
        if (t.isNotEmpty()) order.push_back (t.getIntValue());
    sanitizeOrder (order);
    setOrder (order);
    const auto nm = apvts.state.getProperty ("presetName").toString();
    if (nm.isNotEmpty()) currentPresetName = nm;
}

// ============================================================================ estado
void VortexProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    juce::StringArray o;
    for (int s : getOrder()) o.add (juce::String (s));
    state.setProperty ("order", o.joinIntoString (","), nullptr);
    state.setProperty ("presetName", currentPresetName, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void VortexProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            restoreOrderFromState();
        }
}

// ============================================================================ presets
void VortexProcessor::applyPresetData (const FactoryPreset& fp)
{
    for (int s = 0; s < kMaxSlots; ++s)
    {
        if (s < fp.count)
        {
            const auto& ps = fp.slots[s];
            setParamReal (slotId (s, "type"), (float) ps.type);
            setParamReal (slotId (s, "bypass"), 0.0f);
            setParamReal (slotId (s, "mix"), ps.mix);
            for (int p = 0; p < kParamsPerModule; ++p) setParamReal (paramId (s, p), ps.p[p]);
        }
        else
            setParamReal (slotId (s, "type"), (float) Empty);
    }
    std::vector<int> order;
    for (int s = 0; s < fp.count; ++s) order.push_back (s);
    setOrder (order);
    setParamReal ("drywet", fp.dryWet);
    setParamReal ("sync", (float) fp.sync);
}

void VortexProcessor::loadFactoryPreset (int index)
{
    const auto& all = factoryPresets();
    if (index < 0 || index >= (int) all.size()) return;
    applyPresetData (all[(size_t) index]);
    currentPresetName = all[(size_t) index].name;
}

juce::File VortexProcessor::userPresetDir()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("VORTEX Audio").getChildFile ("VORTEX").getChildFile ("Presets");
}

juce::Array<juce::File> VortexProcessor::listUserPresets() const
{
    juce::Array<juce::File> files;
    userPresetDir().findChildFiles (files, juce::File::findFiles, false, "*.vortex");
    files.sort();
    return files;
}

bool VortexProcessor::saveUserPreset (const juce::String& name)
{
    const auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    auto dir = userPresetDir();
    if (! dir.createDirectory().wasOk()) return false;

    auto state = apvts.copyState();
    juce::StringArray o;
    for (int s : getOrder()) o.add (juce::String (s));
    state.setProperty ("order", o.joinIntoString (","), nullptr);
    state.setProperty ("presetName", clean, nullptr);
    if (auto xml = state.createXml())
        if (xml->writeTo (dir.getChildFile (clean + ".vortex")))
        {
            currentPresetName = clean;
            return true;
        }
    return false;
}

bool VortexProcessor::loadUserPreset (const juce::File& file)
{
    if (auto xml = juce::XmlDocument::parse (file))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            restoreOrderFromState();
            currentPresetName = file.getFileNameWithoutExtension();
            return true;
        }
    return false;
}

// Smart Randomize: cadenas de 2 a 4 modulos con valores dentro de rangos "musicales".
void VortexProcessor::randomize()
{
    const int count = 2 + rnd.nextInt (3);
    std::vector<int> order;
    for (int s = 0; s < kMaxSlots; ++s)
    {
        if (s >= count) { setParamReal (slotId (s, "type"), (float) Empty); continue; }
        const int type = 1 + rnd.nextInt (4);
        setParamReal (slotId (s, "type"), (float) type);
        setParamReal (slotId (s, "bypass"), 0.0f);
        setParamReal (slotId (s, "mix"), 0.75f + 0.25f * rnd.nextFloat());
        for (int p = 0; p < kParamsPerModule; ++p)
        {
            float v = 0.12f + 0.76f * rnd.nextFloat();
            if (type == Fracture && p == 0) v = 0.45f + 0.5f * rnd.nextFloat();
            if (type == Morph && p == 0) v = 0.3f + 0.7f * rnd.nextFloat();
            setParamReal (paramId (s, p), v);
        }
        order.push_back (s);
    }
    setOrder (order);
    currentPresetName = "Random";
}

juce::AudioProcessorEditor* VortexProcessor::createEditor() { return new VortexEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VortexProcessor(); }
