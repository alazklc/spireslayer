#include "parser.h"
#include <ctype.h>
#include <string.h>
#include <stdlib.h>

// Global list of reserved keywords that cannot serve as exact standalone entity names.
static const char *RESERVED_KEYWORDS[] = {
    "Ironclad", "gains",  "gold",     "max",     "hp",      "card",
    "relic",    "potion", "buys",     "for",     "removes", "upgraded",
    "upgrades", "enters", "room",     "learns",  "is",      "effective",
    "against",  "fights", "heals",    "takes",   "damage",  "discards",
    "sells",    "marks",  "as",       "exhaust", "Total",   "Floor",
    "Where",    "Deck",   "size",     "Relics",  "Potions", "What",
    "Defeated", "Health", "Exhausts", "Exit",    NULL};

int is_reserved_keyword(const char *word) {
  for (int i = 0; RESERVED_KEYWORDS[i] != NULL; i++) {
    if (strcmp(word, RESERVED_KEYWORDS[i]) == 0)
      return 1;
  }
  return 0;
}

void skip_whitespace(const char **line) {
  while (**line == ' ') {
    (*line)++;
  }
}

int match_keyword(const char **line, const char *keyword) {
  skip_whitespace(line);
  size_t len = strlen(keyword);
  // Use strncmp to guarantee exact characters are matched length-wise
  /* Exact token boundary check: after matching the prefix via strncmp, the very next
   * character MUST be either a space or the physical end of the string. This prevents
   * dangerous prefix matches (e.g., matching the keyword "Bash" against the user's
   * card named "Bashexhaust"). */
  if (strncmp(*line, keyword, len) == 0) {
    char next = (*line)[len];
    if (next == ' ' || next == '\0') {
      *line += len;
      skip_whitespace(line);
      return 1;
    }
  }
  return 0;
}

int parse_positive_integer(const char **line, int *value) {
  skip_whitespace(line);
  /* The assignment strictly outlaws 0 and leading zeros natively (e.g. "07").
   * Returning early on '0' gracefully handles these edge cases by intentionally
   * failing the parse chain, falling through to the INVALID prompt. */
  if (**line == '0')
    return 0; // Strictly forbids zero or any leading zeros
  if (!isdigit((unsigned char)**line))
    return 0;

  long long numeric_val = 0;
  while (isdigit((unsigned char)**line)) {
    numeric_val = numeric_val * 10 + (**line - '0');
    /* Safe 32-bit overflow guard. Accumulation into a long long allows measuring
     * beyond standard 32-bit limits accurately so we can predictably reject 
     * giant erroneous inputs rather than silently overflowing. */
    if (numeric_val > 2147483647LL)
      return 0; // Guard against integer overflow checks out to max 32-bit bound
    (*line)++;
  }
  *value = (int)numeric_val;
  skip_whitespace(line);
  return 1;
}

int parse_name(const char **line, char *out_name) {
  skip_whitespace(line);
  out_name[0] = '\0';
  int insert_idx = 0;
  int is_first_word = 1;

  const char *start = *line;

  while (isalpha((unsigned char)*start)) {
    char word[1024];
    int w_idx = 0;
    const char *word_start = start;

    while (isalpha((unsigned char)*start)) {
      word[w_idx++] = *start;
      start++;
    }
    word[w_idx] = '\0';

    // Cease grabbing trailing string if we step onto a reserved bounding entity
    if (is_reserved_keyword(word)) {
      start = word_start;
      break;
    }

    if (!is_first_word) {
      out_name[insert_idx++] = ' ';
    }
    strcpy(&out_name[insert_idx], word);
    insert_idx += w_idx;
    is_first_word = 0;

    /*
     * Ensures exact consecutive single word spacing by looking ahead. 
     * Verifies spacing isn't an arbitrary multi-gap void.
     * This peek-ahead logic prevents consuming the single space if the following
     * token turns out NOT to be part of the name (e.g. it's a reserved keyword),
     * ensuring that commands like "fights Goblin for 10 gold" parse "Goblin"
     * clean without eating the space before "for".
     */
    if (*start == ' ' && isalpha((unsigned char)*(start + 1))) {
      const char *next_start = start + 1;
      char next_word[1024];
      int n_idx = 0;
      const char *temp = next_start;
      
      while (isalpha((unsigned char)*temp)) {
        next_word[n_idx++] = *temp;
        temp++;
      }
      next_word[n_idx] = '\0';

      // Sub-evaluate if upcoming token is reserved, preventing absorption of command tokens.
      if (is_reserved_keyword(next_word)) {
        break;
      }
      start++; // Safely advance over validating single space
    } else {
      break;
    }
  }

  // Entire parse fails if no valid alphabetic identifiers were found at all.
  if (is_first_word) {
    return 0;
  }

  out_name[insert_idx] = '\0';
  *line = start;
  skip_whitespace(line);
  return 1;
}
