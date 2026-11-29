#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// beat: fractional transport position at the end of the block that crossed a beat;
// position: fractional transport position when the event is delivered.
typedef void(^ExpoJuceBeatBlock)(double beat, double bpm, double position);

@interface ExpoJuceBridge : NSObject

// Returns YES on success (or if already initialized). Swift: `setup() -> Bool`.
+ (BOOL)setup;
// As setup, with a preferred I/O buffer size (samples) and sample rate (<= 0 → defaults 128 / 48000).
// Swift: `setup(bufferSize:sampleRate:) -> Bool`.
+ (BOOL)setupWithBufferSize:(int)bufferSize sampleRate:(double)sampleRate NS_SWIFT_NAME(setup(bufferSize:sampleRate:));
// "step N: <error>" describing the last setup failure. Swift: `setupErrorMessage() -> String`.
+ (NSString *)setupErrorMessage NS_SWIFT_NAME(setupErrorMessage());
+ (void)shutdown;

// ── Diagnostics ──────────────────────────────────────────────────
+ (NSDictionary<NSString *, id> *)getDiagnostics NS_SWIFT_NAME(getDiagnostics());
// Returns NO if not queued (engine not ready / device not playing).
+ (BOOL)playTestTone:(double)durationMs NS_SWIFT_NAME(playTestTone(durationMs:));
// See ExpoJuceAudioEngine.h. Any thread. Swift: `setDisplayRateHint(_:) -> Bool`.
+ (BOOL)setDisplayRateHint:(double)hz NS_SWIFT_NAME(setDisplayRateHint(_:));
+ (void)startBeatTimer;
+ (void)stopBeatTimer;
// Touch path diagnostics from JucePadView (main thread): see ExpoJuceAudioEngine.h.
+ (void)reportTouchPath:(NSArray<NSDictionary<NSString *, id> *> *)entries NS_SWIFT_NAME(reportTouchPath(_:));
+ (void)reportLastTouch:(NSDictionary<NSString *, id> *)touch NS_SWIFT_NAME(reportLastTouch(_:));
// Slow-touch probe from JucePadView (main thread): see ExpoJuceAudioEngine.h.
+ (void)reportSlowTouchLog:(NSArray<NSDictionary<NSString *, id> *> *)entries NS_SWIFT_NAME(reportSlowTouchLog(_:));
+ (void)countPadTouches:(int)touches over100ms:(int)over100ms over1s:(int)over1s NS_SWIFT_NAME(countPadTouches(_:over100ms:over1s:));
+ (double)longestMainThreadGapMsFrom:(double)fromSec to:(double)toSec NS_SWIFT_NAME(longestMainThreadGapMs(from:to:));

// ── Synth (MIDI-style) ───────────────────────────────────────────
+ (void)noteOn:(int)note velocity:(int)velocity;
// noteOn from a native touch (JucePadView). touchTimestamp = UITouch.timestamp (seconds since boot).
// Swift: `padNoteOn(_:velocity:touchTimestamp:)`.
+ (void)padNoteOn:(int)note velocity:(int)velocity touchTimestamp:(double)touchTimestamp NS_SWIFT_NAME(padNoteOn(_:velocity:touchTimestamp:));
// As padNoteOn, with entryTimestamp = CACurrentMediaTime() at touchesBegan entry (touch latency legs).
// Swift: `padNoteOn(_:velocity:touchTimestamp:entryTimestamp:)`.
+ (void)padNoteOn:(int)note velocity:(int)velocity touchTimestamp:(double)touchTimestamp entryTimestamp:(double)entryTimestamp NS_SWIFT_NAME(padNoteOn(_:velocity:touchTimestamp:entryTimestamp:));
+ (void)noteOff:(int)note;
+ (void)allNotesOff;

