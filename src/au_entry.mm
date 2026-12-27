// Native AUv2 adapter. The shared Plugin remains the DSP/state implementation;
// this file only translates Audio Unit calls to the existing host doorway.
#include "plugin.h"
#include <AudioToolbox/AudioToolbox.h>
#include <AudioUnit/AudioUnit.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreMIDI/CoreMIDI.h>
#include <cmath>
#include <memory>
#include <new>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stddef.h>
#include <pthread.h>
#if defined(HEIST_AU_DIAGNOSTICS)
#import <Foundation/Foundation.h>
#endif

#if defined(HEIST_AU_DIAGNOSTICS)
#define DIAG_INC(field) __atomic_add_fetch(&(field), 1, __ATOMIC_RELAXED)
#define DIAG_SET(field, value) __atomic_store_n(&(field), (value), __ATOMIC_RELAXED)
#define DIAG_GET(field) __atomic_load_n(&(field), __ATOMIC_RELAXED)
#endif

#if defined(HEIST_AU_DIAGNOSTIC_LOG) || defined(HEIST_AU_ALWAYS_LOG)
static void AuDiag(const char* fmt, ...) {
  FILE* f = fopen("/tmp/heist-auv2.log", "a");
  if (!f) return;
  va_list ap; va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap);
  fputc('\n', f); fclose(f);
}
#define AU_DIAG(...) AuDiag(__VA_ARGS__)
#else
#define AU_DIAG(...) do {} while (0)
#endif

