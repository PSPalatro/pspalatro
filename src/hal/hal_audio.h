#pragma once

// ponytail: PSP audio channel management. Wraps libpspaudiolib
// (pspAudioInit / pspAudioSetChannelCallback / pspAudioEnd). The
// OggVorbis decoder remains in audio.c — it's a 3rd-party lib, not
// a hardware abstraction.

// Callback signature: called by PSP audio hardware on each buffer refill.
// buf = destination buffer to fill, length = bytes, userdata = passed-through arg.
typedef void (*hal_audio_callback_fn)(void *buf, unsigned int length, void *userdata);

void hal_audio_init(void);
void hal_audio_set_channel_callback(int channel, hal_audio_callback_fn cb, void *userdata);
// Stop a channel's callback: libpspaudiolib zeroes the buffer itself, so no
// app callback runs — used to kill the silence-mixing callback when audio is off.
void hal_audio_stop_channel(int channel);
void hal_audio_end(void);