// ── MIDI byte input ──────────────────────────────────────────────
// See ExpoJuceAudioEngine.h / ExpoJuceMidiInput.h. Any thread.
+ (BOOL)setMidiInputMapActions:(NSArray<NSNumber *> *)actions velocity:(nullable NSArray<NSNumber *> *)velocity NS_SWIFT_NAME(setMidiInputMap(actions:velocity:));
+ (void)setMidiInputEnabled:(BOOL)enabled NS_SWIFT_NAME(setMidiInputEnabled(_:));
+ (int)releaseMidiInputHolds NS_SWIFT_NAME(releaseMidiInputHolds());
+ (double)midiInputClock NS_SWIFT_NAME(midiInputClock());
+ (int)midiInputBytes:(NSArray<NSNumber *> *)bytes format:(int)format arrival:(double)arrivalSeconds NS_SWIFT_NAME(midiInputBytes(_:format:arrival:));
// `handler` runs on a background serial queue with { events, now, epoch } while listening is on.
// Returns a token; clearMidiInputHandler / setMidiInputListening act only for the latest token.
+ (uint64_t)setMidiInputHandler:(void (^)(NSDictionary<NSString *, id> *batch))handler NS_SWIFT_NAME(setMidiInputHandler(_:));
+ (void)clearMidiInputHandler:(uint64_t)token NS_SWIFT_NAME(clearMidiInputHandler(_:));
+ (void)setMidiInputListening:(BOOL)listening token:(uint64_t)token NS_SWIFT_NAME(setMidiInputListening(_:token:));
// Engine ownership across module instances (a reload may create the new module before the old
// one is destroyed). releaseModule stops the beat timer and shuts down only for the latest claim.
+ (uint64_t)claimModule NS_SWIFT_NAME(claimModule());
+ (void)releaseModule:(uint64_t)token NS_SWIFT_NAME(releaseModule(_:));
// The address of expojuce_midi_input_bytes (ExpoJuceMidiInput.h), for native code that finds it
// through the Objective-C runtime (NSClassFromString(@"ExpoJuceBridge")) when dlsym cannot, e.g.
// in an executable whose global symbols were stripped.
+ (void *)midiInputBytesFunction NS_SWIFT_NAME(midiInputBytesFunction());
// The addresses of expojuce_output_tap_open, _read and _close (ExpoJuceOutputTap.h), found the same
// way: the engine's output for native code that records or streams it.
+ (void *)outputTapOpenFunction NS_SWIFT_NAME(outputTapOpenFunction());
+ (void *)outputTapReadFunction NS_SWIFT_NAME(outputTapReadFunction());
+ (void *)outputTapCloseFunction NS_SWIFT_NAME(outputTapCloseFunction());

// ── Global Synth Params ──────────────────────────────────────────
+ (void)setWaveform:(NSString *)waveform;
+ (void)setFilterCutoff:(double)hz;
+ (void)setFilterResonance:(double)q;
+ (void)setAttack:(double)ms;
+ (void)setDecay:(double)ms;
+ (void)setSustain:(double)level;
+ (void)setRelease:(double)ms;
+ (void)setDetune:(double)cents;
+ (void)setMasterLevel:(double)level;

// ── Effects ──────────────────────────────────────────────────────
// Lock-free, any thread; remembered across setup / rebuilds. NO for an unknown effect or
// parameter, or a non-finite value. Swift: `setEffectEnabled(_:enabled:)`,
// `setEffectParam(_:param:value:)`, `getEffectsState()`.
+ (BOOL)setEffectEnabled:(NSString *)effectId enabled:(BOOL)enabled NS_SWIFT_NAME(setEffectEnabled(_:enabled:));
+ (BOOL)setEffectParam:(NSString *)effectId param:(NSString *)param value:(double)value NS_SWIFT_NAME(setEffectParam(_:param:value:));
+ (NSDictionary<NSString *, id> *)getEffectsState NS_SWIFT_NAME(getEffectsState());

// ── Metronome / backing track / analysis ─────────────────────────
+ (BOOL)setMetronome:(NSDictionary<NSString *, id> *)options NS_SWIFT_NAME(setMetronome(_:)); // NO: unknown style
+ (void)setBackingTrackOptions:(NSDictionary<NSString *, id> *)options NS_SWIFT_NAME(setBackingTrackOptions(_:));
// `completion` runs on a background queue: result, or errorCode + errorMessage.
+ (void)loadBackingTrack:(NSString *)uri
                 gapless:(nullable NSDictionary<NSString *, id> *)gapless
              completion:(void (^)(NSDictionary<NSString *, id> *_Nullable result, NSString *_Nullable errorCode,
                                   NSString *_Nullable errorMessage))completion
    NS_SWIFT_NAME(loadBackingTrack(_:gapless:completion:));
+ (void)unloadBackingTrack;
+ (NSDictionary<NSString *, id> *)getAnalysis NS_SWIFT_NAME(getAnalysis());

// ── Arpeggiator (0.7.0+) ─────────────────────────────────────────
// Lock-free, any thread; remembered before setup and across rebuilds. NO (nothing applied): unknown
// mode / rate, pattern not 1–16 booleans. Swift: `setArpeggiator(_:)`, `getArpeggiatorState()`.
+ (BOOL)setArpeggiator:(NSDictionary<NSString *, id> *)options NS_SWIFT_NAME(setArpeggiator(_:));
+ (NSDictionary<NSString *, id> *)getArpeggiatorState NS_SWIFT_NAME(getArpeggiatorState());

// ── Drums (0.8.0+) ───────────────────────────────────────────────
// drumHit: voice 0–8 (others ignored), velocity clamped to 1–127; lock-free, any thread.
// Parameters: lock-free, remembered before setup and across rebuilds; unknown keys ignored, values
// clamped. setDrumVoice returns NO for a voice outside 0–8. Swift: `drumHit(_:velocity:)`,
// `padDrumHit(_:velocity:touchTimestamp:)`, `setDrumVoice(_:params:)`, `setDrumKit(_:)`, `getDrumState()`.
+ (void)drumHit:(int)voice velocity:(int)velocity NS_SWIFT_NAME(drumHit(_:velocity:));
+ (void)padDrumHit:(int)voice velocity:(int)velocity touchTimestamp:(double)touchTimestamp NS_SWIFT_NAME(padDrumHit(_:velocity:touchTimestamp:));
+ (void)padDrumHit:(int)voice velocity:(int)velocity touchTimestamp:(double)touchTimestamp entryTimestamp:(double)entryTimestamp NS_SWIFT_NAME(padDrumHit(_:velocity:touchTimestamp:entryTimestamp:));
+ (BOOL)setDrumVoice:(int)voice params:(NSDictionary<NSString *, id> *)params NS_SWIFT_NAME(setDrumVoice(_:params:));
+ (BOOL)setDrumKit:(NSDictionary<NSString *, id> *)params NS_SWIFT_NAME(setDrumKit(_:));
+ (NSDictionary<NSString *, id> *)getDrumState NS_SWIFT_NAME(getDrumState());

