#pragma once

// The engine's output for native code (plain C, safe to include from C, Objective-C, Swift bridging
// headers and C++): what the audio device plays from the engine, as interleaved stereo float frames
// with the host time of each read's first frame, for an app's own native code that records or
// streams it (a video recording's soundtrack, an audio-only take). See OutputTap.h for how it works
// and the README ("Output tap").
//
// One reader at a time, on any thread except the audio thread; poll it every few milliseconds (the
// ring holds about 5 s at 48 kHz; a reader that falls further behind loses whole blocks and resumes
// at the newest one, with correct times). Opening costs nothing on the audio thread; while closed,
// nothing is copied.
//
// Linking weakly. Code that must also run without this library (or with an older version) looks the
// functions up at run time:
//
//     typedef int (*ExpoJuceOutputTapOpenFn)(double *, int *);
//     typedef int (*ExpoJuceOutputTapReadFn)(float *, int, uint64_t *);
//     typedef void (*ExpoJuceOutputTapCloseFn)(void);
//     ExpoJuceOutputTapOpenFn open = (ExpoJuceOutputTapOpenFn)dlsym(RTLD_DEFAULT, "expojuce_output_tap_open");
//
// A release build that strips global symbols from the executable hides them from dlsym; the
// ExpoJuceBridge class methods outputTapOpenFunction, outputTapReadFunction and
// outputTapCloseFunction return the same pointers through the Objective-C runtime, which stripping
// does not affect (as midiInputBytesFunction does for ExpoJuceMidiInput.h).

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// What read returns besides a frame count.
#define EXPOJUCE_OUTPUT_TAP_CLOSED (-1)
// The device restarted at another sample rate: close, open again, and start a new file or stream.
#define EXPOJUCE_OUTPUT_TAP_FORMAT_CHANGED (-2)

// Starts copying the output. Sets the sample rate and channel count (always 2) the frames will have:
// the device's rate, or the last one it ran at when the engine is not running yet (frames arrive once
// it is). Returns 1. Safe at any time, before setup included; the first call allocates the ring
// (about 2 MiB, kept for the process's life).
int expojuce_output_tap_open(double *sampleRate, int *channels);

// Copies up to `maxFrames` interleaved stereo frames into `interleaved` (2 × maxFrames floats),
// oldest first, and sets `hostTime` to the first one's host time in mach_absolute_time units (the
// device's render time stamp for its block; CMClockMakeHostTimeFromSystemUnits takes it). Returns
// the number of frames copied (0 when none are waiting), EXPOJUCE_OUTPUT_TAP_CLOSED or
// EXPOJUCE_OUTPUT_TAP_FORMAT_CHANGED. Never blocks.
int expojuce_output_tap_read(float *interleaved, int maxFrames, uint64_t *hostTime);

// Stops copying. Frames not read yet are dropped.
void expojuce_output_tap_close(void);

#ifdef __cplusplus
}
#endif
