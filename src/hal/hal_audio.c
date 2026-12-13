#include "global.h"
#include "hal_audio.h"
#include <pspaudiolib.h>

void hal_audio_init(void) {
    pspAudioInit();
}

void hal_audio_set_channel_callback(int channel, hal_audio_callback_fn cb, void *userdata) {
    pspAudioSetChannelCallback(channel, cb, userdata);
}

void hal_audio_stop_channel(int channel) {
    pspAudioSetChannelCallback(channel, NULL, NULL);
}

void hal_audio_end(void) {
    pspAudioEnd();
}
