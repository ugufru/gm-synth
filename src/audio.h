#ifndef AUDIO_H
#define AUDIO_H

#include <stdbool.h>
#include <stdint.h>

bool audio_init(void);
void audio_cleanup(void);
void audio_send_midi(uint32_t status, uint32_t data1, uint32_t data2);

#endif
