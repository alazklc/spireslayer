#include "spireslayer.h"
#include "commands.h"
#include "parser.h"

/**
 * Acts as the centralized routing hub parsing arbitrary interactive commands.
 * Elegantly pipes string requests into sub-category helpers for structured
 * isolation.
 */
int spire_execute_line(GameState *state, const char *line) {
  skip_whitespace(&line);

  /* Edge case: blank lines (or lines that were only whitespace) must return 0
   * so the caller prints "INVALID" — the spec requires every non-Exit input
   * to produce exactly one output line. */
  if (*line == '\0')
    return 0;

  /* The order below matters only for performance, not correctness: each handler
   * independently re-parses the full `line` from the start, so there is no
   * cross-handler dependency.  A handler returns 1 if it fully consumed the
   * line (even on semantic errors like "Not enough gold"), which short-circuits
   * the chain. */
  if (handle_gain_commands(state, line))
    return 1;
  if (handle_shop_commands(state, line))
    return 1;
  if (handle_card_management(state, line))
    return 1;
  if (handle_combat_and_interaction(state, line))
    return 1;
  if (handle_query_commands(state, line))
    return 1;

  /* Defensive fallback: main.c already handles "Exit" before reaching this
   * function, so this branch is effectively unreachable during normal
   * execution. It exists as a safety net in case execute_line is invoked from a
   * context that does NOT pre-check Exit. */
  const char *p = line;
  if (match_keyword(&p, "Exit") && *p == '\0') {
    return -1;
  }

  // INVALID string format reached since no modular semantic structures matched
  // cleanly
  return 0;
}