static constexpr UInt32 kAUOutputs = 32; // Master and 31 stereo sub-outputs.
static constexpr UInt32 kMaxFrames = 16384;
// A tagged layout has no trailing AudioChannelDescription records.
static constexpr UInt32 kTaggedLayoutSize = offsetof(AudioChannelLayout, mChannelDescriptions);
static constexpr SInt32 kAUTypeCode = (SInt32)0x61756d75;          // 'aumu'
static constexpr SInt32 kAUManufacturerCode = (SInt32)0x4b314844; // 'K1HD'
#ifndef HEIST_AU_SUBTYPE_CODE
#define HEIST_AU_SUBTYPE_CODE 0x48656973
#endif
static constexpr SInt32 kAUSubtypeCode = (SInt32)HEIST_AU_SUBTYPE_CODE;
struct AuState : HostIf {
#if defined(HEIST_AU_DIAGNOSTICS)
  uint64_t opens = 1, initializations = 0, uninitializations = 0, renders = 0;
  uint64_t processed = 0, audible = 0, midiEvents = 0, sidechainErrors = 0;
  uint64_t gateSilences = 0, busyErrors = 0, renderErrors = 0, stateLoads = 0;
  uint64_t formatRequests = 0, formatRejections = 0, formatFlags = 0;
  uint64_t formatChannels = 0, formatBits = 0, formatScope = 0;
  uint64_t rateMilliHz = 44100000, lastFrames = 0, lastTransport = 0;
  int lastSidechainError = 0, lastRenderError = 0, lastInputPresent = 0, sidechainConnected = 0;
  int callbackMask = 0, lastInternalPlay = 0, lastRunning = 0;
#endif
  Plugin* p = nullptr;
  AudioUnit instance = nullptr;
  void* editorOwner = nullptr;
  void (*resizeEditor)(void*, int, int) = nullptr;
  double rate = 44100;
  bool running = false;
  int renderBusy = 0;
  int cacheInvalid = 0;
  struct MidiSlot { int ready = 0; UInt32 at = 0; UInt8 status = 0, d1 = 0, d2 = 0; };
  static constexpr unsigned midiCapacity = 1024;
  MidiSlot midiSlots[midiCapacity];
  unsigned midiWrite = 0, midiRead = 0;
  bool enqueueMidi(UInt32 at, UInt8 status, UInt8 d1, UInt8 d2) {
    unsigned w = __atomic_load_n(&midiWrite, __ATOMIC_RELAXED);
    for (int attempt = 0; attempt < 4; ++attempt) {
      if (w - __atomic_load_n(&midiRead, __ATOMIC_ACQUIRE) >= midiCapacity) return false;
      if (__atomic_compare_exchange_n(&midiWrite, &w, w + 1, false, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) {
        auto& slot = midiSlots[w % midiCapacity];
        slot.at = at; slot.status = status; slot.d1 = d1; slot.d2 = d2;
        AtomicStore(&slot.ready, 1);
        return true;
      }
    }
    return false;
  }
  void drainMidi() {
    unsigned r = __atomic_load_n(&midiRead, __ATOMIC_RELAXED);
    for (unsigned count = 0; count < midiCapacity; ++count) {
      auto& slot = midiSlots[r % midiCapacity];
      if (!AtomicLoad(&slot.ready)) break;
      p->midiIn((int)slot.at, slot.status, slot.d1, slot.d2);
      AtomicStore(&slot.ready, 0);
      __atomic_store_n(&midiRead, ++r, __ATOMIC_RELEASE);
    }
    p->sortMidiIn();
  }
  AuState* next = nullptr;
  bool interleaved[kAUOutputs] = {};
  bool inputEnabled = true;
  AudioUnitConnection inputConnection{};
  AURenderCallbackStruct inputCallback{};
  bool cached = false;
  Float64 cachedSampleTime = 0;
  UInt32 cachedFrames = 0;
  UInt32 renderedBuses = 0;
  UInt32 maxFrames = 4096;
  AURenderCallback renderNotify = nullptr;
  void* renderNotifyUser = nullptr;
  struct Listener { AudioUnitPropertyID id; AudioUnitPropertyListenerProc proc; void* user; } listeners[16] = {};
  std::unique_ptr<float[]> scratch;
  HostCallbackInfo hostCallbacks{};
  AUMIDIOutputCallbackStruct midiCallback{};
  const AudioTimeStamp* renderTime = nullptr;
  VstTimeInfo ti{};
  bool tiValid = false;
  CFStringRef presetName = nullptr;
  SInt32 presetNumber = 0;
  explicit AuState(AudioUnit unit) : instance(unit) {
    presetName = CFSTR("Default");
    CFRetain(presetName);
    p = new Plugin(); p->hif = this; p->init(false);
  }
  // Plugin::destroy() owns/deletes its HostIf. The AU state is that HostIf,
  // so detach it first or destruction would recursively delete AuState.
  ~AuState() {
    if (p) { p->hif = nullptr; p->destroy(); p = nullptr; }
    if (presetName) { CFRelease(presetName); presetName = nullptr; }
  }
  float* channel(UInt32 index) const { return scratch.get() + index * maxFrames; }
  void readHostTime(const AudioTimeStamp& ts);
  VstTimeInfo* time(VstInt32) override { return tiValid ? &ti : nullptr; }
  void midiOut(VstEvents*) override;
  void beginEdit(int id) override { parameterEvent(id, kAudioUnitEvent_BeginParameterChangeGesture); }
  void endEdit(int id) override { parameterEvent(id, kAudioUnitEvent_EndParameterChangeGesture); }
  void automate(int id, float) override { parameterEvent(id, kAudioUnitEvent_ParameterValueChange); }
  void paramsChanged() override { AudioUnitParameterChanged(instance); }
  void sizeWindow(int w, int h) override { if (resizeEditor) resizeEditor(editorOwner, w, h); }
  void names(char* prod, char* vend) override { if (prod) strcpy(prod, PLUG_NAME); if (vend) strcpy(vend, PLUG_VENDOR); }
  void parameterEvent(int id, AudioUnitEventType type) {
    if (id < 0 || id >= PARAM_TOTAL) return;
    AudioUnitEvent event{};
    event.mEventType = type;
    event.mArgument.mParameter = {instance, (AudioUnitParameterID)id, kAudioUnitScope_Global, 0};
    AUEventListenerNotify(nullptr, nullptr, &event);
  }
  static void AudioUnitParameterChanged(AudioUnit unit) {
    AudioUnitParameter all{unit, kAUParameterListener_AnyParameter, kAudioUnitScope_Global, 0};
    AUParameterListenerNotify(nullptr, nullptr, &all);
  }
};

void AuState::readHostTime(const AudioTimeStamp& ts) {
  ti = {};
  ti.sampleRate = rate;
  ti.samplePos = ts.mSampleTime;
  auto* user = hostCallbacks.hostUserData;
  if (hostCallbacks.beatAndTempoProc &&
      hostCallbacks.beatAndTempoProc(user, &ti.ppqPos, &ti.tempo) == noErr) {
    if (std::isfinite(ti.ppqPos)) ti.flags |= kVstPpqPosValid;
    if (ti.tempo > 0 && std::isfinite(ti.tempo)) ti.flags |= kVstTempoValid;
  }
  Float32 numerator = 0;
  UInt32 denominator = 0;
  if (hostCallbacks.musicalTimeLocationProc &&
      hostCallbacks.musicalTimeLocationProc(user, nullptr, &numerator, &denominator, &ti.barStartPos) == noErr) {
    ti.flags |= kVstBarsValid;
    if (numerator > 0 && numerator <= 128 && denominator > 0 && denominator <= 128) {
      ti.timeSigNumerator = (int)numerator;
      ti.timeSigDenominator = (int)denominator;
      ti.flags |= kVstTimeSigValid;
    }
  }
  Boolean playing = false, recording = false, changed = false, cycling = false;
  OSStatus status = kAudioUnitErr_CannotDoInCurrentContext;
  if (hostCallbacks.transportStateProc2)
    status = hostCallbacks.transportStateProc2(user, &playing, &recording, &changed, &ti.samplePos,
                                               &cycling, &ti.cycleStartPos, &ti.cycleEndPos);
  else if (hostCallbacks.transportStateProc)
    status = hostCallbacks.transportStateProc(user, &playing, &changed, &ti.samplePos,
                                              &cycling, &ti.cycleStartPos, &ti.cycleEndPos);
  if (!status) {
    if (playing) ti.flags |= kVstTransportPlaying;
    if (recording) ti.flags |= kVstTransportRecording;
    if (changed) ti.flags |= kVstTransportChanged;
    if (cycling) ti.flags |= kVstTransportCycleActive | kVstCyclePosValid;
  }
}

void AuState::midiOut(VstEvents* events) {
  if (!midiCallback.midiOutputCallback || !renderTime || !events) return;
  // Use one packet per event. Heist can emit events whose offsets are out
  // of order, so a packet list shared across events would need sorting.
  for (int i = 0; i < events->numEvents; ++i) {
    const auto* event = events->events[i];
    if (!event || event->type != kVstMidiType) continue;
    const auto* midi = reinterpret_cast<const VstMidiEvent*>(event);
    const UInt8 status = (UInt8)midi->midiData[0];
    const UInt16 size = status >= 0xf8 ? 1 :
      ((status & 0xf0) == 0xc0 || (status & 0xf0) == 0xd0 ? 2 : 3);
    MIDIPacketList packets{};
    auto* packet = MIDIPacketListInit(&packets);
    if (MIDIPacketListAdd(&packets, sizeof packets, packet, midi->deltaFrames >= 0 ? midi->deltaFrames : 0,
                          size, reinterpret_cast<const UInt8*>(midi->midiData)))
      midiCallback.midiOutputCallback(midiCallback.userData, renderTime, 0, &packets);
  }
}

// Each factory result owns its state. The registry is only used by the Cocoa
// editor lookup and never by the render path.
struct AuInstance {
  AudioComponentPlugInInterface iface;
  AuState* state;
};
static pthread_mutex_t gAuRegistryMutex = PTHREAD_MUTEX_INITIALIZER;
static AuState* gAuRegistry = nullptr;
static AuState* AU(void* self) { return self ? static_cast<AuInstance*>(self)->state : nullptr; }
static void AUNotify(void* self, AudioUnitPropertyID id, AudioUnitScope scope, AudioUnitElement elem) {
  auto* a = AU(self); if (!a) return;
  for (auto& l : a->listeners) if (l.proc && l.id == id) l.proc(l.user, a->instance, id, scope, elem);
}
static OSStatus AUOpen(void* self, AudioComponentInstance unit) {
  AU_DIAG("open self=%p", self);
  auto* instance = static_cast<AuInstance*>(self);
  if (!instance || instance->state) return kAudio_ParamError;
  auto* a = new (std::nothrow) AuState(unit);
  if (!a) return memFullErr;
  instance->state = a;
  pthread_mutex_lock(&gAuRegistryMutex);
  a->next = gAuRegistry; gAuRegistry = a;
  pthread_mutex_unlock(&gAuRegistryMutex);
  AU_DIAG("open-created self=%p", self);
  return noErr;
}
static OSStatus AUClose(void* self) {
  AU_DIAG("close self=%p", self);
  auto* instance = static_cast<AuInstance*>(self);
  if (!instance) return noErr;
  auto* a = instance->state;
  pthread_mutex_lock(&gAuRegistryMutex);
  for (AuState** link = &gAuRegistry; *link; link = &(*link)->next)
    if (*link == a) { *link = a->next; break; }
  pthread_mutex_unlock(&gAuRegistryMutex);
  delete a;
  delete instance;
  return noErr;
}

static OSStatus AUInit(void* self) {
  auto* a = AU(self);
  if (!a) return kAudioUnitErr_InvalidProperty;
#if defined(HEIST_AU_DIAGNOSTICS)
  DIAG_INC(a->initializations);
#endif
  if (AtomicLoad(&a->running)) return noErr;
  // Two channels for interleaved AU output staging and two for sidechain.
  a->scratch.reset(new (std::nothrow) float[(kAUOutputs * 2 + 4) * a->maxFrames]);
  if (!a->scratch) return memFullErr;
  a->cached = false;
  AtomicStore(&a->running, true);
  return noErr;
}
static OSStatus AUReset(void* self, AudioUnitScope, AudioUnitElement) {
  auto* a = AU(self);
  if (a) { Plugin::AudioPause pause(a->p); AtomicStore(&a->cacheInvalid, 1); a->p->stopVoices(); a->p->nev = 0; }
  return noErr;
}
static OSStatus AUUninit(void* self) {
  auto* a = AU(self);
  if (a) {
#if defined(HEIST_AU_DIAGNOSTICS)
    DIAG_INC(a->uninitializations);
#endif
    AtomicStore(&a->running, false);
    while (AtomicLoad(&a->renderBusy)) SleepMs(1);
    a->scratch.reset();
  }
  return AUReset(self, kAudioUnitScope_Global, 0);
}
static OSStatus AUGetParam(void* self, AudioUnitParameterID id, AudioUnitScope, AudioUnitElement, AudioUnitParameterValue* v) {
  auto* a = AU(self); if (!a || !v || id >= PARAM_TOTAL) return kAudioUnitErr_InvalidParameter; *v = a->p->fx.getParameter(&a->p->fx, (VstInt32)id); return noErr;
}
static OSStatus AUSetParam(void* self, AudioUnitParameterID id, AudioUnitScope, AudioUnitElement, AudioUnitParameterValue v, UInt32) {
  auto* a = AU(self); if (!a || id >= PARAM_TOTAL) return kAudioUnitErr_InvalidParameter;
  Plugin::RenderAccess access(a->p);
  if (access.acquired) a->p->hostParam((int)id, Clamp(v, 0.f, 1.f));
  else a->p->queueHostParam((int)id, Clamp(v, 0.f, 1.f));
  return noErr;
}
static OSStatus AUSchedule(void* self, const AudioUnitParameterEvent* events, UInt32 count) {
  auto* a = AU(self); if (!a || (!events && count)) return kAudio_ParamError;
  for (UInt32 i = 0; i < count; ++i) {
    const auto& e = events[i]; if (e.parameter >= PARAM_TOTAL) continue;
    float v = e.eventType == kParameterEvent_Ramped ? e.eventValues.ramp.endValue : e.eventValues.immediate.value;
    AUSetParam(self, e.parameter, e.scope, e.element, v, 0);
  }
  return noErr;
}
static OSStatus AUAddRenderNotify(void* self, AURenderCallback proc, void* user) {
  auto* a = AU(self); if (!a || !proc) return kAudio_ParamError;
  a->renderNotify = proc; a->renderNotifyUser = user; return noErr;
}
static OSStatus AURemoveRenderNotify(void* self, AURenderCallback proc, void* user) {
  auto* a = AU(self); if (!a) return kAudio_ParamError;
  if (a->renderNotify != proc || a->renderNotifyUser != user) return kAudio_ParamError;
  a->renderNotify = nullptr; a->renderNotifyUser = nullptr; return noErr;
}
static OSStatus AUAddPropertyListener(void* self, AudioUnitPropertyID id, AudioUnitPropertyListenerProc proc, void* user) {
  auto* a = AU(self); if (!a || !proc) return kAudio_ParamError;
  for (auto& l : a->listeners) if (!l.proc) { l = {id, proc, user}; return noErr; }
  return kAudioComponentErr_TooManyInstances;
}
static OSStatus AURemovePropertyListener(void* self, AudioUnitPropertyID id, AudioUnitPropertyListenerProc proc) {
  auto* a = AU(self); if (!a || !proc) return kAudio_ParamError;
  for (auto& l : a->listeners) if (l.proc == proc && l.id == id) { l = {}; return noErr; }
  return noErr;
}
static OSStatus AURemovePropertyListenerWithUserData(void* self, AudioUnitPropertyID id, AudioUnitPropertyListenerProc proc, void* user) {
  auto* a = AU(self); if (!a || !proc) return kAudio_ParamError;
  for (auto& l : a->listeners) if (l.proc == proc && l.id == id && l.user == user) { l = {}; return noErr; }
  return noErr;
}
struct StereoBuffers {
  UInt32 count;
  AudioBuffer buffers[2];
};
static OSStatus AUPullSidechain(AuState& a, const AudioTimeStamp& ts, UInt32 frames, float** input) {
  if (!a.inputEnabled || (!a.inputConnection.sourceAudioUnit && !a.inputCallback.inputProc)) return noErr;
  const UInt32 bytes = frames * sizeof(float);
  StereoBuffers buffers{2, {{1, bytes, a.channel(kAUOutputs * 2 + 2)},
                            {1, bytes, a.channel(kAUOutputs * 2 + 3)}}};
  auto* io = reinterpret_cast<AudioBufferList*>(&buffers);
  AudioUnitRenderActionFlags flags = 0;
  OSStatus status;
  if (a.inputConnection.sourceAudioUnit)
    status = AudioUnitRender(a.inputConnection.sourceAudioUnit, &flags, &ts,
                             a.inputConnection.sourceOutputNumber, frames, io);
  else
    status = a.inputCallback.inputProc(a.inputCallback.inputProcRefCon, &flags, &ts, 0, frames, io);
  if (status != noErr) return status;
  if (flags & kAudioUnitRenderAction_OutputIsSilence) return noErr;
  if (io->mNumberBuffers != 2) return kAudioUnitErr_FormatNotSupported;
  for (UInt32 i = 0; i < 2; ++i) {
    const auto& buffer = io->mBuffers[i];
    if (buffer.mNumberChannels != 1 || !buffer.mData || buffer.mDataByteSize < bytes)
      return kAudioUnitErr_FormatNotSupported;
    input[i] = static_cast<float*>(buffer.mData);
  }
  return noErr;
}
static OSStatus AURender(void* self, AudioUnitRenderActionFlags* flags, const AudioTimeStamp* ts,
                         UInt32 bus, UInt32 frames, AudioBufferList* io) {
  auto* a = AU(self);
  if (!a) return kAudioUnitErr_Uninitialized;
#if defined(HEIST_AU_DIAGNOSTICS)
  DIAG_INC(a->renders);
  DIAG_SET(a->lastFrames, (uint64_t)frames);
#endif
  int expected = 0;
  if (!__atomic_compare_exchange_n(&a->renderBusy, &expected, 1, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
#if defined(HEIST_AU_DIAGNOSTICS)
    DIAG_INC(a->busyErrors);
#endif
    return kAudioUnitErr_CannotDoInCurrentContext;
  }
  struct RenderBusyGuard {
    AuState* a;
    ~RenderBusyGuard() { AtomicStore(&a->renderBusy, 0); }
  } busy{a};
  if (!AtomicLoad(&a->running)) return kAudioUnitErr_Uninitialized;
  if (bus >= kAUOutputs) return kAudioUnitErr_InvalidElement;
  if (frames > a->maxFrames) return kAudioUnitErr_TooManyFramesToProcess;
  if (!ts || !io) return kAudio_ParamError;
  const bool interleaved = a->interleaved[bus];
  const UInt32 channels = interleaved ? 2 : 1;
  const UInt32 bytes = frames * channels * sizeof(float);
  if (io->mNumberBuffers != (interleaved ? 1u : 2u)) return kAudio_ParamError;
  for (UInt32 i = 0; i < io->mNumberBuffers; ++i) {
    const auto& buffer = io->mBuffers[i];
    if (buffer.mNumberChannels != channels || (buffer.mData && buffer.mDataByteSize < bytes))
      return kAudio_ParamError;
  }
  AudioUnitRenderActionFlags notifyFlags = (flags ? *flags : 0) | kAudioUnitRenderAction_PreRender;
  if (a->renderNotify) a->renderNotify(a->renderNotifyUser, &notifyFlags, ts, bus, frames, io);
  // Different buses pulled for the same block share one engine render.
  // A second pull of the same bus may reuse a stopped host timestamp.
  // Process it again so MIDI, preview and transport requests are serviced.
  const bool timed = ts->mFlags & kAudioTimeStampSampleTimeValid;
  if (__atomic_exchange_n(&a->cacheInvalid, 0, __ATOMIC_ACQ_REL)) a->cached = false;
  const UInt32 busBit = UInt32(1) << bus;
  if (!timed || !a->cached || a->cachedSampleTime != ts->mSampleTime ||
      a->cachedFrames != frames || (a->renderedBuses & busBit)) {
    float* input[2]{};
#if defined(HEIST_AU_DIAGNOSTICS)
    DIAG_SET(a->sidechainConnected, (a->inputEnabled && (a->inputConnection.sourceAudioUnit || a->inputCallback.inputProc)) ? 1 : 0);
#endif
    const auto inputStatus = AUPullSidechain(*a, *ts, frames, input);
    if (inputStatus) {
#if defined(HEIST_AU_DIAGNOSTICS)
      DIAG_INC(a->sidechainErrors);
      DIAG_INC(a->renderErrors);
      DIAG_SET(a->lastSidechainError, (int)inputStatus);
      DIAG_SET(a->lastRenderError, (int)inputStatus);
#endif
      return inputStatus;
    }
#if defined(HEIST_AU_DIAGNOSTICS)
    DIAG_SET(a->lastInputPresent, input[0] ? 1 : 0);
#endif
    float* outputs[kAUOutputs * 2];
    for (UInt32 i = 0; i < kAUOutputs * 2; ++i) outputs[i] = a->channel(i);
    a->readHostTime(*ts);
    a->tiValid = true;
    a->renderTime = ts;
    {
      Plugin::RenderAccess access(a->p);
#if defined(HEIST_AU_DIAGNOSTICS)
      if (access.acquired) DIAG_INC(a->processed); else DIAG_INC(a->gateSilences);
      DIAG_SET(a->lastTransport, (uint64_t)a->ti.flags);
      DIAG_SET(a->lastInternalPlay, (int)AtomicLoad(&a->p->internalPlay));
#endif
      if (access.acquired) a->drainMidi();
      a->p->hostProcess(input[0] ? input : nullptr, outputs, kAUOutputs * 2, (int)frames, access.acquired);
#if defined(HEIST_AU_DIAGNOSTICS)
      float peak = 0;
      for (UInt32 i = 0; i < frames; ++i) {
        peak = fmaxf(peak, fabsf(outputs[0][i]));
        peak = fmaxf(peak, fabsf(outputs[1][i]));
      }
      if (peak > 0) DIAG_INC(a->audible);
#endif
    }
    a->renderTime = nullptr;
    a->tiValid = false;
    a->cachedSampleTime = ts->mSampleTime;
    a->cachedFrames = frames;
    a->cached = timed;
    a->renderedBuses = 0;
  }
  a->renderedBuses |= busBit;
  auto* left = a->channel(bus * 2);
  auto* right = a->channel(bus * 2 + 1);
  if (interleaved) {
    auto& buffer = io->mBuffers[0];
    auto* samples = buffer.mData ? static_cast<float*>(buffer.mData) : a->channel(kAUOutputs * 2);
    for (UInt32 i = 0; i < frames; ++i) {
      samples[2 * i] = left[i];
      samples[2 * i + 1] = right[i];
    }
    buffer.mData = samples;
    buffer.mDataByteSize = bytes;
  } else {
    for (UInt32 i = 0; i < 2; ++i) {
      auto& buffer = io->mBuffers[i];
      auto* samples = i ? right : left;
      if (buffer.mData && buffer.mData != samples) memcpy(buffer.mData, samples, bytes);
      else buffer.mData = samples;
      buffer.mDataByteSize = bytes;
    }
  }
  if (flags) *flags &= ~kAudioUnitRenderAction_OutputIsSilence;
  notifyFlags = (flags ? *flags : 0) | kAudioUnitRenderAction_PostRender;
  if (a->renderNotify) a->renderNotify(a->renderNotifyUser, &notifyFlags, ts, bus, frames, io);
  return noErr;
}
static OSStatus AUMIDI(void* self, UInt32 status, UInt32 d1, UInt32 d2, UInt32 at) {
  auto* a = AU(self); if (!a || !a->p) return kAudioUnitErr_InvalidProperty;
#if defined(HEIST_AU_DIAGNOSTICS)
  DIAG_INC(a->midiEvents);
#endif
  return a->enqueueMidi(at, (UInt8)status, (UInt8)d1, (UInt8)d2) ? noErr : kAudioUnitErr_CannotDoInCurrentContext;
}

static OSStatus AUPropInfoImpl(void* self, AudioUnitPropertyID id, AudioUnitScope scope, AudioUnitElement elem, UInt32* size, Boolean* writable) {
  auto* a = AU(self); if (!a) return kAudioUnitErr_InvalidProperty; *writable = false;
  const bool inputBus = scope == kAudioUnitScope_Input && elem == 0;
  // AUv2 hosts commonly negotiate sample rate on the input/output bus
  // scope. Keep accepting Global as well for hosts and validators that use
  // the legacy/global query path.
  if (id == kAudioUnitProperty_SampleRate &&
      (scope == kAudioUnitScope_Global || scope == kAudioUnitScope_Input || scope == kAudioUnitScope_Output)) {
    *size = sizeof(Float64); *writable = true; return noErr;
  }
  // Each output element is stereo. ElementCount advertises the bus count.
  if (id == kAudioUnitProperty_SupportedNumChannels && scope == kAudioUnitScope_Global) { *size = 2 * sizeof(AUChannelInfo); return noErr; }
  if (id == kAudioUnitProperty_StreamFormat && ((scope == kAudioUnitScope_Output && elem < kAUOutputs) || inputBus)) {
    *size = sizeof(AudioStreamBasicDescription); *writable = true; return noErr;
  }
  if (id == kAudioUnitProperty_SupportedChannelLayoutTags && scope == kAudioUnitScope_Output && elem < kAUOutputs) {
    *size = sizeof(AudioChannelLayoutTag); return noErr;
  }
  if (id == kAudioUnitProperty_AudioChannelLayout && scope == kAudioUnitScope_Output && elem < kAUOutputs) {
    *size = kTaggedLayoutSize; *writable = true; return noErr;
  }
  if (id == kAudioUnitProperty_CocoaUI && scope == kAudioUnitScope_Global) {
    *size = sizeof(AudioUnitCocoaViewInfo); return noErr;
  }
  if (id == kAudioUnitProperty_ElementCount && (scope == kAudioUnitScope_Input || scope == kAudioUnitScope_Output || scope == kAudioUnitScope_Global)) {
    *size = sizeof(UInt32); *writable = inputBus && !a->running; return noErr;
  }
  if (inputBus && a->inputEnabled) {
    if (id == kAudioUnitProperty_SetRenderCallback) { *size = sizeof(AURenderCallbackStruct); *writable = true; return noErr; }
    if (id == kAudioUnitProperty_MakeConnection) { *size = sizeof(AudioUnitConnection); *writable = true; return noErr; }
    if (id == kAudioUnitProperty_ElementName) { *size = sizeof(CFStringRef); return noErr; }
  }
  if (id == kAudioUnitProperty_ElementName && scope == kAudioUnitScope_Output && elem < kAUOutputs) { *size = sizeof(CFStringRef); return noErr; }
  if (id == kAudioUnitProperty_MaximumFramesPerSlice && scope == kAudioUnitScope_Global) { *size = sizeof(UInt32); *writable = !a->running; return noErr; }
  if (scope == kAudioUnitScope_Global && elem == 0) {
    if (id == kAudioUnitProperty_HostCallbacks) { *size = sizeof(HostCallbackInfo); *writable = true; return noErr; }
    if (id == kAudioUnitProperty_MIDIOutputCallback) { *size = sizeof(AUMIDIOutputCallbackStruct); *writable = true; return noErr; }
    if (id == kAudioUnitProperty_MIDIOutputCallbackInfo) { *size = sizeof(CFArrayRef); return noErr; }
  }
  if (id == kAudioUnitProperty_ParameterList && scope == kAudioUnitScope_Global) { *size = PARAM_TOTAL * sizeof(AudioUnitParameterID); return noErr; }
  if (id == kAudioUnitProperty_ClassInfo && scope == kAudioUnitScope_Global) { *size = sizeof(CFPropertyListRef); *writable = true; return noErr; }
  if (id == kAudioUnitProperty_FactoryPresets && scope == kAudioUnitScope_Global) { *size = sizeof(CFArrayRef); return noErr; }
  if (id == kAudioUnitProperty_PresentPreset && scope == kAudioUnitScope_Global) { *size = sizeof(AUPreset); *writable = true; return noErr; }
  if (id == kAudioUnitProperty_ParameterInfo && scope == kAudioUnitScope_Global && elem < PARAM_TOTAL) { *size = sizeof(AudioUnitParameterInfo); return noErr; }
  if ((id == kAudioUnitProperty_Latency || id == kAudioUnitProperty_TailTime) && scope == kAudioUnitScope_Global) { *size = sizeof(Float64); return noErr; }
  return kAudioUnitErr_InvalidProperty;
}
static OSStatus AUPropInfo(void* self, AudioUnitPropertyID id, AudioUnitScope scope, AudioUnitElement elem, UInt32* size, Boolean* writable) {
  // Both outputs are optional. Hosts can ask only whether a property is
  // writable, only for its size, or simply whether it exists.
  UInt32 unusedSize = 0;
  Boolean unusedWritable = false;
  const OSStatus status = AUPropInfoImpl(self, id, scope, elem,
                                         size ? size : &unusedSize,
                                         writable ? writable : &unusedWritable);
  AU_DIAG("get-property-info self=%p id=%u scope=%u elem=%u wantsSize=%d wantsWritable=%d status=%d",
          self, (unsigned)id, (unsigned)scope, (unsigned)elem, size != nullptr, writable != nullptr, (int)status);
  return status;
}
static OSStatus AUGetProp(void* self, AudioUnitPropertyID id, AudioUnitScope scope, AudioUnitElement elem, void* data, UInt32* size) {
  AU_DIAG("get-property self=%p id=%u scope=%u elem=%u size=%u", self, (unsigned)id, (unsigned)scope, (unsigned)elem, size ? (unsigned)*size : 0u);
  auto* a = AU(self); if (!a || !data || !size) return kAudioUnitErr_InvalidProperty;
  if (id == kAudioUnitProperty_SupportedNumChannels && scope == kAudioUnitScope_Global) {
    const AUChannelInfo layouts[] = {{0, 2}, {2, 2}};
    const UInt32 need = sizeof layouts; if (*size < need) return kAudio_ParamError;
    memcpy(data, layouts, need);
    *size = need; return noErr;
  }
  if (id == kAudioUnitProperty_MaximumFramesPerSlice && scope == kAudioUnitScope_Global) { if (*size < sizeof(UInt32)) return kAudio_ParamError; *(UInt32*)data = a->maxFrames; *size = sizeof(UInt32); return noErr; }
  if (id == kAudioUnitProperty_ElementCount && scope == kAudioUnitScope_Input) { if (*size < sizeof(UInt32)) return kAudio_ParamError; *(UInt32*)data = a->inputEnabled ? 1 : 0; *size = sizeof(UInt32); return noErr; }
  if (id == kAudioUnitProperty_ElementCount && (scope == kAudioUnitScope_Output || scope == kAudioUnitScope_Global)) {
    if (*size < sizeof(UInt32)) return kAudio_ParamError;
    *(UInt32*)data = scope == kAudioUnitScope_Output ? kAUOutputs : 1;
    *size = sizeof(UInt32); return noErr;
  }
  if (id == kAudioUnitProperty_ElementName && scope == kAudioUnitScope_Output && elem < kAUOutputs) {
    if (*size < sizeof(CFStringRef)) return kAudio_ParamError;
    *(CFStringRef*)data = elem ? CFStringCreateWithFormat(nullptr, nullptr, CFSTR("Out %u"), (unsigned)elem) :
                                 (CFStringRef)CFRetain(CFSTR("Master"));
    *size = sizeof(CFStringRef); return noErr;
  }
  if (id == kAudioUnitProperty_ElementName && scope == kAudioUnitScope_Input && elem == 0 && a->inputEnabled) {
    if (*size < sizeof(CFStringRef)) return kAudio_ParamError;
    *(CFStringRef*)data = (CFStringRef)CFRetain(CFSTR("Sidechain"));
    *size = sizeof(CFStringRef); return noErr;
  }
  if (id == kAudioUnitProperty_MIDIOutputCallbackInfo && scope == kAudioUnitScope_Global && elem == 0) {
    if (*size < sizeof(CFArrayRef)) return kAudio_ParamError;
    const void* names[] = {CFSTR("Heist MIDI Out")};
    *(CFArrayRef*)data = CFArrayCreate(nullptr, names, 1, &kCFTypeArrayCallBacks);
    *size = sizeof(CFArrayRef); return noErr;
  }
  if (id == kAudioUnitProperty_ParameterList && scope == kAudioUnitScope_Global) { if (*size < PARAM_TOTAL * sizeof(AudioUnitParameterID)) return kAudio_ParamError; for (int i=0;i<PARAM_TOTAL;i++) ((AudioUnitParameterID*)data)[i]=i; *size=PARAM_TOTAL*sizeof(AudioUnitParameterID); return noErr; }
  if (id == kAudioUnitProperty_SampleRate &&
      (scope == kAudioUnitScope_Global || scope == kAudioUnitScope_Input || scope == kAudioUnitScope_Output)) {
    if (*size < sizeof(Float64)) return kAudio_ParamError;
    *(Float64*)data=a->rate; *size=sizeof(Float64); return noErr;
  }
  if (id == kAudioUnitProperty_StreamFormat &&
      ((scope == kAudioUnitScope_Output && elem < kAUOutputs) ||
       (scope == kAudioUnitScope_Input && elem == 0))) {
    if (*size < sizeof(AudioStreamBasicDescription)) return kAudio_ParamError;
    AudioStreamBasicDescription f{}; f.mSampleRate=a->rate; f.mFormatID=kAudioFormatLinearPCM;
    const bool interleaved = scope == kAudioUnitScope_Output && a->interleaved[elem];
    f.mFormatFlags=kAudioFormatFlagsNativeFloatPacked | (interleaved ? 0 : kAudioFormatFlagIsNonInterleaved);
    f.mFramesPerPacket=1;
    f.mChannelsPerFrame = (scope == kAudioUnitScope_Input && !a->inputEnabled) ? 0 : 2;
    f.mBytesPerFrame=interleaved ? 8 : 4;
    f.mBytesPerPacket=f.mBytesPerFrame; f.mBitsPerChannel=32; *(AudioStreamBasicDescription*)data=f;
    *size=sizeof f; return noErr;
  }
  if (id == kAudioUnitProperty_SupportedChannelLayoutTags && scope == kAudioUnitScope_Output && elem < kAUOutputs) {
    if (*size < sizeof(AudioChannelLayoutTag)) return kAudio_ParamError;
    *(AudioChannelLayoutTag*)data = kAudioChannelLayoutTag_Stereo; *size = sizeof(AudioChannelLayoutTag); return noErr;
  }
  if (id == kAudioUnitProperty_AudioChannelLayout && scope == kAudioUnitScope_Output && elem < kAUOutputs) {
    if (*size < kTaggedLayoutSize) return kAudio_ParamError;
    AudioChannelLayout layout{};
    layout.mChannelLayoutTag = kAudioChannelLayoutTag_Stereo;
    memcpy(data, &layout, kTaggedLayoutSize);
    *size = kTaggedLayoutSize; return noErr;
  }
  if (id == kAudioUnitProperty_CocoaUI && scope == kAudioUnitScope_Global) {
    if (*size < sizeof(AudioUnitCocoaViewInfo)) return kAudio_ParamError;
#if defined(HEIST_AU_DIAGNOSTICS)
    CFBundleRef bundle = CFBundleGetBundleWithIdentifier(CFSTR("audio.heist.Heist.diagnostic.au"));
#else
    CFBundleRef bundle = CFBundleGetBundleWithIdentifier(CFSTR("audio.heist.Heist.au"));
#endif
    if (!bundle) return kAudioUnitErr_CannotDoInCurrentContext;
    CFURLRef location = CFBundleCopyBundleURL(bundle);
#if defined(HEIST_AU_DIAGNOSTICS)
    CFStringRef viewClass = CFStringCreateWithCString(kCFAllocatorDefault, "HeistDiagCocoaViewFactory", kCFStringEncodingUTF8);
#else
    CFStringRef viewClass = CFStringCreateWithCString(kCFAllocatorDefault, "HeistAUCocoaViewFactory", kCFStringEncodingUTF8);
#endif
    if (!location || !viewClass) { if (location) CFRelease(location); if (viewClass) CFRelease(viewClass); return kAudioUnitErr_CannotDoInCurrentContext; }
    AudioUnitCocoaViewInfo* info = static_cast<AudioUnitCocoaViewInfo*>(data);
    info->mCocoaAUViewBundleLocation = location;
    info->mCocoaAUViewClass[0] = viewClass;
    *size = sizeof(AudioUnitCocoaViewInfo); return noErr;
  }
  if (id == kAudioUnitProperty_PresentPreset && scope == kAudioUnitScope_Global) {
    if (*size < sizeof(AUPreset)) return kAudio_ParamError;
    AUPreset* preset = static_cast<AUPreset*>(data); preset->presetNumber = a->presetNumber;
    preset->presetName = a->presetName ? (CFStringRef)CFRetain(a->presetName) : CFStringCreateWithCString(kCFAllocatorDefault, "Default", kCFStringEncodingUTF8);
    *size = sizeof(AUPreset); return noErr;
  }
  if (id == kAudioUnitProperty_FactoryPresets && scope == kAudioUnitScope_Global) {
    if (*size < sizeof(CFArrayRef)) return kAudio_ParamError;
    // AUPreset is a small C struct rather than a CFType, so the array uses
    // null callbacks and points at a process-lifetime preset record.
    static AUPreset preset = {0, CFSTR("Default")};
    const void* values[] = { &preset };
    CFArrayRef presets = CFArrayCreate(kCFAllocatorDefault, values, 1, nullptr);
    if (!presets) return kAudioUnitErr_CannotDoInCurrentContext;
    *(CFArrayRef*)data = presets; *size = sizeof(CFArrayRef); return noErr;
  }
  if (id == kAudioUnitProperty_ParameterInfo && scope == kAudioUnitScope_Global && elem < PARAM_TOTAL) {
    if (*size < sizeof(AudioUnitParameterInfo)) return kAudio_ParamError;
    AudioUnitParameterInfo* info = static_cast<AudioUnitParameterInfo*>(data); memset(info, 0, sizeof(*info));
    char name[64]; a->p->paramName((int)elem, name, sizeof(name));
    if (!name[0]) snprintf(name, sizeof(name), "Parameter %u", (unsigned)elem);
    strncpy(info->name, name, sizeof(info->name) - 1);
    info->cfNameString = CFStringCreateWithCString(kCFAllocatorDefault, name, kCFStringEncodingUTF8);
    if (!info->cfNameString) return kAudioUnitErr_CannotDoInCurrentContext;
    info->unit = kAudioUnitParameterUnit_Generic;
    info->minValue = 0.f; info->maxValue = 1.f;
    info->defaultValue = elem == PARAM_MASTER ? FaderDbToPos(0.f, 2.f) : 0.f;
    info->flags = kAudioUnitParameterFlag_IsReadable | kAudioUnitParameterFlag_IsWritable |
                  kAudioUnitParameterFlag_IsHighResolution | kAudioUnitParameterFlag_CanRamp |
                  kAudioUnitParameterFlag_HasCFNameString | kAudioUnitParameterFlag_CFNameRelease;
    *size = sizeof(*info); return noErr;
  }
  if ((id == kAudioUnitProperty_Latency || id == kAudioUnitProperty_TailTime) && scope == kAudioUnitScope_Global) { if (*size < sizeof(Float64)) return kAudio_ParamError; *(Float64*)data = 0.0; *size = sizeof(Float64); return noErr; }
  if (id == kAudioUnitProperty_ClassInfo && scope == kAudioUnitScope_Global) {
    if (*size < sizeof(CFPropertyListRef)) return kAudio_ParamError;
    UiHold hold(a->p->editor);
    Str state = a->p->save();
    CFDataRef blob = CFDataCreate(kCFAllocatorDefault, (const UInt8*)state.c(), (CFIndex)state.len);
    if (!blob) return kAudioUnitErr_CannotDoInCurrentContext;
    // ClassInfo is a dictionary, not the raw state blob. Live and auval use
    // these standard keys when deciding whether an AU can save/restore state.
    SInt32 type = kAUTypeCode;
    SInt32 subtype = kAUSubtypeCode;
    SInt32 manufacturer = kAUManufacturerCode;
    // This is the Audio Unit preset dictionary format version, not the
    // plug-in's marketing/build version. Hosts such as Live reject a ClassInfo
    // dictionary with an unknown preset-standard version.
    SInt32 version = 1;
    SInt32 presetNumber = a->presetNumber;
    CFNumberRef nType = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &type);
    CFNumberRef nSubtype = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &subtype);
    CFNumberRef nManufacturer = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &manufacturer);
    CFNumberRef nVersion = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &version);
    CFNumberRef nPreset = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &presetNumber);
    CFStringRef name = a->presetName ? (CFStringRef)CFRetain(a->presetName) : CFStringCreateWithCString(kCFAllocatorDefault, "Default", kCFStringEncodingUTF8);
    const void* keys[] = { CFSTR(kAUPresetTypeKey), CFSTR(kAUPresetSubtypeKey), CFSTR(kAUPresetManufacturerKey), CFSTR(kAUPresetVersionKey), CFSTR(kAUPresetNameKey), CFSTR(kAUPresetNumberKey), CFSTR(kAUPresetDataKey) };
    const void* values[] = { nType, nSubtype, nManufacturer, nVersion, name, nPreset, blob };
    CFDictionaryRef dict = CFDictionaryCreate(kCFAllocatorDefault, keys, values, 7, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    if (nType) CFRelease(nType); if (nSubtype) CFRelease(nSubtype); if (nManufacturer) CFRelease(nManufacturer); if (nVersion) CFRelease(nVersion); if (nPreset) CFRelease(nPreset); if (name) CFRelease(name); CFRelease(blob);
    if (!dict) return kAudioUnitErr_CannotDoInCurrentContext;
    *(CFPropertyListRef*)data = dict; *size = sizeof(CFPropertyListRef); return noErr;
  }
  return kAudioUnitErr_InvalidProperty;
}
static OSStatus AUSetProp(void* self, AudioUnitPropertyID id, AudioUnitScope scope, AudioUnitElement elem, const void* data, UInt32 size) {
  AU_DIAG("set-property self=%p id=%u scope=%u elem=%u size=%u", self, (unsigned)id, (unsigned)scope, (unsigned)elem, (unsigned)size);
  auto* a=AU(self); if (!a) return kAudioUnitErr_InvalidProperty;
  if (!data && size) return kAudio_ParamError;
  if (scope == kAudioUnitScope_Input && elem == 0) {
    if (id == kAudioUnitProperty_ElementCount) {
      if (size != sizeof(UInt32)) return kAudio_ParamError;
      const auto count = *(const UInt32*)data;
      if (count > 1) return kAudioUnitErr_InvalidElement;
      if (bool(count) == a->inputEnabled) return noErr;
      if (a->running) return kAudioUnitErr_Initialized;
      a->inputEnabled = count != 0;
      if (!a->inputEnabled) {
        a->inputCallback = {};
        a->inputConnection = {};
      }
      AUNotify(self, id, scope, elem);
      return noErr;
    }
    if (id == kAudioUnitProperty_SetRenderCallback) {
      if (size != sizeof(AURenderCallbackStruct)) return kAudio_ParamError;
      const auto callback = *(const AURenderCallbackStruct*)data;
      if (callback.inputProc && !a->inputEnabled) {
        const UInt32 count = 1;
        const auto status = AUSetProp(self, kAudioUnitProperty_ElementCount, scope, elem, &count, sizeof count);
        if (status) return status;
      }
      a->inputCallback = callback;
      a->inputConnection = {};
      return noErr;
    }
    if (id == kAudioUnitProperty_MakeConnection) {
      if (size != sizeof(AudioUnitConnection)) return kAudio_ParamError;
      const auto connection = *(const AudioUnitConnection*)data;
      if (connection.destInputNumber != 0) return kAudioUnitErr_InvalidElement;
      if (connection.sourceAudioUnit) {
        AudioStreamBasicDescription format{};
        UInt32 formatSize = sizeof format;
        auto status = AudioUnitGetProperty(connection.sourceAudioUnit, kAudioUnitProperty_StreamFormat,
                                           kAudioUnitScope_Output, connection.sourceOutputNumber,
                                           &format, &formatSize);
        if (status) return status;
        status = AUSetProp(self, kAudioUnitProperty_StreamFormat, scope, elem, &format, formatSize);
        if (status) return status;
      }
      a->inputConnection = connection;
      a->inputCallback = {};
      return noErr;
    }
  }
  if (id==kAudioUnitProperty_SampleRate &&
      (scope==kAudioUnitScope_Global || scope==kAudioUnitScope_Input || scope==kAudioUnitScope_Output) &&
      size>=sizeof(Float64)) {
    const Float64 rate = *(const Float64*)data;
    if (!(rate > 0.0)) return kAudioUnitErr_InvalidProperty;
    a->rate=rate; a->p->setRate(a->rate);
#if defined(HEIST_AU_DIAGNOSTICS)
    DIAG_SET(a->rateMilliHz, (uint64_t)(rate * 1000));
#endif
    AUNotify(self, id, scope, elem); return noErr;
  }
  if (id == kAudioUnitProperty_MaximumFramesPerSlice && scope == kAudioUnitScope_Global) {
    if (size != sizeof(UInt32)) return kAudio_ParamError;
    const auto frames = *(const UInt32*)data;
    if (!frames || frames > kMaxFrames) return kAudio_ParamError;
    if (frames == a->maxFrames) return noErr;
    if (a->running) return kAudioUnitErr_Initialized;
    a->maxFrames = frames;
    AUNotify(self, id, scope, elem);
    return noErr;
  }
  if (id == kAudioUnitProperty_HostCallbacks && scope == kAudioUnitScope_Global && elem == 0) {
    if (size != sizeof(HostCallbackInfo) && size != offsetof(HostCallbackInfo, transportStateProc2))
      return kAudio_ParamError;
    a->hostCallbacks = {};
    memcpy(&a->hostCallbacks, data, size);
#if defined(HEIST_AU_DIAGNOSTICS)
    DIAG_SET(a->callbackMask, (a->hostCallbacks.beatAndTempoProc ? 1 : 0) |
      (a->hostCallbacks.musicalTimeLocationProc ? 2 : 0) |
      ((a->hostCallbacks.transportStateProc || a->hostCallbacks.transportStateProc2) ? 4 : 0));
#endif
    return noErr;
  }
  if (id == kAudioUnitProperty_MIDIOutputCallback && scope == kAudioUnitScope_Global && elem == 0) {
    if (size != sizeof(AUMIDIOutputCallbackStruct)) return kAudio_ParamError;
    a->midiCallback = *(const AUMIDIOutputCallbackStruct*)data;
    return noErr;
  }
  if (id == kAudioUnitProperty_StreamFormat &&
      ((scope == kAudioUnitScope_Output && elem < kAUOutputs) ||
       (scope == kAudioUnitScope_Input && elem == 0))) {
    if (size < sizeof(AudioStreamBasicDescription)) return kAudio_ParamError;
    const auto* f=(const AudioStreamBasicDescription*)data;
#if defined(HEIST_AU_DIAGNOSTICS)
    DIAG_INC(a->formatRequests);
    DIAG_SET(a->formatFlags, (uint64_t)f->mFormatFlags);
    DIAG_SET(a->formatChannels, (uint64_t)f->mChannelsPerFrame);
    DIAG_SET(a->formatBits, (uint64_t)f->mBitsPerChannel);
    DIAG_SET(a->formatScope, (uint64_t)scope);
#endif
    if (scope == kAudioUnitScope_Input && f->mChannelsPerFrame == 0) {
      const UInt32 count = 0;
      return AUSetProp(self, kAudioUnitProperty_ElementCount, scope, elem, &count, sizeof count);
    }
    AU_DIAG("set-format scope=%u elem=%u rate=%.3f format=0x%08x flags=0x%08x bytes=%u frames=%u channels=%u bits=%u",
            (unsigned)scope, (unsigned)elem, f->mSampleRate, (unsigned)f->mFormatID,
            (unsigned)f->mFormatFlags, (unsigned)f->mBytesPerFrame,
            (unsigned)f->mFramesPerPacket, (unsigned)f->mChannelsPerFrame,
            (unsigned)f->mBitsPerChannel);
    const bool interleaved = !(f->mFormatFlags & kAudioFormatFlagIsNonInterleaved);
    const UInt32 sampleBytes = interleaved ? 8 : 4;
    if (f->mFormatID != kAudioFormatLinearPCM || f->mChannelsPerFrame != 2 ||
        f->mFramesPerPacket != 1 || f->mBitsPerChannel != 32 ||
        !(f->mSampleRate > 0) || !std::isfinite(f->mSampleRate) ||
        f->mBytesPerFrame != sampleBytes || f->mBytesPerPacket != sampleBytes ||
        (f->mFormatFlags & kAudioFormatFlagIsBigEndian) || !(f->mFormatFlags & kAudioFormatFlagIsFloat) ||
        !(f->mFormatFlags & kAudioFormatFlagIsPacked)) {
      AU_DIAG("set-format rejected");
#if defined(HEIST_AU_DIAGNOSTICS)
      DIAG_INC(a->formatRejections);
#endif
      return kAudioUnitErr_FormatNotSupported;
    }
    if (scope == kAudioUnitScope_Input) {
      if (interleaved) return kAudioUnitErr_FormatNotSupported;
      const UInt32 count = 1;
      const auto status = AUSetProp(self, kAudioUnitProperty_ElementCount, scope, elem, &count, sizeof count);
      if (status) return status;
    } else {
      a->interleaved[elem] = interleaved;
    }
    a->cached = false;
    a->rate=f->mSampleRate; a->p->setRate(a->rate);
#if defined(HEIST_AU_DIAGNOSTICS)
    DIAG_SET(a->rateMilliHz, (uint64_t)(a->rate * 1000));
#endif
    AUNotify(self, id, scope, elem); AU_DIAG("set-format accepted"); return noErr;
  }
  if (id==kAudioUnitProperty_AudioChannelLayout && scope==kAudioUnitScope_Output && elem<kAUOutputs) {
    if (size < kTaggedLayoutSize) return kAudio_ParamError;
    AudioChannelLayout layout{};
    memcpy(&layout, data, kTaggedLayoutSize);
    if (layout.mChannelLayoutTag != kAudioChannelLayoutTag_Stereo ||
        layout.mNumberChannelDescriptions != 0)
      return kAudioUnitErr_FormatNotSupported;
    return noErr;
  }
  if (id==kAudioUnitProperty_PresentPreset && scope==kAudioUnitScope_Global) {
    if (size < sizeof(AUPreset)) return kAudio_ParamError;
    const auto* preset = static_cast<const AUPreset*>(data);
    if (preset->presetName) {
      CFRetain(preset->presetName);
      if (a->presetName) CFRelease(a->presetName);
      a->presetName = preset->presetName;
    }
    a->presetNumber = preset->presetNumber;
    AUNotify(self, id, scope, elem);
    return noErr;
  }
  if (id==kAudioUnitProperty_ClassInfo && scope==kAudioUnitScope_Global && size>=sizeof(CFPropertyListRef)) {
    CFPropertyListRef plist = *(const CFPropertyListRef*)data; if (!plist) return kAudio_ParamError;
    if (CFGetTypeID(plist) == CFDictionaryGetTypeID()) plist = (CFPropertyListRef)CFDictionaryGetValue((CFDictionaryRef)plist, CFSTR(kAUPresetDataKey));
    if (!plist) return kAudio_ParamError;
    const UInt8* bytes = nullptr; CFIndex n = 0; Str text;
    if (CFGetTypeID(plist) == CFDataGetTypeID()) { bytes = CFDataGetBytePtr((CFDataRef)plist); n = CFDataGetLength((CFDataRef)plist); }
    else if (CFGetTypeID(plist) == CFStringGetTypeID()) {
      CFStringRef s = (CFStringRef)plist; CFIndex max = CFStringGetMaximumSizeForEncoding(CFStringGetLength(s), kCFStringEncodingUTF8) + 1;
      char* tmp = (char*)malloc((size_t)max); if (!tmp) return kAudioUnitErr_CannotDoInCurrentContext;
      bool ok = CFStringGetCString(s, tmp, max, kCFStringEncodingUTF8); if (ok) text.set(tmp); free(tmp); if (!ok) return kAudio_ParamError;
    } else return kAudio_ParamError;
    if (!text.s && bytes && n >= 0) text.set((const char*)bytes, (int)n);
    if (!text.s) return kAudio_ParamError;
    HostLoad load(a->p);
#if defined(HEIST_AU_DIAGNOSTICS)
    DIAG_INC(a->stateLoads);
#endif
    return a->p->load(text.c(), LOAD_SESSION) ? noErr : kAudio_ParamError;
  }
  return kAudioUnitErr_InvalidProperty;
}

