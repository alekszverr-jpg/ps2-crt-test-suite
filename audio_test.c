#include <audsrv.h>
#include <loadfile.h>
#include <sbv_patches.h>
#include <math.h>
#include <stdint.h>
#include "audio_test.h"

extern unsigned char audsrv_irx[];
extern unsigned int size_audsrv_irx;
extern unsigned char freesd_irx[];
extern unsigned int size_freesd_irx;

#define SAMPLE_RATE 48000
#define TONE_SAMPLES 4800
#define TONE_BLOCK_SAMPLES 960
#define PULSE_SAMPLES 2400
#define AMPLITUDE 8192

static int ready;
static int playing;
static int last_channel = -1;
static int last_frequency;
static int tone_offset;
static int pulse_offset = PULSE_SAMPLES;
static int16_t silence[TONE_BLOCK_SAMPLES * 2] __attribute__((aligned(128)));
static const char *error_message = "AUDIO NOT INITIALIZED";
static int16_t pcm[TONE_SAMPLES * 2] __attribute__((aligned(128)));
static int16_t pulse_pcm[PULSE_SAMPLES * 2] __attribute__((aligned(128)));
static void generate(int16_t *buffer, int channel, int frequency, int pulse);

int audio_test_init(void)
{
    audsrv_fmt_t format = {SAMPLE_RATE, 16, 2};
    int result = 0;
    if (ready)
        return 0;
    /* A launcher may already have patched LOADFILE. Try the module load
       even if the patch reports that it found no unpatched handler. */
    sbv_patch_enable_lmb();
    if (SifLoadModule("rom0:LIBSD", 0, 0) < 0) {
        if (SifExecModuleBuffer(freesd_irx, size_freesd_irx, 0, 0, &result) < 0 || result == 1) {
            error_message = "ERROR LOADING LIBSD";
            return -1;
        }
    }
    if (SifExecModuleBuffer(audsrv_irx, size_audsrv_irx, 0, 0, &result) < 0 || result == 1) {
        error_message = "ERROR LOADING AUDSRV";
        return -1;
    }
    if (audsrv_init() != 0) {
        error_message = "ERROR INIT AUDSRV";
        return -1;
    }
    if (audsrv_set_format(&format) != 0 || audsrv_set_volume(50) != 0) {
        error_message = "ERROR AUDIO FORMAT OR VOLUME";
        audsrv_quit();
        return -1;
    }
    ready = 1;
    error_message = "";
    generate(pulse_pcm, AUDIO_MONO, 1000, 1);
    return 0;
}

const char *audio_test_error(void)
{
    return error_message;
}

void audio_test_stop(void)
{
    if (ready && playing) {
        audsrv_fmt_t format = {SAMPLE_RATE, 16, 2};
        audsrv_stop_audio();
        audsrv_set_format(&format);
    }
    playing = 0;
    last_channel = -1;
    pulse_offset = PULSE_SAMPLES;
}

void audio_test_quit(void)
{
    audio_test_stop();
    if (ready)
        audsrv_quit();
    ready = 0;
}

static void generate(int16_t *buffer, int channel, int frequency, int pulse)
{
    int i;
    const int samples = pulse ? PULSE_SAMPLES : TONE_SAMPLES;
    for (i = 0; i < samples; ++i) {
        float envelope = 1.0f;
        if (pulse) {
            if (i < 96)
                envelope = i / 96.0f;
            else if (i >= samples - 96)
                envelope = (samples - i) / 96.0f;
        }
        const int16_t sample = (int16_t)(AMPLITUDE * envelope *
            sinf(6.28318530718f * frequency * i / SAMPLE_RATE));
        buffer[2 * i] = channel == AUDIO_RIGHT ? 0 : sample;
        buffer[2 * i + 1] = channel == AUDIO_LEFT ? 0 :
                         channel == AUDIO_PHASE ? -sample : sample;
    }
}

int audio_test_tone(int channel, int frequency)
{
    const int bytes = TONE_BLOCK_SAMPLES * 2 * sizeof(int16_t);
    int queued;
    if (!ready)
        return -1;
    if (last_channel != channel || last_frequency != frequency) {
        audio_test_stop();
        generate(pcm, channel, frequency, 0);
        last_channel = channel;
        last_frequency = frequency;
        tone_offset = 0;
    }
    /* Keep a small queue and never wait for the audio ring to drain. */
    queued = audsrv_queued();
    if (queued < 0) {
        error_message = "ERROR AUDIO QUEUE";
        return -1;
    }
    /* audsrv pre-fills half its ring with silence and does not advance its
       read head while stopped. Always submit the initial block to unmute. */
    while ((!playing || queued < bytes * 2) && audsrv_available() >= bytes) {
        const int remaining = (TONE_SAMPLES - tone_offset) * 4;
        const int requested = remaining < bytes ? remaining : bytes;
        const int sent = audsrv_play_audio((const char *)(pcm + 2 * tone_offset), requested);
        if (sent < 0 || audsrv_get_error() != 0 || sent % 4 != 0) {
            error_message = "ERROR PCM PLAYBACK";
            return -1;
        }
        if (!sent)
            break;
        tone_offset = (tone_offset + sent / 4) % TONE_SAMPLES;
        queued += sent;
        playing = 1;
        if (sent != requested)
            break;
    }
    return 0;
}

int audio_test_pulse(void)
{
    if (!ready)
        return -1;
    pulse_offset = 0;
    last_channel = -1;
    return audio_test_pulse_update();
}

int audio_test_pulse_update(void)
{
    const int bytes = sizeof(silence);
    int queued = audsrv_queued();
    if (!ready || queued < 0) {
        error_message = "ERROR PULSE QUEUE";
        return -1;
    }
    while ((!playing || queued < bytes * 2) && audsrv_available() >= bytes) {
        const int remaining = PULSE_SAMPLES - pulse_offset;
        const int samples = remaining > 0 && remaining < TONE_BLOCK_SAMPLES ?
                            remaining : TONE_BLOCK_SAMPLES;
        const int16_t *data = remaining > 0 ? pulse_pcm + pulse_offset * 2 : silence;
        const int sent = audsrv_play_audio((const char *)data, samples * 4);
        if (sent < 0 || audsrv_get_error() != 0 || sent % 4 != 0) {
            error_message = "ERROR PULSE PLAYBACK";
            return -1;
        }
        if (!sent)
            break;
        if (remaining > 0)
            pulse_offset += sent / 4;
        queued += sent;
        playing = 1;
    }
    return 0;
}
