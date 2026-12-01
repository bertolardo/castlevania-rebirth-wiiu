#pragma once
#include <cstdint>

bool wiiu_audio_init();
void wiiu_audio_push(const int16_t* interleavedStereo, int frames);
void wiiu_audio_shutdown();