static AudioComponentMethod AULookup(SInt16 selector) {
  AU_DIAG("lookup selector=0x%04x", (unsigned short)selector);
  switch (selector) {
    case kAudioUnitInitializeSelect: return (AudioComponentMethod)AUInit;
    case kAudioUnitUninitializeSelect: return (AudioComponentMethod)AUUninit;
    case kAudioUnitResetSelect: return (AudioComponentMethod)AUReset;
    case kAudioUnitGetParameterSelect: return (AudioComponentMethod)AUGetParam;
    case kAudioUnitSetParameterSelect: return (AudioComponentMethod)AUSetParam;
    case kAudioUnitScheduleParametersSelect: return (AudioComponentMethod)AUSchedule;
    case kAudioUnitAddRenderNotifySelect: return (AudioComponentMethod)AUAddRenderNotify;
    case kAudioUnitRemoveRenderNotifySelect: return (AudioComponentMethod)AURemoveRenderNotify;
    case kAudioUnitAddPropertyListenerSelect: return (AudioComponentMethod)AUAddPropertyListener;
    case kAudioUnitRemovePropertyListenerSelect: return (AudioComponentMethod)AURemovePropertyListener;
    case kAudioUnitRemovePropertyListenerWithUserDataSelect: return (AudioComponentMethod)AURemovePropertyListenerWithUserData;
    case kAudioUnitRenderSelect: return (AudioComponentMethod)AURender;
    case kMusicDeviceMIDIEventSelect: return (AudioComponentMethod)AUMIDI;
    case kAudioUnitGetPropertyInfoSelect: return (AudioComponentMethod)AUPropInfo;
    case kAudioUnitGetPropertySelect: return (AudioComponentMethod)AUGetProp;
    case kAudioUnitSetPropertySelect: return (AudioComponentMethod)AUSetProp;
    default: return nullptr;
  }
}
extern "C" __attribute__((visibility("default"))) AudioComponentPlugInInterface* AUPluginFactory(const AudioComponentDescription* desc) {
  AU_DIAG("factory desc=%p type=0x%08x subtype=0x%08x manufacturer=0x%08x", desc,
          desc ? (unsigned)desc->componentType : 0u,
          desc ? (unsigned)desc->componentSubType : 0u,
          desc ? (unsigned)desc->componentManufacturer : 0u);
  auto* instance = new (std::nothrow) AuInstance{{AUOpen, AUClose, AULookup, nullptr}, nullptr};
  return instance ? &instance->iface : nullptr;
}
static AuState* AUForInstance(AudioUnit unit) {
  pthread_mutex_lock(&gAuRegistryMutex);
  AuState* result = nullptr;
  for (auto* a = gAuRegistry; a; a = a->next) if (a->instance == unit) { result = a; break; }
  pthread_mutex_unlock(&gAuRegistryMutex);
  return result;
}
#if defined(HEIST_AU_DIAGNOSTICS)
// Called only by the editor's export action. The render path stores counters
// in the instance and never opens files or formats strings.
extern "C" NSString* HeistAUDiagnosticReport(AudioUnit unit) {
  auto* a = AUForInstance(unit);
  if (!a) return nil;
  NSProcessInfo* process = [NSProcessInfo processInfo];
  return [NSString stringWithFormat:
    @"Heist AU diagnostic report\n"
     "Build: " HEIST_DISPLAY_VERSION "\n"
     "Component: Heist Audio / Heist Diagnostic (aumu HsD1 K1HD)\n"
     "Date: %@\nHost process: %@\nmacOS: %@\n"
     "Sample rate: %.3f Hz\nOutput buses: %u\n"
     "Format requests: %llu\nFormat rejections: %llu\n"
     "Last format scope: %llu, channels: %llu, bits: %llu, flags: 0x%llx\n"
     "Initialized now: %d\nInitialize calls: %llu\nUninitialize calls: %llu\n"
     "Render calls: %llu\nEngine blocks admitted: %llu\n"
     "Blocks with nonzero master output: %llu\nBlocks silenced by state gate: %llu\n"
     "Concurrent render rejections: %llu\nLast requested frames: %llu\n"
     "Sidechain errors: %llu\nLast sidechain error (OSStatus): %d\n"
     "Last render error (OSStatus): %d\nSidechain connected: %d\nLast sidechain audio present: %d\n"
     "Host callbacks (tempo=1, musical time=2, transport=4): %d\n"
     "Last host transport flags: 0x%llx\nLast internal PLAY state: %d\nCurrent internal PLAY state: %d\n"
     "MIDI events received: %llu\nState loads: %llu\n\n"
     "This report contains counters and host information only. No audio or preset data is included.\n",
    [NSDate date], process.processName, process.operatingSystemVersionString,
    DIAG_GET(a->rateMilliHz) / 1000.0, (unsigned)kAUOutputs,
    (unsigned long long)DIAG_GET(a->formatRequests), (unsigned long long)DIAG_GET(a->formatRejections),
    (unsigned long long)DIAG_GET(a->formatScope), (unsigned long long)DIAG_GET(a->formatChannels),
    (unsigned long long)DIAG_GET(a->formatBits), (unsigned long long)DIAG_GET(a->formatFlags),
    (int)AtomicLoad(&a->running), (unsigned long long)DIAG_GET(a->initializations),
    (unsigned long long)DIAG_GET(a->uninitializations), (unsigned long long)DIAG_GET(a->renders),
    (unsigned long long)DIAG_GET(a->processed), (unsigned long long)DIAG_GET(a->audible),
    (unsigned long long)DIAG_GET(a->gateSilences), (unsigned long long)DIAG_GET(a->busyErrors),
    (unsigned long long)DIAG_GET(a->lastFrames), (unsigned long long)DIAG_GET(a->sidechainErrors),
    DIAG_GET(a->lastSidechainError), DIAG_GET(a->lastRenderError), DIAG_GET(a->sidechainConnected), DIAG_GET(a->lastInputPresent),
    DIAG_GET(a->callbackMask), (unsigned long long)DIAG_GET(a->lastTransport),
    DIAG_GET(a->lastInternalPlay), (int)AtomicLoad(&a->p->internalPlay), (unsigned long long)DIAG_GET(a->midiEvents),
    (unsigned long long)DIAG_GET(a->stateLoads)];
}
#endif
extern "C" bool HeistAUOpenEditor(AudioUnit unit, void* owner, void (*resize)(void*, int, int)) {
  auto* a = AUForInstance(unit);
  if (!a || a->editorOwner) return false;
  if (!a->p->editor) a->p->editor = CreateEditor(a->p);
  if (!a->p->editor || !a->p->editor->open(owner)) return false;
  a->editorOwner = owner;
  a->resizeEditor = resize;
  resize(owner, a->p->editor->w, a->p->editor->h);
  return true;
}
extern "C" void HeistAUCloseEditor(AudioUnit unit, void* owner) {
  auto* a = AUForInstance(unit);
  if (!a || a->editorOwner != owner) return;
  a->resizeEditor = nullptr;
  a->editorOwner = nullptr;
  a->p->editor->close();
}
extern "C" void HeistAUIdleEditor(AudioUnit unit, void* owner) {
  auto* a = AUForInstance(unit);
  if (a && a->editorOwner == owner) a->p->editorIdle();
}
