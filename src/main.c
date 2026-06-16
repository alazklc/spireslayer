#include <stdio.h>
#include <string.h>

#include "spireslayer.h"
#include "state.h"

/*
 * chomp_newline: fgets retains the trailing '\n' from stdin; we must strip it
 * before any keyword/name matching, otherwise the final token would carry a
 * hidden newline and every `*p == '\0'` end-of-line check would fail.
 */

static void chomp_newline(char *line) {
  size_t len = strlen(line);

  if (len > 0 && line[len - 1] == '\n') {
    line[len - 1] = '\0';
  }
}

/*
 * trim_whitespace: Only ASCII spaces (0x20) are trimmed — tabs and other
 * whitespace are intentionally left intact.  The assignment grammar defines
 * whitespace as spaces only, so trimming anything else would silently accept
 * malformed input.
 */
static void trim_whitespace(char *line) {
  // Trim leading spaces
  char *start = line;
  while (*start == ' ')
    start++;

  if (start != line) {
    size_t len = strlen(start);
    memmove(line, start, len + 1);
  }

  // Trim trailing spaces
  size_t len = strlen(line);
  while (len > 0 && line[len - 1] == ' ') {
    line[--len] = '\0';
  }
}

/*
 * execute_line: Prints the "» " prompt BEFORE evaluating the command.
 * The return value convention is inverted relative to typical C usage:
 *   1  → command was valid and fully handled (caller does nothing)
 *   0  → no handler matched; caller must print "INVALID"
 *  -1  → the line was "Exit" (unused path; main's strcmp catches it first)
 */
static int execute_line(GameState *state, const char *line) {
  printf("» ");
  int ret = spire_execute_line(state, line);
  if (ret != 0)
    return ret;
  return 0;
}

int main(void) {
  /* +2 accounts for the trailing '\n' that fgets preserves plus the NUL
   * terminator */
  char line[MAX_LINE_LENGTH + 2];
  GameState state;

  init_game_state(&state);

  while (1) {
    fflush(stdout);

    if (fgets(line, sizeof(line), stdin) == NULL) {
      break;
    }

    chomp_newline(line);
    trim_whitespace(line);

    /* "Exit" is checked here BEFORE dispatching to avoid printing ">> INVALID".
     * This is the only command that terminates the REPL loop. */
    if (strcmp(line, "Exit") == 0) {
      break;
    }

    int status = execute_line(&state, line);

    /* status == 0 means no handler recognised the line; per spec we echo
     * INVALID. status == 1 means the command was already fully processed inside
     * execute_line. */
    if (status == 0) {
      printf("INVALID\n");
    }
  }

  // Ensures we leave no memory leaks when exiting gracefully
  free_game_state(&state);

  return 0;
}