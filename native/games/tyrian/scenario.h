#ifndef NATIVE_TYRIAN_SCENARIO_H
#define NATIVE_TYRIAN_SCENARIO_H
#include <SDL.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "port_keyboard.h"
/* Linked only in selftest builds. Wrappers observe the real upstream menus;
 * input is emitted as SDL events, never by changing the engine's game state. */
bool native_scenario_init(void);
uint32_t native_scenario_path_signature(void);
bool native_scenario_active(void);
uint64_t native_scenario_duration_us(void);
int native_scenario_poll(SDL_Event *event);
void native_scenario_gameplay(bool entered);
void native_scenario_simulation(void);
void native_scenario_frame(void);
bool native_scenario_pass(void);
void native_scenario_report(FILE *out);
bool native_scenario_keyboard_enabled(void);
bool native_scenario_score_enabled(void);
void native_scenario_keyboard_input(const PortKeyboard *editor,PortInput *input);
void native_scenario_operation(bool entering,bool saving,unsigned slot);
#endif
