#include <juce_audio_utils/juce_audio_utils.h>
#include <vst.h>

#include <cmath>
#include <cstring>

juce::AudioProcessor* createGmPluginFilter();

namespace {
constexpr int outputs = 2;
constexpr int maximumEventBytes = 65536;
constexpr int maximumChunkBytes = 512 * 1024;
constexpr int indexedProgramNameOpcode = 0x1d;

// VST 2.4 event packets store their event pointers immediately after this header.
struct EventPacketHeader {
    int32_t count;
    intptr_t reserved;
};

class Adapter final {
public:
    Adapter() : processor(createGmPluginFilter()) {
        effect.magic_number = VST_MAGICNUMBER;
        effect.control = dispatch;
        effect.process = process;
        effect.process_float = process;
        effect.get_parameter = getParameter;
        effect.set_parameter = setParameter;
        effect.num_params = processor->getParameters().size();
        effect.num_programs = processor->getNumPrograms() + 1;
        effect.num_outputs = outputs;
        effect.flags = VST_EFFECT_FLAG_INSTRUMENT | VST_EFFECT_FLAG_SUPPORTS_FLOAT
            | VST_EFFECT_FLAG_CHUNKS | VST_EFFECT_FLAG_EDITOR;
        effect.input_output_ratio = 1.0f;
        effect.unique_id = VST_FOURCC('H', 'r', 'T', 'h');
        effect.version = HARMONIC_THREAD_VST2_VERSION;
        effect.effect_internal = this;
        for (auto* parameter : processor->getParameters())
            if (auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*>(parameter))
                if (identified->paramID == "gmMode") gmParameter = parameter;
        midi.ensureSize(maximumEventBytes);
    }

    vst_effect_t effect {};

private:
    juce::ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<juce::AudioProcessor> processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    juce::AudioProcessorParameter* gmParameter = nullptr;
    juce::MidiBuffer midi;
    juce::MemoryBlock chunk;
    vst_rect_t rect {};
    double sampleRate = 44100;
    int blockSize = 1024;
    int queuedBytes = 0;
    bool active = false;

    static Adapter& from(vst_effect_t* instance) {
        return *static_cast<Adapter*>(instance->effect_internal);
    }

    static intptr_t copyString(void* destination, const juce::String& text, size_t capacity) {
        if (destination == nullptr) return 0;
        text.copyToUTF8(static_cast<char*>(destination), capacity);
        return 1;
    }

    juce::AudioProcessorParameter* parameter(uint32_t index) const {
        const auto& params = processor->getParameters();
        return index < static_cast<uint32_t>(params.size()) ? params[static_cast<int>(index)] : nullptr;
    }

    static float VST_FUNCTION_INTERFACE getParameter(vst_effect_t* instance, uint32_t index) {
        if (auto* p = from(instance).parameter(index)) return p->getValue();
        return 0;
    }

    static void VST_FUNCTION_INTERFACE setParameter(vst_effect_t* instance, uint32_t index, float value) {
        if (auto* p = from(instance).parameter(index); p != nullptr && std::isfinite(value))
            p->setValueNotifyingHost(juce::jlimit(0.f, 1.f, value));
    }

    int currentProgram() const {
        if (gmParameter != nullptr && gmParameter->getValue() >= .5f) return 0;
        return processor->getCurrentProgram() + 1;
    }

    juce::String programName(int index) const {
        return index == 0 ? juce::String("General MIDI") : processor->getProgramName(index - 1);
    }

    bool setProgram(intptr_t index) {
        if (index < 0 || index >= effect.num_programs) return false;
        if (index == 0 && gmParameter != nullptr) gmParameter->setValueNotifyingHost(1.f);
        else if (index > 0) processor->setCurrentProgram(static_cast<int>(index - 1));
        return true;
    }

    void setActive(bool playing) {
        if (active == playing) return;
        active = playing;
        if (active) processor->prepareToPlay(sampleRate, blockSize);
        else {
            processor->releaseResources();
            midi.clear();
            queuedBytes = 0;
        }
    }