// ── Sampler (0.10.0+) ────────────────────────────────────────────
// 16 slots (0–15; others ignored / NO). Hits and key notes: velocity clamped to 1–127, lock-free,
// any thread. Parameters: lock-free reads, remembered before setup and across rebuilds; unknown
// keys ignored, values clamped. loadSamplerSlot's completion runs on a background queue.
+ (void)samplerHit:(int)slot velocity:(int)velocity NS_SWIFT_NAME(samplerHit(_:velocity:));
+ (void)padSamplerHit:(int)slot velocity:(int)velocity touchTimestamp:(double)touchTimestamp entryTimestamp:(double)entryTimestamp NS_SWIFT_NAME(padSamplerHit(_:velocity:touchTimestamp:entryTimestamp:));
+ (void)samplerRelease:(int)slot NS_SWIFT_NAME(samplerRelease(_:));
+ (void)samplerNoteOn:(int)note velocity:(int)velocity NS_SWIFT_NAME(samplerNoteOn(_:velocity:));
+ (void)samplerNoteOff:(int)note NS_SWIFT_NAME(samplerNoteOff(_:));
+ (BOOL)setSamplerSlot:(int)slot params:(NSDictionary<NSString *, id> *)params NS_SWIFT_NAME(setSamplerSlot(_:params:));
+ (BOOL)setSampler:(NSDictionary<NSString *, id> *)settings NS_SWIFT_NAME(setSampler(_:));
+ (NSDictionary<NSString *, id> *)getSamplerState NS_SWIFT_NAME(getSamplerState());
// `params` (partial, nil = none) are applied right before the sample is published, only if it is.
+ (void)loadSamplerSlot:(int)slot
                    uri:(NSString *)uri
                 params:(nullable NSDictionary<NSString *, id> *)params
             completion:(void (^)(NSDictionary<NSString *, id> *_Nullable result, NSString *_Nullable errorCode,
                                  NSString *_Nullable errorMessage))completion
    NS_SWIFT_NAME(loadSamplerSlot(_:uri:params:completion:));
+ (BOOL)unloadSamplerSlot:(int)slot NS_SWIFT_NAME(unloadSamplerSlot(_:));

// ── Transport ────────────────────────────────────────────────────
+ (void)startTransport;
+ (void)stopTransport;
+ (void)setTempo:(double)bpm;
+ (void)setTransportPosition:(double)beat;
+ (double)getTransportPosition;
+ (double)getTempo;
+ (BOOL)isTransportPlaying;
+ (void)setBeatCallback:(ExpoJuceBeatBlock)callback;

// ── Loop sequence, background, Now Playing (0.9.0-rc.5) ─────────
// See ExpoJuceAudioEngine.h. Any thread.
+ (BOOL)setSequenceData:(const double *_Nullable)data count:(NSInteger)count loopBeats:(double)loopBeats fromBeat:(double)fromBeat endBeat:(double)endBeat NS_SWIFT_NAME(setSequence(data:count:loopBeats:fromBeat:endBeat:));
+ (void)setSequenceMuted:(BOOL)muted NS_SWIFT_NAME(setSequenceMuted(_:));
// handler runs on a background serial queue. Returns a token, as for the MIDI input handler.
+ (uint64_t)setEngineEventHandler:(void (^)(NSString *name, NSDictionary<NSString *, id> *body))handler NS_SWIFT_NAME(setEngineEventHandler(_:));
+ (void)clearEngineEventHandler:(uint64_t)token NS_SWIFT_NAME(clearEngineEventHandler(_:));
+ (void)setSequenceNotesListening:(BOOL)listening token:(uint64_t)token NS_SWIFT_NAME(setSequenceNotesListening(_:token:));
+ (void)setBackgroundPolicyKeepAlive:(BOOL)keepAlive idleStopSeconds:(double)idleStopSeconds NS_SWIFT_NAME(setBackgroundPolicy(keepAlive:idleStopSeconds:));
+ (BOOL)setNowPlaying:(nullable NSDictionary<NSString *, id> *)info NS_SWIFT_NAME(setNowPlaying(_:));
+ (BOOL)enableRemoteCommands:(NSArray<NSString *> *)commands NS_SWIFT_NAME(enableRemoteCommands(_:));

@end

NS_ASSUME_NONNULL_END
