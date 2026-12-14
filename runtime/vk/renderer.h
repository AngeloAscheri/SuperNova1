// What the renderer (runtime/vk) gives the rest of the runtime.
#pragma once
#include <SDL3/SDL_events.h>
#include <stdbool.h>
#include <stdint.h>

uint64_t renderer_present_count(void);  // frames the game has presented, over in-place reboots too
uint64_t vk_frame_counter(void);        // the same
void input_handle_event(const SDL_Event *e);
bool input_user_blocked(const SDL_Event *e);