    void openEditor() {
        if (editor == nullptr) editor.reset(processor->createEditorAndMakeActive());
        if (editor != nullptr) {
            rect.bottom = static_cast<int16_t>(editor->getHeight());
            rect.right = static_cast<int16_t>(editor->getWidth());
        }
    }

    void enqueue(const void* packet) {
        if (packet == nullptr) return;
        const auto* header = static_cast<const EventPacketHeader*>(packet);
        if (header->count < 0 || header->count > 4096) return;
        const auto* pointers = reinterpret_cast<const vst_event_t* const*>(header + 1);
        for (int i = 0; i < header->count; ++i) {
            const auto* event = pointers[i];
            if (event == nullptr) continue;
            const int offset = std::max(0, event->offset);
            if (event->type == VST_EVENT_TYPE_MIDI && event->size >= 24) {
                const auto& source = reinterpret_cast<const vst_event_midi_t*>(event)->midi;
                const auto status = static_cast<juce::uint8>(source.data[0]);
                if (status >= 0x80 && status < 0xf0) {
                    const int size = juce::MidiMessage::getMessageLengthFromFirstByte(status);
                    if (queuedBytes + size + 8 > maximumEventBytes) continue;
                    midi.addEvent(source.data, size, offset);
                    queuedBytes += size + 8;
                }
            } else if (event->type == VST_EVENT_TYPE_MIDI_SYSEX
                       && event->size >= static_cast<int>(sizeof(vst_event_midi_sysex_t)) - 8) {
                const auto& source = reinterpret_cast<const vst_event_midi_sysex_t*>(event)->sysex;
                if (source.data == nullptr || source.size < 2 || source.size > maximumEventBytes - queuedBytes - 8)
                    continue;
                midi.addEvent(source.data, source.size, offset);
                queuedBytes += source.size + 8;
            }
        }
    }

    static void VST_FUNCTION_INTERFACE process(vst_effect_t* instance, const float* const*, float** channels, int32_t samples) {
        auto& self = from(instance);
        if (samples <= 0 || channels == nullptr || channels[0] == nullptr || channels[1] == nullptr) return;
        juce::AudioBuffer<float> audio(channels, outputs, samples);
        if (self.active) self.processor->processBlock(audio, self.midi);
        else audio.clear();
        self.midi.clear();
        self.queuedBytes = 0;
    }

