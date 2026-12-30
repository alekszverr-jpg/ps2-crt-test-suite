#ifndef AUDIO_TEST_H
#define AUDIO_TEST_H

enum { AUDIO_LEFT, AUDIO_RIGHT, AUDIO_MONO, AUDIO_PHASE, AUDIO_CHANNEL_COUNT };
int audio_test_init(void);
void audio_test_stop(void);
void audio_test_quit(void);
int audio_test_tone(int channel, int frequency);
int audio_test_pulse(void);
int audio_test_pulse_update(void);
const char *audio_test_error(void);

#endif
