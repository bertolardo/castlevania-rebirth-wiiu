#pragma once

// Native Wii U host-input bridge. Desktop builds use the SDL platform backend.
void wiiu_input_init();
void wiiu_input_poll();
void wiiu_input_shutdown();