    static intptr_t VST_FUNCTION_INTERFACE dispatch(vst_effect_t* instance, int32_t operation, int32_t index,
                                                   intptr_t value, void* data, float number) {
        auto& self = from(instance);
        switch (operation) {
            case VST_EFFECT_OPCODE_INITIALIZE: return 1;
            case VST_EFFECT_OPCODE_DESTROY: self.setActive(false); delete &self; return 1;
            case VST_EFFECT_OPCODE_SET_SAMPLE_RATE:
                if (std::isfinite(number) && number >= 8000 && number <= 768000) self.sampleRate = number;
                return 1;
            case VST_EFFECT_OPCODE_SET_BLOCK_SIZE:
                if (value > 0 && value <= 1048576) self.blockSize = static_cast<int>(value);
                return 1;
            case VST_EFFECT_OPCODE_SUSPEND_RESUME: self.setActive(value != 0); return 1;
            case VST_EFFECT_OPCODE_PROCESS_BEGIN: self.setActive(true); return 1;
            case VST_EFFECT_OPCODE_PROCESS_END: self.setActive(false); return 1;
            case VST_EFFECT_OPCODE_EVENT: self.enqueue(data); return 1;
            case VST_EFFECT_OPCODE_CATEGORY: return VST_EFFECT_CATEGORY_INSTRUMENT;
            case VST_EFFECT_OPCODE_VST_VERSION: return 2400;
            case VST_EFFECT_OPCODE_VENDOR_VERSION: return instance->version;
            case VST_EFFECT_OPCODE_TAIL_SAMPLES: return static_cast<intptr_t>(self.sampleRate * self.processor->getTailLengthSeconds());
            case VST_EFFECT_OPCODE_NAME: return copyString(data, "Harmonic Thread", VST_BUFFER_SIZE_EFFECT_NAME);
            case VST_EFFECT_OPCODE_PRODUCT_NAME: return copyString(data, "Harmonic Thread", VST_BUFFER_SIZE_PRODUCT_NAME);
            case VST_EFFECT_OPCODE_VENDOR_NAME: return copyString(data, "OnjMusic", VST_BUFFER_SIZE_VENDOR_NAME);
            case VST_EFFECT_OPCODE_PROGRAM_SET: return self.setProgram(value);
            case VST_EFFECT_OPCODE_PROGRAM_GET: return self.currentProgram();
            case VST_EFFECT_OPCODE_PROGRAM_GET_NAME:
                return copyString(data, self.programName(self.currentProgram()), VST_BUFFER_SIZE_PROGRAM_NAME);
            case indexedProgramNameOpcode:
                if (index < 0 || index >= instance->num_programs) return 0;
                return copyString(data, self.programName(index), VST_BUFFER_SIZE_PROGRAM_NAME);
            case VST_EFFECT_OPCODE_PARAM_GET_NAME:
            case VST_EFFECT_OPCODE_PARAM_GET_LABEL:
            case VST_EFFECT_OPCODE_PARAM_GET_VALUE:
            case VST_EFFECT_OPCODE_PARAM_IS_AUTOMATABLE:
                if (auto* p = self.parameter(static_cast<uint32_t>(index))) {
                    if (operation == VST_EFFECT_OPCODE_PARAM_GET_NAME)
                        return copyString(data, p->getName(VST_BUFFER_SIZE_PARAM_NAME - 1), VST_BUFFER_SIZE_PARAM_NAME);
                    if (operation == VST_EFFECT_OPCODE_PARAM_GET_LABEL)
                        return copyString(data, p->getLabel(), VST_BUFFER_SIZE_PARAM_LABEL);
                    if (operation == VST_EFFECT_OPCODE_PARAM_GET_VALUE)
                        return copyString(data, p->getText(p->getValue(), VST_BUFFER_SIZE_PARAM_VALUE - 1), VST_BUFFER_SIZE_PARAM_VALUE);
                    return p->isAutomatable();
                }
                return 0;
            case VST_EFFECT_OPCODE_GET_CHUNK_DATA:
                if (data == nullptr) return 0;
                self.processor->getStateInformation(self.chunk);
                *static_cast<void**>(data) = self.chunk.getData();
                return static_cast<intptr_t>(self.chunk.getSize());
            case VST_EFFECT_OPCODE_SET_CHUNK_DATA:
                if (data == nullptr || value <= 0 || value > maximumChunkBytes) return 0;
                self.processor->setStateInformation(data, static_cast<int>(value));
                return 1;
            case VST_EFFECT_OPCODE_EDITOR_GET_RECT:
                if (data == nullptr) return 0;
                self.openEditor();
                if (self.editor == nullptr) return 0;
                *static_cast<vst_rect_t**>(data) = &self.rect;
                return 1;
            case VST_EFFECT_OPCODE_EDITOR_OPEN:
                if (data == nullptr) return 0;
                self.openEditor();
                if (self.editor == nullptr) return 0;
                self.editor->addToDesktop(0, data);
                self.editor->setVisible(true);
                return 1;
            case VST_EFFECT_OPCODE_EDITOR_CLOSE: self.editor.reset(); return 1;
            case VST_EFFECT_OPCODE_SUPPORTS:
                if (data == nullptr) return 0;
                for (auto* name : {"receiveVstEvents", "receiveVstMidiEvent", "receiveVstMidiEvents"})
                    if (std::strcmp(name, static_cast<const char*>(data)) == 0) return 1;
                return 0;
            default: return 0;
        }
    }
};
}

extern "C" __declspec(dllexport) vst_effect_t* VST_FUNCTION_INTERFACE VSTPluginMain(vst_host_callback_t callback) {
    if (callback == nullptr || callback(nullptr, VST_HOST_OPCODE_VST_VERSION, 0, 0, nullptr, 0) == 0) return nullptr;
    try {
        return &(new Adapter())->effect;
    } catch (...) {
        return nullptr;
    }
}
