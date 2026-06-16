#ifndef COMMANDS_H
#define COMMANDS_H

#include "state.h"

/**
 * @file commands.h
 * @brief Dispatcher modules handling specific sentence and query groups.
 * 
 * Each handler returns 1 if it successfully completely matches and processes 
 * the line, or 0 if it fails structurally. Valid checks returning 1 may still 
 * trigger failure constraints (e.g., "Not enough gold") printed to the user.
 */

int handle_gain_commands(GameState *state, const char *line);
int handle_shop_commands(GameState *state, const char *line);
int handle_card_management(GameState *state, const char *line);
int handle_combat_and_interaction(GameState *state, const char *line);
int handle_query_commands(GameState *state, const char *line);

#endif /* COMMANDS_H */
