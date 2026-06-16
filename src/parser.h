#ifndef PARSER_H
#define PARSER_H

/**
 * @file parser.h
 * @brief Low-level string parsing primitives for extracting tokens from input paths.
 * 
 * Provides an exact-match token strategy ensuring compliance with specifications such 
 * as reserved keywords, strict integer conditions, and rigid multi-word gap rules.
 */

/**
 * @brief Checks if a parsed word precisely matches any reserved keyword strings.
 * 
 * This guarantees grammar integrity (e.g., stopping entity names from consuming 'Exit').
 */
int is_reserved_keyword(const char *word);

/**
 * @brief Advances the string pointer past any contiguous spacing natively preserving remaining contents.
 */
void skip_whitespace(const char **line);

/**
 * @brief Attempts to exactly match a given keyword block and validates that it stands as its own token.
 * 
 * It ensures the token is followed by a space or the end of the string, preventing partial substring 
 * matches (e.g., preventing 'Bashexhaust' from matching the 'Bash' keyword block).
 */
int match_keyword(const char **line, const char *keyword);

/**
 * @brief Extracts a signed 32-bit positive integer (> 0).
 * 
 * Includes tight logic to instantly trigger failure on leading zeros (e.g., '07'), 
 * non-digit starting characters, or values that would exceed integer limits.
 */
int parse_positive_integer(const char **line, int *value);

/**
 * @brief Dynamically streams multiple tokens for parsing entity names into strings.
 * 
 * Assesses subsequent tokens against reserved keyword constraints and correctly enforces single spaces 
 * between valid consecutive inner tokens in accordance with grammatical constraints.
 */
int parse_name(const char **line, char *out_name);

#endif /* PARSER_H */
