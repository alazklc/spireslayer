#ifndef SPIRESLAYER_H
#define SPIRESLAYER_H

#include "state.h"

/**
 * @file spireslayer.h
 * @brief Dispatcher header tying together the core line execution process.
 */

/**
 * @brief Main execution function checking the line against all modular handles recursively.
 * @param state The initialized game state abstraction context tracking scalar numbers.
 * @param line Complete line buffer excluding newline artifacts.
 * @return Returns 1 for handled commands, 0 for invalid syntax paths, and -1 for Exit directive.
 */
int spire_execute_line(GameState *state, const char *line);

#endif /* SPIRESLAYER_H */
